/* The parent-to-child signal channel (docs/design/windows_process_signals.md): an unnamed section
 * holding one atomic word -- the receiver's PID (0 while unclaimed) in the high half, the pending bits
 * in the low half -- and an event that only hurries the receiver. The word is the only record of an
 * accepted request: the sender sets a bit and never takes it back, and the receiver removes it at the
 * moment of delivery. */
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <string.h>

#include <private/crt_signal.h>
#include <private/crt_signal_backend.h>
#include <private/crt_signal_channel.h>

typedef void* HANDLE;
typedef unsigned long DWORD;
typedef int BOOL;
#define CRT_WINAPI __stdcall

__declspec(dllimport) HANDLE CRT_WINAPI CreateFileMappingA(HANDLE file, void* attributes, DWORD protect,
                                                           DWORD size_high, DWORD size_low, const char* name);
__declspec(dllimport) void* CRT_WINAPI MapViewOfFile(HANDLE mapping, DWORD access, DWORD offset_high,
                                                     DWORD offset_low, size_t bytes);
__declspec(dllimport) BOOL CRT_WINAPI UnmapViewOfFile(const void* address);
__declspec(dllimport) HANDLE CRT_WINAPI CreateEventA(void* attributes, BOOL manual_reset, BOOL initial,
                                                     const char* name);
__declspec(dllimport) BOOL CRT_WINAPI SetEvent(HANDLE event);
__declspec(dllimport) BOOL CRT_WINAPI CloseHandle(HANDLE handle);
__declspec(dllimport) HANDLE CRT_WINAPI GetCurrentProcess(void);
__declspec(dllimport) DWORD CRT_WINAPI GetCurrentProcessId(void);
__declspec(dllimport) BOOL CRT_WINAPI DuplicateHandle(HANDLE source_process, HANDLE source, HANDLE target_process,
                                                      HANDLE* target, DWORD access, BOOL inherit, DWORD options);
__declspec(dllimport) BOOL CRT_WINAPI WriteProcessMemory(HANDLE process, void* address, const void* buffer,
                                                         size_t size, size_t* written);
__declspec(dllimport) DWORD CRT_WINAPI WaitForSingleObject(HANDLE handle, DWORD milliseconds);
__declspec(dllimport) unsigned long long CRT_WINAPI GetTickCount64(void);
__declspec(dllimport) void CRT_WINAPI Sleep(DWORD milliseconds);
__declspec(dllimport) BOOL CRT_WINAPI SwitchToThread(void);
__declspec(dllimport) HANDLE CRT_WINAPI CreateThread(void* attributes, size_t stack_size,
                                                     DWORD(CRT_WINAPI* start)(void*), void* parameter, DWORD flags,
                                                     DWORD* thread_id);

#define CHANNEL_VERSION 1U
#define CHANNEL_BYTES 4096U
#define PAGE_READWRITE_FLAG 0x04UL
#define FILE_MAP_ALL 0x000F001FUL
#define DUPLICATE_SAME_ACCESS_FLAG 0x2UL
/* How often the receiver rereads the word without being told to: the longest a failed notification
 * delays an accepted request. */
#define RECHECK_MILLISECONDS 1000UL
/* How long after the spawn kill() still waits for a child to claim its channel. */
#define CLAIM_GRACE_MILLISECONDS 2000ULL
#define SENDER_SLOTS 1024
#define CHANNEL_SIGNAL_MAX 32
/* A process in a group looks at the group's counter this often: nothing hurries it, since the one
 * event a member has is its parent's. */
#define GROUP_RECHECK_MILLISECONDS 100UL
#define SIGNAL_TERM 15

struct channel_shared {
  uint32_t version;
  uint32_t reserved;
  volatile uint64_t word;
};

struct sender_entry {
  unsigned long pid;
  struct crt_signal_channel channel;
  unsigned long long started;
};

static struct sender_entry senders[SENDER_SLOTS];
/* For tests: send without the notification, as if it had failed. */
int __crt_windows_channel_test_mute;
static volatile long senders_lock;

static struct crt_signal_channel own;   /* the channel this process was given */
/* The group this process is a member of: a section whose one word counts the SIGTERM requests sent
 * to it, and how many of them this process has taken (docs/design/windows_process_signals.md). */
static struct crt_signal_channel own_group;
static volatile uint64_t own_group_seen;
static volatile long own_claimed;       /* 1 once this process is its receiver */
static unsigned long own_parent;        /* who sends on it */
/* The receiver must not outlive the last CRT thread: Windows ends a process only with its last
 * thread, and pthread_exit() of the last one has to end it. */
enum { RECEIVER_NONE, RECEIVER_RUNNING, RECEIVER_STOPPING };
static volatile long receiver_state;
static volatile long exec_state;    /* CRT_CHANNEL_EXEC_* */
static volatile long ending_lock;   /* between execve() changing state and a default action */
static unsigned long exec_mask;     /* the mask that crossed the execve() */
static struct crt_signal_channel forking;
static uint64_t fork_inbox[CRT_SIGNAL_CHANNEL_VALUES];          /* written into a fork() child by its parent */

int __crt_windows_signal_blocked_everywhere(int sig);
int __crt_windows_signal_external(int sig, int on_receiver, unsigned long sender);
unsigned long __crt_windows_signal_current_mask(void);
void __crt_windows_signal_give_back(void);

static void lock_senders(void) {
  while (__atomic_exchange_n(&senders_lock, 1, __ATOMIC_ACQUIRE) != 0) {
    SwitchToThread();
  }
}

static void unlock_senders(void) {
  __atomic_store_n(&senders_lock, 0, __ATOMIC_RELEASE);
}

int __crt_windows_channel_create(struct crt_signal_channel* channel) {
  struct channel_shared* shared;

  memset(channel, 0, sizeof(*channel));
  channel->section = CreateFileMappingA((HANDLE)(long long)-1, 0, PAGE_READWRITE_FLAG, 0, CHANNEL_BYTES, 0);
  channel->event = CreateEventA(0, 0, 0, 0);
  if (channel->section != 0) {
    channel->view = MapViewOfFile(channel->section, FILE_MAP_ALL, 0, 0, CHANNEL_BYTES);
  }
  if (channel->view == 0 || channel->event == 0) {
    __crt_windows_channel_discard(channel);
    return -1;
  }
  shared = (struct channel_shared*)channel->view;
  shared->version = CHANNEL_VERSION;
  return 0;
}

void __crt_windows_channel_discard(struct crt_signal_channel* channel) {
  if (channel->view != 0) {
    UnmapViewOfFile(channel->view);
  }
  if (channel->section != 0) {
    CloseHandle(channel->section);
  }
  if (channel->event != 0) {
    CloseHandle(channel->event);
  }
  memset(channel, 0, sizeof(*channel));
}

/* `group` is the group the child joins, or 0 for this process's own: whoever starts a process from
 * inside a group puts it in that group, unless it starts a group of its own. */
static void give(const struct crt_signal_channel* channel, void* process, unsigned long parent,
                 const struct crt_signal_channel* group, uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]) {
  HANDLE section = 0;
  HANDLE event = 0;
  HANDLE given = 0;
  const struct crt_signal_channel* in = group != 0 ? group : &own_group;

  memset(values, 0, CRT_SIGNAL_CHANNEL_VALUES * sizeof(values[0]));
  if (channel->section == 0 || channel->event == 0 ||
      !DuplicateHandle(GetCurrentProcess(), channel->section, process, &section, 0, 0, DUPLICATE_SAME_ACCESS_FLAG) ||
      !DuplicateHandle(GetCurrentProcess(), channel->event, process, &event, 0, 0, DUPLICATE_SAME_ACCESS_FLAG)) {
    return;
  }
  values[0] = (uint64_t)(uintptr_t)section;
  values[1] = (uint64_t)(uintptr_t)event;
  values[2] = parent;
  if (in->section != 0 &&
      DuplicateHandle(GetCurrentProcess(), in->section, process, &given, 0, 0, DUPLICATE_SAME_ACCESS_FLAG)) {
    values[3] = (uint64_t)(uintptr_t)given;
    /* What the child has yet to take: for a group this process belongs to, what it has not taken itself. */
    values[4] = group != 0 ? (group->view != 0 ? ((struct channel_shared*)group->view)->word : 0)
                           : __atomic_load_n(&own_group_seen, __ATOMIC_SEQ_CST);
  }
}

void __crt_windows_channel_give(const struct crt_signal_channel* channel, void* process,
                                const struct crt_signal_channel* group, uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]) {
  give(channel, process, GetCurrentProcessId(), group, values);
}

int __crt_windows_group_create(struct crt_signal_channel* group) {
  struct channel_shared* shared;

  memset(group, 0, sizeof(*group));
  group->section = CreateFileMappingA((HANDLE)(long long)-1, 0, PAGE_READWRITE_FLAG, 0, CHANNEL_BYTES, 0);
  if (group->section != 0) {
    group->view = MapViewOfFile(group->section, FILE_MAP_ALL, 0, 0, CHANNEL_BYTES);
  }
  if (group->view == 0) {
    __crt_windows_channel_discard(group);
    return -1;
  }
  shared = (struct channel_shared*)group->view;
  shared->version = CHANNEL_VERSION;
  return 0;
}

void __crt_windows_group_post(const struct crt_signal_channel* group) {
  (void)__atomic_fetch_add(&((struct channel_shared*)group->view)->word, 1, __ATOMIC_SEQ_CST);
}

/* setpgid(0, 0): this process is a member of the group `section` (a handle it was given) from now
 * on, and of no other. The old view stays mapped: a receiver may be reading it. */
void __crt_windows_group_adopt(void* section) {
  void* view = MapViewOfFile(section, FILE_MAP_ALL, 0, 0, CHANNEL_BYTES);
  HANDLE old = own_group.section;

  if (view == 0 || ((struct channel_shared*)view)->version != CHANNEL_VERSION) {
    return;
  }
  __atomic_store_n(&own_group_seen, ((struct channel_shared*)view)->word, __ATOMIC_SEQ_CST);
  own_group.section = section;
  __atomic_store_n(&own_group.view, view, __ATOMIC_SEQ_CST);
  if (old != 0) {
    CloseHandle(old);
  }
}

void __crt_windows_channel_remember(unsigned long pid, struct crt_signal_channel* channel) {
  int i;

  if (channel->view == 0) {
    return;
  }
  lock_senders();
  for (i = 0; i < SENDER_SLOTS; ++i) {
    if (senders[i].pid == 0) {
      senders[i].pid = pid;
      senders[i].channel = *channel;
      senders[i].started = GetTickCount64();
      memset(channel, 0, sizeof(*channel));
      break;
    }
  }
  unlock_senders();
  __crt_windows_channel_discard(channel); /* a full table: that child cannot be signalled */
}

void __crt_windows_channel_forget(unsigned long pid) {
  struct crt_signal_channel gone;
  int i;

  memset(&gone, 0, sizeof(gone));
  lock_senders();
  for (i = 0; i < SENDER_SLOTS; ++i) {
    if (pid != 0 && senders[i].pid == pid) {
      gone = senders[i].channel;
      memset(&senders[i], 0, sizeof(senders[i]));
      break;
    }
  }
  unlock_senders();
  __crt_windows_channel_discard(&gone);
}

long __crt_windows_channel_send(unsigned long pid, int sig, void* process) {
  uint64_t bit = (uint64_t)1 << (unsigned int)(sig - 1);

  for (;;) {
    int claimed = 0;
    int found = 0;
    unsigned long long started = 0;
    int i;

    lock_senders();
    for (i = 0; i < SENDER_SLOTS; ++i) {
      if (senders[i].pid == pid) {
        struct channel_shared* shared = (struct channel_shared*)senders[i].channel.view;
        uint64_t word = __atomic_load_n(&shared->word, __ATOMIC_SEQ_CST);

        found = 1;
        started = senders[i].started;
        while ((word >> 32) != 0 && !claimed) {
          claimed = __atomic_compare_exchange_n(&shared->word, &word, word | bit, 0, __ATOMIC_SEQ_CST,
                                                __ATOMIC_SEQ_CST);
        }
        if (claimed && !__crt_windows_channel_test_mute) {
          SetEvent(senders[i].channel.event);
        }
        break;
      }
    }
    unlock_senders();
    if (claimed) {
      return 0;
    }
    if (!found) {
      return -ENOSYS;
    }
    /* Unclaimed: still starting, or never going to. */
    if (WaitForSingleObject(process, 0) == 0) {
      return -ESRCH;
    }
    if (GetTickCount64() - started >= CLAIM_GRACE_MILLISECONDS) {
      return -ENOSYS;
    }
    Sleep(1);
  }
}

void __crt_windows_channel_inherit(const uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]) {
  if (values[0] != 0 && values[1] != 0) {
    own.section = (void*)(uintptr_t)values[0];
    own.event = (void*)(uintptr_t)values[1];
    own_parent = (unsigned long)values[2];
    own_group.section = (void*)(uintptr_t)values[3];
    __atomic_store_n(&own_group_seen, values[4], __ATOMIC_SEQ_CST);
  }
}

void __crt_windows_channel_pass_on(void* process, uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]) {
  give(&own, process, own_parent, 0, values);
}

/* Takes back a request a thread was chosen for and did not run: it is process-pending again. */
void __crt_windows_channel_return(unsigned long bits) {
  if (bits != 0 && __atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) != 0) {
    (void)__atomic_fetch_or(&((struct channel_shared*)own.view)->word, (uint64_t)bits, __ATOMIC_SEQ_CST);
    SetEvent(own.event);
  }
}

/* A handler returned, and with it a mask: look again now rather than at the next recheck. */
void __crt_windows_channel_kick(void) {
  if (__atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) != 0 &&
      (__atomic_load_n(&((struct channel_shared*)own.view)->word, __ATOMIC_SEQ_CST) & 0xffffffffULL) != 0) {
    SetEvent(own.event);
  }
}

static void lock_ending(void) {
  while (__atomic_exchange_n(&ending_lock, 1, __ATOMIC_ACQUIRE) != 0) {
    SwitchToThread();
  }
}

static void unlock_ending(void) {
  __atomic_store_n(&ending_lock, 0, __ATOMIC_RELEASE);
}

void __crt_windows_channel_execing(int execing) {
  if (execing == CRT_CHANNEL_EXEC_STARTING) {
    /* What a thread was chosen for and has not run crosses the execve() as pending. */
    __crt_windows_signal_give_back();
    exec_mask = __crt_windows_signal_current_mask();
  }
  lock_ending(); /* a default action already under way ends the process first */
  __atomic_store_n(&exec_state, execing, __ATOMIC_SEQ_CST);
  unlock_ending();
  if (execing != CRT_CHANNEL_EXEC_STARTING && __atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) != 0) {
    SetEvent(own.event);
  }
}

/* A SIGTERM sent to the group this process belongs to is a request on its own channel, as if its
 * parent had sent it: every member looks for itself, whoever its parent is or was. Only the
 * receiver counts: a waiter that handed the channel to an execve() successor leaves it to that. */
static void take_group_request(struct channel_shared* shared, uint64_t self) {
  void* view = __atomic_load_n(&own_group.view, __ATOMIC_ACQUIRE);
  uint64_t seen;
  uint64_t counted;

  if (view == 0) {
    return;
  }
  counted = __atomic_load_n(&((struct channel_shared*)view)->word, __ATOMIC_SEQ_CST);
  seen = __atomic_load_n(&own_group_seen, __ATOMIC_SEQ_CST);
  while (counted != seen) {
    if (__atomic_compare_exchange_n(&own_group_seen, &seen, counted, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
      uint64_t word = __atomic_load_n(&shared->word, __ATOMIC_SEQ_CST);
      uint64_t bit = (uint64_t)1 << (SIGNAL_TERM - 1);

      while ((word >> 32) == self &&
             !__atomic_compare_exchange_n(&shared->word, &word, word | bit, 0, __ATOMIC_SEQ_CST,
                                          __ATOMIC_SEQ_CST)) {
      }
      break;
    }
  }
}

/* Test hooks that hold open the two windows between the receiver and a thread that unblocks (see
 * kill_child_sigterm_test). */
#define TEST_UNBLOCKER_LATE 1  /* an unblocking thread lets the receiver look first */
#define TEST_RECEIVER_SLOW 2   /* the receiver is slow to hand over what it took */
#define TEST_RECEIVER_PAUSE 4  /* the receiver stops once between its looks, and then sets ... */
#define TEST_RECEIVER_PAUSED 8 /* ... this */
/* 16: a thread starting as the last other one leaves (signal_backend.c)
 * 32: a spawn or execve() stops with its child just created (syscall.c) */
volatile int __crt_windows_channel_test_hold;

static void test_pause_between_looks(int on_receiver) {
  if (on_receiver && (__crt_windows_channel_test_hold & TEST_RECEIVER_PAUSE) != 0) {
    __crt_windows_channel_test_hold =
        (__crt_windows_channel_test_hold & ~TEST_RECEIVER_PAUSE) | TEST_RECEIVER_PAUSED;
    Sleep(300);
  }
}

/* Non-zero while the receiver may hold a request that is in neither place a thread looks: off the
 * channel, and not yet pending on a thread. */
static volatile long handing_over;

/* For a thread that unblocked a signal, after its own look at the channel: what the receiver took
 * before that look is pending on a thread once this returns. */
void __crt_windows_channel_settle(void) {
  while (__atomic_load_n(&handing_over, __ATOMIC_SEQ_CST) != 0) {
    SwitchToThread();
  }
}

static void deliver(int on_receiver) {
  struct channel_shared* shared;
  uint64_t self = (uint64_t)GetCurrentProcessId();
  int sig;

  if (__atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) == 0) {
    return;
  }
  shared = (struct channel_shared*)own.view;
  if (!on_receiver && (__crt_windows_channel_test_hold & TEST_UNBLOCKER_LATE) != 0) {
    SetEvent(own.event);
    Sleep(500);
  }
  take_group_request(shared, self);
  for (sig = 1; sig < CHANNEL_SIGNAL_MAX; ++sig) {
    uint64_t bit = (uint64_t)1 << (unsigned int)(sig - 1);
    uint64_t word = __atomic_load_n(&shared->word, __ATOMIC_SEQ_CST);
    enum crt_signal_disposition disposition;
    long state;
    int blocked;

    if ((word & bit) == 0) {
      continue;
    }
    state = __atomic_load_n(&exec_state, __ATOMIC_SEQ_CST);
    if (state == CRT_CHANNEL_EXEC_STARTING) {
      continue;
    }
    /* The mask first, the disposition after it: a thread that installs a handler and then unblocks
     * must not be seen as unblocked with the disposition it had before. */
    blocked = state == CRT_CHANNEL_EXEC_WAITING ? (exec_mask & (unsigned long)bit) != 0
                                                : __crt_windows_signal_blocked_everywhere(sig);
    test_pause_between_looks(on_receiver);
    if (blocked) {
      continue;
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    disposition = __crt_signal_disposition(sig);
    if (state == CRT_CHANNEL_EXEC_WAITING && disposition == CRT_SIGNAL_CAUGHT) {
      disposition = CRT_SIGNAL_DEFAULT; /* the old image's handler never runs */
    }
    if (disposition == CRT_SIGNAL_DEFAULT) {
      /* Taken under the lock execve() takes: no successor is half made when the process ends. */
      lock_ending();
      if (__atomic_load_n(&exec_state, __ATOMIC_SEQ_CST) == CRT_CHANNEL_EXEC_STARTING) {
        unlock_ending();
        continue;
      }
    }
    if (on_receiver) {
      __atomic_fetch_add(&handing_over, 1, __ATOMIC_SEQ_CST); /* before the request leaves the channel */
    }
    for (;;) {
      if ((word & bit) == 0 || (word >> 32) != self) {
        break; /* another thread delivered it, or this process is no longer the receiver */
      }
      if (__atomic_compare_exchange_n(&shared->word, &word, word & ~bit, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
        if (disposition == CRT_SIGNAL_DEFAULT) {
          (void)__crt_signal_backend_default_action(sig);
        } else if (disposition == CRT_SIGNAL_CAUGHT) {
          if (on_receiver && (__crt_windows_channel_test_hold & TEST_RECEIVER_SLOW) != 0) {
            Sleep(800);
          }
          if (!__crt_windows_signal_external(sig, on_receiver, own_parent)) {
            __crt_windows_channel_return((unsigned long)bit); /* blocked meanwhile */
          }
        }
        break;
      }
    }
    if (on_receiver) {
      __atomic_fetch_sub(&handing_over, 1, __ATOMIC_SEQ_CST);
    }
    if (disposition == CRT_SIGNAL_DEFAULT) {
      unlock_ending(); /* another thread took it first */
    }
  }
}

void __crt_windows_channel_deliver(void) {
  deliver(0);
}

static DWORD CRT_WINAPI receiver_main(void* argument) {
  (void)argument;
  for (;;) {
    long stopping = RECEIVER_STOPPING;

    if (__atomic_compare_exchange_n(&receiver_state, &stopping, RECEIVER_NONE, 0, __ATOMIC_SEQ_CST,
                                    __ATOMIC_SEQ_CST)) {
      return 0;
    }
    deliver(1);
    /* An execve() successor that has claimed the channel receives on it from now on. This thread
     * must leave the event to it: the event wakes one waiter. */
    if (__atomic_load_n(&exec_state, __ATOMIC_SEQ_CST) == CRT_CHANNEL_EXEC_WAITING &&
        (__atomic_load_n(&((struct channel_shared*)own.view)->word, __ATOMIC_SEQ_CST) >> 32) !=
            (uint64_t)GetCurrentProcessId()) {
      __atomic_store_n(&receiver_state, RECEIVER_NONE, __ATOMIC_SEQ_CST);
      SetEvent(own.event);
      return 0;
    }
    (void)WaitForSingleObject(own.event, own_group.view != 0 ? GROUP_RECHECK_MILLISECONDS : RECHECK_MILLISECONDS);
  }
}

static int start_receiver(void) {
  HANDLE thread = CreateThread(0, 0x10000, receiver_main, 0, 0x00010000UL /* STACK_SIZE_PARAM_IS_A_RESERVATION */, 0);

  if (thread == 0) {
    return -1;
  }
  CloseHandle(thread);
  return 0;
}

void __crt_windows_channel_last_thread_ended(void) {
  long running = RECEIVER_RUNNING;

  if (__atomic_compare_exchange_n(&receiver_state, &running, RECEIVER_STOPPING, 0, __ATOMIC_SEQ_CST,
                                  __ATOMIC_SEQ_CST)) {
    SetEvent(own.event);
  }
}

/* A thread that was still starting when the others ended brings the receiver back. */
void __crt_windows_channel_thread_started(void) {
  long expected = RECEIVER_STOPPING;

  if (__atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) == 0 ||
      __atomic_compare_exchange_n(&receiver_state, &expected, RECEIVER_RUNNING, 0, __ATOMIC_SEQ_CST,
                                  __ATOMIC_SEQ_CST)) {
    return;
  }
  expected = RECEIVER_NONE;
  if (__atomic_compare_exchange_n(&receiver_state, &expected, RECEIVER_RUNNING, 0, __ATOMIC_SEQ_CST,
                                  __ATOMIC_SEQ_CST) &&
      start_receiver() != 0) {
    __atomic_store_n(&receiver_state, RECEIVER_NONE, __ATOMIC_SEQ_CST);
  }
}

void __crt_windows_channel_claim(void) {
  struct channel_shared* shared;
  uint64_t word;

  if (own.section == 0 || __atomic_load_n(&own_claimed, __ATOMIC_ACQUIRE) != 0) {
    return;
  }
  own.view = MapViewOfFile(own.section, FILE_MAP_ALL, 0, 0, CHANNEL_BYTES);
  if (own.view == 0) {
    return;
  }
  shared = (struct channel_shared*)own.view;
  if (shared->version != CHANNEL_VERSION) {
    return;
  }
  if (own_group.section != 0) {
    void* view = MapViewOfFile(own_group.section, FILE_MAP_ALL, 0, 0, CHANNEL_BYTES);

    if (view != 0 && ((struct channel_shared*)view)->version == CHANNEL_VERSION) {
      __atomic_store_n(&own_group.view, view, __ATOMIC_RELEASE);
    }
  }
  /* The thread first: a claimed channel must have someone reading it. It does nothing until
   * own_claimed is set. */
  receiver_state = RECEIVER_RUNNING;
  if (start_receiver() != 0) {
    receiver_state = RECEIVER_NONE;
    return;
  }
  word = __atomic_load_n(&shared->word, __ATOMIC_SEQ_CST);
  while (!__atomic_compare_exchange_n(&shared->word, &word,
                                      (word & 0xffffffffULL) | ((uint64_t)GetCurrentProcessId() << 32), 0,
                                      __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
  }
  __atomic_store_n(&own_claimed, 1, __ATOMIC_RELEASE);
  SetEvent(own.event);
}

void __crt_windows_channel_fork_set(const struct crt_signal_channel* channel) {
  if (channel != 0) {
    forking = *channel;
  } else {
    memset(&forking, 0, sizeof(forking));
  }
}

void __crt_windows_channel_fork_hook(void* process) {
  uint64_t values[CRT_SIGNAL_CHANNEL_VALUES];
  size_t written = 0;

  /* Same image at the same address: the child's fork_inbox is where this one is. Written even when
   * empty, over whatever the memory copy brought along. */
  __crt_windows_channel_give(&forking, process, 0, values);
  (void)WriteProcessMemory(process, fork_inbox, values, sizeof(fork_inbox), &written);
  __crt_windows_group_fork_hook(process);
}

void __crt_windows_channel_after_fork_child(void) {
  uint64_t values[CRT_SIGNAL_CHANNEL_VALUES];

  /* The parent's handles and views did not come along (nothing here is inheritable): forget the
   * numbers without closing them. */
  memset(senders, 0, sizeof(senders));
  senders_lock = 0;
  memset(&forking, 0, sizeof(forking));
  memset(&own, 0, sizeof(own));
  memset(&own_group, 0, sizeof(own_group));
  own_group_seen = 0;
  own_claimed = 0;
  receiver_state = RECEIVER_NONE;
  exec_state = CRT_CHANNEL_EXEC_NONE;
  ending_lock = 0;
  handing_over = 0;
  memcpy(values, fork_inbox, sizeof(values));
  memset(fork_inbox, 0, sizeof(fork_inbox));
  __crt_windows_channel_inherit(values);
  __crt_windows_channel_claim();
}

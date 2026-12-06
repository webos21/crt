/* kill(child, SIGTERM) to a child this process started, with default, ignored and blocked
 * dispositions. The same checks hold on Linux; the Windows-only cases are the ones about the channel
 * itself (docs/design/windows_process_signals.md). */
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
extern int __crt_windows_channel_test_mute;
extern volatile int __crt_windows_channel_test_hold;
#endif

#define CHECK(condition, what)                                                                    \
  do {                                                                                            \
    if (!(condition)) {                                                                           \
      fprintf(stderr, "kill_child_sigterm_test: line %d: %s (errno %d)\n", __LINE__, what, errno); \
      return 1;                                                                                   \
    }                                                                                             \
  } while (0)

static long long now_ms(void) {
  struct timespec now;

  clock_gettime(CLOCK_MONOTONIC, &now);
  return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void pause_ms(int ms) {
  struct timespec time = {ms / 1000, (long)(ms % 1000) * 1000000L};

  while (nanosleep(&time, &time) != 0 && errno == EINTR) {
  }
}

static void say(char c) {
  (void)write(1, &c, 1);
}

static void* park(void* arg) {
  (void)arg;
  pause_ms(30000);
  return 0;
}

static pid_t getppid_of_test;
static volatile sig_atomic_t runs;
static volatile sig_atomic_t seen_code;
static volatile sig_atomic_t seen_pid;
static pthread_t runner;

/* What the handler's record says about the sender. The CRT on macOS passes Darwin's si_code
 * through (not Linux's SI_USER), so it is not checked there. */
#if defined(CRT_TARGET_OS_MACOS) || defined(__APPLE__)
#define SENT_BY(parent) ((void)(parent), (void)seen_code, (void)seen_pid, 1)
#else
#define SENT_BY(parent) (seen_code == SI_USER && seen_pid == (parent))
#endif

static void on_term(int sig, siginfo_t* info, void* context) {
  (void)sig;
  (void)context;
  runner = pthread_self();
  seen_code = info->si_code;
  seen_pid = info->si_pid;
  ++runs;
}

static int catch_term(void) {
  struct sigaction action;

  memset(&action, 0, sizeof action);
  action.sa_sigaction = on_term;
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  return sigaction(SIGTERM, &action, 0);
}

static void until_run(void) {
  long long end = now_ms() + 10000;

  while (runs == 0 && now_ms() < end) {
  }
}

/* A thread other than the initial one, with SIGTERM unblocked, parked in a sleep. */
static void* sleeper_thread(void* arg) {
  sigset_t term;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  sigprocmask(SIG_UNBLOCK, &term, 0);
  say('r');
  while (runs == 0) {
    pause_ms(20);
  }
  *(int*)arg = pthread_equal(runner, pthread_self());
  return 0;
}

/* Widens, on Windows, the windows between the channel's receiver and a thread that unblocks (the
 * bits are in signal_channel.c). Elsewhere the same cases run as they are. */
static void hold(int bits) {
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  __crt_windows_channel_test_hold = bits;
#else
  (void)bits;
#endif
}

static void until_paused(void) {
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  long long end = now_ms() + 5000;

  while ((__crt_windows_channel_test_hold & 8) == 0 && now_ms() < end) {
    pause_ms(5);
  }
#endif
}

/* Children that catch SIGTERM; each exits 0 when what it saw is right. */
static int handler_child(const char* mode) {
  sigset_t term;
  sigset_t old;
  char byte;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  if (catch_term() != 0) {
    return 30;
  }
  if (strcmp(mode, "catch-compute") == 0) {
    say('r');
    until_run();
  } else if (strcmp(mode, "catch-sleep") == 0) {
    say('r');
    while (runs == 0) {
      pause_ms(20);
    }
  } else if (strcmp(mode, "catch-blocked") == 0) {
    /* Several requests while blocked: one delivery, before sigprocmask() returns. */
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
    if (read(0, &byte, 1) != 1 || runs != 0) {
      return 31;
    }
    sigprocmask(SIG_UNBLOCK, &term, 0);
    if (runs != 1) {
      return 32;
    }
    pause_ms(1200);
  } else if (strcmp(mode, "catch-handover") == 0) {
    /* The receiver takes the request first: still delivered before sigprocmask() returns. */
    sigprocmask(SIG_BLOCK, &term, 0);
    hold(1 | 2);
    say('r');
    if (read(0, &byte, 1) != 1 || runs != 0) {
      return 35;
    }
    sigprocmask(SIG_UNBLOCK, &term, 0);
    if (runs != 1) {
      return 36;
    }
  } else if (strcmp(mode, "catch-suspend") == 0) {
    sigprocmask(SIG_BLOCK, &term, &old);
    say('r');
    if (sigsuspend(&old) != -1 || errno != EINTR) {
      return 33;
    }
  } else if (strcmp(mode, "catch-thread") == 0) {
    pthread_t thread;
    int on_it = 0;

    sigprocmask(SIG_BLOCK, &term, 0);
    if (pthread_create(&thread, 0, sleeper_thread, &on_it) != 0 || pthread_join(thread, 0) != 0 || !on_it) {
      return 34;
    }
  } else {
    return 98;
  }
  return runs == 1 && SENT_BY(getppid_of_test) ? 0 : 35;
}

static const char* self_path;

/* Replaces this image with the test program in `mode`. */
static pthread_t exiting_thread;

static volatile sig_atomic_t interrupted;

static void note_interrupted(int sig) {
  (void)sig;
  interrupted = 1;
}

static void* signal_the_exiting_thread(void* arg) {
  (void)arg;
  for (;;) {
    pthread_kill(exiting_thread, SIGUSR1);
  }
  return 0;
}

/* exit() while another thread is interrupting this one to run a handler. */
static int exit_under_signals(void) {
  pthread_t sender;

  exiting_thread = pthread_self();
  if (signal(SIGUSR1, note_interrupted) == SIG_ERR || pthread_create(&sender, 0, signal_the_exiting_thread, 0) != 0) {
    return 49;
  }
  /* No sleep: one that restarts on every interruption need never end. */
  while (!interrupted) {
  }
  _exit(0);
}

static int exec_into(const char* mode) {
  char parent[16];
  char* args[] = {(char*)self_path, (char*)mode, parent, 0};

  snprintf(parent, sizeof parent, "%d", (int)getppid_of_test);
  execv(self_path, args);
  return 40;
}

/* What a request meets across execve(). */
static int exec_child(const char* mode) {
  sigset_t term;
  char byte;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  if (strcmp(mode, "exec-plain") == 0) {
    /* The handler of the old image does not survive. */
    return catch_term() != 0 ? 41 : exec_into("sleep");
  }
  if (strcmp(mode, "exec-twice") == 0) {
    return exec_into("exec-plain");
  }
  if (strcmp(mode, "exec-direct") == 0) {
    return exec_into("sleep");
  }
  if (strcmp(mode, "exec-direct-twice") == 0) {
    return exec_into("exec-direct");
  }
  if (strcmp(mode, "exec-ignored") == 0) {
    signal(SIGTERM, SIG_IGN);
    return exec_into("sleep");
  }
  if (strcmp(mode, "exec-pending") == 0) {
    /* Accepted while blocked, before execve(): the successor gets it. */
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
    return read(0, &byte, 1) != 1 ? 42 : exec_into("exec-unblock");
  }
  if (strcmp(mode, "exec-unblock") == 0) {
    if (catch_term() != 0 || runs != 0) {
      return 43;
    }
    sigprocmask(SIG_UNBLOCK, &term, 0);
    return runs == 1 && SENT_BY(getppid_of_test) ? 0 : 44;
  }
  if (strcmp(mode, "exec-install") == 0) {
    /* execve() successor with the request pending: the handler it installs before unblocking runs,
     * even if the receiver was looking while it did that. */
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
    return read(0, &byte, 1) != 1 ? 45 : exec_into("exec-install-successor");
  }
  if (strcmp(mode, "exec-install-successor") == 0) {
    hold(1 | 4);
    until_paused();
    if (catch_term() != 0 || runs != 0) {
      return 46;
    }
    sigprocmask(SIG_UNBLOCK, &term, 0);
    return runs == 1 ? 0 : 47;
  }
  if (strcmp(mode, "exec-hold") == 0) {
    hold(32); /* execve() writes the successor's pid and stops */
    return exec_into("sleep");
  }
  if (strcmp(mode, "exec-fails") == 0) {
    /* This image stays the receiver, handler and all. */
    if (catch_term() != 0 || execv("/no/such/program", (char* const[]){"x", 0}) != -1) {
      return 45;
    }
    say('r');
    until_run();
    return runs == 1 ? 0 : 46;
  }
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  if (strcmp(mode, "exec-native") == 0) {
    char ping[512];
    char* args[] = {"ping.exe", "-n", "30", "127.0.0.1", 0};
    const char* root = getenv("SystemRoot");

    snprintf(ping, sizeof ping, "%s/System32/ping.exe", root != 0 ? root : "C:/Windows");
    say('r');
    execv(ping, args);
    return 47;
  }
#endif
  return 98;
}

/* A child that spawns one of its own: held right after the new process is made ("spawn-hold",
 * "spawn-group-hold"), or reporting its pid once the spawn is done ("spawn-leave"). */
static int spawner_child(const char* mode) {
  char* args[] = {(char*)self_path, "quiet-sleep", "0", 0}; /* three: a child mode, not the whole test */
  posix_spawnattr_t attr;
  unsigned int reported;
  pid_t pid;

  if (posix_spawnattr_init(&attr) != 0 ||
      (strcmp(mode, "spawn-group-hold") == 0 &&
       (posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) != 0 || posix_spawnattr_setpgroup(&attr, 0) != 0))) {
    return 60;
  }
  if (strcmp(mode, "spawn-leave") != 0) {
    hold(32);
  }
  if (posix_spawn(&pid, self_path, 0, &attr, args, environ) != 0) {
    return 61;
  }
  reported = (unsigned int)pid;
  (void)write(1, &reported, sizeof reported);
  pause_ms(30000);
  return 62;
}

/* The programs the test signals. Each writes 'r' once it is set up. */
static int child_main(const char* mode) {
  sigset_t term;
  char byte;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  if (strcmp(mode, "exit-under-signals") == 0) {
    return exit_under_signals();
  }
  if (strncmp(mode, "exec-", 5) == 0) {
    return exec_child(mode);
  }
  if (strncmp(mode, "catch-", 6) == 0) {
    return handler_child(mode);
  }
  if (strcmp(mode, "quiet-sleep") == 0) {
    pause_ms(30000);
    return 0;
  }
  if (strncmp(mode, "spawn-", 6) == 0) {
    return spawner_child(mode);
  }
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  if (strncmp(mode, "fork-", 5) == 0) {
    pid_t pid;
    unsigned int reported;

    if (strcmp(mode, "fork-hold") == 0) {
      hold(32); /* fork() writes the child's pid and stops before resuming it */
    }
    pid = fork();
    if (pid == 0) {
      pause_ms(30000);
      _exit(0);
    }
    reported = (unsigned int)pid;
    (void)write(1, &reported, sizeof reported);
    pause_ms(30000);
    return 63;
  }
#endif
  if (strcmp(mode, "sleep") == 0) {
    say('r');
  } else if (strcmp(mode, "ignore") == 0) {
    signal(SIGTERM, SIG_IGN);
    say('r');
  } else if (strcmp(mode, "block") == 0) {
    /* Blocked until the parent says so; unblocking delivers before sigprocmask() returns. */
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
    if (read(0, &byte, 1) != 1) {
      return 20;
    }
    say('u');
    sigprocmask(SIG_UNBLOCK, &term, 0);
    say('X');
    return 21;
  } else if (strcmp(mode, "one-thread-open") == 0) {
    pthread_t thread;

    /* The new thread keeps SIGTERM unblocked; this one blocks it. */
    if (pthread_create(&thread, 0, park, 0) != 0) {
      return 22;
    }
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
  } else if (strcmp(mode, "last-thread") == 0 || strcmp(mode, "detached-worker") == 0 ||
             strcmp(mode, "detached-late") == 0) {
    pthread_t thread;

    /* pthread_exit() of the last thread ends the process, with a receiver or not; a thread
     * left running can still be signalled. */
    if (strcmp(mode, "detached-late") == 0) {
      hold(16); /* the worker registers after this thread has found itself the last one */
    }
    if (strcmp(mode, "last-thread") != 0) {
      if (pthread_create(&thread, 0, park, 0) != 0) {
        return 23;
      }
      say('r');
    }
    pthread_exit(0);
  } else if (strcmp(mode, "exit") == 0) {
    return 7;
  } else {
    return 98;
  }
  pause_ms(30000);
  return 0;
}

struct child {
  pid_t pid;
  int in;
  int out;
};

static int start(char* self, const char* mode, struct child* child) {
  char parent[16];
  char* args[] = {self, (char*)mode, parent, 0};
  posix_spawn_file_actions_t actions;
  int in[2];
  int out[2];
  int result;

  snprintf(parent, sizeof parent, "%d", (int)getpid());
  if (pipe(in) != 0 || pipe(out) != 0 || posix_spawn_file_actions_init(&actions) != 0) {
    return -1;
  }
  posix_spawn_file_actions_adddup2(&actions, in[0], 0);
  posix_spawn_file_actions_adddup2(&actions, out[1], 1);
  posix_spawn_file_actions_addclose(&actions, in[1]);
  posix_spawn_file_actions_addclose(&actions, out[0]);
  result = posix_spawn(&child->pid, self, &actions, 0, args, environ);
  posix_spawn_file_actions_destroy(&actions);
  close(in[0]);
  close(out[1]);
  child->in = in[1];
  child->out = out[0];
  return result == 0 ? 0 : -1;
}

/* The next byte the child writes; 0 at end of file, -1 after 10 s of nothing. */
static int next_byte(int fd) {
  struct pollfd entry = {fd, POLLIN, 0};
  char byte;

  if (poll(&entry, 1, 10000) <= 0) {
    return -1;
  }
  return read(fd, &byte, 1) == 1 ? byte : 0;
}

/* Whether every process writing to `fd` has ended. */
static int gone(int fd) {
  int byte;

  do {
    byte = next_byte(fd);
  } while (byte > 0);
  return byte == 0;
}

/* The wait status, within `ms`, or -1. */
static int status_within(pid_t pid, int ms) {
  long long end = now_ms() + ms;
  int status;

  for (;;) {
    pid_t got = waitpid(pid, &status, WNOHANG);

    if (got == pid) {
      return status;
    }
    if (got != 0 || now_ms() >= end) {
      return -1;
    }
    pause_ms(5);
  }
}

static void* send_many(void* arg) {
  int i;

  for (i = 0; i < 50; ++i) {
    if (kill(*(pid_t*)arg, SIGTERM) != 0) {
      return (void*)1;
    }
  }
  return 0;
}

static int terminated(int status) {
  return status >= 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM;
}

static void finish(struct child* child) {
  close(child->in);
  close(child->out);
}

static volatile sig_atomic_t chld_code;
static volatile sig_atomic_t chld_status;

static void on_chld(int sig, siginfo_t* info, void* context) {
  (void)sig;
  (void)context;
  chld_code = info->si_code;
  chld_status = info->si_status;
}

int main(int argc, char** argv) {
  struct child child;
  struct sigaction action;
  int status;
  int i;
  int failed = 0;

  self_path = argv[0];
  if (argc == 3) {
    getppid_of_test = (pid_t)atoi(argv[2]);
    return child_main(argv[1]);
  }

  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a running child");
  CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
  CHECK(kill(child.pid, SIGTERM) == -1 && errno == ESRCH, "reaped: ESRCH");
  finish(&child);

  /* No wait for the child to be ready: a request made while it starts is not lost. */
  for (i = 0; i < 20; ++i) {
    CHECK(start(argv[0], "sleep", &child) == 0, "start");
    CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM right after the spawn");
    CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
    finish(&child);
  }

  CHECK(start(argv[0], "ignore", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a child that ignores it");
  CHECK(status_within(child.pid, 1500) == -1, "which keeps running");
  CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL");
  status = status_within(child.pid, 10000);
  CHECK(status >= 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "died by SIGKILL");
  finish(&child);

  CHECK(start(argv[0], "block", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a child that blocks it");
  CHECK(status_within(child.pid, 1500) == -1, "pending, so it keeps running");
  CHECK(write(child.in, "g", 1) == 1, "let it unblock");
  CHECK(next_byte(child.out) == 'u', "about to unblock");
  CHECK(next_byte(child.out) == 0, "delivered before sigprocmask() returned");
  CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
  finish(&child);

  CHECK(start(argv[0], "one-thread-open", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "one thread does not block it");
  CHECK(terminated(status_within(child.pid, 10000)), "so the process dies");
  finish(&child);

  CHECK(start(argv[0], "last-thread", &child) == 0, "start");
  status = status_within(child.pid, 10000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the last thread ends the process");
  finish(&child);

  CHECK(start(argv[0], "detached-late", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(1000);
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a worker that started as the initial thread left");
  CHECK(terminated(status_within(child.pid, 10000)), "received");
  finish(&child);

  CHECK(start(argv[0], "detached-worker", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(100);
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM after the initial thread left");
  CHECK(terminated(status_within(child.pid, 10000)), "still received");
  finish(&child);

  {
    static const char* const modes[] = {"catch-compute", "catch-sleep", "catch-suspend", "catch-thread"};

    for (i = 0; i < 4; ++i) {
      CHECK(start(argv[0], modes[i], &child) == 0, "start");
      CHECK(next_byte(child.out) == 'r', modes[i]);
      pause_ms(50);
      CHECK(kill(child.pid, SIGTERM) == 0, modes[i]);
      status = status_within(child.pid, 15000);
      if (status < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "%s: status 0x%x\n", modes[i], status);
        return 1;
      }
      finish(&child);
    }
  }

  /* Concurrent and repeated senders while blocked coalesce. */
  CHECK(start(argv[0], "catch-blocked", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  {
    pthread_t senders[4];
    void* result;

    for (i = 0; i < 4; ++i) {
      CHECK(pthread_create(&senders[i], 0, send_many, &child.pid) == 0, "sender");
    }
    for (i = 0; i < 4; ++i) {
      CHECK(pthread_join(senders[i], &result) == 0 && result == 0, "every send was accepted");
    }
  }
  CHECK(write(child.in, "g", 1) == 1, "let it unblock");
  status = status_within(child.pid, 15000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "one delivery for them all");
  finish(&child);

  {
    static const char* const modes[] = {"exec-plain", "exec-twice"};

    for (i = 0; i < 2; ++i) {
      int round;

      /* The successor announces itself; and a request made while it starts is not lost. */
      CHECK(start(argv[0], modes[i], &child) == 0, "start");
      CHECK(next_byte(child.out) == 'r', modes[i]);
      CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to the old pid");
      CHECK(terminated(status_within(child.pid, 10000)), "ends the successor");
      CHECK(next_byte(child.out) == 0, "which is gone");
      finish(&child);
      for (round = 0; round < 10; ++round) {
      /* With no handler ever installed: one made before the execve() would rightly take it. */
      CHECK(start(argv[0], i == 0 ? "exec-direct" : "exec-direct-twice", &child) == 0, "start");
      CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM before it has execed");
      CHECK(terminated(status_within(child.pid, 10000)), "is not lost");
      CHECK(gone(child.out), "and nothing is left running");
      finish(&child);
      }
    }
  }

  CHECK(start(argv[0], "exec-ignored", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a successor that ignores it");
  CHECK(status_within(child.pid, 1500) == -1, "which keeps running");
  CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL of the old pid");
  CHECK(status_within(child.pid, 10000) >= 0, "reaped");
  CHECK(next_byte(child.out) == 0, "ends the successor too");
  finish(&child);

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  {
    /* SIGKILL of a caller while it is creating a process leaves nothing behind; once a spawn is done,
     * its child outlives it. */
    static const char* const modes[] = {"exec-hold", "spawn-hold", "spawn-group-hold", "fork-hold",
                                        "spawn-leave", "fork-leave"};
    int mode;

    for (mode = 0; mode < 6; ++mode) {
      unsigned int made = 0;

      CHECK(start(argv[0], modes[mode], &child) == 0, "start");
      CHECK(read(child.out, &made, sizeof made) == (ssize_t)sizeof made, modes[mode]);
      CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL the caller");
      CHECK(status_within(child.pid, 10000) >= 0, "reaped");
      if (mode >= 4) { /* the *-leave modes */
        pause_ms(500);
        CHECK(kill((pid_t)made, 0) == 0, "a finished child outlives its parent");
        CHECK(kill((pid_t)made, SIGKILL) == 0, "end it");
      } else {
        for (i = 0; i < 500 && kill((pid_t)made, 0) == 0; ++i) {
          pause_ms(10);
        }
        if (i == 500) {
          kill((pid_t)made, SIGKILL); /* do not leave it for the next run */
          fprintf(stderr, "%s: the new process was left behind\n", modes[mode]);
          failed = 1;
        }
      }
      finish(&child);
    }
    CHECK(!failed, "no process left by a caller killed while creating it");
  }
#endif

  CHECK(start(argv[0], "exec-pending", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM while blocked");
  CHECK(write(child.in, "g", 1) == 1, "let it execve()");
  status = status_within(child.pid, 15000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the successor had it pending");
  finish(&child);

  {
    static const char* const modes[] = {"catch-handover", "exec-install"};

    for (i = 0; i < 2; ++i) {
      CHECK(start(argv[0], modes[i], &child) == 0, "start");
      CHECK(next_byte(child.out) == 'r', modes[i]);
      CHECK(kill(child.pid, SIGTERM) == 0, modes[i]);
      CHECK(write(child.in, "g", 1) == 1, modes[i]);
      status = status_within(child.pid, 15000);
      if (status < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "%s: status 0x%x\n", modes[i], status);
        failed = 1;
      }
      finish(&child);
    }
    CHECK(!failed, "delivered to the handler before sigprocmask() returned");
  }

  for (i = 0; i < 200; ++i) {
    CHECK(start(argv[0], "exit-under-signals", &child) == 0, "start");
    status = status_within(child.pid, 10000);
    if (status < 0) {
      fprintf(stderr, "exit-under-signals: round %d did not end\n", i);
      kill(child.pid, SIGKILL);
    }
    CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "exit() while being signalled ends");
    finish(&child);
  }

  CHECK(start(argv[0], "exec-fails", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM after a failed execve()");
  status = status_within(child.pid, 15000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the handler still runs");
  finish(&child);

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  CHECK(start(argv[0], "exec-native", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(500);
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to the pid that execed a native program");
  CHECK(terminated(status_within(child.pid, 10000)), "the waiter takes the default action");
  finish(&child);
#endif

  /* fork() then execve(), as a shell or timeout starts a command. */
  for (i = 0; i < 10; ++i) {
    int out[2];
    char byte;

    CHECK(pipe(out) == 0, "pipe");
    child.pid = fork();
    if (child.pid == 0) {
      char* args[] = {argv[0], "sleep", "0", 0};

      dup2(out[1], 1);
      execv(argv[0], args);
      _exit(48);
    }
    close(out[1]);
    CHECK(child.pid > 0, "fork");
    if (i % 2 == 0) {
      CHECK(read(out[0], &byte, 1) == 1, "the command is running");
    }
    CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to the fork()ed pid");
    CHECK(terminated(status_within(child.pid, 10000)), "ends the command");
    CHECK(gone(out[0]), "and nothing is left");
    close(out[0]);
  }

  /* A fork() child that catches. */
  getppid_of_test = getpid();
  {
    int ready[2];
    char byte;

    CHECK(pipe(ready) == 0, "pipe");
    child.pid = fork();
    if (child.pid == 0) {
      if (catch_term() != 0 || write(ready[1], "r", 1) != 1) {
        _exit(1);
      }
      until_run();
      _exit(runs == 1 && SENT_BY(getppid_of_test) ? 0 : 2);
    }
    CHECK(child.pid > 0 && read(ready[0], &byte, 1) == 1, "fork child ready");
    CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to it");
    status = status_within(child.pid, 15000);
    CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "its handler ran");
    close(ready[0]);
    close(ready[1]);
  }

  /* A fork() child, and what its parent's SIGCHLD handler is told. */
  memset(&action, 0, sizeof action);
  action.sa_sigaction = on_chld;
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "catch SIGCHLD");
  child.pid = fork();
  if (child.pid == 0) {
    pause_ms(30000);
    _exit(0);
  }
  CHECK(child.pid > 0, "fork");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a fork() child");
  for (i = 0; i < 2000 && chld_code == 0; ++i) {
    sigset_t none;
    sigset_t chld;

    sigemptyset(&chld);
    sigaddset(&chld, SIGCHLD);
    sigprocmask(SIG_BLOCK, &chld, &none);
    sigprocmask(SIG_SETMASK, &none, 0); /* where Windows looks for an exited child */
    pause_ms(5);
  }
  CHECK(chld_code == CLD_KILLED && chld_status == SIGTERM, "SIGCHLD: killed by SIGTERM");
  CHECK(terminated(status_within(child.pid, 10000)), "waitpid agrees");
  signal(SIGCHLD, SIG_DFL);

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  /* The notification fails: the receiver's own reread still takes the request. */
  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(50);
  __crt_windows_channel_test_mute = 1;
  CHECK(kill(child.pid, SIGTERM) == 0, "accepted without a notification");
  __crt_windows_channel_test_mute = 0;
  CHECK(terminated(status_within(child.pid, 5000)), "delivered by the recheck");
  finish(&child);

  /* ... and a TERM-to-KILL grace shorter than that interval ends in SIGKILL. */
  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(50);
  __crt_windows_channel_test_mute = 1;
  CHECK(kill(child.pid, SIGTERM) == 0, "accepted without a notification");
  __crt_windows_channel_test_mute = 0;
  CHECK(kill(child.pid, SIGKILL) == 0, "the grace ran out first");
  status = status_within(child.pid, 5000);
  CHECK(status >= 0 && WIFSIGNALED(status), "and the child is gone");
  finish(&child);

  /* Exited and not yet reaped. */
  CHECK(start(argv[0], "exit", &child) == 0, "start");
  CHECK(next_byte(child.out) == 0, "it exits");
  pause_ms(500);
  CHECK(kill(child.pid, SIGTERM) == -1 && errno == ESRCH, "exited: ESRCH");
  status = status_within(child.pid, 5000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 7, "its own status");
  finish(&child);

  /* A program that is not a CRT one never claims its channel; one said to be native has none. */
  {
    /* ping itself, not through cmd.exe: a grandchild would outlive the SIGKILL below. */
    char* args[] = {"ping.exe", "-n", "20", "127.0.0.1", 0};
    posix_spawn_file_actions_t quiet;
    int sink[2];
    char* hinted[64];
    long long before;
    int count = 0;

    CHECK(pipe(sink) == 0 && posix_spawn_file_actions_init(&quiet) == 0 &&
              posix_spawn_file_actions_adddup2(&quiet, sink[1], 1) == 0,
          "somewhere for its output");
    CHECK(posix_spawnp(&child.pid, "ping.exe", &quiet, 0, args, environ) == 0, "start ping.exe");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "unclaimed: ENOSYS");
    CHECK(now_ms() - before >= 1000, "after waiting for a claim");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "again");
    CHECK(now_ms() - before < 500, "and at once");
    CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL it");
    CHECK(status_within(child.pid, 5000) >= 0, "reap");

    while (environ[count] != 0 && count < 62) {
      hinted[count] = environ[count];
      ++count;
    }
    hinted[count] = "CRT_SPAWN_NATIVE_WINDOWS=1";
    hinted[count + 1] = 0;
    CHECK(posix_spawnp(&child.pid, "ping.exe", &quiet, 0, args, hinted) == 0, "start hinted ping.exe");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "hinted native: ENOSYS");
    CHECK(now_ms() - before < 500, "without waiting");
    CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL it");
    CHECK(status_within(child.pid, 5000) >= 0, "reap");
  }
#endif

  printf("kill_child_sigterm_test: ok\n");
  return 0;
}

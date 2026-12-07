#ifndef CRT_PRIVATE_CRT_SIGNAL_CHANNEL_H
#define CRT_PRIVATE_CRT_SIGNAL_CHANNEL_H

/* Windows only: how a CRT parent asks its own CRT child to take a signal.
 * docs/design/windows_process_signals.md is the contract; the code is
 * libc/src/arch/windows/common/signal_channel.c. */

#include <stdint.h>

/* What passes through the bootstrap pipe: section, event, parent pid, then the group's section and
 * the requests to it the child must not take. */
#define CRT_SIGNAL_CHANNEL_VALUES 5

/* One end's handles to a channel: a shared section and the event that hurries its receiver. */
struct crt_signal_channel {
  void* section;
  void* event;
  void* view;
};

/* ---- the sender (the parent) ---- */

/* A new channel for a child about to be started; neither handle is inheritable. 0 or -1. */
int __crt_windows_channel_create(struct crt_signal_channel* channel);
/* Duplicates the channel into the (suspended) child and stores the child's handle values in
 * values[0..1], with the sender's pid; zeros for no channel or a failure. The child also gets a
 * handle to `group` (a section from __crt_windows_group_create(), for a child that starts a group
 * of its own), or else to the group this process belongs to, if any. */
void __crt_windows_channel_give(const struct crt_signal_channel* channel, void* process,
                                const struct crt_signal_channel* group, uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]);
/* Closes this end. */
void __crt_windows_channel_discard(struct crt_signal_channel* channel);
/* Takes over `channel` as the one for the child `pid`, started now. */
void __crt_windows_channel_remember(unsigned long pid, struct crt_signal_channel* channel);
/* The child was reaped. */
void __crt_windows_channel_forget(unsigned long pid);
/* kill(pid, sig): 0 once the channel has accepted the request, -ESRCH if the child exited first,
 * -ENOSYS without a channel (or with one nobody claimed). `process` is a handle that can be waited on. */
long __crt_windows_channel_send(unsigned long pid, int sig, void* process);

/* ---- the receiver (the child) ---- */

/* The handles a parent gave this process; not claimed yet. */
void __crt_windows_channel_inherit(const uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]);
/* This process's handles, for a relaunch waiter to hand on. */
void __crt_windows_channel_pass_on(void* process, uint64_t values[CRT_SIGNAL_CHANNEL_VALUES]);
/* Called by the process that runs user code, before it does: claim and start receiving. */
void __crt_windows_channel_claim(void);
/* Delivers what is deliverable now; for a call that unblocked something. */
void __crt_windows_channel_deliver(void);
/* Waits for the receiver to finish handing over what it has taken off the channel. */
void __crt_windows_channel_settle(void);

/* execve() with this process's channel. STARTING (before the successor is created): nothing is
 * delivered, so the process cannot end between creating the successor and tying it. WAITING (the
 * successor is tied, not yet resumed): until it claims, this waiter receives for it, applying what
 * an execve() leaves of the dispositions and the calling thread's mask. NONE: the successor could
 * not be started after all. */
enum { CRT_CHANNEL_EXEC_NONE, CRT_CHANNEL_EXEC_STARTING, CRT_CHANNEL_EXEC_WAITING };
void __crt_windows_channel_execing(int execing);
/* For the signal backend. */
void __crt_windows_channel_return(unsigned long bits);
void __crt_windows_channel_kick(void);
/* The signal backend's notice of CRT threads coming and going. */
void __crt_windows_channel_thread_started(void);
void __crt_windows_channel_last_thread_ended(void);

/* ---- fork() ---- */

/* The channel __crt_windows_memcopy_fork()'s child will receive on; the hook it calls with the
 * suspended child, after copying memory into it. */
void __crt_windows_channel_fork_set(const struct crt_signal_channel* channel);
void __crt_windows_channel_fork_hook(void* process);
void __crt_windows_channel_after_fork_child(void);

/* ---- process groups (syscall.c) ---- */

/* Part of the fork hook: hands the suspended child its group's job. */
void __crt_windows_group_fork_hook(void* process);
/* A group is a section holding one counter of the SIGTERM requests sent to it. Every process in
 * it, whoever started it, counts them itself, so none depends on its parent still being there. */
int __crt_windows_group_create(struct crt_signal_channel* group);
void __crt_windows_group_post(const struct crt_signal_channel* group);
/* setpgid(0, 0): this process now belongs to the group of this section handle. */
void __crt_windows_group_adopt(void* section);
/* setpgid(0, 0) in a fork() child. 0, also when there is no job to join, or -errno. */
long __crt_windows_join_own_group(void);

#endif

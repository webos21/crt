#ifndef CRT_PRIVATE_CRT_SIGNAL_BACKEND_H
#define CRT_PRIVATE_CRT_SIGNAL_BACKEND_H

#include <signal.h>
#include <stdint.h>

/* Real, host OS-level signal disposition to request for a CRT/Bionic-numbered
 * signal (1..NSIG-1). Handlers stay in signal.c's signal_actions[] table;
 * self-directed delivery (raise()/abort()) goes through __crt_signal_backend_raise()
 * below and uses signal.c's software path only where the host cannot send. This
 * backend layer is what lets a *real*, asynchronously OS-delivered signal (SIGCHLD from an
 * actual child exit, a real kill() from another process, Ctrl-C, ...)
 * actually reach a handler registered through sigaction()/signal(), instead
 * of silently going to the host's default disposition. */
enum crt_signal_backend_action {
  /* Restore the host's own default disposition for this signal. */
  CRT_SIGNAL_BACKEND_DEFAULT,
  /* Ask the host to drop the signal without invoking anything. */
  CRT_SIGNAL_BACKEND_IGNORE,
  /* Route real delivery of this signal through __crt_signal_dispatch(). */
  CRT_SIGNAL_BACKEND_DISPATCH
};

/* Implemented once per host under libc/src/arch/{linux,macos,windows}/common/.
 *
 * Returns 0 on success. A host is free to treat a signal that has no real
 * OS-level equivalent (e.g. Linux-only SIGSTKFLT/SIGPWR on macOS) as a
 * successful no-op: signal.c's software delivery already
 * covers self-directed delivery for such signals regardless, and there is
 * nothing at the OS level to hook up. Returns -1 with errno set only for a
 * genuine failure to change a signal that *does* have a real OS mapping. */
int __crt_signal_backend_set_action(int bionic_sig, enum crt_signal_backend_action action);

/* Applies (and optionally reads back) `how`/`set` the same way sigprocmask()
 * does, but against the real host signal mask, so that blocking host calls
 * (poll, sigsuspend, ...) actually observe the block/unblock state. Best
 * effort, one-way push: signal.c's own `signal_mask` bookkeeping remains the
 * source of truth read back through sigprocmask()'s `oldset`, this just keeps
 * the host mask in sync. Returns 0 on success, -1 with errno set on failure. */
int __crt_signal_backend_set_mask(int how, const sigset_t* set);

/* The fuller forms. Return 1 when the host backend does not provide the operation
 * (macOS and Windows: signal.c then keeps its own software bookkeeping), 0 on success,
 * -1 with errno set on failure.
 *
 * set_action_ex: like set_action(DISPATCH) but also hands the host the handler's sa_flags
 * (SA_RESTART, SA_NODEFER, SA_ONSTACK, SA_NOCLDSTOP, SA_NOCLDWAIT) and its sa_mask: the signals
 * blocked while the handler runs. A handler that depends on them -- WTF's, which blocks every
 * other signal for the duration -- is otherwise interrupted by a second signal in the middle of
 * its work.
 *
 * sigprocmask: the calling thread's real mask (it is per thread in the kernel), read and written
 * in one step; `oldset` receives the previous mask.
 *
 * sigsuspend: atomically replace the thread's mask and wait for a signal whose handler returns;
 * fails with EINTR. */
int __crt_signal_backend_set_action_ex(int bionic_sig, enum crt_signal_backend_action action,
                                       int flags, const sigset_t* mask);
int __crt_signal_backend_sigprocmask(int how, const sigset_t* set, sigset_t* oldset);
int __crt_signal_backend_sigsuspend(const sigset_t* mask);

/* raise(): send `sig` to the calling thread through the host, as Bionic's tgkill() does, so that the
 * host applies the disposition and the mask (a blocked signal stays pending, a default action ends the
 * process with a status the parent sees as WIFSIGNALED). Returns 0, -1 with errno set, or 1 when the
 * host cannot send this signal: signal.c then delivers it in software. */
int __crt_signal_backend_raise(int bionic_sig);

/* A SIG_DFL delivery that reached signal.c's software path, for a signal whose default action is not
 * "ignore": end (or stop) the process the way the host does for that signal. Does not return for a
 * terminating signal unless the host itself ignores it (Linux: the init process of a PID namespace).
 * Returns 0, or -1 with errno set when the host cannot perform the action (stop on Windows). */
int __crt_signal_backend_default_action(int bionic_sig);

#if defined(CRT_TARGET_OS_WINDOWS)
/* The exit code of a process this PAL ends for a signal: this tag in the high half, the signal number
 * in the low one. waitpid() reports such a status as "killed by <signal>". A parent that is not a CRT
 * program sees the whole value as an ordinary exit code. */
#define CRT_EXIT_SIGNAL_TAG 0x4B110000UL
#endif

#if defined(CRT_TARGET_OS_MACOS)
/* Signal number translation, both ways; 0 means there is no equivalent. */
int __crt_macos_darwin_signal(int bionic_sig);
int __crt_macos_bionic_signal(int darwin_sig);
#if defined(__aarch64__)
__attribute__((visibility("hidden"))) uint32_t __crt_macos_darwin_sigmask(const sigset_t* set);
#endif
#endif

/* Implemented once, in libc/src/signal.c. Every backend's own OS-level signal
 * entry point calls this after translating the host's native signal number
 * back to Bionic/Linux numbering. Looks up signal_actions[bionic_sig] and
 * invokes it as raise()'s software delivery does. */
void __crt_signal_dispatch(int bionic_sig);

/* Same, for a backend that received the host's own siginfo_t and ucontext_t
 * (Linux: the kernel's records, which are the Bionic layouts in <signal.h> and
 * <ucontext.h>). An SA_SIGINFO handler is then called with that real siginfo_t
 * and ucontext_t -- si_addr for a fault, uc_mcontext.gregs[] for a thread that was
 * interrupted -- instead of the synthesized record raise() builds. `uctx` is
 * passed through untouched and may be null. */
void __crt_signal_dispatch_info(int bionic_sig, const siginfo_t* info, void* uctx);

#if defined(CRT_TARGET_OS_MACOS)
/* macOS only: threads made by pthread_create() are Apple pthreads underneath (libc/src/pthread.c), so a
 * thread-directed signal goes through Apple's pthread_kill with the Darwin signal number. Returns 0 or
 * an errno value. __crt_macos_main_pthread() is Apple's pthread_t of the initial thread. */
int __crt_macos_thread_kill(void* apple_pthread, int bionic_sig);
void* __crt_macos_main_pthread(void);
#endif

#endif

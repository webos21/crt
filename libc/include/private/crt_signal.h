#ifndef CRT_PRIVATE_CRT_SIGNAL_H
#define CRT_PRIVATE_CRT_SIGNAL_H

#include <signal.h>

void __crt_signal_get_mask(sigset64_t* mask);
void __crt_signal_set_mask(sigset64_t mask);
void __crt_signal_reset_defaults(sigset64_t mask);
/* The signals whose disposition is SIG_IGN, and setting that for each signal in `mask`: what a
 * backend that starts programs itself (Windows) has to carry into the new one. */
sigset64_t __crt_signal_ignored_set(void);
void __crt_signal_ignore(sigset64_t mask);
/* What delivering `sig` now would do. */
enum crt_signal_disposition { CRT_SIGNAL_DEFAULT, CRT_SIGNAL_IGNORED, CRT_SIGNAL_CAUGHT };
enum crt_signal_disposition __crt_signal_disposition(int sig);

/* Monotonically increasing count of how many times a real signal handler has
 * actually been invoked (SIG_IGN and default-disposition deliveries don't
 * count, matching real EINTR semantics: those never "catch" a signal).
 * The fallback waits in libc/src/poll.c use it to detect delivery during
 * sigprocmask(). It cannot detect delivery after the check and before the
 * wait starts; a native atomic mask-and-wait (Linux, macOS/arm64 pselect) does not need it. */
unsigned long __crt_signal_delivery_generation(void);

#endif

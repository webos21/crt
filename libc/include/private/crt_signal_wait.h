#ifndef CRT_PRIVATE_CRT_SIGNAL_WAIT_H
#define CRT_PRIVATE_CRT_SIGNAL_WAIT_H

/* Windows only: what a CRT wait needs to know to end the way it does under Linux when a handler ran
 * (docs/design/windows_process_signals.md, "Waits"). Counts are of the calling thread. */

/* Caught handlers run so far, and those among them installed without SA_RESTART. */
unsigned long __crt_windows_signal_handler_runs(void);
unsigned long __crt_windows_signal_interrupts(void);
/* ppoll()/pselect(): the count taken before the temporary mask, so that a handler between installing
 * it and waiting still ends the wait. 0 clears it; the previous value is returned. */
unsigned long __crt_windows_signal_set_wait_baseline(unsigned long runs_plus_one);
unsigned long __crt_windows_signal_wait_baseline(void);
/* Around a blocking step: begin returns nonzero if a signal is already deliverable (do not block);
 * end delivers what arrived. The event is set when something becomes pending. */
int __crt_windows_signal_wait_begin(volatile void* address);
int __crt_windows_signal_wait_end(void);
void* __crt_windows_signal_wake_event(void);
/* For tests: run between ppoll()'s mask change and its wait. */
extern void (*__crt_windows_ppoll_test_hook)(void);

#endif

#ifndef CRT_POLL_H
#define CRT_POLL_H

#include <signal.h> /* sigset_t, used by ppoll() below. */
#include <sys/types.h>
#include <time.h> /* struct timespec, used by ppoll() below. */

#ifdef __cplusplus
extern "C" {
#endif

typedef __crt_nfds_t nfds_t;

struct pollfd {
  int fd;
  short events;
  short revents;
};

#define POLLIN 0x0001
#define POLLPRI 0x0002
#define POLLOUT 0x0004
#define POLLERR 0x0008
#define POLLHUP 0x0010
#define POLLNVAL 0x0020

int poll(struct pollfd* fds, nfds_t nfds, int timeout);
/* Available on all CRT hosts. Linux uses the kernel's ppoll: nanosecond
 * timeout and an atomic sigmask. The poll()-based implementation elsewhere
 * rounds the timeout to milliseconds and does not replace sigmask atomically
 * with the wait. */
int ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* tmo_p, const sigset_t* sigmask);

#ifdef __cplusplus
}
#endif

#endif

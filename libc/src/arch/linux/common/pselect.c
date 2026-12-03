#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

/* select(), pselect() and ppoll() as in Bionic's libc/bionic/poll.cpp: the kernel installs the temporary mask,
 * waits and restores the old one in one system call, so a signal cannot slip in between. The kernel
 * writes the remaining time back; the caller's timeout is const, so it gets a copy. */

#define CRT_KERNEL_SIGSET_SIZE sizeof(unsigned long)

int pselect(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds,
            const struct timespec* timeout, const sigset_t* sigmask) {
  struct timespec remaining;
  /* pselect6 takes the mask and its size through one structure: it has no argument registers left. */
  struct {
    const sigset_t* mask;
    unsigned long size;
  } mask_argument = {sigmask, CRT_KERNEL_SIGSET_SIZE};

  if (timeout != 0) {
    remaining = *timeout;
  }
  return (int)syscall(SYS_pselect6, (long)nfds, readfds, writefds, exceptfds,
                      timeout != 0 ? &remaining : 0, &mask_argument);
}

/* Linux and Bionic write the remaining time back into select()'s timeout. pselect6 also covers
 * aarch64, which has no select system call. */
int select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout) {
  struct timespec remaining;
  int result;

  if (timeout != 0) {
    if (timeout->tv_sec < 0 || timeout->tv_usec < 0 || timeout->tv_usec >= 1000000L) {
      errno = EINVAL;
      return -1;
    }
    remaining.tv_sec = timeout->tv_sec;
    remaining.tv_nsec = timeout->tv_usec * 1000L;
  }
  result = (int)syscall(SYS_pselect6, (long)nfds, readfds, writefds, exceptfds,
                        timeout != 0 ? &remaining : 0, 0L);
  if (timeout != 0) {
    timeout->tv_sec = remaining.tv_sec;
    timeout->tv_usec = remaining.tv_nsec / 1000;
  }
  return result;
}

int ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* timeout, const sigset_t* sigmask) {
  struct timespec remaining;

  if (timeout != 0) {
    remaining = *timeout;
  }
  return (int)syscall(SYS_ppoll, fds, (long)nfds, timeout != 0 ? &remaining : 0, sigmask,
                      (long)CRT_KERNEL_SIGSET_SIZE, 0L);
}

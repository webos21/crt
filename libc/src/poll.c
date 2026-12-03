#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <sys/select.h>
#include <time.h>

#include <private/crt_signal.h>
#if defined(CRT_TARGET_OS_WINDOWS)
#include <private/crt_signal_wait.h>

void (*__crt_windows_ppoll_test_hook)(void);
#endif

#if defined(CRT_TARGET_OS_LINUX)
long __crt_sys_ppoll(struct pollfd* fds, unsigned long nfds, const struct timespec* timeout);
#else
long __crt_sys_poll(struct pollfd* fds, unsigned long nfds, int timeout);
#endif

static long normalize_poll_result(long result) {
  if (result < 0 && result >= -4095) {
    return __set_errno((int)-result);
  }
  return result;
}

int poll(struct pollfd* fds, nfds_t nfds, int timeout) {
#if defined(CRT_TARGET_OS_LINUX)
  struct timespec ts;
  const struct timespec* tsp = 0;
#endif
  long result;

  if (fds == 0 && nfds != 0) {
    errno = EFAULT;
    return -1;
  }
  if (timeout < -1) {
    errno = EINVAL;
    return -1;
  }

#if defined(CRT_TARGET_OS_LINUX)
  if (timeout >= 0) {
    ts.tv_sec = (time_t)(timeout / 1000);
    ts.tv_nsec = (long)(timeout % 1000) * 1000000L;
    tsp = &ts;
  }
  result = __crt_sys_ppoll(fds, (unsigned long)nfds, tsp);
#else
  result = __crt_sys_poll(fds, (unsigned long)nfds, timeout);
#endif
  return (int)normalize_poll_result(result);
}

#if !defined(CRT_TARGET_OS_LINUX)
/* Wayland uses ppoll() on every host. This poll()-based implementation
 * preserves per-entry revents, but replacing the mask and entering the wait
 * are not atomic. The generation check only covers delivery during unmask. */
int ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* tmo_p, const sigset_t* sigmask) {
  int timeout_ms = -1;
  sigset_t oldmask;
  int masked = 0;
  int result;
  int saved_errno;
#if defined(CRT_TARGET_OS_WINDOWS)
  unsigned long previous_baseline = 0;
#endif

  if (tmo_p != 0) {
    if (tmo_p->tv_sec < 0 || tmo_p->tv_nsec < 0 || tmo_p->tv_nsec >= 1000000000L) {
      errno = EINVAL;
      return -1;
    }
    if (tmo_p->tv_sec > ((time_t)2147483)) {
      timeout_ms = 2147483647;
    } else {
      timeout_ms = (int)(tmo_p->tv_sec * 1000 + (tmo_p->tv_nsec + 999999) / 1000000);
    }
  }

  if (sigmask != 0) {
    unsigned long generation_before_unmask = __crt_signal_delivery_generation();
#if defined(CRT_TARGET_OS_WINDOWS)
    unsigned long runs = __crt_windows_signal_handler_runs();
#endif

    if (sigprocmask(SIG_SETMASK, sigmask, &oldmask) != 0) {
      return -1;
    }
    masked = 1;
    if (__crt_signal_delivery_generation() != generation_before_unmask) {
      sigprocmask(SIG_SETMASK, &oldmask, 0);
      errno = EINTR;
      return -1;
    }
#if defined(CRT_TARGET_OS_WINDOWS)
    previous_baseline = __crt_windows_signal_set_wait_baseline(runs + 1);
    if (__crt_windows_ppoll_test_hook != 0) {
      __crt_windows_ppoll_test_hook();
    }
#endif
  }

  result = poll(fds, nfds, timeout_ms);
  saved_errno = errno;
#if defined(CRT_TARGET_OS_WINDOWS)
  if (masked) {
    (void)__crt_windows_signal_set_wait_baseline(previous_baseline);
  }
#endif

  if (masked) {
    if (sigprocmask(SIG_SETMASK, &oldmask, 0) != 0 && result >= 0) {
      return -1;
    }
    errno = saved_errno;
  }
  return result;
}
#endif

#if !defined(CRT_TARGET_OS_LINUX)
static int select_has_fd(const fd_set* set, int fd) {
  return set != 0 && FD_ISSET(fd, set);
}

int select(
    int nfds,
    fd_set* readfds,
    fd_set* writefds,
    fd_set* exceptfds,
    struct timeval* timeout) {
  struct pollfd fds[FD_SETSIZE];
  int fd;
  int count = 0;
  int timeout_ms = -1;
  int ready;

  if (nfds < 0 || nfds > FD_SETSIZE) {
    errno = EINVAL;
    return -1;
  }
  if (timeout != 0) {
    if (timeout->tv_sec < 0 || timeout->tv_usec < 0 || timeout->tv_usec >= 1000000L) {
      errno = EINVAL;
      return -1;
    }
    if (timeout->tv_sec > ((time_t)2147483)) {
      timeout_ms = 2147483647;
    } else {
      timeout_ms = (int)(timeout->tv_sec * 1000 + (timeout->tv_usec + 999) / 1000);
    }
  }

  for (fd = 0; fd < nfds; ++fd) {
    short events = 0;

    if (select_has_fd(readfds, fd)) {
      events |= POLLIN;
    }
    if (select_has_fd(writefds, fd)) {
      events |= POLLOUT;
    }
    if (select_has_fd(exceptfds, fd)) {
      events |= POLLPRI;
    }
    if (events == 0) {
      continue;
    }
    fds[count].fd = fd;
    fds[count].events = events;
    fds[count].revents = 0;
    ++count;
  }

  ready = poll(fds, (nfds_t)count, timeout_ms);
  if (ready < 0) {
    return -1; /* the sets stay as the caller passed them */
  }
  for (fd = 0; fd < count; ++fd) {
    if ((fds[fd].revents & POLLNVAL) != 0) {
      errno = EBADF;
      return -1;
    }
  }

  if (readfds != 0) {
    FD_ZERO(readfds);
  }
  if (writefds != 0) {
    FD_ZERO(writefds);
  }
  if (exceptfds != 0) {
    FD_ZERO(exceptfds);
  }

  /* As on Linux, the result counts ready bits; a bit is only reported in a set that asked for it. */
  ready = 0;
  for (fd = 0; fd < count; ++fd) {
    if ((fds[fd].events & POLLIN) != 0 && (fds[fd].revents & (POLLIN | POLLHUP | POLLERR)) != 0) {
      FD_SET(fds[fd].fd, readfds);
      ++ready;
    }
    if ((fds[fd].events & POLLOUT) != 0 && (fds[fd].revents & (POLLOUT | POLLERR)) != 0) {
      FD_SET(fds[fd].fd, writefds);
      ++ready;
    }
    if ((fds[fd].events & POLLPRI) != 0 && (fds[fd].revents & POLLPRI) != 0) {
      FD_SET(fds[fd].fd, exceptfds);
      ++ready;
    }
  }
  return ready;
}
#endif

/* Linux and macOS/arm64 define pselect() with a native atomic mask-and-wait under src/arch/. */
#if !defined(CRT_TARGET_OS_LINUX) && !(defined(CRT_TARGET_OS_MACOS) && defined(__aarch64__))
int pselect(
    int nfds,
    fd_set* readfds,
    fd_set* writefds,
    fd_set* exceptfds,
    const struct timespec* timeout,
    const sigset_t* sigmask) {
  struct timeval tv;
  struct timeval* tvp = 0;
  sigset_t oldmask;
  int masked = 0;
  int result;
  int saved_errno;
#if defined(CRT_TARGET_OS_WINDOWS)
  unsigned long previous_baseline = 0;
#endif

  if (timeout != 0) {
    if (timeout->tv_sec < 0 || timeout->tv_nsec < 0 ||
        timeout->tv_nsec >= 1000000000L) {
      errno = EINVAL;
      return -1;
    }
    tv.tv_sec = timeout->tv_sec;
    tv.tv_usec = timeout->tv_nsec / 1000;
    tvp = &tv;
  }

  if (sigmask != 0) {
    unsigned long generation_before_unmask = __crt_signal_delivery_generation();
#if defined(CRT_TARGET_OS_WINDOWS)
    unsigned long runs = __crt_windows_signal_handler_runs();
#endif

    if (sigprocmask(SIG_SETMASK, sigmask, &oldmask) != 0) {
      return -1;
    }
    masked = 1;
    /* Real kernel signal delivery happens on the way back to userspace from
     * any syscall, including this sigprocmask() -- so if one of the signals
     * this call just unblocked was already pending, its handler has already
     * run by the time sigprocmask() returns here, not merely "at some later
     * point". Without this check, a plain non-atomic "unblock, then
     * separately call select()" sequence would silently miss exactly that
     * case (the classic pselect() lost-wakeup problem: GNU make's
     * jobserver_acquire(), for one concrete, reproduced example, depends on
     * pselect() reporting this as an interruption instead of blocking
     * forever on an event that has already happened). */
    if (__crt_signal_delivery_generation() != generation_before_unmask) {
      sigprocmask(SIG_SETMASK, &oldmask, 0);
      errno = EINTR;
      return -1;
    }
#if defined(CRT_TARGET_OS_WINDOWS)
    previous_baseline = __crt_windows_signal_set_wait_baseline(runs + 1);
    if (__crt_windows_ppoll_test_hook != 0) {
      __crt_windows_ppoll_test_hook();
    }
#endif
  }

  result = select(nfds, readfds, writefds, exceptfds, tvp);
  saved_errno = errno;
#if defined(CRT_TARGET_OS_WINDOWS)
  if (masked) {
    (void)__crt_windows_signal_set_wait_baseline(previous_baseline);
  }
#endif

  if (masked) {
    if (sigprocmask(SIG_SETMASK, &oldmask, 0) != 0 && result == 0) {
      return -1;
    }
    errno = saved_errno;
  }
  return result;
}
#endif

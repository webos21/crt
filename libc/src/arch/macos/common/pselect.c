#include <errno.h>
#include <stdint.h>
#include <sys/select.h>

#include <private/crt_signal_backend.h>

struct crt_darwin_fd_set {
  uint32_t bits[FD_SETSIZE / 32];
};

struct crt_darwin_timespec {
  int64_t tv_sec;
  int64_t tv_nsec;
};

long __crt_sys_pselect(int nfds, struct crt_darwin_fd_set* readfds,
                      struct crt_darwin_fd_set* writefds, struct crt_darwin_fd_set* exceptfds,
                      const struct crt_darwin_timespec* timeout, const uint32_t* sigmask);

static struct crt_darwin_fd_set* copy_to_darwin(struct crt_darwin_fd_set* host,
                                              const fd_set* set, int nfds) {
  int fd;
  if (set == 0) return 0;

  *host = (struct crt_darwin_fd_set){0};
  for (fd = 0; fd < nfds; ++fd) {
    if (FD_ISSET(fd, set)) host->bits[fd / 32] |= (uint32_t)1 << (fd % 32);
  }
  return host;
}

static void copy_from_darwin(fd_set* set, const struct crt_darwin_fd_set* host, int nfds) {
  int fd;
  if (set == 0) return;

  FD_ZERO(set);
  for (fd = 0; fd < nfds; ++fd) {
    if (host->bits[fd / 32] & ((uint32_t)1 << (fd % 32))) FD_SET(fd, set);
  }
}

int pselect(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds,
            const struct timespec* timeout, const sigset_t* sigmask) {
  struct crt_darwin_fd_set read_host, write_host, except_host;
  struct crt_darwin_timespec timeout_host;
  uint32_t mask_host;
  long result;

  if (nfds < 0 || nfds > FD_SETSIZE) return __set_errno(EINVAL);
  if (timeout != 0) {
    if (timeout->tv_sec < 0 || timeout->tv_nsec < 0 || timeout->tv_nsec >= 1000000000L) {
      return __set_errno(EINVAL);
    }
    timeout_host.tv_sec = timeout->tv_sec;
    timeout_host.tv_nsec = timeout->tv_nsec;
  }
  if (sigmask != 0) mask_host = __crt_macos_darwin_sigmask(sigmask);

  // Only the kernel changes the mask; no handler can run in a userspace gap before the wait.
  result = __crt_sys_pselect(nfds, copy_to_darwin(&read_host, readfds, nfds),
                            copy_to_darwin(&write_host, writefds, nfds),
                            copy_to_darwin(&except_host, exceptfds, nfds),
                            timeout != 0 ? &timeout_host : 0, sigmask != 0 ? &mask_host : 0);
  if (result < 0) return __set_errno((int)-result);

  copy_from_darwin(readfds, &read_host, result == 0 ? 0 : nfds);
  copy_from_darwin(writefds, &write_host, result == 0 ? 0 : nfds);
  copy_from_darwin(exceptfds, &except_host, result == 0 ? 0 : nfds);
  return (int)result;
}

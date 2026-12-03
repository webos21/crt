/* select() returns the number of ready bits, not of ready descriptors, and leaves the sets alone on error. */
#include <errno.h>
#include <stdio.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static int fail(const char* message) {
  fprintf(stderr, "select_ready_bits_test: %s (errno %d)\n", message, errno);
  return 1;
}

int main(void) {
  struct timeval tv = {0, 0};
  fd_set r, w;
  int pair[2];
  int result;
  char byte = 'x';

  if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0) return fail("socketpair");

  FD_ZERO(&r);
  FD_SET(pair[0], &r);
  if (select(pair[0] + 1, &r, 0, 0, &tv) != 0 || FD_ISSET(pair[0], &r)) {
    return fail("a timeout clears the sets");
  }

  if (write(pair[1], &byte, 1) != 1) return fail("make the socket readable");
  FD_ZERO(&r);
  FD_ZERO(&w);
  FD_SET(pair[0], &r);
  FD_SET(pair[0], &w);
  tv.tv_sec = 5;
  tv.tv_usec = 0;
  result = select(pair[0] + 1, &r, &w, 0, &tv);
  if (result != 2 || !FD_ISSET(pair[0], &r) || !FD_ISSET(pair[0], &w)) {
    fprintf(stderr, "select_ready_bits_test: result %d\n", result);
    return fail("one readable and writable descriptor counts twice");
  }
#if defined(CRT_TARGET_OS_LINUX)
  if (tv.tv_sec > 5 || (tv.tv_sec == 5 && tv.tv_usec != 0) || tv.tv_sec < 4) {
    return fail("Linux writes the remaining time back");
  }
  tv.tv_sec = 0;
  tv.tv_usec = 20000;
  FD_ZERO(&r);
  if (select(0, &r, 0, 0, &tv) != 0 || tv.tv_sec != 0 || tv.tv_usec != 0) {
    return fail("an expired timeout reads as zero");
  }
#endif

  tv.tv_sec = 0;
  tv.tv_usec = -1;
  errno = 0;
  if (select(0, 0, 0, 0, &tv) != -1 || errno != EINVAL) return fail("reject a negative tv_usec");

  if (close(pair[0]) != 0) return fail("close");
  FD_ZERO(&r);
  FD_ZERO(&w);
  FD_SET(pair[0], &r);
  FD_SET(pair[1], &w);
  tv.tv_usec = 0;
  errno = 0;
  result = select((pair[0] > pair[1] ? pair[0] : pair[1]) + 1, &r, &w, 0, &tv);
  if (result != -1 || errno != EBADF) return fail("a closed descriptor is EBADF");
  if (!FD_ISSET(pair[0], &r) || !FD_ISSET(pair[1], &w)) return fail("an error leaves the sets unchanged");

  close(pair[1]);
  puts("select_ready_bits_test: ok");
  return 0;
}

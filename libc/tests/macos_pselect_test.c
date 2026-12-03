#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static volatile sig_atomic_t caught_sigchld;

static void handle_sigchld(int sig) {
  caught_sigchld = sig;
}

static int fail(const char* message) {
  fprintf(stderr, "macos_pselect_test: %s (errno %d)\n", message, errno);
  return 1;
}

static int check_pending_signal(void) {
  struct sigaction action = {0};
  sigset_t blocked, temporary, current, original;
  const struct timespec short_wait = {0, 1000000};
  const struct timespec long_wait = {2, 123};
  struct timespec timeout = long_wait;
  int result;

  action.sa_handler = handle_sigchld;
  action.sa_flags = SA_RESTART;
  sigemptyset(&blocked);
  sigaddset(&blocked, SIGCHLD);
  sigemptyset(&temporary);
  sigaddset(&temporary, SIGUSR1);
  if (sigaction(SIGCHLD, &action, 0) != 0 ||
      sigprocmask(SIG_SETMASK, &blocked, &original) != 0 ||
      kill(getpid(), SIGCHLD) != 0) {
    return fail("queue blocked SIGCHLD");
  }

  if (pselect(0, 0, 0, 0, &short_wait, &blocked) != 0 || caught_sigchld != 0) {
    return fail("SIGCHLD must remain blocked during a timed wait");
  }
  errno = 0;
  result = pselect(0, 0, 0, 0, &timeout, &temporary);
  if (result != -1 || errno != EINTR || caught_sigchld != SIGCHLD) {
    return fail("unblocking a pending SIGCHLD must interrupt pselect");
  }
  if (timeout.tv_sec != long_wait.tv_sec || timeout.tv_nsec != long_wait.tv_nsec) {
    return fail("pselect changed the caller's timeout");
  }
  if (sigprocmask(SIG_SETMASK, 0, &current) != 0 || current != blocked ||
      sigprocmask(SIG_SETMASK, &original, 0) != 0) {
    return fail("restore the old mask after EINTR");
  }
  return 0;
}

static int check_fd_sets(void) {
  const struct timespec now = {0, 0};
  fd_set r, w, e;
  int pair[2], high;
  char byte = 'x';

  if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0) return fail("socketpair");
  high = fcntl(pair[0], F_DUPFD, 65);
  if (high < 65 || high >= FD_SETSIZE || close(pair[0]) != 0) return fail("duplicate a high fd");

  FD_ZERO(&r);
  FD_SET(high, &r);
  if (pselect(high + 1, &r, 0, 0, &now, 0) != 0 || FD_ISSET(high, &r)) {
    return fail("zero timeout clears an idle read fd");
  }

  if (write(pair[1], &byte, 1) != 1) return fail("make the socket readable");
  FD_SET(high, &r);
  FD_ZERO(&w);
  FD_SET(high, &w);
  FD_ZERO(&e);
  FD_SET(high, &e);
  if (pselect(high + 1, &r, &w, &e, &now, 0) != 2 ||
      !FD_ISSET(high, &r) || !FD_ISSET(high, &w) || FD_ISSET(high, &e)) {
    return fail("read and write bits on the same high fd must count separately");
  }

  if (close(high) != 0 || close(pair[1]) != 0) return fail("close sockets");
  errno = 0;
  if (pselect(high + 1, &r, 0, 0, &now, 0) != -1 || errno != EBADF || !FD_ISSET(high, &r)) {
    return fail("closed fd must return EBADF and leave fd sets unchanged");
  }
  if (pselect(FD_SETSIZE + 1, 0, 0, 0, &now, 0) != -1 || errno != EINVAL) {
    return fail("reject nfds beyond FD_SETSIZE");
  }
  return 0;
}

int main(void) {
  if (check_pending_signal() != 0 || check_fd_sets() != 0) return 1;
  puts("macos_pselect_test: ok");
  return 0;
}

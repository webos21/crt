/* Linux pselect()/ppoll() must install the temporary signal mask in the same system call that waits.
 *
 * A pending signal alone does not prove that: an "unblock, then wait" sequence also reports it. The window
 * it leaves is a few user-space instructions, which no timing test hits reliably. So a tracer looks at the
 * system calls the wait actually makes: between two markers there must be exactly one pselect6/ppoll that
 * carries a signal mask, and no rt_sigprocmask. The tracer also queues a blocked SIGCHLD when that call is
 * entered, which only a mask installed by the call itself can turn into EINTR before the 5 s timeout. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__aarch64__)
#define NR_PSELECT6 72
#define NR_PPOLL 73
#define NR_PTRACE 117
#define NR_KILL 129
#else
#define NR_PSELECT6 270
#define NR_PPOLL 271
#define NR_PTRACE 101
#define NR_KILL 62
#endif

#define TRACE_ME 0L
#define TRACE_SYSCALL 24L
#define TRACE_KILL 8L
#define TRACE_SETOPTIONS 0x4200L
#define TRACE_O_SYSGOOD 1L
#define TRACE_GET_SYSCALL_INFO 0x420eL
#define SKIPPED 77

struct syscall_info {
  uint8_t op; /* 1: entry */
  uint8_t pad[3];
  uint32_t arch;
  uint64_t instruction_pointer;
  uint64_t stack_pointer;
  uint64_t nr;
  uint64_t args[6];
};

static volatile sig_atomic_t caught;

static void handle_sigchld(int sig) {
  caught = sig;
}

static int fail(const char* message) {
  fprintf(stderr, "linux_atomic_wait_test: %s (errno %d)\n", message, errno);
  return 1;
}

/* A marker the tracer can see that makes no signal-mask system call of its own. */
static void marker(void) {
  syscall(NR_KILL, (long)getpid(), (long)SIGSTOP);
}

static int traced_wait(int use_ppoll) {
  struct sigaction action = {0};
  sigset_t blocked, empty, current;
  struct timespec timeout = {5, 123};
  int result;

  action.sa_handler = handle_sigchld;
  sigemptyset(&blocked);
  sigaddset(&blocked, SIGCHLD);
  sigemptyset(&empty);
  if (sigaction(SIGCHLD, &action, 0) != 0 || sigprocmask(SIG_SETMASK, &blocked, 0) != 0) {
    return fail("prepare SIGCHLD");
  }
  if (syscall(NR_PTRACE, TRACE_ME, 0L, 0L, 0L) != 0) return SKIPPED;

  marker();
  errno = 0;
  result = use_ppoll ? ppoll(0, 0, &timeout, &empty) : pselect(0, 0, 0, 0, &timeout, &empty);
  if (result != -1 || errno != EINTR || caught != SIGCHLD) {
    return fail("a SIGCHLD queued at the wait's entry must interrupt it");
  }
  marker();

  if (timeout.tv_sec != 5 || timeout.tv_nsec != 123) return fail("the caller's timeout changed");
  if (sigprocmask(SIG_SETMASK, 0, &current) != 0 || current != blocked) {
    return fail("the old mask was not restored");
  }
  return 0;
}

static int trace(int use_ppoll) {
  int status = 0, markers = 0, waits = 0, mask_calls = 0;
  pid_t child = fork();

  if (child < 0) return fail("fork");
  if (child == 0) _exit(traced_wait(use_ppoll));

  if (waitpid(child, &status, 0) != child) return fail("first stop");
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  if (!WIFSTOPPED(status) || WSTOPSIG(status) != SIGSTOP) return fail("unexpected first stop");
  if (syscall(NR_PTRACE, TRACE_SETOPTIONS, (long)child, 0L, TRACE_O_SYSGOOD) != 0) {
    return fail("PTRACE_SETOPTIONS");
  }

  for (;;) {
    long deliver = 0;

    if (WSTOPSIG(status) == (SIGTRAP | 0x80)) {
      struct syscall_info info = {0};

      if (syscall(NR_PTRACE, TRACE_GET_SYSCALL_INFO, (long)child, (long)sizeof(info), &info) < 0) {
        syscall(NR_PTRACE, TRACE_KILL, (long)child, 0L, 0L);
        waitpid(child, &status, 0);
        return SKIPPED; /* Linux before 5.3 */
      }
      if (info.op == 1 && markers == 1) {
        if (info.nr == SYS_rt_sigprocmask) ++mask_calls;
        if (info.nr == NR_PSELECT6 || info.nr == NR_PPOLL) {
          /* pselect6: args[5] points to {mask, size}; ppoll: args[3] is the mask. */
          uint64_t mask = info.nr == NR_PSELECT6 ? info.args[5] : info.args[3];

          if (info.nr != (uint64_t)(use_ppoll ? NR_PPOLL : NR_PSELECT6) || mask == 0) mask_calls += 100;
          if (++waits == 1 && kill(child, SIGCHLD) != 0) return fail("queue SIGCHLD");
        }
      }
    } else if (WSTOPSIG(status) == SIGSTOP) {
      ++markers;
    } else {
      deliver = WSTOPSIG(status);
    }

    if (syscall(NR_PTRACE, TRACE_SYSCALL, (long)child, 0L, deliver) != 0) return fail("resume");
    if (waitpid(child, &status, 0) != child) return fail("waitpid");
    if (!WIFSTOPPED(status)) break;
  }

  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return fail("traced child failed");
  if (waits != 1 || mask_calls != 0) {
    fprintf(stderr, "linux_atomic_wait_test: %s: %d wait calls, mask-call score %d\n",
            use_ppoll ? "ppoll" : "pselect", waits, mask_calls);
    return 1;
  }
  return 0;
}

static int check_fd_sets(void) {
  const struct timespec now = {0, 0};
  const struct timespec invalid = {0, 1000000000L};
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
  errno = 0;
  if (pselect(0, 0, 0, 0, &invalid, 0) != -1 || errno != EINVAL) return fail("reject a bad timeout");
  errno = 0;
  if (ppoll(0, 0, &invalid, 0) != -1 || errno != EINVAL) return fail("ppoll rejects a bad timeout");
  errno = 0;
  if (pselect(-1, 0, 0, 0, &now, 0) != -1 || errno != EINVAL) return fail("reject a negative nfds");
  {
    struct timeval zero = {0, 0};

    FD_SET(high, &r);
    FD_SET(high, &w);
    if (select(high + 1, &r, &w, 0, &zero) != 2) return fail("select counts ready bits");
  }
  if (close(high) != 0 || close(pair[1]) != 0) return fail("close sockets");
  errno = 0;
  if (pselect(high + 1, &r, 0, 0, &now, 0) != -1 || errno != EBADF || !FD_ISSET(high, &r)) {
    return fail("closed fd must return EBADF and leave fd sets unchanged");
  }
  return 0;
}

int main(void) {
  int use_ppoll;

  if (check_fd_sets() != 0) return 1;
  for (use_ppoll = 0; use_ppoll <= 1; ++use_ppoll) {
    int result = trace(use_ppoll);

    if (result == SKIPPED) {
      puts("linux_atomic_wait_test: skipped, ptrace is not available");
      return 0;
    }
    if (result != 0) return 1;
  }
  puts("linux_atomic_wait_test: ok");
  return 0;
}

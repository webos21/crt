/* A SIGCHLD handler learns which child changed state and how: si_pid, si_code (CLD_EXITED or
 * CLD_KILLED) and si_status (the exit code, or the terminating signal). toybox's timeout computes
 * its exit status from exactly these fields in a handler it leaves with siglongjmp().
 *
 * Every host delivers the signal at a different point. The cases below reach it through pselect()
 * (a child exits while the call waits), by unblocking SIGCHLD (the exit happened while it was
 * blocked) and through sigsuspend(). Each case also checks that the exit is reported once, that
 * waitpid() still reaps the child once with the status the handler saw, and, for two children that
 * exit while the signal is blocked, that every child is reported at most once.
 *
 * Linux and macOS are the reference: this is what their kernels do. */

#include <errno.h>
#include <poll.h>
#include <setjmp.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

#define MAX_SEEN 8
#define WAIT_LIMIT_MS 10000

struct seen_record {
  int signo;
  int code;
  int status;
  int pid;
};

static volatile struct seen_record seen[MAX_SEEN];
static volatile sig_atomic_t seen_count;
static int idle_pipe[2]; /* never written: pselect() and poll() wait on its read end */

static int fail_at(int line, const char* what) {
  fprintf(stderr, "sigchld_siginfo_test: line %d: %s (errno %d)\n", line, what, errno);
  return 1;
}

#define CHECK(condition, what)         \
  do {                                 \
    if (!(condition)) {                \
      return fail_at(__LINE__, what);  \
    }                                  \
  } while (0)

static void on_sigchld(int sig, siginfo_t* info, void* context) {
  int n = seen_count;

  (void)sig;
  (void)context;
  if (n < MAX_SEEN) {
    seen[n].signo = info->si_signo;
    seen[n].code = info->si_code;
    seen[n].status = info->si_status;
    seen[n].pid = (int)info->si_pid;
  }
  seen_count = (sig_atomic_t)(n + 1);
}

static void change_mask(int how) {
  sigset_t set;

  sigemptyset(&set);
  sigaddset(&set, SIGCHLD);
  sigprocmask(how, &set, 0);
}

static void sleep_ms(long ms) {
  struct timespec delay;

  delay.tv_sec = ms / 1000;
  delay.tv_nsec = (ms % 1000) * 1000000L;
  nanosleep(&delay, 0);
}

static pid_t spawn_child(const char* self, const char* mode, int stdout_fd) {
  char* args[3];
  posix_spawn_file_actions_t actions;
  pid_t pid = -1;
  int result;
  int with_actions = stdout_fd >= 0;

  args[0] = (char*)self;
  args[1] = (char*)mode;
  args[2] = 0;
  if (with_actions) {
    if (posix_spawn_file_actions_init(&actions) != 0) {
      return -1;
    }
    if (posix_spawn_file_actions_adddup2(&actions, stdout_fd, 1) != 0) {
      posix_spawn_file_actions_destroy(&actions);
      return -1;
    }
  }
  result = posix_spawn(&pid, self, with_actions ? &actions : 0, 0, args, environ);
  if (with_actions) {
    posix_spawn_file_actions_destroy(&actions);
  }
  return result == 0 ? pid : -1;
}

/* Returns 0 once the read end sees end-of-file: every holder of the write end has ended. */
static int wait_for_eof(int fd) {
  int waited = 0;

  while (waited < WAIT_LIMIT_MS) {
    struct pollfd entry;
    char byte[16];
    int ready;

    entry.fd = fd;
    entry.events = POLLIN;
    entry.revents = 0;
    ready = poll(&entry, 1, 100);
    if (ready > 0) {
      ssize_t count = read(fd, byte, sizeof byte);

      if (count == 0) {
        return 0;
      }
      if (count < 0 && errno != EINTR) {
        return -1;
      }
    } else if (ready == 0) {
      waited += 100;
    } else if (errno != EINTR) {
      return -1;
    }
  }
  return -1;
}

static int idle_wait(long timeout_ms, int unblock_mask) {
  fd_set fds;
  struct timespec timeout;
  sigset_t mask;

  FD_ZERO(&fds);
  FD_SET(idle_pipe[0], &fds);
  timeout.tv_sec = timeout_ms / 1000;
  timeout.tv_nsec = (timeout_ms % 1000) * 1000000L;
  sigemptyset(&mask);
  if (!unblock_mask) {
    sigaddset(&mask, SIGCHLD);
  }
  return pselect(idle_pipe[0] + 1, &fds, 0, 0, &timeout, &mask);
}

enum method { BY_PSELECT, BY_UNBLOCK, BY_SIGSUSPEND, METHOD_COUNT };

struct scenario {
  const char* mode;
  int code;
  int status;
  int kill_it; /* the parent ends the child with SIGKILL */
};

static const struct scenario scenarios[] = {
    {"exit7", CLD_EXITED, 7, 0},
    {"term", CLD_KILLED, SIGTERM, 0},
    {"sleep", CLD_KILLED, SIGKILL, 1},
};

static int reaped_as_reported(pid_t pid, const struct scenario* scenario) {
  int status = 0;

  if (waitpid(pid, &status, 0) != pid) {
    return 0;
  }
  if (scenario->code == CLD_EXITED) {
    if (!WIFEXITED(status) || WEXITSTATUS(status) != scenario->status) {
      return 0;
    }
  } else if (!WIFSIGNALED(status) || WTERMSIG(status) != scenario->status) {
    return 0;
  }
  /* The child is reaped exactly once. */
  errno = 0;
  return waitpid(pid, &status, WNOHANG) == -1 && errno == ECHILD;
}

static int run_case(const char* self, const struct scenario* scenario, enum method method) {
  int out[2] = {-1, -1};
  pid_t pid;
  int result;
  int attempts;

  seen_count = 0;
  change_mask(SIG_BLOCK);
  if (method == BY_UNBLOCK) {
    CHECK(pipe(out) == 0, "pipe");
  }
  pid = spawn_child(self, scenario->mode, method == BY_UNBLOCK ? out[1] : -1);
  if (method == BY_UNBLOCK) {
    close(out[1]);
  }
  CHECK(pid > 0, "spawn the child");
  if (scenario->kill_it) {
    CHECK(kill(pid, SIGKILL) == 0, "SIGKILL the child");
  }

  if (method == BY_PSELECT) {
    errno = 0;
    result = idle_wait(WAIT_LIMIT_MS, 1);
    CHECK(result == -1 && errno == EINTR, "pselect() is interrupted by the child's exit");
  } else if (method == BY_SIGSUSPEND) {
    sigset_t empty;

    sigemptyset(&empty);
    errno = 0;
    result = sigsuspend(&empty);
    CHECK(result == -1 && errno == EINTR, "sigsuspend() returns after the child's exit");
  } else {
    CHECK(wait_for_eof(out[0]) == 0, "the child ended");
    close(out[0]);
    sleep_ms(50);
    CHECK(seen_count == 0, "nothing is delivered while SIGCHLD is blocked");
    /* The exit may be noticed a moment after the pipe closed: try to unblock until it shows. */
    for (attempts = 0; attempts < 500 && seen_count == 0; ++attempts) {
      change_mask(SIG_UNBLOCK);
      if (seen_count != 0) {
        break;
      }
      change_mask(SIG_BLOCK);
      sleep_ms(10);
    }
  }

  CHECK(seen_count == 1, "exactly one delivery for one child");
  CHECK(seen[0].signo == SIGCHLD, "si_signo is SIGCHLD");
  CHECK(seen[0].pid == (int)pid, "si_pid is the child");
  CHECK(seen[0].code == scenario->code, "si_code is CLD_EXITED or CLD_KILLED");
  CHECK(seen[0].status == scenario->status, "si_status is the exit code or the signal");

  /* The same exit is not reported again at the next checkpoints. */
  change_mask(SIG_BLOCK);
  change_mask(SIG_UNBLOCK);
  errno = 0;
  result = idle_wait(100, 1);
  CHECK(result == 0, "a later pselect() only times out");
  CHECK(seen_count == 1, "no second delivery for the same exit");

  CHECK(reaped_as_reported(pid, scenario), "waitpid() reaps once with the reported status");
  return 0;
}

static int run_two_children(const char* self) {
  int out_a[2];
  int out_b[2];
  pid_t pid_a;
  pid_t pid_b;
  int reaped[2];
  int status = 0;
  int attempts;
  int i;
  int j;

  seen_count = 0;
  change_mask(SIG_BLOCK);
  CHECK(pipe(out_a) == 0 && pipe(out_b) == 0, "pipes");
  pid_a = spawn_child(self, "exit7", out_a[1]);
  close(out_a[1]);
  pid_b = spawn_child(self, "exit7", out_b[1]);
  close(out_b[1]);
  CHECK(pid_a > 0 && pid_b > 0, "spawn two children");
  CHECK(wait_for_eof(out_a[0]) == 0 && wait_for_eof(out_b[0]) == 0, "both children ended");
  close(out_a[0]);
  close(out_b[0]);
  sleep_ms(50);
  CHECK(seen_count == 0, "nothing is delivered while SIGCHLD is blocked");
  for (attempts = 0; attempts < 500 && seen_count == 0; ++attempts) {
    change_mask(SIG_UNBLOCK);
    if (seen_count != 0) {
      break;
    }
    change_mask(SIG_BLOCK);
    sleep_ms(10);
  }
  /* A signal may be coalesced into one delivery (Linux); the next checkpoints report the rest. */
  for (attempts = 0; attempts < 5; ++attempts) {
    change_mask(SIG_BLOCK);
    change_mask(SIG_UNBLOCK);
    (void)idle_wait(50, 1);
  }
  CHECK(seen_count >= 1 && seen_count <= 2, "one or two deliveries for two children");
  for (i = 0; i < seen_count; ++i) {
    CHECK(seen[i].pid == (int)pid_a || seen[i].pid == (int)pid_b, "si_pid is one of the children");
    CHECK(seen[i].code == CLD_EXITED && seen[i].status == 7, "both exited 7");
    for (j = 0; j < i; ++j) {
      CHECK(seen[i].pid != seen[j].pid, "a child is reported at most once");
    }
  }
  reaped[0] = 0;
  reaped[1] = 0;
  for (i = 0; i < 2; ++i) {
    pid_t pid = waitpid(-1, &status, 0);

    CHECK(pid == pid_a || pid == pid_b, "waitpid(-1) returns one of the children");
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 7, "status 7");
    reaped[pid == pid_a ? 0 : 1] += 1;
  }
  CHECK(reaped[0] == 1 && reaped[1] == 1, "each child is reaped once");
  errno = 0;
  CHECK(waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD, "no child is left");
  return 0;
}

static sigjmp_buf timeout_jump;
static volatile int timeout_status;

/* toybox timeout.c's handler: the exit status is si_status, plus 128 unless the child exited. */
static void timeout_style_handler(int sig, siginfo_t* info, void* context) {
  (void)sig;
  (void)context;
  timeout_status = info->si_status + ((info->si_code != CLD_EXITED) << 7);
  siglongjmp(timeout_jump, 1);
}

static int run_timeout_style(const char* self, const char* mode, int expected) {
  struct sigaction action;
  struct pollfd entry;
  pid_t pid;
  int status = 0;

  change_mask(SIG_UNBLOCK);
  memset(&action, 0, sizeof action);
  action.sa_sigaction = timeout_style_handler;
  action.sa_flags = SA_NOCLDSTOP | SA_SIGINFO;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "install the timeout-style handler");
  timeout_status = -1;
  entry.fd = idle_pipe[0];
  entry.events = POLLIN;
  entry.revents = 0;
  if (sigsetjmp(timeout_jump, 1) == 0) {
    pid = spawn_child(self, mode, -1);
    CHECK(pid > 0, "spawn the child");
    /* The child ends while poll() waits: the handler leaves poll() with siglongjmp(). */
    (void)poll(&entry, 1, WAIT_LIMIT_MS);
    return fail_at(__LINE__, "poll() returned without the handler running");
  }
  CHECK(timeout_status == expected, "the status timeout computes from the handler's siginfo_t");
  CHECK(wait(&status) > 0, "the child is still there to reap");
  action.sa_sigaction = on_sigchld;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "reinstall the recording handler");
  return 0;
}

/* SIGCHLD's default action is "ignore", and an ignored signal interrupts nothing: a child that
 * exits while poll() waits does not end the wait. (Only a caught signal does, as the cases above
 * show.) */
static int run_default_action_does_not_interrupt(const char* self) {
  struct sigaction action;
  struct pollfd entry;
  pid_t pid;
  int status = 0;
  int result;

  memset(&action, 0, sizeof action);
  action.sa_handler = SIG_DFL;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "restore the default SIGCHLD action");
  change_mask(SIG_UNBLOCK);
  pid = spawn_child(self, "exit7", -1);
  CHECK(pid > 0, "spawn the child");
  entry.fd = idle_pipe[0];
  entry.events = POLLIN;
  entry.revents = 0;
  errno = 0;
  result = poll(&entry, 1, 1000);
  CHECK(result == 0, "poll() runs to its timeout despite the child's exit");
  CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7,
        "the child is reaped with status 7");
  memset(&action, 0, sizeof action);
  action.sa_sigaction = on_sigchld;
  action.sa_flags = SA_NOCLDSTOP | SA_SIGINFO;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "reinstall the recording handler");
  return 0;
}

static int run_self_delivery(void) {
  seen_count = 0;
  change_mask(SIG_UNBLOCK);
  CHECK(raise(SIGCHLD) == 0, "raise(SIGCHLD)");
  CHECK(seen_count == 1 && seen[0].signo == SIGCHLD, "raise() runs the handler once");
  change_mask(SIG_BLOCK);
  CHECK(raise(SIGCHLD) == 0, "raise(SIGCHLD) while blocked");
  CHECK(seen_count == 1, "a blocked SIGCHLD stays pending");
  change_mask(SIG_UNBLOCK);
  CHECK(seen_count == 2, "the pending SIGCHLD is delivered on unblock");
  return 0;
}

/* A blocking waitpid() that reaps the child: the handler has run for it by the time the call returns,
 * whether or not any other wait looked first. */
static int run_waitpid_reaps(const char* self) {
  int round;

  for (round = 0; round < 2; ++round) {
    int status = 0;
    pid_t pid;

    seen_count = 0;
    pid = spawn_child(self, "exit7", -1);
    CHECK(pid > 0, "spawn");
    if (round == 1) {
      sleep_ms(500); /* exited before the call */
    }
    {
      pid_t reaped;

      /* The macOS kernel may end the wait for the handler first; Linux returns the child. */
      do {
        reaped = waitpid(pid, &status, 0);
      } while (reaped == -1 && errno == EINTR);
      CHECK(reaped == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7, "reap");
    }
    CHECK(seen_count == 1 && seen[0].pid == (int)pid && seen[0].code == CLD_EXITED && seen[0].status == 7,
          "one SIGCHLD, delivered when waitpid() returned");
  }
  return 0;
}

int main(int argc, char** argv) {
  struct sigaction action;
  int scenario;
  int method;

  if (argc > 1) {
    if (strcmp(argv[1], "exit7") == 0) {
      return 7;
    }
    if (strcmp(argv[1], "term") == 0) {
      raise(SIGTERM);
      return 99;
    }
    if (strcmp(argv[1], "sleep") == 0) {
      sleep(60);
      return 0;
    }
    return 98;
  }

  CHECK(pipe(idle_pipe) == 0, "pipe");
  memset(&action, 0, sizeof action);
  action.sa_sigaction = on_sigchld;
  action.sa_flags = SA_NOCLDSTOP | SA_SIGINFO;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "install the SIGCHLD handler");

  for (scenario = 0; scenario < (int)(sizeof scenarios / sizeof scenarios[0]); ++scenario) {
    for (method = 0; method < METHOD_COUNT; ++method) {
      if (run_case(argv[0], &scenarios[scenario], (enum method)method) != 0) {
        fprintf(stderr, "sigchld_siginfo_test: scenario %s, method %d\n", scenarios[scenario].mode, method);
        return 1;
      }
    }
  }
  if (run_two_children(argv[0]) != 0) {
    return 1;
  }
  if (run_timeout_style(argv[0], "exit7", 7) != 0 || run_timeout_style(argv[0], "term", 128 + SIGTERM) != 0) {
    return 1;
  }
  if (run_waitpid_reaps(argv[0]) != 0) {
    return 1;
  }
  if (run_default_action_does_not_interrupt(argv[0]) != 0 || run_self_delivery() != 0) {
    return 1;
  }
  printf("sigchld_siginfo_test: ok\n");
  return 0;
}

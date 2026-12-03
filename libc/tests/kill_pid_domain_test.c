/* kill() and its error domain: which pid or group gets which errno. Linux and macOS are the
 * reference; the rules and the differences Windows keeps on purpose are in
 * docs/design/signal_delivery.md ("kill() and the pid domain").
 *
 * Common to every host: the existence probe (signal 0) of this process, of a live child and of a
 * pid that does not exist; EINVAL for an invalid signal sent to a live process; SIGKILL ends a
 * child and waitpid() reports it as killed; a process group created by posix_spawn() is ended as a
 * whole, descendants included.
 *
 * Windows only: a catchable signal Windows cannot deliver is ENOSYS (it has no way to deliver
 * it) but only while the target exists, and a child that has exited and is not yet reaped no
 * longer answers the probe (a Linux zombie still does; macOS was not checked), whatever its exit
 * code: 259 is Windows' STILL_ACTIVE and must not read as "alive".
 *
 * waitpid() also reports how an execve() successor ended: by a signal, or with its exit status. */

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

#define WAIT_LIMIT_MS 10000

static int fail_at(int line, const char* what) {
  fprintf(stderr, "kill_pid_domain_test: line %d: %s (errno %d)\n", line, what, errno);
  return 1;
}

#define CHECK(condition, what)         \
  do {                                 \
    if (!(condition)) {                \
      return fail_at(__LINE__, what);  \
    }                                  \
  } while (0)

static void sleep_ms(long ms) {
  struct timespec delay;

  delay.tv_sec = ms / 1000;
  delay.tv_nsec = (ms % 1000) * 1000000L;
  nanosleep(&delay, 0);
}

/* Spawns `self mode`; stdout_fd >= 0 becomes the child's stdout. pgroup_leader makes it the
 * leader of a process group of its own. */
static pid_t spawn_child(const char* self, const char* mode, int stdout_fd, int pgroup_leader) {
  char* args[3];
  posix_spawn_file_actions_t actions;
  posix_spawnattr_t attr;
  pid_t pid = -1;
  int result;
  int with_actions = stdout_fd >= 0;

  args[0] = (char*)self;
  args[1] = (char*)mode;
  args[2] = 0;
  if (with_actions &&
      (posix_spawn_file_actions_init(&actions) != 0 ||
       posix_spawn_file_actions_adddup2(&actions, stdout_fd, 1) != 0)) {
    return -1;
  }
  if (pgroup_leader) {
    if (posix_spawnattr_init(&attr) != 0 ||
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) != 0 ||
        posix_spawnattr_setpgroup(&attr, 0) != 0) {
      return -1;
    }
  }
  result = posix_spawn(&pid, self, with_actions ? &actions : 0, pgroup_leader ? &attr : 0, args, environ);
  if (with_actions) {
    posix_spawn_file_actions_destroy(&actions);
  }
  if (pgroup_leader) {
    posix_spawnattr_destroy(&attr);
  }
  return result == 0 ? pid : -1;
}

/* 0 once the read end sees end-of-file (every holder of the write end ended), 1 if `want` bytes
 * arrived first, -1 on timeout or error. */
static int wait_for_data_or_eof(int fd, int want_byte) {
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
      ssize_t count = read(fd, byte, want_byte ? 1 : sizeof byte);

      if (count == 0) {
        return 0;
      }
      if (count > 0 && want_byte) {
        return 1;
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

static int probe_is(pid_t target, int expected_errno) {
  errno = 0;
  if (expected_errno == 0) {
    return kill(target, 0) == 0;
  }
  return kill(target, 0) == -1 && errno == expected_errno;
}

static int check_signal_numbers_and_unknown_pid(void) {
  pid_t self = getpid();

  errno = 0;
  CHECK(kill(self, 0) == 0, "the probe of this process");
  errno = 0;
  CHECK(kill(self, -1) == -1 && errno == EINVAL, "a negative signal number is EINVAL");
  errno = 0;
  CHECK(kill(self, 1000) == -1 && errno == EINVAL, "an out-of-range signal number is EINVAL");
  /* No process has this id on any host. */
  CHECK(probe_is((pid_t)2147483000, ESRCH), "the probe of a pid that does not exist is ESRCH");
  errno = 0;
  CHECK(kill((pid_t)2147483000, SIGTERM) == -1 && errno == ESRCH,
        "a catchable signal for a pid that does not exist is ESRCH, not ENOSYS");
  errno = 0;
  CHECK(kill((pid_t)2147483000, SIGKILL) == -1 && errno == ESRCH, "SIGKILL for a missing pid is ESRCH");
  return 0;
}

static int check_live_and_dead_child(const char* self) {
  pid_t pid = spawn_child(self, "sleep", -1, 0);
  int status = 0;
  int tries;

  CHECK(pid > 0, "spawn a sleeping child");
  CHECK(probe_is(pid, 0), "the probe of a live child");
  errno = 0;
  CHECK(kill(pid, 1000) == -1 && errno == EINVAL, "an invalid signal for a live child is EINVAL");
#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
  errno = 0;
  /* SIGTERM to an own child is delivered (kill_child_sigterm_test.c); another signal is not. */
  CHECK(kill(pid, SIGHUP) == -1 && errno == ENOSYS, "Windows cannot deliver SIGHUP to a live child");
  CHECK(probe_is(pid, 0), "the child is still alive after the refused signal");
#endif
  CHECK(kill(pid, SIGKILL) == 0, "SIGKILL for a live child");
  CHECK(waitpid(pid, &status, 0) == pid, "waitpid() reaps the killed child");
  CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "waitpid() reports death by SIGKILL");
  /* The pid is gone; allow a moment for the host to forget it. */
  for (tries = 0; tries < 100 && !probe_is(pid, ESRCH); ++tries) {
    sleep_ms(10);
  }
  CHECK(probe_is(pid, ESRCH), "the probe of a reaped child is ESRCH");
  errno = 0;
  CHECK(kill(pid, SIGTERM) == -1 && errno == ESRCH, "a catchable signal for a reaped child is ESRCH");
  return 0;
}

static int check_exited_but_unreaped_child(const char* self) {
  int out[2];
  pid_t pid;
  int status = 0;
  int tries;

  CHECK(pipe(out) == 0, "pipe");
  pid = spawn_child(self, "exit0", out[1], 0);
  close(out[1]);
  CHECK(pid > 0, "spawn a child that exits at once");
  CHECK(wait_for_data_or_eof(out[0], 0) == 0, "the child ended");
  close(out[0]);
#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
  /* Windows: an exited child that was not reaped is gone for the probe. */
  for (tries = 0; tries < 500 && !probe_is(pid, ESRCH); ++tries) {
    sleep_ms(10);
  }
  CHECK(probe_is(pid, ESRCH), "Windows: the probe of an exited, unreaped child is ESRCH");
#elif defined(CRT_TARGET_OS_LINUX)
  (void)tries;
  /* A Linux zombie still answers. macOS is not pinned: its answer was not checked. */
  CHECK(probe_is(pid, 0), "the probe of an exited, unreaped child (a zombie) is 0");
#else
  (void)tries;
#endif
  CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
        "waitpid() still reaps the child after the probe");
  return 0;
}

#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
static int check_exit_code_259(const char* self) {
  int out[2];
  pid_t pid;
  int status = 0;
  int tries;

  CHECK(pipe(out) == 0, "pipe");
  pid = spawn_child(self, "exit259", out[1], 0);
  close(out[1]);
  CHECK(pid > 0, "spawn a child that exits with 259");
  CHECK(wait_for_data_or_eof(out[0], 0) == 0, "the child ended");
  close(out[0]);
  for (tries = 0; tries < 500 && !probe_is(pid, ESRCH); ++tries) {
    sleep_ms(10);
  }
  CHECK(probe_is(pid, ESRCH), "the probe of a child that exited with 259 is ESRCH");
  errno = 0;
  CHECK(kill(pid, SIGTERM) == -1 && errno == ESRCH,
        "a catchable signal for a child that exited with 259 is ESRCH");
  CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == (259 & 0xff),
        "waitpid() reports the low bits of 259");
  return 0;
}
#endif

/* `mode` execve()s this program again; what waitpid() says about `pid` is the successor's end. */
static int check_execve_status(const char* self) {
  pid_t pid;
  int status = 0;

  pid = spawn_child(self, "exec-raise", -1, 0);
  CHECK(pid > 0, "spawn a child that execs a program which raises SIGTERM");
  CHECK(waitpid(pid, &status, 0) == pid, "waitpid() reaps it");
  CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM,
        "the execve() successor's death by SIGTERM is reported as such");
  pid = spawn_child(self, "exec-exit7", -1, 0);
  CHECK(pid > 0, "spawn a child that execs a program which exits 7");
  CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7,
        "the execve() successor's exit status is reported");
  return 0;
}

static int check_process_group(const char* self) {
  int out[2];
  pid_t leader;
  int status = 0;

  CHECK(pipe(out) == 0, "pipe");
  /* The leader starts a descendant of its own group and reports that it did, through the pipe both
   * of them keep open: end-of-file then means no member of the group is left, zombies aside. */
  leader = spawn_child(self, "group-leader", out[1], 1);
  close(out[1]);
  CHECK(leader > 0, "spawn a group leader");
  CHECK(wait_for_data_or_eof(out[0], 1) == 1, "the leader started its descendant");
  errno = 0;
  CHECK(kill(-leader, 0) == 0, "the probe of a live process group");
#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
  errno = 0;
  CHECK(kill(-leader, SIGTERM) == -1 && errno == ENOSYS,
        "Windows cannot deliver SIGTERM to a live group");
#endif
  errno = 0;
  CHECK(kill(-leader, SIGKILL) == 0, "SIGKILL for the process group");
  CHECK(wait_for_data_or_eof(out[0], 0) == 0, "the group, descendants included, is gone");
  close(out[0]);
  CHECK(waitpid(leader, &status, 0) == leader, "waitpid() reaps the group leader");
  CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "the leader died by SIGKILL");
#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
  /* The group is gone and forgotten. */
  errno = 0;
  CHECK(kill(-leader, SIGTERM) == -1 && errno == ESRCH,
        "Windows: a catchable signal for a group that is gone is ESRCH, not ENOSYS");
#endif
  return 0;
}

int main(int argc, char** argv) {
  if (argc > 1) {
    if (strcmp(argv[1], "sleep") == 0) {
      sleep(60);
      return 0;
    }
    if (strcmp(argv[1], "exit0") == 0) {
      return 0;
    }
    if (strcmp(argv[1], "exit259") == 0) {
      return 259;
    }
    if (strcmp(argv[1], "exit7") == 0) {
      return 7;
    }
    if (strcmp(argv[1], "raise-term") == 0) {
      raise(SIGTERM);
      return 5;
    }
    if (strcmp(argv[1], "exec-raise") == 0 || strcmp(argv[1], "exec-exit7") == 0) {
      char* args[3];

      args[0] = argv[0];
      args[1] = strcmp(argv[1], "exec-raise") == 0 ? "raise-term" : "exit7";
      args[2] = 0;
      execv(argv[0], args);
      return 11;
    }
    if (strcmp(argv[1], "group-leader") == 0) {
      /* Same group as this leader; stdout (the test's pipe) is inherited. */
      pid_t leaf = spawn_child(argv[0], "sleep", -1, 0);

      if (leaf <= 0 || write(1, "r", 1) != 1) {
        return 10;
      }
      sleep(60);
      return 0;
    }
    return 98;
  }
  if (check_signal_numbers_and_unknown_pid() != 0 || check_live_and_dead_child(argv[0]) != 0 ||
      check_exited_but_unreaped_child(argv[0]) != 0 || check_execve_status(argv[0]) != 0 ||
      check_process_group(argv[0]) != 0) {
    return 1;
  }
#if defined(CRT_TARGET_OS_WINDOWS) || defined(_WIN32)
  if (check_exit_code_259(argv[0]) != 0) {
    return 1;
  }
#endif
  printf("kill_pid_domain_test: ok\n");
  return 0;
}

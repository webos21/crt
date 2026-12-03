/* kill(child, SIGTERM) to a child this process started, with default, ignored and blocked
 * dispositions. The same checks hold on Linux; the Windows-only cases are the ones about the channel
 * itself (docs/design/windows_process_signals.md). */
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ;

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
extern int __crt_windows_channel_test_mute;
#endif

#define CHECK(condition, what)                                                                    \
  do {                                                                                            \
    if (!(condition)) {                                                                           \
      fprintf(stderr, "kill_child_sigterm_test: line %d: %s (errno %d)\n", __LINE__, what, errno); \
      return 1;                                                                                   \
    }                                                                                             \
  } while (0)

static long long now_ms(void) {
  struct timespec now;

  clock_gettime(CLOCK_MONOTONIC, &now);
  return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void pause_ms(int ms) {
  struct timespec time = {ms / 1000, (long)(ms % 1000) * 1000000L};

  while (nanosleep(&time, &time) != 0 && errno == EINTR) {
  }
}

static void say(char c) {
  (void)write(1, &c, 1);
}

static void* park(void* arg) {
  (void)arg;
  pause_ms(30000);
  return 0;
}

/* The programs the test signals. Each writes 'r' once it is set up. */
static int child_main(const char* mode) {
  sigset_t term;
  char byte;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  if (strcmp(mode, "sleep") == 0) {
    say('r');
  } else if (strcmp(mode, "ignore") == 0) {
    signal(SIGTERM, SIG_IGN);
    say('r');
  } else if (strcmp(mode, "block") == 0) {
    /* Blocked until the parent says so; unblocking delivers before sigprocmask() returns. */
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
    if (read(0, &byte, 1) != 1) {
      return 20;
    }
    say('u');
    sigprocmask(SIG_UNBLOCK, &term, 0);
    say('X');
    return 21;
  } else if (strcmp(mode, "one-thread-open") == 0) {
    pthread_t thread;

    /* The new thread keeps SIGTERM unblocked; this one blocks it. */
    if (pthread_create(&thread, 0, park, 0) != 0) {
      return 22;
    }
    sigprocmask(SIG_BLOCK, &term, 0);
    say('r');
  } else if (strcmp(mode, "last-thread") == 0 || strcmp(mode, "detached-worker") == 0) {
    pthread_t thread;

    /* pthread_exit() of the last thread ends the process, with a receiver or not; a thread
     * left running can still be signalled. */
    if (strcmp(mode, "detached-worker") == 0) {
      if (pthread_create(&thread, 0, park, 0) != 0) {
        return 23;
      }
      say('r');
    }
    pthread_exit(0);
  } else if (strcmp(mode, "exit") == 0) {
    return 7;
  } else {
    return 98;
  }
  pause_ms(30000);
  return 0;
}

struct child {
  pid_t pid;
  int in;
  int out;
};

static int start(char* self, const char* mode, struct child* child) {
  char* args[] = {self, (char*)mode, 0};
  posix_spawn_file_actions_t actions;
  int in[2];
  int out[2];
  int result;

  if (pipe(in) != 0 || pipe(out) != 0 || posix_spawn_file_actions_init(&actions) != 0) {
    return -1;
  }
  posix_spawn_file_actions_adddup2(&actions, in[0], 0);
  posix_spawn_file_actions_adddup2(&actions, out[1], 1);
  posix_spawn_file_actions_addclose(&actions, in[1]);
  posix_spawn_file_actions_addclose(&actions, out[0]);
  result = posix_spawn(&child->pid, self, &actions, 0, args, environ);
  posix_spawn_file_actions_destroy(&actions);
  close(in[0]);
  close(out[1]);
  child->in = in[1];
  child->out = out[0];
  return result == 0 ? 0 : -1;
}

/* The next byte the child writes; 0 at end of file, -1 after 10 s of nothing. */
static int next_byte(int fd) {
  struct pollfd entry = {fd, POLLIN, 0};
  char byte;

  if (poll(&entry, 1, 10000) <= 0) {
    return -1;
  }
  return read(fd, &byte, 1) == 1 ? byte : 0;
}

/* The wait status, within `ms`, or -1. */
static int status_within(pid_t pid, int ms) {
  long long end = now_ms() + ms;
  int status;

  for (;;) {
    pid_t got = waitpid(pid, &status, WNOHANG);

    if (got == pid) {
      return status;
    }
    if (got != 0 || now_ms() >= end) {
      return -1;
    }
    pause_ms(5);
  }
}

static int terminated(int status) {
  return status >= 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM;
}

static void finish(struct child* child) {
  close(child->in);
  close(child->out);
}

static volatile sig_atomic_t chld_code;
static volatile sig_atomic_t chld_status;

static void on_chld(int sig, siginfo_t* info, void* context) {
  (void)sig;
  (void)context;
  chld_code = info->si_code;
  chld_status = info->si_status;
}

int main(int argc, char** argv) {
  struct child child;
  struct sigaction action;
  int status;
  int i;

  if (argc == 2) {
    return child_main(argv[1]);
  }

  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a running child");
  CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
  CHECK(kill(child.pid, SIGTERM) == -1 && errno == ESRCH, "reaped: ESRCH");
  finish(&child);

  /* No wait for the child to be ready: a request made while it starts is not lost. */
  for (i = 0; i < 20; ++i) {
    CHECK(start(argv[0], "sleep", &child) == 0, "start");
    CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM right after the spawn");
    CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
    finish(&child);
  }

  CHECK(start(argv[0], "ignore", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a child that ignores it");
  CHECK(status_within(child.pid, 1500) == -1, "which keeps running");
  CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL");
  status = status_within(child.pid, 10000);
  CHECK(status >= 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "died by SIGKILL");
  finish(&child);

  CHECK(start(argv[0], "block", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a child that blocks it");
  CHECK(status_within(child.pid, 1500) == -1, "pending, so it keeps running");
  CHECK(write(child.in, "g", 1) == 1, "let it unblock");
  CHECK(next_byte(child.out) == 'u', "about to unblock");
  CHECK(next_byte(child.out) == 0, "delivered before sigprocmask() returned");
  CHECK(terminated(status_within(child.pid, 10000)), "it died by SIGTERM");
  finish(&child);

  CHECK(start(argv[0], "one-thread-open", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  CHECK(kill(child.pid, SIGTERM) == 0, "one thread does not block it");
  CHECK(terminated(status_within(child.pid, 10000)), "so the process dies");
  finish(&child);

  CHECK(start(argv[0], "last-thread", &child) == 0, "start");
  status = status_within(child.pid, 10000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the last thread ends the process");
  finish(&child);

  CHECK(start(argv[0], "detached-worker", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(100);
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM after the initial thread left");
  CHECK(terminated(status_within(child.pid, 10000)), "still received");
  finish(&child);

  /* A fork() child, and what its parent's SIGCHLD handler is told. */
  memset(&action, 0, sizeof action);
  action.sa_sigaction = on_chld;
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  CHECK(sigaction(SIGCHLD, &action, 0) == 0, "catch SIGCHLD");
  child.pid = fork();
  if (child.pid == 0) {
    pause_ms(30000);
    _exit(0);
  }
  CHECK(child.pid > 0, "fork");
  CHECK(kill(child.pid, SIGTERM) == 0, "SIGTERM to a fork() child");
  for (i = 0; i < 2000 && chld_code == 0; ++i) {
    sigset_t none;
    sigset_t chld;

    sigemptyset(&chld);
    sigaddset(&chld, SIGCHLD);
    sigprocmask(SIG_BLOCK, &chld, &none);
    sigprocmask(SIG_SETMASK, &none, 0); /* where Windows looks for an exited child */
    pause_ms(5);
  }
  CHECK(chld_code == CLD_KILLED && chld_status == SIGTERM, "SIGCHLD: killed by SIGTERM");
  CHECK(terminated(status_within(child.pid, 10000)), "waitpid agrees");
  signal(SIGCHLD, SIG_DFL);

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  /* The notification fails: the receiver's own reread still takes the request. */
  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(50);
  __crt_windows_channel_test_mute = 1;
  CHECK(kill(child.pid, SIGTERM) == 0, "accepted without a notification");
  __crt_windows_channel_test_mute = 0;
  CHECK(terminated(status_within(child.pid, 5000)), "delivered by the recheck");
  finish(&child);

  /* ... and a TERM-to-KILL grace shorter than that interval ends in SIGKILL. */
  CHECK(start(argv[0], "sleep", &child) == 0, "start");
  CHECK(next_byte(child.out) == 'r', "ready");
  pause_ms(50);
  __crt_windows_channel_test_mute = 1;
  CHECK(kill(child.pid, SIGTERM) == 0, "accepted without a notification");
  __crt_windows_channel_test_mute = 0;
  CHECK(kill(child.pid, SIGKILL) == 0, "the grace ran out first");
  status = status_within(child.pid, 5000);
  CHECK(status >= 0 && WIFSIGNALED(status), "and the child is gone");
  finish(&child);

  /* Exited and not yet reaped. */
  CHECK(start(argv[0], "exit", &child) == 0, "start");
  CHECK(next_byte(child.out) == 0, "it exits");
  pause_ms(500);
  CHECK(kill(child.pid, SIGTERM) == -1 && errno == ESRCH, "exited: ESRCH");
  status = status_within(child.pid, 5000);
  CHECK(status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 7, "its own status");
  finish(&child);

  /* A program that is not a CRT one never claims its channel; one said to be native has none. */
  {
    /* ping itself, not through cmd.exe: a grandchild would outlive the SIGKILL below. */
    char* args[] = {"ping.exe", "-n", "20", "127.0.0.1", 0};
    posix_spawn_file_actions_t quiet;
    int sink[2];
    char* hinted[64];
    long long before;
    int count = 0;

    CHECK(pipe(sink) == 0 && posix_spawn_file_actions_init(&quiet) == 0 &&
              posix_spawn_file_actions_adddup2(&quiet, sink[1], 1) == 0,
          "somewhere for its output");
    CHECK(posix_spawnp(&child.pid, "ping.exe", &quiet, 0, args, environ) == 0, "start ping.exe");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "unclaimed: ENOSYS");
    CHECK(now_ms() - before >= 1000, "after waiting for a claim");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "again");
    CHECK(now_ms() - before < 500, "and at once");
    CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL it");
    CHECK(status_within(child.pid, 5000) >= 0, "reap");

    while (environ[count] != 0 && count < 62) {
      hinted[count] = environ[count];
      ++count;
    }
    hinted[count] = "CRT_SPAWN_NATIVE_WINDOWS=1";
    hinted[count + 1] = 0;
    CHECK(posix_spawnp(&child.pid, "ping.exe", &quiet, 0, args, hinted) == 0, "start hinted ping.exe");
    before = now_ms();
    CHECK(kill(child.pid, SIGTERM) == -1 && errno == ENOSYS, "hinted native: ENOSYS");
    CHECK(now_ms() - before < 500, "without waiting");
    CHECK(kill(child.pid, SIGKILL) == 0, "SIGKILL it");
    CHECK(status_within(child.pid, 5000) >= 0, "reap");
  }
#endif

  printf("kill_child_sigterm_test: ok\n");
  return 0;
}

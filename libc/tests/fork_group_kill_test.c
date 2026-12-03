/* The process group a fork() child makes with setpgid(0, 0), as Toybox timeout uses it.
 * Linux is the reference. Where Windows reaches less, the difference is asserted
 * (docs/design/windows_process_signals.md, "Process groups"). */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
#define WINDOWS_GROUPS 1
#else
#define WINDOWS_GROUPS 0
#endif

#define CHECK(condition, what)                                                              \
  do {                                                                                      \
    if (!(condition)) {                                                                     \
      fprintf(stderr, "fork_group_kill_test: %s (line %d, errno %d)\n", what, __LINE__, errno); \
      exit(1);                                                                              \
    }                                                                                       \
  } while (0)

static char* self_path;

static void say(char byte) {
  if (write(1, &byte, 1) != 1) {
    _exit(40);
  }
}

static void linger(void) {
  struct timespec time = {20, 0};

  nanosleep(&time, 0);
}

/* The next byte, or 0 once every writer is gone. */
static int next_byte(int fd) {
  char byte;
  ssize_t got = read(fd, &byte, 1);

  CHECK(got >= 0, "read");
  return got == 1 ? byte : 0;
}

static int group_error(pid_t pid, int sig) {
  errno = 0;
  return kill(-pid, sig) == 0 ? 0 : errno;
}

struct child {
  pid_t pid;
  int in;  /* the parent releases the child's steps here */
  int out; /* the child and its descendants report here */
};

enum shape {
  PLAIN,          /* fork, setpgid, stay */
  EXEC,           /* fork, setpgid, execv */
  EXEC_TREE,      /* ... and the new program fork()s a descendant */
  EXEC_ORPHAN     /* ... and exits, leaving the descendant */
};

/* The child joins its group only when told to, so that the parent can look before. */
static struct child start(enum shape shape) {
  struct child child;
  int in[2];
  int out[2];
  char byte;

  CHECK(pipe(in) == 0 && pipe(out) == 0, "pipe");
  child.pid = fork();
  CHECK(child.pid >= 0, "fork");
  if (child.pid == 0) {
    close(in[1]);
    close(out[0]);
    dup2(out[1], 1);
    say('f');
    if (read(in[0], &byte, 1) != 1) {
      _exit(41);
    }
    if (setpgid(0, 0) != 0 || setpgid(0, 0) != 0) {
      _exit(42);
    }
    if (shape == PLAIN) {
      say('g');
      linger();
      _exit(43);
    }
    {
      char* args[] = {self_path, shape == EXEC ? "stay" : shape == EXEC_TREE ? "tree" : "orphan", 0};

      execv(self_path, args);
    }
    _exit(44);
  }
  close(in[0]);
  close(out[1]);
  child.in = in[1];
  child.out = out[0];
  CHECK(next_byte(child.out) == 'f', "the child runs");
  return child;
}

static void join(struct child* child, char expected) {
  CHECK(write(child->in, "j", 1) == 1, "release");
  CHECK(next_byte(child->out) == expected, "the child is in its group");
}

static void finish(struct child* child) {
  close(child->in);
  close(child->out);
}

static int signalled(pid_t pid, int sig) {
  int status = 0;

  return waitpid(pid, &status, 0) == pid && WIFSIGNALED(status) && WTERMSIG(status) == sig;
}

int main(int argc, char** argv) {
  struct child child;
  struct child other;
  int status;
  int i;

  self_path = argv[0];
  if (argc == 2) {
    if (strcmp(argv[1], "stay") != 0) {
      if (fork() == 0) {
        say('d');
        linger();
        _exit(45);
      }
      if (strcmp(argv[1], "orphan") == 0) {
        _exit(0);
      }
    } else {
      say('s');
    }
    linger();
    return 46;
  }
  alarm(120);

  /* Before setpgid() there is no such group; afterwards there is, and SIGTERM and SIGKILL reach it. */
  other = start(PLAIN);
  join(&other, 'g');
  for (i = 0; i < 2; ++i) {
    int sig = i == 0 ? SIGTERM : SIGKILL;

    child = start(PLAIN);
    CHECK(group_error(child.pid, 0) == ESRCH, "no group before setpgid");
    CHECK(group_error(child.pid, sig) == ESRCH, "nor anything to signal");
    join(&child, 'g');
    CHECK(group_error(child.pid, 0) == 0, "the group exists");
    CHECK(group_error(child.pid, sig) == 0, "signal the group");
    CHECK(signalled(child.pid, sig), "the leader ends by it");
    CHECK(group_error(child.pid, 0) == ESRCH, "the group is gone");
    CHECK(group_error(other.pid, 0) == 0, "a sibling group is untouched");
    finish(&child);
  }
  CHECK(group_error(other.pid, SIGKILL) == 0 && signalled(other.pid, SIGKILL), "end the sibling");
  finish(&other);

  /* A child that never joins has no group, and can still be signalled by pid. */
  child = start(PLAIN);
  CHECK(group_error(child.pid, SIGKILL) == ESRCH, "never joined");
  CHECK(kill(child.pid, SIGKILL) == 0 && signalled(child.pid, SIGKILL), "by pid");
  CHECK(group_error(child.pid, 0) == ESRCH, "still no group");
  finish(&child);

  /* The group survives execv(). */
  for (i = 0; i < 10; ++i) {
    int sig = i % 2 == 0 ? SIGTERM : SIGKILL;

    child = start(EXEC);
    join(&child, 's');
    CHECK(group_error(child.pid, sig) == 0, "signal the group after execv");
    CHECK(signalled(child.pid, sig), "the command ends by it");
    CHECK(next_byte(child.out) == 0, "and nothing is left");
    finish(&child);
  }

  /* SIGKILL of the group ends descendants too. */
  child = start(EXEC_TREE);
  join(&child, 'd');
  CHECK(group_error(child.pid, SIGKILL) == 0, "kill the tree");
  CHECK(next_byte(child.out) == 0, "the descendant ended");
  CHECK(signalled(child.pid, SIGKILL), "and the leader");
  finish(&child);

  /* SIGTERM of the group: Windows reaches only the leader, which this process can signal. */
  child = start(EXEC_TREE);
  join(&child, 'd');
  CHECK(group_error(child.pid, SIGTERM) == 0, "SIGTERM a tree");
  CHECK(signalled(child.pid, SIGTERM), "the leader ends");
  if (WINDOWS_GROUPS) {
    CHECK(group_error(child.pid, 0) == 0, "the descendant keeps the group");
    CHECK(group_error(child.pid, SIGTERM) == ENOSYS, "which SIGTERM no longer reaches");
    CHECK(group_error(child.pid, SIGKILL) == 0, "SIGKILL does");
  }
  CHECK(next_byte(child.out) == 0, "nothing is left");
  finish(&child);

  /* The leader exited and was reaped; its descendant keeps the group addressable. */
  child = start(EXEC_ORPHAN);
  join(&child, 'd');
  CHECK(waitpid(child.pid, &status, 0) == child.pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
        "the leader exited");
  CHECK(group_error(child.pid, 0) == 0, "the group outlives its leader");
  CHECK(group_error(child.pid, SIGKILL) == 0, "kill it");
  CHECK(next_byte(child.out) == 0, "the orphan ended");
  finish(&child);

  /* More groups, and more children that never make one, than any fixed table holds. */
  for (i = 0; i < 200; ++i) {
    pid_t pid = fork();

    CHECK(pid >= 0, "fork in a loop");
    if (pid == 0) {
      _exit(i % 2 == 0 && setpgid(0, 0) != 0 ? 1 : 0);
    }
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0, "reap");
  }
  child = start(PLAIN);
  join(&child, 'g');
  CHECK(group_error(child.pid, SIGKILL) == 0 && signalled(child.pid, SIGKILL), "groups still work");
  finish(&child);

  puts("fork_group_kill_test: ok");
  return 0;
}

/* What a new program inherits of the signal dispositions, as with exec on Linux and Bionic's
 * posix_spawn(): ignored stays ignored, a caught signal becomes default, POSIX_SPAWN_SETSIGDEF
 * overrides an inherited ignore, and it holds across execve() and further generations. */
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

static void caught(int sig) {
  (void)sig;
}

/* Runs `self mode sig` and returns the wait status, or -1. */
static int run(char* self, const char* mode, int sig, const posix_spawnattr_t* attr) {
  char number[16];
  char* args[] = {self, (char*)mode, number, 0};
  pid_t pid;
  int status;

  snprintf(number, sizeof number, "%d", sig);
  if (posix_spawn(&pid, self, 0, attr, args, environ) != 0 || waitpid(pid, &status, 0) != pid) {
    return -1;
  }
  return status;
}

static int survived(int status) {
  return status >= 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int killed_by(int status, int sig) {
  return status >= 0 && WIFSIGNALED(status) && WTERMSIG(status) == sig;
}

#define CHECK(condition, what)                                                              \
  do {                                                                                      \
    if (!(condition)) {                                                                     \
      fprintf(stderr, "spawn_sigign_test: line %d: %s (errno %d)\n", __LINE__, what, errno); \
      return 1;                                                                             \
    }                                                                                       \
  } while (0)

int main(int argc, char** argv) {
  posix_spawnattr_t attr;
  sigset_t defaults;

  if (argc == 3) {
    int sig = atoi(argv[2]);

    if (strcmp(argv[1], "raise") == 0) {
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
      /* The query agrees with the behavior. (On Linux and macOS the CRT's query does not yet
       * report a disposition inherited from the kernel, so only the behavior is checked there.) */
      struct sigaction now;

      if (sigaction(sig, 0, &now) != 0 || (now.sa_handler != SIG_IGN && now.sa_handler != SIG_DFL)) {
        return 12;
      }
      if (now.sa_handler == SIG_DFL) {
        raise(sig);
        return 13;
      }
#endif
      raise(sig);
      return 0;
    }
    if (strcmp(argv[1], "exec") == 0) {
      char* args[] = {argv[0], "raise", argv[2], 0};

      execv(argv[0], args);
      return 10;
    }
    if (strcmp(argv[1], "spawn") == 0) {
      int status = run(argv[0], "raise", sig, 0);

      return survived(status) ? 0 : 11;
    }
    return 98;
  }

  CHECK(signal(SIGTERM, SIG_IGN) != SIG_ERR && signal(SIGUSR1, SIG_IGN) != SIG_ERR &&
            signal(SIGINT, caught) != SIG_ERR,
        "set the parent's dispositions");
  CHECK(survived(run(argv[0], "raise", SIGTERM, 0)), "a spawned program keeps SIGTERM ignored");
  CHECK(survived(run(argv[0], "raise", SIGUSR1, 0)), "and SIGUSR1");
  CHECK(killed_by(run(argv[0], "raise", SIGINT, 0), SIGINT), "a caught signal becomes default");
  CHECK(survived(run(argv[0], "exec", SIGTERM, 0)), "ignored survives execve()");
  CHECK(survived(run(argv[0], "spawn", SIGTERM, 0)), "ignored reaches the next generation");

  CHECK(posix_spawnattr_init(&attr) == 0 && sigemptyset(&defaults) == 0 &&
            sigaddset(&defaults, SIGTERM) == 0 &&
            posix_spawnattr_setsigdefault(&attr, &defaults) == 0 &&
            posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF) == 0,
        "attributes");
  CHECK(killed_by(run(argv[0], "raise", SIGTERM, &attr), SIGTERM),
        "POSIX_SPAWN_SETSIGDEF overrides the inherited ignore");
  CHECK(survived(run(argv[0], "raise", SIGUSR1, &attr)), "only for the signals it names");
  posix_spawnattr_destroy(&attr);

  CHECK(signal(SIGTERM, SIG_DFL) != SIG_ERR, "restore the default");
  CHECK(killed_by(run(argv[0], "raise", SIGTERM, 0), SIGTERM), "a default signal stays default");
  printf("spawn_sigign_test: ok\n");
  return 0;
}

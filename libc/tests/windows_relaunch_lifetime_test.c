/* A fork-capable program is two processes: the one the parent knows only waits for the one that runs
 * main(). SIGKILL of the parent's pid must end both, and must end nothing the program itself started
 * (docs/design/windows_process_signals.md, "Prerequisites"). */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

typedef void* HANDLE;
__declspec(dllimport) HANDLE OpenProcess(unsigned long access, int inherit, unsigned long pid);
__declspec(dllimport) unsigned long WaitForSingleObject(HANDLE handle, unsigned long milliseconds);
__declspec(dllimport) int TerminateProcess(HANDLE process, unsigned int code);
__declspec(dllimport) int CloseHandle(HANDLE handle);

#define PROCESS_ACCESS (0x00100000UL /* SYNCHRONIZE */ | 0x0001UL /* PROCESS_TERMINATE */)
#define ENDED 0UL /* WAIT_OBJECT_0 */
#define RUNNING 258UL /* WAIT_TIMEOUT */

static int fail_at(int line, const char* what) {
  fprintf(stderr, "windows_relaunch_lifetime_test: line %d: %s (errno %d)\n", line, what, errno);
  return 1;
}

static void report(const char* name, long pid) {
  char line[64];
  int length = snprintf(line, sizeof line, "%s %ld\n", name, pid);

  (void)write(1, line, (size_t)length);
}

/* "main": the process the test kills. It starts a program of its own and a fork() child, both of
 * which report themselves on the same pipe and must outlive it. */
static int run_main(char* self) {
  char* args[] = {self, "sleeper", 0};
  pid_t spawned;
  pid_t forked;

  report("main", (long)getpid());
  if (posix_spawn(&spawned, self, 0, 0, args, environ) != 0) {
    return 10;
  }
  report("spawned", (long)spawned);
  forked = fork();
  if (forked == 0) {
    report("forked", (long)getpid());
    sleep(30);
    _exit(0);
  }
  if (forked < 0) {
    return 11;
  }
  sleep(30);
  return 0;
}

enum { P_MAIN, P_SPAWNED, P_SLEEPER, P_FORKED, P_COUNT };

static int read_reports(int fd, long pids[P_COUNT]) {
  static const char* const names[P_COUNT] = {"main", "spawned", "sleeper", "forked"};
  char text[512];
  size_t used = 0;
  int waited = 0;

  while (waited < 20000) {
    struct pollfd entry = {fd, POLLIN, 0};
    int have = 0;
    int i;

    if (poll(&entry, 1, 100) > 0) {
      ssize_t count = read(fd, text + used, sizeof text - 1 - used);

      if (count <= 0) {
        return -1;
      }
      used += (size_t)count;
    } else {
      waited += 100;
    }
    text[used] = 0;
    for (i = 0; i < P_COUNT; ++i) {
      const char* at = strstr(text, names[i]);

      if (at != 0 && strchr(at, '\n') != 0) {
        pids[i] = strtol(at + strlen(names[i]), 0, 10);
        ++have;
      }
    }
    if (have == P_COUNT) {
      return 0;
    }
  }
  return -1;
}

int main(int argc, char** argv) {
  char* args[] = {argv[0], "main", 0};
  posix_spawn_file_actions_t actions;
  long pids[P_COUNT] = {0};
  HANDLE handles[P_COUNT] = {0};
  const char* failure = 0;
  int failure_line = 0;
  int out[2];
  int status = 0;
  pid_t outer;
  int i;

  if (argc > 1 && strcmp(argv[1], "main") == 0) {
    return run_main(argv[0]);
  }
  if (argc > 1 && strcmp(argv[1], "sleeper") == 0) {
    report("sleeper", (long)getpid());
    sleep(30);
    return 0;
  }
  if (pipe(out) != 0 || posix_spawn_file_actions_init(&actions) != 0 ||
      posix_spawn_file_actions_adddup2(&actions, out[1], 1) != 0 ||
      posix_spawn(&outer, argv[0], &actions, 0, args, environ) != 0) {
    return fail_at(__LINE__, "start the program");
  }
  close(out[1]);

#define EXPECT(condition, what)  \
  do {                           \
    if (!(condition)) {          \
      failure = (what);          \
      failure_line = __LINE__;   \
      goto done;                 \
    }                            \
  } while (0)

  EXPECT(read_reports(out[0], pids) == 0, "every process reported itself");
  for (i = 0; i < P_COUNT; ++i) {
    handles[i] = OpenProcess(PROCESS_ACCESS, 0, (unsigned long)pids[i]);
    EXPECT(handles[i] != 0, "open a reported process");
  }
  /* Without these two the test would not be looking at relaunch pairs at all. */
  EXPECT(pids[P_MAIN] != (long)outer, "main() runs behind a relaunch waiter");
  EXPECT(pids[P_SLEEPER] != pids[P_SPAWNED], "the program it started does too");

  EXPECT(kill(outer, SIGKILL) == 0, "SIGKILL the pid this parent knows");
  EXPECT(waitpid(outer, &status, 0) == outer && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL,
         "waitpid() reports death by SIGKILL");
  EXPECT(WaitForSingleObject(handles[P_MAIN], 10000) == ENDED, "the process running main() ended too");
  EXPECT(WaitForSingleObject(handles[P_SPAWNED], 500) == RUNNING, "a program it spawned still runs");
  EXPECT(WaitForSingleObject(handles[P_SLEEPER], 0) == RUNNING, "and so does that program's main()");
  EXPECT(WaitForSingleObject(handles[P_FORKED], 0) == RUNNING, "its fork() child still runs");

  /* One level down, the same rule: the spawned program's waiter takes its main() with it. */
  EXPECT(kill((pid_t)pids[P_SPAWNED], SIGKILL) == 0, "SIGKILL the spawned program's pid");
  EXPECT(WaitForSingleObject(handles[P_SLEEPER], 10000) == ENDED, "its main() ended too");

done:
  if (failure != 0) {
    (void)kill(outer, SIGKILL);
  }
  for (i = 0; i < P_COUNT; ++i) {
    if (handles[i] != 0) {
      (void)TerminateProcess(handles[i], 1);
      CloseHandle(handles[i]);
    }
  }
  close(out[0]);
  posix_spawn_file_actions_destroy(&actions);
  if (failure != 0) {
    return fail_at(failure_line, failure);
  }
  printf("windows_relaunch_lifetime_test: ok\n");
  return 0;
}

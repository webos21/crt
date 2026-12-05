/* How each wait ends when a parent's SIGTERM runs a handler during it, as Linux does it
 * (docs/design/windows_process_signals.md, "Waits"). */
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pthread.h>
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

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
extern void (*__crt_windows_ppoll_test_hook)(void);
#endif

static volatile sig_atomic_t runs;

static void on_term(int sig) {
  (void)sig;
  ++runs;
}

static int install(void (*handler)(int), int flags) {
  struct sigaction action;

  memset(&action, 0, sizeof action);
  action.sa_handler = handler;
  action.sa_flags = flags;
  return sigaction(SIGTERM, &action, 0);
}

static void pause_ms(int ms) {
  struct timespec time = {ms / 1000, (long)(ms % 1000) * 1000000L};

  while (nanosleep(&time, &time) != 0 && errno == EINTR) {
  }
}

static void say(char c) {
  (void)write(1, &c, 1);
}

/* A child of this child that lives until `*release` is closed. */
static pid_t start_waiting_child(int* release) {
  int in[2];
  pid_t pid;
  char byte;

  if (pipe(in) != 0) {
    return -1;
  }
  pid = fork();
  if (pid == 0) {
    close(in[1]);
    signal(SIGTERM, SIG_IGN);
    (void)read(in[0], &byte, 1);
    _exit(5);
  }
  close(in[0]);
  *release = in[1];
  return pid;
}

/* The wait named by `mode`, interrupted by the parent. 0 when it ended as it should. */
static int child_main(const char* mode) {
  int fds[2];
  fd_set reads;
  sigset_t term;
  sigset_t old;
  int status = 0;
  int release;
  pid_t pid;

  sigemptyset(&term);
  sigaddset(&term, SIGTERM);
  if (pipe(fds) != 0 || install(on_term, SA_RESTART) != 0) {
    return 2;
  }
  FD_ZERO(&reads);
  FD_SET(fds[0], &reads);

  if (strcmp(mode, "poll") == 0) {
    struct pollfd entry = {fds[0], POLLIN, 0};

    say('r');
    return poll(&entry, 1, -1) == -1 && errno == EINTR && runs == 1 ? 0 : 3;
  }
  if (strcmp(mode, "select") == 0) {
    struct timeval limit = {20, 0};

    say('r');
    return select(fds[0] + 1, &reads, 0, 0, &limit) == -1 && errno == EINTR && runs == 1 ? 0 : 3;
  }
  if (strcmp(mode, "pselect") == 0 || strcmp(mode, "ppoll") == 0) {
    struct pollfd entry = {fds[0], POLLIN, 0};
    int result;

    sigprocmask(SIG_BLOCK, &term, &old);
    say('r');
    result = mode[1] == 's' ? pselect(fds[0] + 1, &reads, 0, 0, 0, &old) : ppoll(&entry, 1, 0, &old);
    return result == -1 && errno == EINTR && runs == 1 ? 0 : 3;
  }
  if (strcmp(mode, "nanosleep") == 0) {
    struct timespec limit = {3, 0};
    struct timespec rem = {-1, -1};
    struct timespec start;
    struct timespec end;
    long long slept_ms;

    clock_gettime(CLOCK_MONOTONIC, &start);
    say('r');
    if (nanosleep(&limit, &rem) != -1 || errno != EINTR || runs != 1) {
      return 3;
    }
    /* `rem` is what is left of the request, and sleeping it completes the request. */
    if (rem.tv_sec < 0 || rem.tv_sec >= 3 || rem.tv_nsec < 0 || rem.tv_nsec >= 1000000000L) {
      return 4;
    }
    if (nanosleep(&rem, &rem) != 0) {
      return 5;
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    slept_ms = (long long)(end.tv_sec - start.tv_sec) * 1000 + (end.tv_nsec - start.tv_nsec) / 1000000;
    return slept_ms >= 2900 && slept_ms < 15000 ? 0 : 6;
  }
  if (strcmp(mode, "ignored") == 0) {
    struct pollfd entry = {fds[0], POLLIN, 0};

    if (install(SIG_IGN, 0) != 0) {
      return 2;
    }
    say('r');
    return poll(&entry, 1, 1500) == 0 ? 0 : 3;
  }
  if (strcmp(mode, "waitpid") == 0 || strcmp(mode, "waitany") == 0) {
    if (install(on_term, 0) != 0 || (pid = start_waiting_child(&release)) < 0) {
      return 2;
    }
    say('r');
    if (waitpid(mode[4] == 'p' ? pid : -1, &status, 0) != -1 || errno != EINTR || runs != 1) {
      return 3;
    }
    close(release);
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 5 ? 0 : 4;
  }
  if (strcmp(mode, "restart") == 0) {
    char byte;

    /* SA_RESTART: waitpid() goes on, and returns the child once the parent lets it end. */
    if ((pid = start_waiting_child(&release)) < 0) {
      return 2;
    }
    {
      pid_t helper = fork();

      if (helper == 0) {
        (void)read(0, &byte, 1);
        (void)write(release, "x", 1);
        _exit(0);
      }
      if (helper < 0) {
        return 2;
      }
    }
    close(release);
    say('r');
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 5 && runs == 1 ? 0 : 3;
  }
  return 98;
}

static int signal_in_wait(char* self, const char* mode) {
  char* args[] = {self, (char*)mode, 0};
  posix_spawn_file_actions_t actions;
  int in[2];
  int out[2];
  pid_t pid;
  int status = 0;
  char byte = 0;
  int i;

  if (pipe(in) != 0 || pipe(out) != 0 || posix_spawn_file_actions_init(&actions) != 0) {
    return -1;
  }
  posix_spawn_file_actions_adddup2(&actions, in[0], 0);
  posix_spawn_file_actions_adddup2(&actions, out[1], 1);
  posix_spawn_file_actions_addclose(&actions, in[1]);
  posix_spawn_file_actions_addclose(&actions, out[0]);
  if (posix_spawn(&pid, self, &actions, 0, args, environ) != 0) {
    return -1;
  }
  posix_spawn_file_actions_destroy(&actions);
  close(in[0]);
  close(out[1]);
  if (read(out[0], &byte, 1) != 1 || byte != 'r') {
    return -1;
  }
  pause_ms(300); /* into the wait */
  if (kill(pid, SIGTERM) != 0) {
    return -1;
  }
  if (strcmp(mode, "restart") == 0) {
    pause_ms(300);
    (void)write(in[1], "g", 1);
  }
  for (i = 0; i < 2000; ++i) {
    if (waitpid(pid, &status, WNOHANG) == pid) {
      break;
    }
    pause_ms(5);
  }
  if (i == 2000) {
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return -1;
  }
  close(in[1]);
  close(out[0]);
  return status;
}

#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
static pthread_t window_thread;
static volatile int in_window;

static void* send_into_window(void* arg) {
  (void)arg;
  while (!in_window) {
    pause_ms(1);
  }
  pthread_kill(window_thread, SIGTERM);
  return 0;
}

/* Holds the thread between the mask change and the wait until another thread's signal has run. */
static void raise_between(void) {
  sig_atomic_t before = runs;

  __crt_windows_ppoll_test_hook = 0;
  in_window = 1;
  while (runs == before) {
  }
}

static int arm_window(pthread_t* sender) {
  in_window = 0;
  window_thread = pthread_self();
  __crt_windows_ppoll_test_hook = raise_between;
  return pthread_create(sender, 0, send_into_window, 0);
}

/* A handler between installing the temporary mask and waiting still ends the wait. */
static int mask_window(void) {
  sigset_t none;
  fd_set reads;
  struct pollfd entry;
  struct timespec limit = {5, 0};
  int fds[2];
  pthread_t sender;

  sigemptyset(&none);
  if (pipe(fds) != 0 || install(on_term, SA_RESTART) != 0) {
    return 1;
  }
  entry.fd = fds[0];
  entry.events = POLLIN;
  FD_ZERO(&reads);
  FD_SET(fds[0], &reads);
  if (arm_window(&sender) != 0 || ppoll(&entry, 1, &limit, &none) != -1 || errno != EINTR) {
    return 2;
  }
  pthread_join(sender, 0);
  if (arm_window(&sender) != 0) {
    return 4;
  }
  if (pselect(fds[0] + 1, &reads, 0, 0, &limit, &none) != -1 || errno != EINTR) {
    return 3;
  }
  pthread_join(sender, 0);
  signal(SIGTERM, SIG_DFL);
  close(fds[0]);
  close(fds[1]);
  return 0;
}

/* waitpid(-1) with the child table full has no room for the wake-up event. */
static int full_table(char* self) {
  char* args[] = {self, "waitany-full", 0};
  pid_t pid;
  int status = 0;

  if (posix_spawn(&pid, self, 0, 0, args, environ) != 0 || waitpid(pid, &status, 0) != pid) {
    return -1;
  }
  return status;
}

static pthread_t full_waiter;

static void* interrupt_later(void* arg) {
  (void)arg;
  pause_ms(500);
  pthread_kill(full_waiter, SIGTERM);
  return 0;
}

static int full_table_child(void) {
  pid_t pids[128];
  pthread_t thread;
  int count = 0;
  int status;
  int in[2];
  char byte;

  if (pipe(in) != 0 || install(on_term, 0) != 0) {
    return 2;
  }
  while (count < 128) {
    pid_t pid = fork();

    if (pid == 0) {
      close(in[1]);
      (void)read(in[0], &byte, 1);
      _exit(0);
    }
    if (pid < 0) {
      break;
    }
    pids[count++] = pid;
  }
  if (count < 64) {
    return 3;
  }
  full_waiter = pthread_self();
  if (pthread_create(&thread, 0, interrupt_later, 0) != 0) {
    return 4;
  }
  if (waitpid(-1, &status, 0) != -1 || errno != EINTR || runs != 1) {
    return 5;
  }
  pthread_join(thread, 0);
  close(in[1]);
  while (count > 0) {
    --count;
    if (waitpid(pids[count], &status, 0) != pids[count]) {
      return 6;
    }
  }
  return 0;
}
#endif

int main(int argc, char** argv) {
  static const char* const modes[] = {"poll",    "select",  "pselect", "ppoll",  "nanosleep",
                                      "ignored", "waitpid", "waitany", "restart"};
  size_t i;

  if (argc == 2) {
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
    if (strcmp(argv[1], "waitany-full") == 0) {
      return full_table_child();
    }
#endif
    return child_main(argv[1]);
  }
  for (i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
    int status = signal_in_wait(argv[0], modes[i]);

    if (status < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
      fprintf(stderr, "signal_wait_eintr_test: %s: status 0x%x\n", modes[i], status);
      return 1;
    }
  }
#if defined(_WIN32) || defined(CRT_TARGET_OS_WINDOWS)
  {
    int window = mask_window();
    int status;

    if (window != 0) {
      fprintf(stderr, "signal_wait_eintr_test: mask window: step %d (errno %d)\n", window, errno);
      return 1;
    }
    status = full_table(argv[0]);
    if (status < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
      fprintf(stderr, "signal_wait_eintr_test: full table: status 0x%x\n", status);
      return 1;
    }
  }
#endif
  printf("signal_wait_eintr_test: ok\n");
  return 0;
}

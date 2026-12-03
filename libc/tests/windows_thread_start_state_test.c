/* A new thread must have its own context before it waits for anything. It once waited for its
 * creator first, got a temporary context with an empty signal mask, and left that one registered as
 * a second signal state: two kernel handles leaked per thread, and a signal sent to the process could
 * be aimed at the stale state and never run (kill_child_sigterm_test, catch-thread). */
#include <pthread.h>
#include <stdio.h>

__declspec(dllimport) void* __stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall GetProcessHandleCount(void*, unsigned*);

#define THREADS 400

static unsigned handle_count(void) {
  unsigned count = 0;
  return GetProcessHandleCount(GetCurrentProcess(), &count) ? count : 0;
}

static void* nothing(void* arg) {
  return arg;
}

static int create_and_join(int count) {
  int i;

  for (i = 0; i < count; ++i) {
    pthread_t thread;

    if (pthread_create(&thread, 0, nothing, 0) != 0 || pthread_join(thread, 0) != 0) {
      return -1;
    }
  }
  return 0;
}

int main(void) {
  unsigned before;
  unsigned after;

  /* The first threads allocate what lasts for the process. */
  if (create_and_join(20) != 0) {
    return 1;
  }
  before = handle_count();
  if (before == 0 || create_and_join(THREADS) != 0) {
    return 1;
  }
  after = handle_count();
  if (after > before + THREADS / 8) {
    fprintf(stderr, "windows_thread_start_state_test: handles grew from %u to %u over %d threads\n", before,
            after, THREADS);
    return 1;
  }
  puts("windows_thread_start_state_test: ok");
  return 0;
}

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>

static volatile sig_atomic_t caught;
static int done;

static void handle_signal(int sig) {
  caught = sig;
}

static void* interrupt_sleep(void* arg) {
  const pthread_t target = *(const pthread_t*)arg;
  const struct timespec delay = {0, 40000000L};

  /* Retry in case the first signal arrived before the sleeper entered the wait. */
  for (int i = 0; i < 30; ++i) {
    if (nanosleep(&delay, 0) != 0) return arg;
    if (__atomic_load_n(&done, __ATOMIC_ACQUIRE)) break;
    if (pthread_kill(target, SIGUSR1) != 0) return arg;
  }
  return 0;
}

static int fail(const char* message) {
  fprintf(stderr, "macos_nanosleep_rem_test: %s\n", message);
  return 1;
}

static long long as_ns(struct timespec time) {
  return (long long)time.tv_sec * 1000000000LL + time.tv_nsec;
}

int main(void) {
  const struct timespec request = {1, 20000000L};
  const struct timespec invalid = {0, 1000000000L};
  struct timespec remaining = request;
  struct timespec before, after;
  struct sigaction action = {0};
  pthread_t target = pthread_self(), worker;
  void* worker_result;
  int result, error;
  long long total;

  action.sa_handler = handle_signal;
  if (sigaction(SIGUSR1, &action, 0) != 0 || clock_gettime(CLOCK_MONOTONIC, &before) != 0 ||
      pthread_create(&worker, 0, interrupt_sleep, &target) != 0) {
    return fail("start the signal sender");
  }
  result = nanosleep(&remaining, &remaining);
  error = errno;
  __atomic_store_n(&done, 1, __ATOMIC_RELEASE);
  if (pthread_join(worker, &worker_result) != 0 || worker_result != 0) {
    return fail("join the signal sender");
  }
  if (result != -1 || error != EINTR || caught != SIGUSR1) {
    return fail("a caught signal must interrupt nanosleep with EINTR");
  }
  if (remaining.tv_sec < 0 || remaining.tv_nsec < 0 || remaining.tv_nsec >= 1000000000L ||
      as_ns(remaining) <= 0 || as_ns(remaining) >= as_ns(request)) {
    return fail("EINTR must update the aliased request with a normalized remainder");
  }
  if (nanosleep(&remaining, &remaining) != 0 || clock_gettime(CLOCK_MONOTONIC, &after) != 0) {
    return fail("retry the remaining sleep");
  }
  total = as_ns(after) - as_ns(before);
  if (total < as_ns(request) - 100000000LL || total > as_ns(request) + 500000000LL) {
    return fail("retry must finish the original duration");
  }

  remaining = request;
  if (nanosleep(&invalid, &remaining) != -1 || errno != EINVAL || as_ns(remaining) != as_ns(request)) {
    return fail("EINVAL must leave the remainder untouched");
  }
  puts("macos_nanosleep_rem_test: ok");
  return 0;
}

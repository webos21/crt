/* rwlock interleavings that otherwise need luck. This fixture owns pthread.c and acts around its
 * compare-and-swap.
 *
 * - A contended lock must never sleep on a state in which it could be taken: the last unlock has then
 *   already sent its wakeup. pthread_rwlock_wrlock() used to read the state again after its exchange
 *   had failed, so an unlock between the two left it waiting on 0. Here the holder releases right
 *   after the waiter's exchange has failed. The wait is bounded so that a lost wakeup fails the test
 *   instead of hanging it.
 * - As in Bionic, another reader changing the count must not make pthread_rwlock_tryrdlock() give up.
 *   Here one arrives right before the exchange.
 * - As in Bionic, a reader count that is already full gives EAGAIN. */
#if defined(CRT_TARGET_OS_LINUX) || defined(CRT_TARGET_OS_MACOS)
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <time.h>

#include <private/crt_atomic.h>
#include <private/crt_wait.h>

static pthread_rwlock_t rwlock;
static int release_after_failed_cas;
static int released;
static int add_reader_before_cas;
/* A write lock is released by its owner only, so a second thread holds it. */
static int holder_has_lock;
static int holder_may_unlock;
static int holder_result;
static int held_by_thread;

static void* write_holder(void* arg) {
  int result = pthread_rwlock_wrlock(&rwlock);

  (void)arg;
  __atomic_store_n(&holder_has_lock, 1, __ATOMIC_RELEASE);
  while (!__atomic_load_n(&holder_may_unlock, __ATOMIC_ACQUIRE)) {
    sched_yield();
  }
  holder_result = result != 0 ? result : pthread_rwlock_unlock(&rwlock);
  return 0;
}

static pthread_t holder;

static int release_holder(void) {
  if (!held_by_thread) {
    return pthread_rwlock_unlock(&rwlock);
  }
  __atomic_store_n(&holder_may_unlock, 1, __ATOMIC_RELEASE);
  return pthread_join(holder, 0) != 0 ? -1 : holder_result;
}

static int test_compare_exchange(crt_atomic_int* atomic, int* expected, int desired) {
  int on_state = atomic == (crt_atomic_int*)&rwlock.__private[0];
  int exchanged;

  if (add_reader_before_cas && on_state) {
    add_reader_before_cas = 0;
    __atomic_fetch_add(&atomic->value, 1, __ATOMIC_ACQ_REL);
  }
  exchanged = crt_atomic_compare_exchange_acq_rel(atomic, expected, desired);
  if (!exchanged && release_after_failed_cas && on_state) {
    release_after_failed_cas = 0;
    released = release_holder() == 0;
  }
  return exchanged;
}

static int test_wait32(int* addr, int expected) {
  const struct timespec bound = {2, 0};

  return __crt_wait32_timed(addr, expected, &bound);
}

static int test_wait32_shared(int* addr, int expected) {
  const struct timespec bound = {2, 0};

  return __crt_wait32_timed_shared(addr, expected, &bound);
}

#define crt_atomic_compare_exchange_acq_rel test_compare_exchange
#define __crt_wait32 test_wait32
#define __crt_wait32_shared test_wait32_shared
#include "../src/pthread.c"
#undef crt_atomic_compare_exchange_acq_rel
#undef __crt_wait32
#undef __crt_wait32_shared

static int run_case(const char* name, int pshared, int held_by_writer) {
  pthread_rwlockattr_t attr;
  int result;

  if (pthread_rwlockattr_init(&attr) != 0 || pthread_rwlockattr_setpshared(&attr, pshared) != 0 ||
      pthread_rwlock_init(&rwlock, &attr) != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: %s: setup\n", name);
    return 1;
  }
  held_by_thread = held_by_writer;
  if (held_by_writer) {
    holder_has_lock = 0;
    holder_may_unlock = 0;
    result = pthread_create(&holder, 0, write_holder, 0);
    while (result == 0 && !__atomic_load_n(&holder_has_lock, __ATOMIC_ACQUIRE)) {
      sched_yield();
    }
  } else {
    result = pthread_rwlock_rdlock(&rwlock);
  }
  if (result != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: %s: first lock %d\n", name, result);
    return 1;
  }
  released = 0;
  release_after_failed_cas = 1;
  result = pthread_rwlock_wrlock(&rwlock);
  if (!released) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: %s: the interleaving was not reached\n", name);
    return 1;
  }
  if (result != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: %s: wrlock %d%s\n", name, result,
            result == ETIMEDOUT ? " (slept on a free lock)" : "");
    return 1;
  }
  if (pthread_rwlock_unlock(&rwlock) != 0 || pthread_rwlock_destroy(&rwlock) != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: %s: final unlock\n", name);
    return 1;
  }
  return 0;
}

static int run_second_reader_case(void) {
  int result;
  int i;

  if (pthread_rwlock_init(&rwlock, 0) != 0 || pthread_rwlock_rdlock(&rwlock) != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: second reader: setup\n");
    return 1;
  }
  add_reader_before_cas = 1;
  result = pthread_rwlock_tryrdlock(&rwlock);
  if (add_reader_before_cas || result != 0) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: tryrdlock beside another reader: %d\n", result);
    add_reader_before_cas = 0;
    return 1;
  }
  for (i = 0; i < 3; ++i) { /* The first, the injected one and the retried one. */
    if (pthread_rwlock_unlock(&rwlock) != 0) {
      fprintf(stderr, "pthread_rwlock_wakeup_test: second reader: unlock %d\n", i);
      return 1;
    }
  }
  return pthread_rwlock_destroy(&rwlock) != 0;
}

static int run_full_reader_count_case(void) {
  const int maximum = (1 << 29) - 1; /* Bionic's reader count field. */
  int tried;
  int locked;

  if (pthread_rwlock_init(&rwlock, 0) != 0) {
    return 1;
  }
  rwlock.__private[0] = maximum;
  tried = pthread_rwlock_tryrdlock(&rwlock);
  locked = pthread_rwlock_rdlock(&rwlock);
  if (tried != EAGAIN || locked != EAGAIN || rwlock.__private[0] != maximum) {
    fprintf(stderr, "pthread_rwlock_wakeup_test: full reader count: %d %d\n", tried, locked);
    return 1;
  }
  return 0;
}

int main(void) {
  int failed = 0;

  failed |= run_second_reader_case();
  failed |= run_full_reader_count_case();

  failed |= run_case("private, held by a reader", PTHREAD_PROCESS_PRIVATE, 0);
  failed |= run_case("private, held by a writer", PTHREAD_PROCESS_PRIVATE, 1);
  failed |= run_case("shared, held by a reader", PTHREAD_PROCESS_SHARED, 0);
  failed |= run_case("shared, held by a writer", PTHREAD_PROCESS_SHARED, 1);
  if (failed) {
    return 1;
  }
  puts("pthread_rwlock_wakeup_test: ok");
  return 0;
}
#else
#include <stdio.h>

int main(void) {
  /* Like pthread_detach_lifetime_test, this fixture does not wrap the Windows backend. The corrected
   * code is common to all hosts. */
  puts("pthread_rwlock_wakeup_test: skipped (Linux and macOS)");
  return 0;
}
#endif

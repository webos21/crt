#include <errno.h>
#include <pthread.h>
#include <stdio.h>

static int fail(const char* message) {
  fprintf(stderr, "pthread_rwlock_test: %s\n", message);
  return 1;
}

static pthread_rwlock_t other_lock = PTHREAD_RWLOCK_INITIALIZER;
static int other_results[3];

static void* other_thread_on_write_lock(void* arg) {
  (void)arg;
  other_results[0] = pthread_rwlock_unlock(&other_lock);
  other_results[1] = pthread_rwlock_tryrdlock(&other_lock);
  other_results[2] = pthread_rwlock_trywrlock(&other_lock);
  return 0;
}

static void* other_thread_unlock(void* arg) {
  (void)arg;
  other_results[0] = pthread_rwlock_unlock(&other_lock);
  return 0;
}

static int run_thread(void* (*routine)(void*)) {
  pthread_t thread;

  return pthread_create(&thread, 0, routine, 0) != 0 || pthread_join(thread, 0) != 0;
}

/* Bionic records the writer: only it may release a write lock, and it cannot wait for itself. */
static int check_writer_ownership(void) {
  if (pthread_rwlock_wrlock(&other_lock) != 0 ||
      pthread_rwlock_rdlock(&other_lock) != EDEADLK ||
      pthread_rwlock_wrlock(&other_lock) != EDEADLK) {
    return fail("owner relocks its write lock");
  }
  if (run_thread(other_thread_on_write_lock) != 0 || other_results[0] != EPERM ||
      other_results[1] != EBUSY || other_results[2] != EBUSY) {
    return fail("another thread on a write lock");
  }
  /* Still held, and still the owner's to release. */
  if (pthread_rwlock_unlock(&other_lock) != 0 || pthread_rwlock_unlock(&other_lock) != EPERM) {
    return fail("owner unlock");
  }
  /* trywrlock() records the owner too. */
  if (pthread_rwlock_trywrlock(&other_lock) != 0 ||
      pthread_rwlock_wrlock(&other_lock) != EDEADLK ||
      pthread_rwlock_unlock(&other_lock) != 0) {
    return fail("trywrlock owner");
  }
  /* A read lock records no owner. */
  if (pthread_rwlock_rdlock(&other_lock) != 0 || run_thread(other_thread_unlock) != 0 ||
      other_results[0] != 0 || pthread_rwlock_destroy(&other_lock) != 0) {
    return fail("read unlock from another thread");
  }
  return 0;
}

int main(void) {
  pthread_rwlock_t rwlock = PTHREAD_RWLOCK_INITIALIZER;
  pthread_rwlock_t dynamic_rwlock;
  pthread_rwlockattr_t attr;

  if (pthread_rwlock_init(0, 0) != EINVAL ||
      pthread_rwlock_destroy(0) != EINVAL ||
      pthread_rwlock_rdlock(0) != EINVAL ||
      pthread_rwlock_tryrdlock(0) != EINVAL ||
      pthread_rwlock_wrlock(0) != EINVAL ||
      pthread_rwlock_trywrlock(0) != EINVAL ||
      pthread_rwlock_unlock(0) != EINVAL) {
    return fail("invalid rwlock arguments");
  }

  if (pthread_rwlockattr_init(0) != EINVAL ||
      pthread_rwlockattr_init(&attr) != 0 ||
      pthread_rwlockattr_destroy(0) != EINVAL) {
    return fail("rwlock attr");
  }

  if (pthread_rwlock_init(&dynamic_rwlock, &attr) != 0 ||
      pthread_rwlock_destroy(&dynamic_rwlock) != 0 ||
      pthread_rwlockattr_destroy(&attr) != 0) {
    return fail("dynamic rwlock");
  }

  /* As in Bionic, a destroyed attribute object is no longer valid. */
  if (pthread_rwlock_init(&dynamic_rwlock, &attr) != EINVAL) {
    return fail("destroyed rwlock attr");
  }

  if (check_writer_ownership() != 0) {
    return 1;
  }

  if (pthread_rwlock_rdlock(&rwlock) != 0 ||
      pthread_rwlock_tryrdlock(&rwlock) != 0 ||
      pthread_rwlock_trywrlock(&rwlock) != EBUSY ||
      pthread_rwlock_destroy(&rwlock) != EBUSY ||
      pthread_rwlock_unlock(&rwlock) != 0 ||
      pthread_rwlock_unlock(&rwlock) != 0) {
    return fail("reader lock");
  }

  if (pthread_rwlock_wrlock(&rwlock) != 0 ||
      pthread_rwlock_tryrdlock(&rwlock) != EBUSY ||
      pthread_rwlock_trywrlock(&rwlock) != EBUSY ||
      pthread_rwlock_destroy(&rwlock) != EBUSY ||
      pthread_rwlock_unlock(&rwlock) != 0 ||
      pthread_rwlock_unlock(&rwlock) != EPERM) {
    return fail("writer lock");
  }

  if (pthread_rwlock_destroy(&rwlock) != 0) {
    return fail("destroy unlocked");
  }

  printf("pthread_rwlock_test: ok\n");
  return 0;
}

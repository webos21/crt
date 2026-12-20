/* syscall(SYS_futex, ...) on every host: WebKit's libpas locks use it directly (PAS_OS(LINUX) is true for
 * CRT's Windows/macOS targets). Two properties matter and are checked here:
 *  - a failing futex call must not be silent about errno, and a successful one must leave errno alone
 *    (the old ENOSYS stub overwrote the EAGAIN that recvmsg() had just reported, which made WebKit close
 *    its IPC connection);
 *  - FUTEX_WAIT really blocks until FUTEX_WAKE (the stub returned at once, turning every contended
 *    lock into a busy spin). */
#include <errno.h>
#include <linux/futex.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      printf("syscall_futex_test: FAIL line %d: %s\n", __LINE__, #cond); \
      return 1;                                                          \
    }                                                                    \
  } while (0)

static int word;
static int woken;

static void* waiter(void* arg) {
  (void)arg;
  while (__atomic_load_n(&word, __ATOMIC_ACQUIRE) == 0) {
    syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 0, (void*)0, (void*)0, 0);
  }
  __atomic_store_n(&woken, 1, __ATOMIC_RELEASE);
  return 0;
}

static long long now_ms(void) {
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(void) {
  struct timespec timeout;
  long long start;
  long result;
  pthread_t thread;
  int i;

  /* A mismatching value fails with EAGAIN without sleeping. */
  word = 1;
  errno = 0;
  result = syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 0, (void*)0, (void*)0, 0);
  CHECK(result == -1 && errno == EAGAIN);

  /* A timed wait on a matching value sleeps for about the timeout and reports ETIMEDOUT. */
  timeout.tv_sec = 0;
  timeout.tv_nsec = 100 * 1000000L;
  start = now_ms();
  errno = 0;
  result = syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 1, &timeout, (void*)0, 0);
  CHECK(result == -1 && errno == ETIMEDOUT);
  CHECK(now_ms() - start >= 80);

  /* Success leaves errno untouched. */
  errno = EAGAIN;
  result = syscall(SYS_futex, &word, FUTEX_WAKE_PRIVATE, 1, (void*)0, (void*)0, 0);
  CHECK(result >= 0 && errno == EAGAIN);

  /* Unknown commands stay an honest ENOSYS (the Linux kernel answers the same). */
  errno = 0;
  result = syscall(SYS_futex, &word, FUTEX_PRIVATE_FLAG | 99, 0, (void*)0, (void*)0, 0);
  CHECK(result == -1 && errno == ENOSYS);

  /* A waiter really blocks, then wakes. */
  word = 0;
  woken = 0;
  CHECK(pthread_create(&thread, 0, waiter, 0) == 0);
  usleep(150 * 1000);
  CHECK(__atomic_load_n(&woken, __ATOMIC_ACQUIRE) == 0);
  __atomic_store_n(&word, 1, __ATOMIC_RELEASE);
  for (i = 0; i < 100 && !__atomic_load_n(&woken, __ATOMIC_ACQUIRE); i++) {
    syscall(SYS_futex, &word, FUTEX_WAKE_PRIVATE, 1, (void*)0, (void*)0, 0);
    usleep(10 * 1000);
  }
  CHECK(__atomic_load_n(&woken, __ATOMIC_ACQUIRE) == 1);
  CHECK(pthread_join(thread, 0) == 0);

  printf("syscall_futex_test: ok\n");
  return 0;
}

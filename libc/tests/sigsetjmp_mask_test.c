/* sigsetjmp(env, 1) records the signal mask and siglongjmp() puts it back, as in Bionic; with
 * savesigs 0 the mask is left alone. */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition, what)                                                  \
  do {                                                                          \
    if (!(condition)) {                                                         \
      fprintf(stderr, "sigsetjmp_mask_test: %s (line %d)\n", what, __LINE__);   \
      exit(1);                                                                  \
    }                                                                           \
  } while (0)

static sigjmp_buf jump;
static volatile sig_atomic_t runs;

static void change(int how, int sig) {
  sigset_t set;

  sigemptyset(&set);
  sigaddset(&set, sig);
  CHECK(sigprocmask(how, &set, 0) == 0, "sigprocmask");
}

static int blocked(int sig) {
  sigset_t set;

  CHECK(sigprocmask(SIG_BLOCK, 0, &set) == 0, "read the mask");
  return sigismember(&set, sig);
}

static void leave(int sig) {
  (void)sig;
  ++runs;
  siglongjmp(jump, 1);
}

int main(void) {
  int save;

  for (save = 0; save <= 1; ++save) {
    /* SIGUSR1 blocked and SIGTERM not at sigsetjmp(); both turned around before siglongjmp(). */
    change(SIG_BLOCK, SIGUSR1);
    change(SIG_UNBLOCK, SIGTERM);
    if (sigsetjmp(jump, save) == 0) {
      change(SIG_UNBLOCK, SIGUSR1);
      change(SIG_BLOCK, SIGTERM);
      siglongjmp(jump, 1);
    }
    CHECK(blocked(SIGUSR1) == save, "a signal blocked at sigsetjmp()");
    CHECK(blocked(SIGTERM) == !save, "a signal unblocked at sigsetjmp()");
  }

  /* Leaving a handler: with the mask restored the same signal is delivered again. */
  change(SIG_UNBLOCK, SIGTERM);
  CHECK(signal(SIGTERM, leave) != SIG_ERR, "signal");
  if (sigsetjmp(jump, 1) == 0 || runs < 3) {
    CHECK(!blocked(SIGTERM), "not left blocked by the handler");
    raise(SIGTERM);
    CHECK(0, "the handler leaves with siglongjmp()");
  }
  CHECK(runs == 3 && !blocked(SIGTERM), "three deliveries");

  puts("sigsetjmp_mask_test: ok");
  return 0;
}

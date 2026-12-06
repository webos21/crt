/* As in Bionic, setjmp() and sigsetjmp(env, 1) record the signal mask and longjmp()/siglongjmp() put it
 * back; _setjmp() and sigsetjmp(env, 0) leave it alone. */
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
static jmp_buf plain;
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

static void leave_plain(int sig) {
  (void)sig;
  ++runs;
  change(SIG_BLOCK, SIGUSR2); /* what the handler changed before it left */
  longjmp(plain, 1);
}

int main(void) {
  int save;
  int again;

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

  /* setjmp() restores the mask at longjmp(); _setjmp() does not, whichever of longjmp() and _longjmp()
   * leaves. A jmp_buf used for one and then the other follows the call that filled it last. */
  for (save = 0; save <= 3; ++save) {
    int records = (save & 1) == 0;
    int via_underscore = save >= 2;

    change(SIG_BLOCK, SIGUSR1);
    change(SIG_UNBLOCK, SIGTERM);
    again = records ? setjmp(plain) : _setjmp(plain);
    if (again == 0) {
      change(SIG_UNBLOCK, SIGUSR1);
      change(SIG_BLOCK, SIGTERM);
      if (via_underscore) {
        _longjmp(plain, 1);
      }
      longjmp(plain, 1);
    }
    CHECK(blocked(SIGUSR1) == records, "setjmp() records the mask and _setjmp() does not");
    CHECK(blocked(SIGTERM) == !records, "a signal unblocked at setjmp()");
  }
  change(SIG_UNBLOCK, SIGUSR1);
  change(SIG_UNBLOCK, SIGTERM);

  /* The buffer's last filler decides: _setjmp() after setjmp() drops the mask. */
  change(SIG_BLOCK, SIGUSR1);
  if (setjmp(plain) == 0) {
    /* only to fill it */
  }
  change(SIG_UNBLOCK, SIGUSR1);
  again = _setjmp(plain);
  if (again == 0) {
    change(SIG_BLOCK, SIGTERM);
    longjmp(plain, 1);
  }
  CHECK(!blocked(SIGUSR1) && blocked(SIGTERM), "_setjmp() after setjmp() keeps no mask");
  change(SIG_UNBLOCK, SIGTERM);

  /* A handler left with longjmp() has its changes to the mask undone; with _setjmp() they stay. */
  CHECK(signal(SIGTERM, leave_plain) != SIG_ERR, "signal");
  runs = 0;
  if (setjmp(plain) == 0 || runs < 3) {
    CHECK(!blocked(SIGTERM), "not left blocked by the handler");
    raise(SIGTERM);
    CHECK(0, "the handler leaves with longjmp()");
  }
  CHECK(runs == 3 && !blocked(SIGTERM) && !blocked(SIGUSR2), "three deliveries with longjmp()");
  runs = 0;
  if (_setjmp(plain) == 0) {
    raise(SIGTERM);
    CHECK(0, "the handler leaves with longjmp()");
  }
  CHECK(runs == 1 && blocked(SIGUSR2), "_setjmp() keeps what the handler blocked");
  change(SIG_UNBLOCK, SIGUSR2);

  puts("sigsetjmp_mask_test: ok");
  return 0;
}

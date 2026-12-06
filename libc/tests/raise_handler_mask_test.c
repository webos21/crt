/* raise() runs a handler with the mask sigaction() asked for: the signal itself (unless SA_NODEFER) and
 * sa_mask blocked, and the caller's mask back afterwards. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition, what)                                                  \
  do {                                                                          \
    if (!(condition)) {                                                         \
      fprintf(stderr, "raise_handler_mask_test: %s (line %d)\n", what, __LINE__); \
      exit(1);                                                                  \
    }                                                                           \
  } while (0)

static volatile sig_atomic_t runs;
static volatile sig_atomic_t self_blocked;
static volatile sig_atomic_t other_blocked;

static int blocked(int sig) {
  sigset_t set;

  CHECK(sigprocmask(SIG_BLOCK, 0, &set) == 0, "read the mask");
  return sigismember(&set, sig);
}

static void handler(int sig) {
  (void)sig;
  ++runs;
  self_blocked = blocked(SIGUSR1);
  other_blocked = blocked(SIGUSR2);
}

static void install(int flags, int with_mask) {
  struct sigaction action;

  action.sa_handler = handler;
  sigemptyset(&action.sa_mask);
  if (with_mask) {
    sigaddset(&action.sa_mask, SIGUSR2);
  }
  action.sa_flags = flags;
  CHECK(sigaction(SIGUSR1, &action, 0) == 0, "sigaction");
}

int main(void) {
  install(0, 1);
  CHECK(raise(SIGUSR1) == 0 && runs == 1, "the handler ran");
  CHECK(self_blocked == 1, "the signal is blocked inside its handler");
  CHECK(other_blocked == 1, "sa_mask is blocked inside the handler");
  CHECK(!blocked(SIGUSR1) && !blocked(SIGUSR2), "the mask is back afterwards");

  install(SA_NODEFER, 0);
  CHECK(raise(SIGUSR1) == 0 && runs == 2, "the handler ran with SA_NODEFER");
  CHECK(self_blocked == 0 && other_blocked == 0, "SA_NODEFER leaves the signal unblocked");

  puts("raise_handler_mask_test: ok");
  return 0;
}

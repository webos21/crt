#include <setjmp.h>
#include <signal.h>

/* Not 1: objects built against the earlier macro put 1 in env[32] and saved no mask. */
#define CRT_SIGJMP_MASK_SAVED 2

void __crt_sigsetjmp_save_mask(sigjmp_buf env, int savesigs) {
  sigset_t mask = 0;

  env[32] = 0;
  if (savesigs != 0 && sigprocmask(SIG_BLOCK, 0, &mask) == 0) {
    env[32] = CRT_SIGJMP_MASK_SAVED;
  }
  env[33] = (intptr_t)mask;
}

void siglongjmp(sigjmp_buf env, int value) {
  if (env[32] == CRT_SIGJMP_MASK_SAVED) {
    sigset_t mask = (sigset_t)env[33];

    sigprocmask(SIG_SETMASK, &mask, 0);
  }
  longjmp((intptr_t*)env, value);
}

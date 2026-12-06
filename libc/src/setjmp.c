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

/* The register restore, in libc/src/arch/<os>/<arch>/setjmp.S. */
extern void __crt_longjmp_regs(intptr_t* env, int value) __attribute__((noreturn));

/* env[30]: whether env[31] holds the mask setjmp() read. The assembly setjmp()/_setjmp() store 0. */
#define CRT_JMP_MASK_FLAG 30
#define CRT_JMP_MASK_WORD 31
#define CRT_JMP_MASK_SAVED 3

int __crt_setjmp_note(jmp_buf env, int first) {
  if (first == 0) {
    sigset_t mask = 0;

    if (sigprocmask(SIG_BLOCK, 0, &mask) == 0) {
      env[CRT_JMP_MASK_WORD] = (intptr_t)mask;
      env[CRT_JMP_MASK_FLAG] = CRT_JMP_MASK_SAVED;
    }
  }
  return first;
}

void longjmp(jmp_buf env, int value) {
  if (env[CRT_JMP_MASK_FLAG] == CRT_JMP_MASK_SAVED) {
    sigset_t mask = (sigset_t)env[CRT_JMP_MASK_WORD];

    sigprocmask(SIG_SETMASK, &mask, 0);
  }
  __crt_longjmp_regs(env, value);
}

void _longjmp(jmp_buf env, int value) {
  longjmp(env, value);
}

void siglongjmp(sigjmp_buf env, int value) {
  if (env[32] == CRT_SIGJMP_MASK_SAVED) {
    sigset_t mask = (sigset_t)env[33];

    sigprocmask(SIG_SETMASK, &mask, 0);
  }
  longjmp((intptr_t*)env, value);
}

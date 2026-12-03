#ifndef CRT_SETJMP_H
#define CRT_SETJMP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef intptr_t jmp_buf[32];
typedef intptr_t sigjmp_buf[34];

int setjmp(jmp_buf env);
int _setjmp(jmp_buf env);
void longjmp(jmp_buf env, int value) __attribute__((noreturn));
void _longjmp(jmp_buf env, int value) __attribute__((noreturn));
void siglongjmp(sigjmp_buf env, int value) __attribute__((noreturn));

/* With savesigs, siglongjmp() restores the signal mask, as in Bionic. env[32] says whether
 * env[33] holds one. */
void __crt_sigsetjmp_save_mask(sigjmp_buf env, int savesigs);

/* A macro, so that setjmp() records the caller's own frame. */
#define sigsetjmp(env, savesigs) (__crt_sigsetjmp_save_mask((env), (savesigs)), setjmp((intptr_t*)(env)))

#ifdef __cplusplus
}
#endif

#endif

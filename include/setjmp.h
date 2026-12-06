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

/* As in Bionic, setjmp() records the signal mask and longjmp() puts it back; _setjmp() records none.
 * The mask is in env[31], and env[30] says whether it is there: _setjmp() and the setjmp() function
 * clear that word, so only the macro below sets it. Called by the macro with what _setjmp() returned
 * (0 the first time, when the mask is read; the value of longjmp() otherwise). */
int __crt_setjmp_note(jmp_buf env, int first);

/* Macros, so that _setjmp() records the caller's own frame. The setjmp() function above keeps working
 * for objects built before the mask was recorded, but saves none. */
#define setjmp(env) __crt_setjmp_note((env), _setjmp(env))
#define sigsetjmp(env, savesigs) (__crt_sigsetjmp_save_mask((env), (savesigs)), _setjmp((intptr_t*)(env)))

#ifdef __cplusplus
}
#endif

#endif

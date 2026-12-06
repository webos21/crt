# `setjmp()` and the signal mask

Review of 2026-12-05; **adopted** 2026-12-06 in the form below, which differs from the first proposal in how
`setjmp()` is made (a macro, so the exported function stays as it was).

## Bionic and CRT

| Call | Bionic | CRT |
|---|---|---|
| `setjmp()` | saves the mask (`sigsetjmp(env, 1)`) | saves it (macro) |
| `_setjmp()` | saves none | saves none |
| `sigsetjmp(env, savesigs)` | as asked | as asked |
| `longjmp()`, `_longjmp()` | one function; restores the mask if the buffer holds one | the same |
| `siglongjmp()` | the same function | restores by its own record, then `longjmp()` |

Bionic sources read: `libc/include/setjmp.h` and `libc/arch-{x86_64,arm64}/bionic/setjmp.S` on `main`. Bionic
also differs in buffer size (`long[11]` on x86_64, `long[32]` on arm64; CRT: `intptr_t[32]`) and protects the buffer
with a cookie and checksum. Neither is part of this.

Before, a program that left a signal handler with `longjmp()` after `setjmp()` kept that signal blocked.

## Design

- `jmp_buf` keeps its size. The register code (`setjmp.S`) uses words 0-29 at most (Windows/x86_64), so word 30
  says whether word 31 holds a mask. The assembly `setjmp`/`_setjmp` store 0 in word 30; `longjmp()` and
  `_longjmp()` are C functions that restore the mask when word 30 is set, then jump through
  `__crt_longjmp_regs` (the former assembly `longjmp`).
- `setjmp(env)` is a macro: `__crt_setjmp_note(env, _setjmp(env))`. `_setjmp()` captures the caller's frame, and the
  note reads the mask after the first return only (`_setjmp()` returned 0) and sets word 30. The C standard allows
  `setjmp` to be a macro. `(setjmp)(env)` and objects built before this change call the exported function, which
  still captures registers only.
- `sigsetjmp(env, savesigs)` keeps its own record (`env[32]`, `env[33]`) and now calls `_setjmp()`, so a buffer
  carries one record at most. `siglongjmp()` is unchanged.
- The Windows `fork()` copies call `_setjmp()`: they only capture registers.

## Compatibility and cost

- An object built before this change keeps its behavior with the new libc: its `setjmp()` and `sigsetjmp(env, 0)`
  call the function (no mask, word 30 cleared), and its `sigsetjmp(env, 1)` and `siglongjmp()` use the old record.
- Every `setjmp()` gains a `sigprocmask()` query, a system call on Linux and macOS. Not measured. Libraries such as
  Lua and libpng call `setjmp()` often; Bionic does the same. `_setjmp()` is the call without it.
- `env` is evaluated twice by the macro.
- In this tree mksh already selects `_setjmp()` or `sigsetjmp()` explicitly.

## Verification

`sigsetjmp_mask_test` covers `setjmp()` restoring a changed mask, `_setjmp()` leaving it with either `longjmp()` or
`_longjmp()`, a buffer used for both, and a handler that changes the mask and leaves with `longjmp()`.
Run on Windows/x64 and Linux/x86_64 locally, and in CI on Windows/x64, Windows/arm64, Linux/amd64, Linux/arm64 and
macOS/arm64. The macOS/x86_64 assembly was only assembled; CI has no such host.

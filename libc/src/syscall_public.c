#include <errno.h>
#include <stdarg.h>
#include <unistd.h>

/* The public, glibc/Bionic-compatible variadic syscall(2): "make this raw
 * syscall number with these arguments, however this platform doesn't have
 * a named wrapper for it". Before this, this function was a pure stub on
 * every OS (`return __set_errno(ENOSYS)` unconditionally, `number` never
 * even inspected) -- harmless for this project's OWN code, which never
 * called the generic syscall() itself (every internal caller already had
 * its own fixed-syscall-number trampoline, e.g. __crt_sys_read/
 * __crt_sys_write in libc/src/arch/linux/{aarch64,x86_64}/syscall.S), but
 * a real gap for any *external* caller -- confirmed for real: LLVM
 * libunwind's own UnwindCursor.hpp calls plain
 * `syscall(SYS_rt_sigprocmask, ...)` directly (its isReadableAddr(),
 * gated on _LIBUNWIND_CHECK_LINUX_SIGRETURN), got ENOSYS back from this
 * stub instead of the real kernel result, and its own
 * `assert(errno == EFAULT || errno == EINVAL)` right after aborted every
 * real run of crt-libcxx-smoke's shared-linkage exception test (see
 * HISTORY.md's 2026-08-21 entry for the full trace).
 *
 * Scoped to Linux only, matching CRT_LINUX_AUXV_FILE/CRT_LINUX_TERMIOS_
 * FILE/CRT_LINUX_CXA_ATEXIT_FILE in libc/CMakeLists.txt: a raw numbered
 * syscall(2) is a Linux-specific concept (this project's own crt1/libc
 * primitives never needed one for macOS/Windows either -- see the guard
 * this file used to skip entirely before this change), so those two
 * platforms keep the original unconditional ENOSYS stub unchanged below.
 *
 * __crt_generic_syscall() (libc/src/arch/linux/{aarch64,x86_64}/
 * syscall.S) is the actual SVC/`syscall`-instruction trampoline; this
 * wrapper's only job is unpacking the C variadic argument list into the
 * fixed 6-long argument list that primitive expects, matching exactly
 * what every other real libc's syscall(2) does (glibc/musl/Bionic all
 * blindly read 6 va_arg(ap, long) slots regardless of how many the
 * caller actually passed -- extra reads are harmless stack/register
 * garbage the target syscall's own argument count simply never looks
 * at). */
#if defined(CRT_TARGET_OS_LINUX)
long __crt_generic_syscall(long number, long a1, long a2, long a3, long a4, long a5, long a6);

long syscall(long number, ...) {
  va_list ap;
  long a1, a2, a3, a4, a5, a6;
  long result;

  va_start(ap, number);
  a1 = va_arg(ap, long);
  a2 = va_arg(ap, long);
  a3 = va_arg(ap, long);
  a4 = va_arg(ap, long);
  a5 = va_arg(ap, long);
  a6 = va_arg(ap, long);
  va_end(ap);

  result = __crt_generic_syscall(number, a1, a2, a3, a4, a5, a6);
  if (result < 0 && result >= -4095) {
    errno = (int)-result;
    return -1;
  }
  return result;
}
#elif defined(CRT_TARGET_OS_MACOS) || defined(CRT_TARGET_OS_WINDOWS)
#include <sys/syscall.h>

/* macOS and Windows have no Linux syscall table. Code written against Bionic (WTF, bmalloc, ...) calls
 * syscall() only for a handful of numbers whose meaning CRT can provide through its own PAL;
 * those are mapped here and everything else stays an honest ENOSYS. (Windows: WTF decides which
 * thread is the main one with `getpid() == syscall(SYS_gettid)`, which was ENOSYS there and made
 * JavaScriptCore abort in WTF::initializeMainThread.) */
#include <linux/futex.h>
#include <private/crt_wait.h>
#include <stdarg.h>
#include <time.h>

/* SYS_futex: WebKit's libpas (PAS_OS(LINUX) is true for CRT's Windows/macOS targets) waits on and wakes
 * its locks with syscall(SYS_futex, ...). This used to be ENOSYS, which had two effects: the wait
 * returned at once (every contended lock turned into a busy spin), and the failed call overwrote
 * errno -- so a recvmsg() that had just reported EAGAIN looked like ENOSYS to WebKit's IPC reader,
 * which then closed the connection ("Error receiving IPC message ... Function not implemented").
 *
 * Only the private and shared WAIT/WAKE commands exist; the rest of the futex API is ENOSYS.
 * FUTEX_WAIT takes a relative timeout. Like the kernel, a wait whose word no longer holds `val`
 * fails with EAGAIN. FUTEX_WAKE reports 0 woken (the OS wake primitives do not count waiters), which
 * the in-tree callers ignore. */
static long futex_wait(int* addr, int private_op, int val, const struct timespec* timeout) {
  int error;

  if (addr == 0) {
    return __set_errno(EFAULT);
  }
  if (__atomic_load_n(addr, __ATOMIC_ACQUIRE) != val) {
    return __set_errno(EAGAIN);
  }
  if (timeout != 0 && (timeout->tv_sec < 0 || timeout->tv_nsec < 0 || timeout->tv_nsec >= 1000000000L)) {
    return __set_errno(EINVAL);
  }
  if (timeout == 0) {
    error = private_op ? __crt_wait32(addr, val) : __crt_wait32_shared(addr, val);
  } else {
    error = private_op ? __crt_wait32_timed(addr, val, timeout)
                       : __crt_wait32_timed_shared(addr, val, timeout);
  }
  if (error == 0) {
    return 0;
  }
  return __set_errno(error == ENOTSUP ? ENOSYS : error);
}

static long futex_wake(int* addr, int private_op, int count) {
  int error;

  if (addr == 0) {
    return __set_errno(EFAULT);
  }
  if (count < 0) {
    return __set_errno(EINVAL);
  }
  if (count == 0) {
    return 0;
  }
  if (count == 1) {
    error = private_op ? __crt_wake32_one(addr) : __crt_wake32_one_shared(addr);
  } else {
    error = private_op ? __crt_wake32_all(addr) : __crt_wake32_all_shared(addr);
  }
  if (error != 0) {
    return __set_errno(error == ENOTSUP ? ENOSYS : error);
  }
  return 0;
}

/* macOS and Windows have no Linux syscall table. Code written against Bionic (WTF, bmalloc, ...) calls
 * syscall() only for a handful of numbers whose meaning CRT can provide through its own PAL;
 * those are mapped here and everything else stays an honest ENOSYS. (Windows: WTF decides which
 * thread is the main one with `getpid() == syscall(SYS_gettid)`, which was ENOSYS there and made
 * JavaScriptCore abort in WTF::initializeMainThread.) A successful call leaves errno untouched. */
long syscall(long number, ...) {
  switch (number) {
    case SYS_gettid:
      return (long)gettid();
    case SYS_getpid:
      return (long)getpid();
    case SYS_futex: {
      va_list ap;
      int* addr;
      int op;
      int val;
      const struct timespec* timeout;
      int private_op;
      long result;

      va_start(ap, number);
      addr = va_arg(ap, int*);
      op = va_arg(ap, int);
      val = va_arg(ap, int);
      timeout = va_arg(ap, const struct timespec*);
      va_end(ap);
      private_op = (op & FUTEX_PRIVATE_FLAG) != 0;
      switch (op & FUTEX_CMD_MASK) {
        case FUTEX_WAIT:
          result = futex_wait(addr, private_op, val, timeout);
          break;
        case FUTEX_WAKE:
          result = futex_wake(addr, private_op, val);
          break;
        default:
          result = __set_errno(ENOSYS);
          break;
      }
      return result;
    }
    default:
      return __set_errno(ENOSYS);
  }
}
#else
long syscall(long number, ...) {
  (void)number;
  return __set_errno(ENOSYS);
}
#endif

#include <private/crt_signal_channel.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <private/crt_fd_table.h>

#if defined(_M_IX86) || defined(__i386__)
#define CRT_WINAPI __stdcall
#else
#define CRT_WINAPI
#endif

/* Windows' own limit is 32767 characters for the whole command line (CreateProcess), so
 * these hold anything the OS can deliver: a limit below it silently dropped the tail of
 * a long argument list (a 280-argument link line lost its libraries). A line of N
 * characters has at most (N + 1) / 2 arguments. */
#define CRT_ARG_MAX 16385
#define CRT_COMMAND_LINE_MAX 32768

__declspec(dllimport) char* CRT_WINAPI GetCommandLineA(void);

int main(int argc, char** argv, char** envp);
void __crt_env_set_initial(char** envp);
/* Defined by libc (syscall.c): the argument vector a parent spilled to a file because it did not
 * fit the 32,767-character command line; 0 when there is none. */
int __crt_windows_take_spilled_argv(char*** argv_out);
void __crt_rootfs_bootstrap(int argc, char** argv);
void exit(int status);
/* Defined by libc/src/arch/windows/common/init_fini_array.c
 * (crt1_ctors_walker OBJECT library), always linked into every
 * executable right alongside this file itself -- see
 * CRT_STARTUP_OBJECTS in libc/CMakeLists.txt -- so this is a plain,
 * strong reference (unlike exit.c's weak reference to the sibling
 * __crt_run_fini_array(), which is ALSO compiled into c_shared and
 * therefore can't assume the walker is present there). */
void __crt_run_init_array(void);
/* Defined by libc/src/arch/windows/common/pseudo_reloc.c
 * (crt1_pseudo_reloc OBJECT library), always linked into every
 * executable right alongside this file itself (see CRT_STARTUP_OBJECTS
 * in libc/CMakeLists.txt) -- same strong-reference reasoning as
 * __crt_run_init_array() above. Must run before absolutely anything
 * else in this function (even __crt_env_set_initial()): any code at all
 * could touch a GNU-ld-auto-imported data reference (e.g. a third-party
 * library's own global, like libffi's ffi_type_sint) before its runtime
 * fixup has been applied. See that file's own comment for the full
 * story. */
void _pei386_runtime_relocator(void);
/* Defined by libc/src/arch/windows/common/dwarf_unwind_safety_net.c
 * (crt1_dwarf_safety_net OBJECT library), always linked into every
 * executable right alongside this file itself -- see
 * CRT_STARTUP_OBJECTS in libc/CMakeLists.txt. See that file's own
 * top comment for the full story; not position-sensitive, just needs to
 * run early. */
void _crt_install_dwarf_unwind_safety_net(void);

#if defined(__aarch64__) || defined(_M_ARM64) || defined(__x86_64__) || defined(_M_X64)
/* Weak reference, not a hard dependency: only targets that actually need
 * fork() (currently crt_mksh and the ctest suite -- see
 * shell/CMakeLists.txt and tests/CMakeLists.txt) link
 * libc/src/arch/windows/common/fork_capable_relaunch.c, which provides
 * the strong definition. Everything else (toybox and other leaf external
 * commands that never call fork()) links none of it, so this stays a
 * null function pointer and the check below is skipped entirely -- see
 * that file's own top comment for why this needs to be opt-in rather
 * than applying to every process unconditionally. */
void __crt_windows_ensure_fork_capable_relaunch(const char* command_line) __attribute__((weak));
#endif

/* This image's __dso_handle (Itanium C++ ABI: the identity a C++ object's registration of its
 * destructor names, __cxa_thread_atexit's third argument). The shared runtime linkage links no
 * static libc++abi, whose own copy would otherwise provide it, so an executable of C++ objects with
 * thread_local destructors (WebCore, Skia) had it undefined. Weak: libc++abi.a's shim wins. */
__attribute__((weak)) void* __dso_handle = &__dso_handle;

static char command_line_storage[CRT_COMMAND_LINE_MAX];
static char* argv_storage[CRT_ARG_MAX];

/* Defined in libc/src/fd.c, the same file that reads it back for the
 * virtual /proc/self/cmdline backing (Windows has no real kernel /proc at
 * all, so this is the only source of truth for it -- compare macOS's
 * _NSGetArgc()/_NSGetArgv(), the real host equivalent used for the same
 * purpose there). Storage has to live inside libc itself, not here:
 * crt1.c's own object is only ever linked into the final executable
 * (CRT_STARTUP_OBJECTS), never into c_shared.dll, so a raw global defined
 * here would leave fd.c's copy inside c_shared.dll permanently unresolved
 * at link time. This is the same reason __crt_env_set_initial() below
 * exists rather than crt1.c owning `environ` directly. */
void __crt_windows_set_args(int argc, char** argv);

static int command_line_space(int c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int parse_windows_command_line(char* command_line, char** argv, int max_args) {
  int argc = 0;
  char* read = command_line;
  char* write = command_line;

  while (*read != 0 && argc + 1 < max_args) {
    int in_quotes = 0;

    while (command_line_space((unsigned char)*read)) {
      ++read;
    }
    if (*read == 0) {
      break;
    }
    argv[argc++] = write;
    while (*read != 0) {
      if (*read == '"') {
        in_quotes = !in_quotes;
        ++read;
        continue;
      }
      if (!in_quotes && command_line_space((unsigned char)*read)) {
        ++read;
        break;
      }
      if (*read == '\\' && read[1] == '"') {
        *write++ = '"';
        read += 2;
        continue;
      }
      *write++ = *read++;
    }
    *write++ = 0;
  }
  argv[argc] = 0;
  return argc;
}

void mainCRTStartup(void) {
  char* command_line;
  char** argv = argv_storage;
  int argc = 0;

  _pei386_runtime_relocator();
  _crt_install_dwarf_unwind_safety_net();
  command_line = GetCommandLineA();
  __crt_env_set_initial(0);
  /* Must run BEFORE the fork-capable relaunch check below: this process's
   * own fd table (and cwd/rootfs/sigmask) only gets populated with
   * whatever a posix_spawn()-ing parent handed it -- e.g. an
   * adddup2()'d fd -- once __crt_child_bootstrap() imports the incoming
   * snapshot. If the relaunch ran first, the relaunch's own fd export
   * (see fork_capable_relaunch.c) would see only the default 0/1/2 and
   * silently drop everything else across the relaunch hop. Applying
   * cwd/rootfs/sigmask here before a relaunch is harmless: the relaunched
   * child re-derives the same state from the same (still-inherited) env
   * vars via its own __crt_child_bootstrap() call. */
  __crt_child_bootstrap();
#if defined(__aarch64__) || defined(_M_ARM64) || defined(__x86_64__) || defined(_M_X64)
  if (__crt_windows_ensure_fork_capable_relaunch != 0) {
    __crt_windows_ensure_fork_capable_relaunch(command_line);
  }
#endif
  /* Past the relaunch: this process runs user code, so it receives its parent's signals. */
  __crt_windows_channel_claim();
  if (command_line != 0) {
    size_t length = strlen(command_line);

    if (length >= sizeof(command_line_storage)) {
      length = sizeof(command_line_storage) - 1;
    }
    memcpy(command_line_storage, command_line, length);
    command_line_storage[length] = 0;
    argc = parse_windows_command_line(command_line_storage, argv_storage, CRT_ARG_MAX);
  }
  if (argc == 0) {
    argv_storage[0] = "";
    argv_storage[1] = 0;
    argc = 1;
  }
  {
    /* After the relaunch check above, which re-runs this startup with the same environment. */
    char** spilled = 0;
    int spilled_count = __crt_windows_take_spilled_argv(&spilled);

    if (spilled_count > 0) {
      argv = spilled;
      argc = spilled_count;
    }
  }
  __crt_windows_set_args(argc, argv);
  __crt_rootfs_bootstrap(argc, argv);
  __crt_run_init_array();
  exit(main(argc, argv, environ));
}

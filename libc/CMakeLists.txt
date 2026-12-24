set(CRT_LIBC_SOURCES
  src/android_api.c
  src/atoi.c
  src/atof.c
  src/abs.c
  src/atol.c
  src/atoll.c
  src/ctype.c
  src/dirent.c
  src/div.c
  src/epoll.c
  src/errno.c
  src/env.c
  src/eventfd.c
  src/exit.c
  src/fd.c
  src/file_lock.c
  src/getopt.c
  src/glob.c
  src/ifaddrs.c
  src/inotify.c
  src/inttypes.c
  src/langinfo.c
  src/libgen.c
  src/locale.c
  src/locale_l.c
  src/malloc.c
  src/mman.c
  src/mntent.c
  src/nl_types.c
  src/poll.c
  src/platform.c
  src/prctl.c
  src/printf.c
  src/process.c
  src/pthread.c
  src/qsort.c
  src/fnmatch.c
  src/random.c
  src/reallocarray.c
  src/resource.c
  src/sched.c
  src/scanf.c
  src/semaphore.c
  src/setjmp.c
  src/shadow.c
  src/signal.c
  src/socket.c
  src/netdb_names.c
  src/stack_protector.c
  src/stdio.c
  src/syslog.c
  src/sysinfo.c
  src/syscall_public.c
  src/strtol.c
  src/strtoll.c
  src/strtoul.c
  src/strtoull.c
  src/tls.c
  src/termios.c
  src/threads.c
  src/time.c
  src/timerfd.c
  src/uchar.c
  src/ucontext.c
  src/utmp.c
  src/utsname.c
  src/user_group.c
  src/wait.c
  src/wchar.c
  src/wctype.c
  src/xattr.c
  src/string/memchr.c
  src/string/memrchr.c
  src/string/memmem.c
  src/string/memset_explicit.c
  src/string/memccpy.c
  src/string/memcmp.c
  src/string/memcpy.c
  src/string/memmove.c
  src/string/memset.c
  src/string/strcat.c
  src/string/strncat.c
  src/string/stpcpy.c
  src/string/stpncpy.c
  src/string/strcasecmp.c
  src/string/strings_compat.c
  src/string/strcoll.c
  src/string/strcspn.c
  src/string/strdup.c
  src/string/strchr.c
  src/string/strlen.c
  src/string/strcmp.c
  src/string/strcpy.c
  src/string/strndup.c
  src/string/strnlen.c
  src/string/strncmp.c
  src/string/strncpy.c
  src/string/strpbrk.c
  src/string/strrchr.c
  src/string/strspn.c
  src/string/strerror.c
  src/string/strlcat.c
  src/string/strlcpy.c
  src/string/strstr.c
  src/string/strtok.c
  src/string/strtok_r.c
  src/string/strxfrm.c
)

set(CRT_GDTOA_SOURCES
  src/gdtoa/dmisc.c
  src/gdtoa/dtoa.c
  src/gdtoa/gdtoa.c
  src/gdtoa/gdtoa_support.c
  src/gdtoa/gethex.c
  src/gdtoa/gmisc.c
  src/gdtoa/hd_init.c
  src/gdtoa/hdtoa.c
  src/gdtoa/hexnan.c
  src/gdtoa/ldtoa.c
  src/gdtoa/misc.c
  src/gdtoa/smisc.c
  src/gdtoa/strtod.c
  src/gdtoa/strtodg.c
  src/gdtoa/strtof.c
  src/gdtoa/strtord.c
  src/gdtoa/strtorQ.c
  src/gdtoa/sum.c
  src/gdtoa/ulp.c
)

list(APPEND CRT_LIBC_SOURCES ${CRT_GDTOA_SOURCES})
set_source_files_properties(${CRT_GDTOA_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/gdtoa/openbsd-compat.h;-Wno-sign-compare;-Wno-uninitialized"
)

# NetBSD/Bionic regex engine import -- see third_party/bionic/README.md for
# provenance and libc/src/regex/netbsd-compat.h for the portability shim
# force-included ahead of every file here. engine.c is deliberately NOT
# listed: it is textually #include'd three times by regexec.c itself (once
# per state representation), never compiled as its own translation unit.
set(CRT_REGEX_SOURCES
  src/regex/regcomp.c
  src/regex/regerror.c
  src/regex/regexec.c
  src/regex/regfree.c
)
list(APPEND CRT_LIBC_SOURCES ${CRT_REGEX_SOURCES})
set_source_files_properties(${CRT_REGEX_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/regex/netbsd-compat.h;-Wno-sign-compare;-Wno-unused-parameter;-Wno-unused-function;-Wno-missing-field-initializers"
)

# One process-wide -femulated-tls runtime.  This source belongs to both the
# static libc and libc.dll; Windows DLL consumers link libc.dll's import
# library and therefore cannot acquire independent compiler-rt copies.
# Windows asks its own resolver (__crt_sys_resolve in its syscall.c).
if(NOT CRT_TARGET_OS STREQUAL "windows")
  list(APPEND CRT_LIBC_SOURCES src/dns.c)
endif()

if(CRT_TARGET_OS STREQUAL "windows")
  list(APPEND CRT_LIBC_SOURCES src/arch/windows/common/emutls.c
    src/arch/windows/common/cxa_thread_atexit.c)
endif()

add_library(c STATIC ${CRT_LIBC_SOURCES})
target_link_libraries(c PRIVATE crt_build_flags)
target_include_directories(c PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/gdtoa"
)
set_target_properties(c PROPERTIES
  OUTPUT_NAME c
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

if(CRT_TARGET_ARCH STREQUAL "host")
  set(CRT_EFFECTIVE_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
else()
  set(CRT_EFFECTIVE_ARCH "${CRT_TARGET_ARCH}")
endif()

if(CRT_TARGET_OS STREQUAL "macos")
  if(CRT_EFFECTIVE_ARCH MATCHES "^(arm64|aarch64)$")
    set(CRT_START_FILE src/arch/macos/aarch64/crt1.S)
    set(CRT_SYSCALL_FILE src/arch/macos/aarch64/syscall.S)
    set(CRT_SETJMP_FILE src/arch/macos/aarch64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/macos/aarch64/ucontext.S)
    set(CRT_MACOS_PSELECT_FILE src/arch/macos/common/pselect.c)
  elseif(CRT_EFFECTIVE_ARCH MATCHES "^(x86_64|AMD64)$")
    set(CRT_START_FILE src/arch/macos/x86_64/crt1.S)
    set(CRT_SYSCALL_FILE src/arch/macos/x86_64/syscall.S)
    set(CRT_SETJMP_FILE src/arch/macos/x86_64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/macos/x86_64/ucontext.S)
  else()
    message(FATAL_ERROR "Unsupported macOS architecture: ${CRT_EFFECTIVE_ARCH}")
  endif()
  set(CRT_MACOS_ERRNO_FILE src/arch/macos/common/errno.c)
  set(CRT_SIGNAL_BACKEND_FILE
    src/arch/macos/common/signal_backend.c
    src/arch/macos/common/macho_symbol.c
    src/arch/macos/common/fork.c
  )
  # Real ioctl(TIOCGETA/TIOCSETA{,W,F}/...)-backed tcgetattr()/tcsetattr()/
  # tcdrain()/tcflow()/tcflush()/tcsendbreak() -- see that file's own
  # comment for the hardcoded-stub round-trip bug this replaces.
  set(CRT_MACOS_TERMIOS_FILE src/arch/macos/common/termios.c)
  set(CRT_MACOS_PLATFORM_FILES
    src/arch/macos/common/jit_permissions.c
    src/arch/macos/common/auxv.c
    ${CRT_MACOS_PSELECT_FILE}
  )
elseif(CRT_TARGET_OS STREQUAL "linux")
  if(CRT_EFFECTIVE_ARCH MATCHES "^(arm64|aarch64)$")
    set(CRT_START_FILE src/arch/linux/aarch64/crt1.S)
    set(CRT_SYSCALL_FILE src/arch/linux/aarch64/syscall.S)
    set(CRT_SETJMP_FILE src/arch/linux/aarch64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/linux/aarch64/ucontext.S)
  elseif(CRT_EFFECTIVE_ARCH MATCHES "^(x86_64|AMD64)$")
    set(CRT_START_FILE src/arch/linux/x86_64/crt1.S)
    set(CRT_SYSCALL_FILE src/arch/linux/x86_64/syscall.S)
    set(CRT_SETJMP_FILE src/arch/linux/x86_64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/linux/x86_64/ucontext.S)
  else()
    message(FATAL_ERROR "Unsupported Linux architecture: ${CRT_EFFECTIVE_ARCH}")
  endif()
  set(CRT_SIGNAL_BACKEND_FILE src/arch/linux/common/signal_backend.c)
  # getauxval() (include/sys/auxv.h) -- Linux-only, no macOS/Windows
  # equivalent kernel mechanism exists (see that file's own comment).
  set(CRT_LINUX_AUXV_FILE src/arch/linux/common/auxv.c)
  # Native ELF TLS block/TCB/dtv for pthread_create()'d threads (see that file's
  # own comment: without it every thread shares the creator's thread_local data).
  set(CRT_LINUX_THREAD_TLS_FILE src/arch/linux/common/thread_tls.c)
  # Real ioctl(TCGETS/TCSETS*)-backed tcgetattr()/tcsetattr()/etc -- see
  # that file's own comment for the round-trip bug this replaces.
  set(CRT_LINUX_TERMIOS_FILE src/arch/linux/common/termios.c)
  # __cxa_atexit()/__cxa_finalize()/__dso_handle -- Itanium C++ ABI static-
  # duration destructor registration, real glibc/Bionic put this in libc
  # itself -- see that file's own comment for why libstdc++/src/cxxabi.c's
  # own copy is guarded out on Linux now that this exists.
  set(CRT_LINUX_CXA_ATEXIT_FILE src/arch/linux/common/cxa_atexit.c)
  # __crt_run_init_array()/__crt_run_fini_array() (.init_array/.fini_array
  # support for the executable's own static link -- see that file's own
  # comment for why this must be linked directly into every executable,
  # not the general libc.a/libc.so sources: crt1.o is always statically
  # embedded regardless of whether libc itself is linked static or
  # shared, so only code that lives alongside it is guaranteed to see
  # the calling executable's own __init_array_start/__init_array_end
  # boundary symbols rather than some other DSO's). Kept as its own
  # object library/install name (crt1_init_array.o) rather than folded
  # into CRT_START_FILE/crt1.o directly: install(FILES
  # "$<TARGET_OBJECTS:crt1>" ... RENAME crt1.o) below assumes exactly one
  # object, and tools/crt-cc already has an established pattern for
  # referencing more than one fixed-named startup object explicitly
  # (dllcrt.o on Windows) rather than merging objects to preserve a
  # single filename.
  set(CRT_INIT_FINI_ARRAY_FILE src/arch/linux/common/init_fini_array.c)
elseif(CRT_TARGET_OS STREQUAL "windows")
  if(CRT_EFFECTIVE_ARCH MATCHES "^(x86_64|AMD64)$")
    set(CRT_START_FILE src/arch/windows/common/crt1.c)
    set(CRT_SYSCALL_FILE src/arch/windows/common/syscall.c src/arch/windows/common/demand_commit.c src/arch/windows/x86_64/fork_memcopy.c)
    set(CRT_SETJMP_FILE src/arch/windows/x86_64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/windows/x86_64/ucontext.S)
    set(CRT_WINDOWS_CHKSTK_FILE src/arch/windows/x86_64/chkstk.S)
  elseif(CRT_EFFECTIVE_ARCH MATCHES "^(arm64|ARM64|aarch64)$")
    set(CRT_START_FILE src/arch/windows/common/crt1.c)
    set(CRT_SYSCALL_FILE src/arch/windows/common/syscall.c src/arch/windows/common/demand_commit.c src/arch/windows/aarch64/fork_memcopy.c)
    set(CRT_SETJMP_FILE src/arch/windows/aarch64/setjmp.S)
    set(CRT_UCONTEXT_FILE src/arch/windows/aarch64/ucontext.S)
    set(CRT_WINDOWS_CHKSTK_FILE src/arch/windows/aarch64/chkstk.S)
  else()
    message(FATAL_ERROR "Unsupported Windows architecture: ${CRT_EFFECTIVE_ARCH}")
  endif()
  set(CRT_SIGNAL_BACKEND_FILE src/arch/windows/common/signal_backend.c
                              src/arch/windows/common/signal_channel.c)
  # __crt_run_init_array()/__crt_run_fini_array() Windows/PE equivalent --
  # see libc/src/arch/windows/common/init_fini_array.c's own comment for
  # why this needs two extra, position-sensitive sentinel objects
  # (ctors_begin.c/ctors_end.c) rather than the single boundary-symbol
  # trick Linux's ELF linker script provides automatically.
  set(CRT_CTORS_BEGIN_FILE src/arch/windows/common/ctors_begin.c)
  set(CRT_CTORS_END_FILE src/arch/windows/common/ctors_end.c)
  set(CRT_CTORS_WALKER_FILE src/arch/windows/common/init_fini_array.c)
  # _pei386_runtime_relocator() -- see that file's own comment. Not
  # position-sensitive (no custom sentinel objects needed: the linker
  # provides __RUNTIME_PSEUDO_RELOC_LIST__/_END__ automatically), just
  # needs to exist somewhere in the link and be called early at startup.
  set(CRT_PSEUDO_RELOC_FILE src/arch/windows/common/pseudo_reloc.c)
  # _crt_install_dwarf_unwind_safety_net() -- see that file's own top
  # comment. Not position-sensitive, just needs to run early (crt1.c
  # calls it right after _pei386_runtime_relocator()).
  set(CRT_DWARF_SAFETY_NET_FILE src/arch/windows/common/dwarf_unwind_safety_net.c)
else()
  message(FATAL_ERROR "Unsupported CRT_TARGET_OS: ${CRT_TARGET_OS}")
endif()

add_library(crt_syscall OBJECT ${CRT_SYSCALL_FILE})
target_link_libraries(crt_syscall PRIVATE crt_build_flags)
target_include_directories(crt_syscall PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_sources(c PRIVATE $<TARGET_OBJECTS:crt_syscall>)
if(CRT_TARGET_OS STREQUAL "macos")
  target_sources(c PRIVATE ${CRT_MACOS_ERRNO_FILE})
  target_sources(c PRIVATE ${CRT_MACOS_TERMIOS_FILE} ${CRT_MACOS_PLATFORM_FILES})
endif()
target_sources(c PRIVATE ${CRT_SIGNAL_BACKEND_FILE})
if(CRT_TARGET_OS STREQUAL "linux")
  target_sources(c PRIVATE ${CRT_LINUX_AUXV_FILE} ${CRT_LINUX_THREAD_TLS_FILE}
    src/arch/linux/common/pselect.c)
  target_sources(c PRIVATE ${CRT_LINUX_TERMIOS_FILE})
  target_sources(c PRIVATE ${CRT_LINUX_CXA_ATEXIT_FILE})
endif()

add_library(crt_setjmp OBJECT ${CRT_SETJMP_FILE})
target_link_libraries(crt_setjmp PRIVATE crt_build_flags)
target_sources(c PRIVATE $<TARGET_OBJECTS:crt_setjmp>)

add_library(crt_ucontext OBJECT ${CRT_UCONTEXT_FILE})
target_link_libraries(crt_ucontext PRIVATE crt_build_flags)
target_include_directories(crt_ucontext PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_sources(c PRIVATE $<TARGET_OBJECTS:crt_ucontext>)

if(CRT_TARGET_OS STREQUAL "windows")
  add_library(crt_windows_chkstk OBJECT ${CRT_WINDOWS_CHKSTK_FILE})
  target_link_libraries(crt_windows_chkstk PRIVATE crt_build_flags)
  target_sources(c PRIVATE $<TARGET_OBJECTS:crt_windows_chkstk>)

  add_library(crt_windows_compiler_abi OBJECT src/arch/windows/common/compiler_abi.c)
  target_link_libraries(crt_windows_compiler_abi PRIVATE crt_build_flags)
  target_sources(c PRIVATE $<TARGET_OBJECTS:crt_windows_compiler_abi>)

  add_library(crt_windows_dllcrt OBJECT src/arch/windows/common/dllcrt.c)
  target_link_libraries(crt_windows_dllcrt PRIVATE crt_build_flags)
endif()

add_library(crt1 OBJECT ${CRT_START_FILE})
target_link_libraries(crt1 PRIVATE crt_build_flags)
target_include_directories(crt1 PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
set_target_properties(crt1 PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

set(CRT_STARTUP_OBJECTS $<TARGET_OBJECTS:crt1>)
if(CRT_TARGET_OS STREQUAL "linux")
  add_library(crt1_init_array OBJECT ${CRT_INIT_FINI_ARRAY_FILE})
  target_link_libraries(crt1_init_array PRIVATE crt_build_flags)
  target_include_directories(crt1_init_array PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
  )
  set_target_properties(crt1_init_array PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  # __crt_run_init_array() (see that file's own comment) must be linked
  # directly into every executable alongside crt1.o itself on Linux.
  # Exposed via PARENT_SCOPE so every subdirectory that builds an
  # executable (shell/, tests/) can list ${CRT_STARTUP_OBJECTS} instead
  # of the bare $<TARGET_OBJECTS:crt1> they'd otherwise need to remember
  # to extend themselves on every executable target.
  list(APPEND CRT_STARTUP_OBJECTS $<TARGET_OBJECTS:crt1_init_array>)
  # crtbegin_so.o: the per-DSO __dso_handle for shared objects linked through
  # tools/crt-cc / tools/crt-c++ (see that file's own comment). Not part of
  # CRT_STARTUP_OBJECTS: executables get __dso_handle from libc.a.
  add_library(crtbegin_so OBJECT src/arch/linux/common/crtbegin_so.c)
  target_link_libraries(crtbegin_so PRIVATE crt_build_flags)
  target_include_directories(crtbegin_so PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
  )
elseif(CRT_TARGET_OS STREQUAL "windows")
  # See libc/src/arch/windows/common/init_fini_array.c's own comment:
  # unlike Linux's single boundary-symbol-driven object, Windows/PE needs
  # THREE separate objects, two of which (begin/end) are POSITION-
  # SENSITIVE on the final link line, not just "linked somewhere" --
  # ctors_begin.o must be the first .ctors/.dtors contributor (right
  # after crt1.o, before any user code), ctors_end.o must be the last
  # (after everything else, including any third-party static libraries a
  # port build links). CRT_STARTUP_OBJECTS below only covers the "must
  # come first" half; CRT_STARTUP_END_OBJECTS (a second, separate
  # PARENT_SCOPE variable) carries the "must come last" half -- every
  # add_executable() call site needs to place sources between the two,
  # not just append CRT_STARTUP_OBJECTS the way Linux/macOS's single
  # variable already could.
  add_library(crt1_ctors_begin OBJECT ${CRT_CTORS_BEGIN_FILE})
  target_link_libraries(crt1_ctors_begin PRIVATE crt_build_flags)
  set_target_properties(crt1_ctors_begin PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  add_library(crt1_ctors_end OBJECT ${CRT_CTORS_END_FILE})
  target_link_libraries(crt1_ctors_end PRIVATE crt_build_flags)
  set_target_properties(crt1_ctors_end PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  add_library(crt1_ctors_walker OBJECT ${CRT_CTORS_WALKER_FILE})
  target_link_libraries(crt1_ctors_walker PRIVATE crt_build_flags)
  set_target_properties(crt1_ctors_walker PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  add_library(crt1_pseudo_reloc OBJECT ${CRT_PSEUDO_RELOC_FILE})
  target_link_libraries(crt1_pseudo_reloc PRIVATE crt_build_flags)
  set_target_properties(crt1_pseudo_reloc PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  add_library(crt1_dwarf_safety_net OBJECT ${CRT_DWARF_SAFETY_NET_FILE})
  target_link_libraries(crt1_dwarf_safety_net PRIVATE crt_build_flags)
  target_include_directories(crt1_dwarf_safety_net PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
  set_target_properties(crt1_dwarf_safety_net PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  # Neither the walker nor the pseudo-reloc/dwarf-safety-net objects
  # (all plain code, not section-merge-order-sensitive data objects) need
  # any particular link position; bundled into the "begin" group purely
  # for convenience, matching how crt1_init_array's own walker rides
  # along with the "always first" group on Linux.
  list(APPEND CRT_STARTUP_OBJECTS $<TARGET_OBJECTS:crt1_ctors_begin> $<TARGET_OBJECTS:crt1_ctors_walker> $<TARGET_OBJECTS:crt1_pseudo_reloc> $<TARGET_OBJECTS:crt1_dwarf_safety_net>)
  set(CRT_STARTUP_END_OBJECTS $<TARGET_OBJECTS:crt1_ctors_end> PARENT_SCOPE)
endif()
if(NOT CRT_TARGET_OS STREQUAL "windows")
  set(CRT_STARTUP_END_OBJECTS "" PARENT_SCOPE)
endif()
set(CRT_STARTUP_OBJECTS "${CRT_STARTUP_OBJECTS}" PARENT_SCOPE)

add_library(c_shared SHARED ${CRT_LIBC_SOURCES})
target_link_libraries(c_shared PRIVATE crt_build_flags crt_compiler_rt_builtins)
target_include_directories(c_shared PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/gdtoa"
)
target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_syscall>)
target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_setjmp>)
target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_ucontext>)
if(CRT_TARGET_OS STREQUAL "macos")
  target_sources(c_shared PRIVATE ${CRT_MACOS_ERRNO_FILE})
  target_sources(c_shared PRIVATE ${CRT_MACOS_TERMIOS_FILE} ${CRT_MACOS_PLATFORM_FILES})
endif()
target_sources(c_shared PRIVATE ${CRT_SIGNAL_BACKEND_FILE})
if(CRT_TARGET_OS STREQUAL "linux")
  target_sources(c_shared PRIVATE ${CRT_LINUX_AUXV_FILE} ${CRT_LINUX_THREAD_TLS_FILE}
    src/arch/linux/common/pselect.c)
  target_sources(c_shared PRIVATE ${CRT_LINUX_TERMIOS_FILE})
  target_sources(c_shared PRIVATE ${CRT_LINUX_CXA_ATEXIT_FILE})
endif()
if(CRT_TARGET_OS STREQUAL "windows")
  target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_windows_chkstk>)
  target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_windows_compiler_abi>)
  target_sources(c_shared PRIVATE $<TARGET_OBJECTS:crt_windows_dllcrt>)
endif()
crt_configure_shared_runtime(c_shared)
set_target_properties(c_shared PROPERTIES
  OUTPUT_NAME c
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  WINDOWS_EXPORT_ALL_SYMBOLS ON
)
if(CRT_TARGET_OS STREQUAL "windows")
  set_target_properties(c_shared PROPERTIES
    ARCHIVE_OUTPUT_NAME c_dll
  )
  # `environ` is part of the public surface (<unistd.h>) but CMake's export-all .def leaves it out
  # (every other data symbol, optarg/timezone/tzname, is exported); a DLL that reads it, such as
  # JavaScriptCore, then fails to link with `undefined symbol: environ`.
  # An explicit export turns lld's automatic export-everything off, so ask for both.
  target_link_options(c_shared PRIVATE "-Wl,--export-all-symbols" "SHELL:-Xlinker /export:environ,DATA")
endif()
if(CRT_TARGET_OS STREQUAL "linux")
  # CRT_1.0 ELF symbol-version namespace (2026-09-14): this library's own
  # ~1000 exported dynamic symbols (readdir/opendir/strtof_l/the full POSIX
  # surface) previously carried no version information at all (confirmed
  # via `readelf -V`). A plain, unversioned reference resolves through the
  # whole process's single global symbol scope in breadth-first load
  # order, not through each library's own dependency chain -- the same
  # root cause already fixed once for libunwind.so's own dynamic-frame-
  # registration API (see ../libstdc++/third_party/libunwind/recipe.json's
  # own patch), and confirmed for real (2026-09-14, isolated
  # 03-gfx-simple -> 04-gfx-media stage acceptance) driving a genuine
  # crash: `crtgfx_skia_example`'s own DT_NEEDED lists real host
  # libvulkan.so.1/libwayland-client.so.0 (which transitively pull in real
  # glibc's own libc.so.6) *before* libc++.so.1 (whose own transitive need
  # is this library), so libc++.so.1's unversioned `strtof_l` reference
  # loses the breadth-first race to real glibc's own `strtof_l` -- called
  # with locale/TLS state this project's own `_start`/crt1.o never
  # initializes the glibc way, segfaulting inside `__strtof_l_internal`.
  # Reordering link order instead (tried and reverted) only trades this
  # crash for the already-fixed readdir/opendir-vs-Vulkan collision, since
  # this library also unversioned-exports those -- link order cannot
  # satisfy both symbol families at once.
  #
  # Giving this library's exports one private version node
  # fixes both directions without picking a side: ELF versioned symbol
  # lookup filters candidates by version-STRING match rather than
  # "first found wins", so once every consumer that calls into this
  # library (libc++.so/libc++abi.so/libunwind.so/libcrtgfx.so/every
  # executable) is rebuilt against it, references this library's own
  # sources actually make (`strtof_l@CRT_1.0`, `readdir@CRT_1.0`, ...)
  # correctly skip real glibc's `@GLIBC_2.17`-style definitions wherever
  # both are present in scope, and real glibc-linked libraries' own
  # `@GLIBC_2.17` references correctly keep skipping this library's
  # same-named symbols -- independent of load/link order either way.
  # Validated the version-filtered-resolution mechanism itself with a
  # disposable, minimal repro (two same-named-but-differently-versioned
  # symbols pulled from two libraries in varying NEEDED order) before
  # applying it here; see TODO.md's dated note for that result.
  #
  # Every exported name carries the node. Which names are exported is the
  # explicit list in libc.map.txt, which is the version script itself.
  set(CRT_LIBC_VERSION_MAP "${CMAKE_CURRENT_SOURCE_DIR}/libc.map.txt")
  set_target_properties(c_shared PROPERTIES LINK_DEPENDS "${CRT_LIBC_VERSION_MAP}")
  target_link_options(c_shared PRIVATE "-Wl,--version-script=${CRT_LIBC_VERSION_MAP}"
    "-Wl,--no-undefined-version")
endif()

install(TARGETS c c_shared
  ARCHIVE DESTINATION lib COMPONENT crt-c
  LIBRARY DESTINATION lib COMPONENT crt-c
  RUNTIME DESTINATION bin COMPONENT crt-c
)
install(FILES "$<TARGET_OBJECTS:crt1>" DESTINATION lib RENAME crt1.o COMPONENT crt-c)
if(CRT_TARGET_OS STREQUAL "linux")
  install(FILES "$<TARGET_OBJECTS:crt1_init_array>" DESTINATION lib RENAME crt1_init_array.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crtbegin_so>" DESTINATION lib RENAME crtbegin_so.o COMPONENT crt-c)
endif()
if(CRT_TARGET_OS STREQUAL "windows")
  # crt_windows_dllcrt (crtDllMainCRTStartup, dllcrt.c) has so far only
  # ever been linked directly into this project's own c_shared/m_shared/
  # etc DLL targets above -- nothing installed a standalone, reusable
  # copy into the sysroot the way crt1.o is installed for EXE builds.
  # tools/crt-cc's own -shared support needs exactly that (see its
  # comment on dllcrt.o) to build a DLL for a third-party port.
  install(FILES "$<TARGET_OBJECTS:crt_windows_dllcrt>" DESTINATION lib RENAME dllcrt.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crt1_ctors_begin>" DESTINATION lib RENAME crt1_ctors_begin.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crt1_ctors_end>" DESTINATION lib RENAME crt1_ctors_end.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crt1_ctors_walker>" DESTINATION lib RENAME crt1_ctors_walker.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crt1_pseudo_reloc>" DESTINATION lib RENAME crt1_pseudo_reloc.o COMPONENT crt-c)
  install(FILES "$<TARGET_OBJECTS:crt1_dwarf_safety_net>" DESTINATION lib RENAME crt1_dwarf_safety_net.o COMPONENT crt-c)
endif()

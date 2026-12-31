# CRT_STARTUP_OBJECTS (crt1.o, plus crt1_init_array.o's object on Linux,
# or crt1_ctors_begin.o+crt1_ctors_walker.o on Windows -- see
# libc/CMakeLists.txt's own comment) is set with PARENT_SCOPE by
# libc/CMakeLists.txt, which add_subdirectory(libc) always processes
# before this file, and must come before the real source(s) here.
# CRT_STARTUP_END_OBJECTS (empty except on Windows, where crt1_ctors_end.o
# must be the LAST .ctors/.dtors contributor on the whole link line) is
# deliberately NOT listed in this add_executable() SOURCES call -- see
# crt_link_startup_end_objects()'s own comment (top-level CMakeLists.txt)
# for why that positioning silently doesn't hold on Ninja, and why it's
# linked in via that helper instead, once, right after this function's
# last target_link_libraries()/target_link_options() call below.
#
# add_crt_test()/add_crt_cxx_test() are defined in the top-level
# CMakeLists.txt (not here) -- this directory and libstdc++/tests both
# need them, and a function defined inside one add_subdirectory()'d file
# is not visible to a sibling add_subdirectory() tree, only to root scope
# and whatever root processes afterward. See the top-level file's own
# comment at their definition site.
add_executable(hello_c
  ${CRT_STARTUP_OBJECTS}
  hello.c
)
target_link_libraries(hello_c PRIVATE crt_build_flags c)
target_link_libraries(hello_c PRIVATE crt_compiler_rt_builtins)
target_link_options(hello_c PRIVATE
  -nostdlib
  -nostartfiles
  -nodefaultlibs
)
if(CRT_TARGET_OS STREQUAL "macos")
  target_link_options(hello_c PRIVATE
    -Wl,-e,_start
    -Wl,-dead_strip
  )
  target_link_libraries(hello_c PRIVATE System)
elseif(CRT_TARGET_OS STREQUAL "linux")
  target_link_options(hello_c PRIVATE
    -Wl,-e,_start
    -Wl,--gc-sections
  )
elseif(CRT_TARGET_OS STREQUAL "windows")
  target_link_options(hello_c PRIVATE
    -Wl,/entry:mainCRTStartup
    -Wl,/subsystem:console
    -Wl,/OPT:REF
  )
  target_link_libraries(hello_c PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
endif()
crt_link_startup_end_objects(hello_c)
add_dependencies(hello_c c crt1)

add_test(NAME hello_c_runs COMMAND hello_c)
set_tests_properties(hello_c_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "Hello from freestanding CRT"
)
set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS hello_c_runs)

add_crt_test(string_memory_test string_memory_test.c)
set_tests_properties(string_memory_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "string_memory_test: ok"
)

add_crt_test(regex_test regex_test.c)
set_tests_properties(regex_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "regex_test: ok"
)

add_crt_test(fd_errno_test fd_errno_test.c)
set_tests_properties(fd_errno_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fd_errno_test: ok"
)

add_crt_test(syscall_futex_test syscall_futex_test.c)
set_tests_properties(syscall_futex_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "syscall_futex_test: ok"
)

if(NOT CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(open_nofollow_test open_nofollow_test.c)
  set_tests_properties(open_nofollow_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "open_nofollow_test: ok"
  )
endif()

add_crt_test(virtual_device_dup_test virtual_device_dup_test.c)
set_tests_properties(virtual_device_dup_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "virtual_device_dup_test: ok"
  TIMEOUT 15
)

add_crt_test(malloc_test malloc_test.c)
# The coalescing fixture needs an untouched heap, not the process heap used by
# startup/environment import. Reuse the independently renamed production
# allocator already used by the cross-instance fault tests, in both layouts.
target_sources(malloc_test PRIVATE malloc_fault_instance_b.c)
set_tests_properties(malloc_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_test: ok"
)

# Exercise the same allocator contract a second time with the diagnostic
# layout enabled, without configuring/building the whole project twice in CI.
# malloc.c is linked directly into this executable before libc.a; its malloc
# family definitions therefore satisfy the symbols and keep the archive's
# ordinary malloc.c object from being selected, while the rest of libc still
# comes from the normal build. Applying CRT_DEBUG_MALLOC to this target also
# enables malloc_test.c's diagnostic-only assertions.
add_crt_test(malloc_debug_test malloc_test.c)
target_sources(malloc_debug_test PRIVATE
  malloc_fault_instance_b.c
  "${CMAKE_SOURCE_DIR}/libc/src/malloc.c"
)
target_compile_definitions(malloc_debug_test PRIVATE CRT_DEBUG_MALLOC=1)
set_tests_properties(malloc_debug_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_test: ok"
)

add_crt_test(malloc_contention_test malloc_contention_test.c)
set_tests_properties(malloc_contention_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_contention_test: ok"
)

# malloc_baseline_test: TODO.md's "Allocator baseline validation before
# Upper Runtime" tranche 1 (deterministic workload + machine-readable
# result format). Run with no arguments -- the shape CTest uses -- this is
# a small, bounded, fast correctness regression ("malloc_baseline_test:
# ok"), matching tranche 3's "keep a bounded correctness variant in
# routine CTest". The same binary also accepts --ops/--seed/--json for
# tools/run_allocator_baseline.py's own opt-in, larger, timed runs at the
# 10^3..10^6 tiers -- see that script and this test's own top comment.
add_crt_test(malloc_baseline_test malloc_baseline_test.c)
set_tests_properties(malloc_baseline_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_baseline_test: ok"
)

# malloc_contention_baseline_test: tranche 3 ("Scale contention
# deliberately") of the same TODO.md item. Run with no arguments -- the
# shape CTest uses -- this is a small, fixed 4-thread, bounded-op
# correctness pass through both the "private" and "shared" access
# patterns (see this test's own top comment). The same binary also
# accepts --threads/--ops/--pattern/--seed/--json for
# tools/run_allocator_contention_baseline.py's own opt-in, larger, timed
# 1/8/16/32-thread sweep.
add_crt_test(malloc_contention_baseline_test malloc_contention_baseline_test.c)
set_tests_properties(malloc_contention_baseline_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_contention_baseline_test: ok"
)

add_crt_test(stdio_test stdio_test.c)
set_tests_properties(stdio_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdio_test: ok"
)

add_crt_test(stdio_file_test stdio_file_test.c)
set_tests_properties(stdio_file_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdio_file_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(stdio_memory_test stdio_memory_test.c)
set_tests_properties(stdio_memory_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdio_memory_test: ok"
)

add_crt_test(stdio_ext_test stdio_ext_test.c)
set_tests_properties(stdio_ext_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdio_ext_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(stdio_edge_test stdio_edge_test.c)
set_tests_properties(stdio_edge_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdio_edge_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(temp_name_test temp_name_test.c)
set_tests_properties(temp_name_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "temp_name_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(file_path_test file_path_test.c)
set_tests_properties(file_path_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "file_path_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(fnmatch_test fnmatch_test.c)
set_tests_properties(fnmatch_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fnmatch_test: ok"
)

add_crt_test(glob_test glob_test.c)
set_tests_properties(glob_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "glob_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(sysconf_test sysconf_test.c)
set_tests_properties(sysconf_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "sysconf_test: ok"
)

add_crt_test(dev_zero_test dev_zero_test.c)
set_tests_properties(dev_zero_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "dev_zero_test: ok"
)

add_crt_test(virtual_proc_test virtual_proc_test.c)
set_tests_properties(virtual_proc_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "virtual_proc_test: ok"
  ENVIRONMENT "CRT_VIRTUAL_PROC_TEST_VAR=hello123"
)

add_crt_test(ioctl_test ioctl_test.c)
set_tests_properties(ioctl_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "ioctl_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(poll_select_test poll_select_test.c)
set_tests_properties(poll_select_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "poll_select_test: ok"
)

add_crt_test(select_ready_bits_test select_ready_bits_test.c)
set_tests_properties(select_ready_bits_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "select_ready_bits_test: ok"
  TIMEOUT 30
)

add_crt_test(poll_pipe_write_end_test poll_pipe_write_end_test.c)
set_tests_properties(poll_pipe_write_end_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "poll_pipe_write_end_test: ok"
)

add_crt_test(termios_echo_roundtrip_test termios_echo_roundtrip_test.c)
set_tests_properties(termios_echo_roundtrip_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "termios_echo_roundtrip_test: (ok|skip)"
)

add_crt_test(termios_line_control_test termios_line_control_test.c)
set_tests_properties(termios_line_control_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "termios_line_control_test: (ok|skip)"
)

add_crt_test(socket_network_test socket_network_test.c)
set_tests_properties(socket_network_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "socket_network_test: ok"
)

add_crt_test(socket_ipv6_test socket_ipv6_test.c)
set_tests_properties(socket_ipv6_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "socket_ipv6_test: (ok|windows)"
)

# Linux: the built-in resolver against in-process servers. Windows: its own resolver behind getaddrinfo().
# (macOS asks its system resolver first and is covered by dns_resolve_test.)
if(CRT_TARGET_OS STREQUAL "linux")
  add_crt_test(dns_client_test dns_client_test.c)
  set_tests_properties(dns_client_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "dns_client_test: ok"
    TIMEOUT 60
  )
elseif(CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(dns_system_test dns_system_test.c)
  set_tests_properties(dns_system_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "dns_system_test: ok"
    TIMEOUT 60
  )
endif()

add_crt_test(dns_resolve_test dns_resolve_test.c)
set_tests_properties(dns_resolve_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "dns_resolve_test: ok"
)

add_crt_test(dns_thread_test dns_thread_test.c)
set_tests_properties(dns_thread_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "dns_thread_test: ok"
)

add_crt_test(dl_test dl_test.c)
add_crt_test(sendfile_test sendfile_test.c)
set_tests_properties(sendfile_test_runs PROPERTIES PASS_REGULAR_EXPRESSION "sendfile_test: ok")
add_crt_test(platform_test platform_test.c)
target_link_libraries(platform_test PRIVATE dl)
set_tests_properties(platform_test_runs PROPERTIES PASS_REGULAR_EXPRESSION "platform_test: ok")
target_link_libraries(dl_test PRIVATE dl)
add_dependencies(dl_test dl)
set_tests_properties(dl_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "dl_test: ok"
)

add_crt_test(dl_iterate_phdr_dladdr_test dl_iterate_phdr_dladdr_test.c)
target_link_libraries(dl_iterate_phdr_dladdr_test PRIVATE dl)
add_dependencies(dl_iterate_phdr_dladdr_test dl)
set_tests_properties(dl_iterate_phdr_dladdr_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "dl_iterate_phdr_dladdr_test: ok"
)
if(CRT_TARGET_OS STREQUAL "linux")
  add_executable(dl_iterate_phdr_shared_test ${CRT_STARTUP_OBJECTS} dl_iterate_phdr_shared_test.c)
  target_link_libraries(dl_iterate_phdr_shared_test PRIVATE crt_build_flags c_shared dl_shared crt_compiler_rt_builtins)
  target_link_options(dl_iterate_phdr_shared_test PRIVATE
    -nostdlib -nostartfiles -nodefaultlibs -fuse-ld=lld -Wl,-e,_start -Wl,--gc-sections)
  crt_link_startup_end_objects(dl_iterate_phdr_shared_test)
  add_dependencies(dl_iterate_phdr_shared_test crt1)
  add_test(NAME dl_iterate_phdr_shared_test_runs COMMAND dl_iterate_phdr_shared_test)
  set_tests_properties(dl_iterate_phdr_shared_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "dl_iterate_phdr_shared_test: ok")
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS dl_iterate_phdr_shared_test_runs)
endif()

add_crt_test(printf_test printf_test.c m)
add_dependencies(printf_test m)
set_tests_properties(printf_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "printf_test: ok 7 ff"
)

add_crt_test(scanf_test scanf_test.c)
set_tests_properties(scanf_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "scanf_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(scanf_edge_matrix_test scanf_edge_matrix_test.c)
set_tests_properties(scanf_edge_matrix_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "scanf_edge_matrix_test: ok"
)

add_crt_test(mman_test mman_test.c)
set_tests_properties(mman_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mman_test: ok"
)

add_crt_test(math_test math_test.c m)
add_dependencies(math_test m)
set_tests_properties(math_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "math_test: ok"
)

add_crt_test(ctype_test ctype_test.c)
set_tests_properties(ctype_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "ctype_test: ok"
)

add_crt_test(locale_test locale_test.c)
set_tests_properties(locale_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "locale_test: ok"
)

add_crt_test(wchar_mbstate_test wchar_mbstate_test.c)
set_tests_properties(wchar_mbstate_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "wchar_mbstate_test: ok"
)

add_crt_test(uchar_test uchar_test.c)
set_tests_properties(uchar_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "uchar_test: ok"
)

add_crt_test(stdlib_test stdlib_test.c)
set_tests_properties(stdlib_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdlib_test: ok"
)

add_crt_test(sigsetjmp_mask_test sigsetjmp_mask_test.c)
set_tests_properties(sigsetjmp_mask_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "sigsetjmp_mask_test: ok"
  TIMEOUT 30
)
add_crt_test(raise_handler_mask_test raise_handler_mask_test.c)
set_tests_properties(raise_handler_mask_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "raise_handler_mask_test: ok"
  TIMEOUT 30
)
add_crt_test(setjmp_test setjmp_test.c)
set_tests_properties(setjmp_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "setjmp_test: ok"
)

add_crt_test(stdlib_string_extra_test stdlib_string_extra_test.c)
set_tests_properties(stdlib_string_extra_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdlib_string_extra_test: ok"
  ENVIRONMENT "CRT_HOST_ENV_TEST=visible"
)

add_crt_test(stdint_test stdint_test.c)
set_tests_properties(stdint_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdint_test: ok"
)

add_crt_test(data_model_test data_model_test.c)
set_tests_properties(data_model_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "data_model_test: ok"
)

add_crt_test(header_abi_test header_abi_test.c)
set_tests_properties(header_abi_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "header_abi_test: ok"
)

add_crt_test(stddef_stdarg_test stddef_stdarg_test.c)
set_tests_properties(stddef_stdarg_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stddef_stdarg_test: ok"
)

add_crt_test(time_test time_test.c)
set_tests_properties(time_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "time_test: ok"
)

if(CRT_TARGET_OS STREQUAL "macos")
  add_crt_test(macos_nanosleep_rem_test macos_nanosleep_rem_test.c)
  set_tests_properties(macos_nanosleep_rem_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "macos_nanosleep_rem_test: ok"
    TIMEOUT 15
  )
endif()

add_crt_test(sched_test sched_test.c)
set_tests_properties(sched_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "sched_test: ok"
)

add_crt_test(process_signal_test process_signal_test.c)
set_tests_properties(process_signal_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "process_signal_test: ok"
)

add_crt_test(job_control_test job_control_test.c)
set_tests_properties(job_control_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "job_control_test: ok"
)

add_crt_test(spawn_status_test spawn_status_test.c)
set_tests_properties(spawn_status_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "spawn_status_test: ok"
  TIMEOUT 60)

add_crt_test(rootfs_process_test rootfs_process_test.c)
set_tests_properties(rootfs_process_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "rootfs_process_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(shell_smoke_test shell_smoke_test.c)
set_tests_properties(shell_smoke_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "shell_smoke_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# TODO.md's/docs/porting/sysroot_ports.md's "Windows mksh subshell status quirk"
# item: a `(subshell); next_command` sequence lost the subshell's real
# exit status on Windows -- see mksh_subshell_status_test.c's own top
# comment for the full root cause (shell/mksh/src/exec.c's execute())
# and the fix.
add_crt_test(mksh_subshell_status_test mksh_subshell_status_test.c)
add_dependencies(mksh_subshell_status_test rootfs)
set_tests_properties(mksh_subshell_status_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mksh_subshell_status_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  ENVIRONMENT "CRT_ROOTFS=${CRT_ROOTFS}"
)

# TODO.md's "Expand Windows shell smoke tests" item: real mksh
# interpreter-level coverage for fd 3+ redirection, `{ }` grouped
# commands, `&`/`wait` backgrounding, and autoconf-shaped subshell/
# redirection idioms -- see mksh_shell_smoke_test.c's own top comment.
add_crt_test(mksh_shell_smoke_test mksh_shell_smoke_test.c)
add_dependencies(mksh_shell_smoke_test rootfs)
set_tests_properties(mksh_shell_smoke_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mksh_shell_smoke_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  ENVIRONMENT "CRT_ROOTFS=${CRT_ROOTFS};PATH=/system/bin:/bin:/usr/bin"
  TIMEOUT 30
)

add_crt_test(mntent_test mntent_test.c)
set_tests_properties(mntent_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mntent_test: ok"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_crt_test(atomic_test atomic_test.c)
set_tests_properties(atomic_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "atomic_test: ok"
)

add_crt_test(stdatomic_test stdatomic_test.c)
set_tests_properties(stdatomic_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "stdatomic_test: ok"
)

add_crt_test(semaphore_test semaphore_test.c)
set_tests_properties(semaphore_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "semaphore_test: ok"
)

add_crt_test(memfd_create_test memfd_create_test.c)
set_tests_properties(memfd_create_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "memfd_create_test: ok"
)

add_crt_test(android_log_test android_log_test.c)
set_tests_properties(android_log_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "I/crtlog: value=42 name=wpe.*E/crtlog: plain text.*W/crtlog: buf x.*android_log_test: ok"
)
add_crt_test(random_state_test random_state_test.c)
set_tests_properties(random_state_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "random_state_test: ok"
)
add_crt_test(shm_open_test shm_open_test.c)
set_tests_properties(shm_open_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "shm_open_test: ok"
)
add_crt_test(socketpair_test socketpair_test.c)
set_tests_properties(socketpair_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "socketpair_test: ok"
  TIMEOUT 60)
if(WIN32)
  # A temp directory too long for a 108-byte AF_UNIX path; it need not exist.
  add_test(NAME socketpair_long_temp_test_runs COMMAND socketpair_test)
  string(REPEAT "t" 120 CRT_LONG_TEMP_NAME)
  set_tests_properties(socketpair_long_temp_test_runs PROPERTIES
    ENVIRONMENT "TEMP=C:/${CRT_LONG_TEMP_NAME};TMP=C:/${CRT_LONG_TEMP_NAME}"
    PASS_REGULAR_EXPRESSION "socketpair_test: ok"
    TIMEOUT 60)
endif()
add_crt_test(sendmsg_scm_rights_test sendmsg_scm_rights_test.c)
set_tests_properties(sendmsg_scm_rights_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "sendmsg_scm_rights_test: ok"
)

add_crt_test(eventfd_test eventfd_test.c)
set_tests_properties(eventfd_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "eventfd_test: ok"
)

add_crt_test(timerfd_test timerfd_test.c)
set_tests_properties(timerfd_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "timerfd_test: ok"
)

add_crt_test(epoll_test epoll_test.c)
set_tests_properties(epoll_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "epoll_test: ok"
)

add_crt_test(prctl_test prctl_test.c)
set_tests_properties(prctl_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "prctl_test: ok"
)

add_crt_test(ifaddrs_test ifaddrs_test.c)
set_tests_properties(ifaddrs_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "ifaddrs_test: ok"
)

add_crt_test(ucontext_test ucontext_test.c)
set_tests_properties(ucontext_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "ucontext_test: ok"
  TIMEOUT 15
)

# Native TLS for pthread_create()'d threads (Linux used to share the creator's
# thread_local data between all threads) and the Bionic surface the Web Runtime
# (WebKit/JavaScriptCore) port needed.
# Every spawned argument reaches the child (Windows startup once kept 255 / 8191 characters).
add_crt_test(long_argv_test long_argv_test.c)
set_tests_properties(long_argv_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "long_argv_test: ok"
)

add_crt_test(pthread_native_tls_test pthread_native_tls_test.c)
set_tests_properties(pthread_native_tls_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_native_tls_test: ok"
)

# New Linux/aarch64 threads with an initial thread pointer at any remainder the loader could choose.
add_crt_test(pthread_tls_tp_align_test pthread_tls_tp_align_test.c)
set_tests_properties(pthread_tls_tp_align_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_tls_tp_align_test: ok"
  SKIP_REGULAR_EXPRESSION "pthread_tls_tp_align_test: skipped"
  TIMEOUT 30
)

# The calling thread's real stack from pthread_getattr_np() (WTF::StackBounds, Web Tranche 1 Windows replay).
add_crt_test(pthread_stack_bounds_test pthread_stack_bounds_test.c)
set_tests_properties(pthread_stack_bounds_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_stack_bounds_test: ok"
)

# Large MAP_NORESERVE mappings, committed on first access on Windows.
add_crt_test(mmap_noreserve_test mmap_noreserve_test.c)
set_tests_properties(mmap_noreserve_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mmap_noreserve_test: ok"
  TIMEOUT 120
)

# Partial munmap and PROT_NONE reservations (WTF::OSAllocator, Web Tranche 1 Windows replay).
add_crt_test(mmap_partial_test mmap_partial_test.c)
set_tests_properties(mmap_partial_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "mmap_partial_test: ok"
  TIMEOUT 120
)

# Executable-memory contract for a JIT (Web Tranche 1C).
add_crt_test(jit_memory_test jit_memory_test.c)
set_tests_properties(jit_memory_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "jit_memory_test: ok"
)

# Per-thread signal masks, sa_mask and a blocking sigsuspend (WTF thread suspend, JSC VM traps).
add_crt_test(signal_vmtrap_test signal_vmtrap_test.c)
set_tests_properties(signal_vmtrap_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "signal_vmtrap_test: ok"
  TIMEOUT 120
  LABELS "signal"
)
# The same binary with its tests in a chosen order: one process must keep working after another test's
# leftovers (a leaked signal mask once made everything after the fault test fail half of the time).
foreach(order IN ITEMS fault,worker worker,fault worker,worker fault,fault)
  string(REPLACE "," "_" order_name "${order}")
  add_test(NAME signal_vmtrap_order_${order_name}_runs COMMAND signal_vmtrap_test)
  set_tests_properties(signal_vmtrap_order_${order_name}_runs PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    ENVIRONMENT "SIGNAL_VMTRAP_ONLY=${order}"
    PASS_REGULAR_EXPRESSION "signal_vmtrap_test: ok"
    TIMEOUT 120
    LABELS "signal"
  )
endforeach()

add_crt_test(memcpy_atomicity_test memcpy_atomicity_test.c)
set_tests_properties(memcpy_atomicity_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "memcpy_atomicity_test: ok"
  TIMEOUT 120)
# Mutex/condition-variable mutual exclusion and wake-ups, and the flags register, while signals interrupt the
# threads using them (WTF's Lock/ParkingLot sit on these). Longer than the "signal" tests: run with
# `ctest -L signal-stress --repeat until-fail:N` on main/nightly.
add_crt_test(signal_sync_stress_test signal_sync_stress_test.c)
set_tests_properties(signal_sync_stress_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "signal_sync_stress_test: ok"
  TIMEOUT 120
  LABELS "signal-stress")
# Emulated TLS with threads still running while the process exits (Windows; compiler-rt's emutls freed its
# TLS index in an atexit handler and a thread using it then aborted the process with status 134).
add_crt_test(emutls_exit_race_test emutls_exit_race_test.c)
set_tests_properties(emutls_exit_race_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "emutls_exit_race_test: ok"
  TIMEOUT 180)
# Bounded sequential pthread churn must not retain a fresh emulated-TLS array
# and object set for every terminated Windows thread.
add_crt_test(emutls_thread_churn_test emutls_thread_churn_test.c)
set_tests_properties(emutls_thread_churn_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "emutls_thread_churn_test: ok"
  TIMEOUT 120)
if(CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(windows_fd_concurrency_test windows_fd_concurrency_test.c)
  set_tests_properties(windows_fd_concurrency_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_fd_concurrency_test: ok" TIMEOUT 60)
  add_crt_test(windows_owned_spawn_group_test windows_owned_spawn_group_test.c)
  set_tests_properties(windows_owned_spawn_group_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_owned_spawn_group_test: ok" TIMEOUT 45)
  add_crt_test(windows_relaunch_lifetime_test windows_relaunch_lifetime_test.c)
  set_tests_properties(windows_relaunch_lifetime_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_relaunch_lifetime_test: ok" TIMEOUT 60)
  # Narrow strings are UTF-8 (docs/design/windows_narrow_strings.md): argv, environment and paths round-trip.
  add_crt_test(windows_utf8_narrow_test windows_utf8_narrow_test.c)
  set_tests_properties(windows_utf8_narrow_test_runs PROPERTIES PASS_REGULAR_EXPRESSION "windows_utf8_narrow_test: ok")
  # A CRT child sees the environment its parent passed, not the PAL's bootstrap transport variables.
  add_crt_test(windows_spawn_environment_test windows_spawn_environment_test.c)
  set_tests_properties(windows_spawn_environment_test_runs PROPERTIES PASS_REGULAR_EXPRESSION "windows_spawn_environment_test: ok")
  foreach(module IN ITEMS a b)
    add_library(emutls_module_${module} SHARED
      emutls_multi_module_${module}.c
      $<TARGET_OBJECTS:crt_windows_dllcrt>)
    target_link_libraries(emutls_module_${module} PRIVATE
      crt_build_flags c_shared crt_compiler_rt_builtins)
    target_include_directories(emutls_module_${module} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/libc/include")
    crt_configure_shared_runtime(emutls_module_${module})
    set_target_properties(emutls_module_${module} PROPERTIES
      PREFIX ""
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
  endforeach()
  target_link_libraries(emutls_module_b PRIVATE emutls_module_a)

  add_executable(emutls_multi_module_test
    ${CRT_STARTUP_OBJECTS}
    emutls_multi_module_test.c)
  target_link_libraries(emutls_multi_module_test PRIVATE
    crt_build_flags c_shared emutls_module_a emutls_module_b
    crt_compiler_rt_builtins ${CRT_WINDOWS_SYSTEM_LIBS})
  target_include_directories(emutls_multi_module_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/libc/include")
  target_link_options(emutls_multi_module_test PRIVATE
    -nostdlib -nostartfiles -nodefaultlibs
    -Wl,/entry:mainCRTStartup -Wl,/subsystem:console -Wl,/OPT:REF)
  crt_link_startup_end_objects(emutls_multi_module_test)
  set_target_properties(emutls_multi_module_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  add_dependencies(emutls_multi_module_test c_shared emutls_module_a emutls_module_b)
  add_test(NAME emutls_multi_module_test_runs COMMAND emutls_multi_module_test)
  set_tests_properties(emutls_multi_module_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "emutls_multi_module_test: ok"
    TIMEOUT 60)
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS
    emutls_multi_module_test_runs)
endif()
# AF_UNIX: stream sockets, socketpair(), SOCK_SEQPACKET records and SCM_RIGHTS descriptor passing, in one
# process and between two. On Windows the stream part is Winsock's and the rest is the CRT's own layer.
add_crt_test(unix_socket_test unix_socket_test.c)
set_tests_properties(unix_socket_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "unix_socket_test: ok"
  TIMEOUT 120)
# Windows: thread_local destructors (libc++abi builds __cxa_thread_atexit for UNIX only).
if(CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(cxa_thread_atexit_test cxa_thread_atexit_test.c)
  set_tests_properties(cxa_thread_atexit_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "cxa_thread_atexit_test: ok")
endif()
# Windows: a new thread has one signal state (it once left a temporary one registered).
if(CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(windows_thread_start_state_test windows_thread_start_state_test.c)
  set_tests_properties(windows_thread_start_state_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_thread_start_state_test: ok"
    TIMEOUT 120)
endif()
# A spawned child with an argument vector far beyond Windows' 32,767-character command line.
add_crt_test(spawn_long_argv_test spawn_long_argv_test.c)
set_tests_properties(spawn_long_argv_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "spawn_long_argv_test: ok"
  TIMEOUT 120)
add_crt_test(spawn_kill_test spawn_kill_test.c)
set_tests_properties(spawn_kill_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "spawn_kill_test: ok"
  TIMEOUT 60)
add_crt_test(fcntl_record_lock_test fcntl_record_lock_test.c)
set_tests_properties(fcntl_record_lock_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fcntl_record_lock_test: ok"
  TIMEOUT 60)
add_crt_test(windows_fd_adopt_handle_test windows_fd_adopt_handle_test.c)
set_tests_properties(windows_fd_adopt_handle_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "windows_fd_adopt_handle_test: (ok|skipped)"
  TIMEOUT 60)
add_crt_test(signal_threads_test signal_threads_test.c)
set_tests_properties(signal_threads_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "signal_threads_test: ok"
  LABELS "signal"
)

add_crt_test(bionic_surface_test bionic_surface_test.c)
set_tests_properties(bionic_surface_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "bionic_surface_test: ok"
)

add_crt_test(wait_test wait_test.c)
set_tests_properties(wait_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "wait_test: ok"
)

add_crt_test(fork_test fork_test.c)
set_tests_properties(fork_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_test: ok"
)

# Default actions as the parent sees them (WIFSIGNALED/WTERMSIG, stop) for raise(), self-kill,
# pthread_kill(self) and abort(). On macOS each core-dumping case may leave a crash report.
add_crt_test(signal_default_action_test signal_default_action_test.c)
set_tests_properties(signal_default_action_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "signal_default_action_test: ok"
  TIMEOUT 180
  LABELS "signal")

add_crt_test(pthread_create_lifetime_test pthread_create_lifetime_test.c)
set_tests_properties(pthread_create_lifetime_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_create_lifetime_test: ok"
  SKIP_REGULAR_EXPRESSION "pthread_create_lifetime_test: skipped"
  TIMEOUT 30
)

add_crt_test(pthread_detach_lifetime_test pthread_detach_lifetime_test.c)
set_tests_properties(pthread_detach_lifetime_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_detach_lifetime_test: ok"
  SKIP_REGULAR_EXPRESSION "pthread_detach_lifetime_test: skipped"
  TIMEOUT 60
)

add_crt_test(pthread_detach_stress_test pthread_detach_stress_test.c)
set_tests_properties(pthread_detach_stress_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_detach_stress_test: ok"
  TIMEOUT 120
)

add_crt_test(fork_tls_lock_test fork_tls_lock_test.c)
set_tests_properties(fork_tls_lock_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_tls_lock_test: ok"
  SKIP_REGULAR_EXPRESSION "fork_tls_lock_test: skipped"
  TIMEOUT 30
)

add_crt_test(fork_thread_test fork_thread_test.c)
set_tests_properties(fork_thread_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_thread_test: ok"
  # A broken post-fork runtime can also deadlock the child instead of crashing it.
  TIMEOUT 60
)

add_crt_test(fork_signal_test fork_signal_test.c)
set_tests_properties(fork_signal_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_signal_test: ok"
)

add_crt_test(pselect_sigchld_test pselect_sigchld_test.c)
set_tests_properties(pselect_sigchld_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pselect_sigchld_test: ok"
  # The scenario under test is a real fork() + blocked-SIGCHLD +
  # pselect() lost-wakeup pattern (docs/design/signal_delivery.md); the test
  # itself uses a bounded 5s pselect() timeout so a regression fails
  # fast instead of hanging, but this TIMEOUT is the outer safety net.
  TIMEOUT 30
)

if(CRT_TARGET_OS STREQUAL "macos" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(arm64|aarch64)$")
  add_crt_test(macos_pselect_test macos_pselect_test.c)
  set_tests_properties(macos_pselect_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "macos_pselect_test: ok"
    TIMEOUT 15
  )
endif()

if(CRT_TARGET_OS STREQUAL "linux")
  add_crt_test(linux_atomic_wait_test linux_atomic_wait_test.c)
  set_tests_properties(linux_atomic_wait_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "linux_atomic_wait_test: ok"
    SKIP_REGULAR_EXPRESSION "linux_atomic_wait_test: skipped"
    TIMEOUT 30
    LABELS "signal"
  )

  # The same checks through libc.so: its source list is separate from libc.a's.
  add_executable(linux_atomic_wait_shared_test ${CRT_STARTUP_OBJECTS} linux_atomic_wait_test.c)
  target_link_libraries(linux_atomic_wait_shared_test PRIVATE crt_build_flags c_shared crt_compiler_rt_builtins)
  target_include_directories(linux_atomic_wait_shared_test PRIVATE "${CMAKE_SOURCE_DIR}/libc/include")
  target_link_options(linux_atomic_wait_shared_test PRIVATE
    -nostdlib -nostartfiles -nodefaultlibs -fuse-ld=lld -Wl,-e,_start -Wl,--gc-sections)
  crt_link_startup_end_objects(linux_atomic_wait_shared_test)
  add_dependencies(linux_atomic_wait_shared_test crt1)
  add_test(NAME linux_atomic_wait_shared_test_runs COMMAND linux_atomic_wait_shared_test)
  set_tests_properties(linux_atomic_wait_shared_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "linux_atomic_wait_test: ok"
    SKIP_REGULAR_EXPRESSION "linux_atomic_wait_test: skipped"
    TIMEOUT 30
    LABELS "signal"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS linux_atomic_wait_shared_test_runs)
endif()

add_crt_test(sigchld_siginfo_test sigchld_siginfo_test.c)
set_tests_properties(sigchld_siginfo_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "sigchld_siginfo_test: ok"
  # Every wait is bounded (10 s); this is the outer safety net for sigsuspend().
  TIMEOUT 60
)

add_crt_test(kill_pid_domain_test kill_pid_domain_test.c)
set_tests_properties(kill_pid_domain_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "kill_pid_domain_test: ok"
  TIMEOUT 60
)

add_crt_test(kill_child_sigterm_test kill_child_sigterm_test.c)
set_tests_properties(kill_child_sigterm_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "kill_child_sigterm_test: ok"
  TIMEOUT 90
)

add_crt_test(fork_group_kill_test fork_group_kill_test.c)
set_tests_properties(fork_group_kill_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_group_kill_test: ok"
  TIMEOUT 150
)

# macOS keeps its own wait behavior; Linux is the reference for the Windows rules.
if(NOT APPLE)
  add_crt_test(signal_wait_eintr_test signal_wait_eintr_test.c)
  set_tests_properties(signal_wait_eintr_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "signal_wait_eintr_test: ok"
    TIMEOUT 120
  )
endif()

add_crt_test(spawn_sigign_test spawn_sigign_test.c)
set_tests_properties(spawn_sigign_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "spawn_sigign_test: ok"
  TIMEOUT 60
)

add_crt_test(fork_runtime_reset_test fork_runtime_reset_test.c)
set_tests_properties(fork_runtime_reset_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_runtime_reset_test: ok"
)

# malloc_fork_regions_test: TODO.md's "Allocator baseline validation
# before Upper Runtime" tranche 5 ("exercise fork interaction and
# allocator regions") -- a many-region, fragmented-heap fork regression.
# See that test's own top comment for why no earlier fork test already
# covered this (none of them touch the allocator's own heap state at all).
add_crt_test(malloc_fork_regions_test malloc_fork_regions_test.c)
set_tests_properties(malloc_fork_regions_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_fork_regions_test: ok"
)

add_crt_test(fork_heap_snapshot_test fork_heap_snapshot_test.c)
set_tests_properties(fork_heap_snapshot_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "fork_heap_snapshot_test: ok"
  SKIP_REGULAR_EXPRESSION "fork_heap_snapshot_test: skipped"
  TIMEOUT 30
)

# malloc_fault_victim: a deliberately-crashing helper for malloc_fault_
# test's own tranche-6 ("make diagnostics permanent and testable")
# expected-fault coverage -- see malloc_fault_victim.c's own top comment.
# Built the same way malloc_debug_test is (libc/src/malloc.c compiled
# directly, CRT_DEBUG_MALLOC=1, so this direct object's own malloc/free
# win over the ordinary archive's), plus malloc_fault_instance_b.c for a
# second, independent instance the owner-mismatch fault needs. NOT
# registered as its own ctest -- add_crt_test() always calls add_test(),
# which would misreport this executable's expected crash as a test
# failure, so this is a plain add_executable() instead, matching how
# windows_dwarf_unwind_safety_net_victim (this same file, above) is also
# built without going through add_crt_test().
add_executable(malloc_fault_victim
  ${CRT_STARTUP_OBJECTS}
  malloc_fault_victim.c
  malloc_fault_instance_b.c
  "${CMAKE_SOURCE_DIR}/libc/src/malloc.c"
)
target_compile_definitions(malloc_fault_victim PRIVATE CRT_DEBUG_MALLOC=1)
target_link_libraries(malloc_fault_victim PRIVATE crt_build_flags c)
target_include_directories(malloc_fault_victim PRIVATE
  "${CMAKE_SOURCE_DIR}/libc/include"
)
target_link_libraries(malloc_fault_victim PRIVATE crt_compiler_rt_builtins)
target_link_options(malloc_fault_victim PRIVATE
  -nostdlib
  -nostartfiles
  -nodefaultlibs
)
if(CRT_TARGET_OS STREQUAL "macos")
  target_link_options(malloc_fault_victim PRIVATE
    -Wl,-e,_start
    -Wl,-dead_strip
  )
  target_link_libraries(malloc_fault_victim PRIVATE System)
elseif(CRT_TARGET_OS STREQUAL "linux")
  target_link_options(malloc_fault_victim PRIVATE
    -Wl,-e,_start
    -Wl,--gc-sections
  )
elseif(CRT_TARGET_OS STREQUAL "windows")
  target_link_options(malloc_fault_victim PRIVATE
    -Wl,/entry:mainCRTStartup
    -Wl,/subsystem:console
    -Wl,/OPT:REF
  )
  target_link_libraries(malloc_fault_victim PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
endif()
crt_link_startup_end_objects(malloc_fault_victim)
add_dependencies(malloc_fault_victim c crt1)

add_crt_test(malloc_fault_test malloc_fault_test.c)
add_dependencies(malloc_fault_test malloc_fault_victim)
target_compile_definitions(malloc_fault_test PRIVATE
  "CRT_MALLOC_FAULT_VICTIM_EXE=\"$<TARGET_FILE:malloc_fault_victim>\""
)
set_tests_properties(malloc_fault_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "malloc_fault_test: ok"
)

# host_abi_firewall_test / host_abi_firewall_fault_test: TODO.md's
# "Allocator baseline validation before Upper Runtime" tranche 7 ("freeze
# the Host ABI firewall before hardware decode") -- see docs/design/host_abi_
# firewall.md's own "Mechanical detection" section for the full design.
# Reuses malloc_fault_instance_b.c as-is (tranche 6) to give the synthetic
# fake host static library its own genuinely separate allocator domain. A
# static archive is sufficient here because its allocator entry points are
# renamed and its private heap state is compiled into distinct translation-
# unit-local storage; the test does not need host dlopen support merely to
# prove the ownership rule.
add_library(host_abi_firewall_fake_host STATIC
  host_abi_firewall_fake_host.c
  malloc_fault_instance_b.c
)
target_compile_definitions(host_abi_firewall_fake_host PRIVATE CRT_DEBUG_MALLOC=1)
target_link_libraries(host_abi_firewall_fake_host PRIVATE crt_build_flags)
target_include_directories(host_abi_firewall_fake_host PRIVATE
  "${CMAKE_SOURCE_DIR}/libc/include"
)

add_crt_test(host_abi_firewall_test host_abi_firewall_test.c)
target_link_libraries(host_abi_firewall_test PRIVATE host_abi_firewall_fake_host)
set_tests_properties(host_abi_firewall_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "host_abi_firewall_test: ok"
)

# host_abi_firewall_fault_victim: deliberately violates the firewall rule
# (see its own top comment) -- NOT registered as its own ctest, matching
# malloc_fault_victim's own reasoning exactly (it is meant to crash).
add_executable(host_abi_firewall_fault_victim
  ${CRT_STARTUP_OBJECTS}
  host_abi_firewall_fault_victim.c
  "${CMAKE_SOURCE_DIR}/libc/src/malloc.c"
)
target_compile_definitions(host_abi_firewall_fault_victim PRIVATE CRT_DEBUG_MALLOC=1)
target_link_libraries(host_abi_firewall_fault_victim PRIVATE
  crt_build_flags c host_abi_firewall_fake_host)
target_include_directories(host_abi_firewall_fault_victim PRIVATE
  "${CMAKE_SOURCE_DIR}/libc/include"
)
target_link_libraries(host_abi_firewall_fault_victim PRIVATE crt_compiler_rt_builtins)
target_link_options(host_abi_firewall_fault_victim PRIVATE
  -nostdlib
  -nostartfiles
  -nodefaultlibs
)
if(CRT_TARGET_OS STREQUAL "macos")
  target_link_options(host_abi_firewall_fault_victim PRIVATE
    -Wl,-e,_start
    -Wl,-dead_strip
  )
  target_link_libraries(host_abi_firewall_fault_victim PRIVATE System)
elseif(CRT_TARGET_OS STREQUAL "linux")
  target_link_options(host_abi_firewall_fault_victim PRIVATE
    -Wl,-e,_start
    -Wl,--gc-sections
  )
elseif(CRT_TARGET_OS STREQUAL "windows")
  target_link_options(host_abi_firewall_fault_victim PRIVATE
    -Wl,/entry:mainCRTStartup
    -Wl,/subsystem:console
    -Wl,/OPT:REF
  )
  target_link_libraries(host_abi_firewall_fault_victim PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
endif()
crt_link_startup_end_objects(host_abi_firewall_fault_victim)
add_dependencies(host_abi_firewall_fault_victim c crt1)

add_crt_test(host_abi_firewall_fault_test host_abi_firewall_fault_test.c)
add_dependencies(host_abi_firewall_fault_test host_abi_firewall_fault_victim)
target_compile_definitions(host_abi_firewall_fault_test PRIVATE
  "CRT_HOST_ABI_FIREWALL_FAULT_VICTIM_EXE=\"$<TARGET_FILE:host_abi_firewall_fault_victim>\""
)
set_tests_properties(host_abi_firewall_fault_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "host_abi_firewall_fault_test: ok"
)

add_crt_test(windows_fd_snapshot_test windows_fd_snapshot_test.c)
set_tests_properties(windows_fd_snapshot_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "windows_fd_snapshot_test: ok"
)

# TODO.md's "Windows shell/process stress hardening" item: many
# concurrently-live children sharing one inherited jobserver-style pipe,
# close-on-exec filtering under load, and a full waitpid(-1) drain -- see
# process_stress_test.c's own top comment for the full design and why it
# runs on every host, not just Windows.
add_crt_test(process_stress_test process_stress_test.c)
set_tests_properties(process_stress_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "process_stress_test: ok"
  TIMEOUT 60
)

# TODO.md's "Windows symlink/delete timing verification" item: a real,
# deterministic reproduction of the DeleteFileA()/CreateSymbolicLinkA()
# delete-pending race, and a regression for the retry loops
# __crt_sys_unlink()/__crt_sys_symlink() gained to fix it -- see
# windows_symlink_delete_race_test.c's own top comment for the full
# design and why it runs on every host.
add_crt_test(windows_symlink_delete_race_test windows_symlink_delete_race_test.c)
set_tests_properties(windows_symlink_delete_race_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "windows_symlink_delete_race_test: ok"
  TIMEOUT 60
)

add_crt_test(pthread_basic_test pthread_basic_test.c)
set_tests_properties(pthread_basic_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_basic_test: ok"
)

add_crt_test(pthread_once_contention_test pthread_once_contention_test.c)
set_tests_properties(pthread_once_contention_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_once_contention_test: ok"
)

add_crt_test(pthread_mutexattr_test pthread_mutexattr_test.c)
set_tests_properties(pthread_mutexattr_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_mutexattr_test: ok"
)

add_crt_test(pthread_mutex_contention_test pthread_mutex_contention_test.c)
set_tests_properties(pthread_mutex_contention_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_mutex_contention_test: ok"
)

add_crt_test(pthread_rwlock_test pthread_rwlock_test.c)
set_tests_properties(pthread_rwlock_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_rwlock_test: ok"
  # A writer relocking its own lock used to wait for ever.
  TIMEOUT 30
)

add_crt_test(pthread_rwlock_contention_test pthread_rwlock_contention_test.c)
set_tests_properties(pthread_rwlock_contention_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_rwlock_contention_test: ok"
)

add_crt_test(pthread_rwlock_wakeup_test pthread_rwlock_wakeup_test.c)
set_tests_properties(pthread_rwlock_wakeup_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_rwlock_wakeup_test: ok"
  SKIP_REGULAR_EXPRESSION "pthread_rwlock_wakeup_test: skipped"
  TIMEOUT 60
)

add_crt_test(pthread_spin_test pthread_spin_test.c)
set_tests_properties(pthread_spin_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_spin_test: ok"
)

add_crt_test(pthread_barrier_test pthread_barrier_test.c)
set_tests_properties(pthread_barrier_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_barrier_test: ok"
)

add_crt_test(pthread_policy_test pthread_policy_test.c)
set_tests_properties(pthread_policy_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_policy_test: ok"
)

add_crt_test(pthread_bionic_api_test pthread_bionic_api_test.c)
set_tests_properties(pthread_bionic_api_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_bionic_api_test: ok"
)

add_crt_test(pthread_cond_test pthread_cond_test.c)
set_tests_properties(pthread_cond_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_cond_test: ok"
)

add_crt_test(pthread_process_shared_test pthread_process_shared_test.c)
set_tests_properties(pthread_process_shared_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_process_shared_test: ok"
)

add_crt_test(threads_test threads_test.c)
set_tests_properties(threads_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "threads_test: ok"
)

add_crt_test(pthread_key_test pthread_key_test.c)
set_tests_properties(pthread_key_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_key_test: ok"
)

add_crt_test(pthread_tls_test pthread_tls_test.c)
set_tests_properties(pthread_tls_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_tls_test: ok"
)

add_crt_test(pthread_key_destructor_test pthread_key_destructor_test.c)
set_tests_properties(pthread_key_destructor_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_key_destructor_test: ok"
)

add_crt_test(pthread_thread_test pthread_thread_test.c)
set_tests_properties(pthread_thread_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_thread_test: ok"
)

add_crt_test(pthread_attr_test pthread_attr_test.c)
set_tests_properties(pthread_attr_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_attr_test: ok"
)

add_crt_test(pthread_detach_test pthread_detach_test.c)
set_tests_properties(pthread_detach_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_detach_test: ok"
)

add_crt_test(pthread_type_test pthread_type_test.c)
set_tests_properties(pthread_type_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "pthread_type_test: ok"
)

add_crt_test(init_array_test init_array_test.c)
set_tests_properties(init_array_test_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "init_array_test: ok"
)

if(CRT_TARGET_OS STREQUAL "windows")
  add_crt_test(windows_ctor_priority_test windows_ctor_priority_test.c)
  set_tests_properties(windows_ctor_priority_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_ctor_priority_test: ok" TIMEOUT 15)

  add_library(windows_ctor_priority_dll SHARED
    windows_ctor_priority_test.c
    $<TARGET_OBJECTS:crt_windows_dllcrt>
    $<TARGET_OBJECTS:crt1_ctors_begin>)
  target_compile_definitions(windows_ctor_priority_dll PRIVATE CRT_CTOR_PRIORITY_DLL=1)
  target_link_libraries(windows_ctor_priority_dll PRIVATE crt_build_flags c_shared crt_compiler_rt_builtins)
  crt_configure_shared_runtime(windows_ctor_priority_dll)
  crt_link_startup_end_objects(windows_ctor_priority_dll)
  set_target_properties(windows_ctor_priority_dll PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS OFF)

  add_crt_test(windows_ctor_priority_dll_test windows_ctor_priority_dll_test.c)
  target_compile_definitions(windows_ctor_priority_dll_test PRIVATE
    CRT_PRIORITY_DLL_PATH="$<TARGET_FILE:windows_ctor_priority_dll>")
  target_link_libraries(windows_ctor_priority_dll_test PRIVATE dl)
  add_dependencies(windows_ctor_priority_dll_test windows_ctor_priority_dll)
  set_tests_properties(windows_ctor_priority_dll_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_ctor_priority_dll_test: ok" TIMEOUT 15
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:c_shared>")
endif()

if(CRT_TARGET_OS STREQUAL "windows")
  # CRT_STARTUP_END_OBJECTS deliberately not listed here -- see
  # crt_link_startup_end_objects()'s own comment (top-level CMakeLists.txt).
  add_executable(windows_export_hygiene_test
    ${CRT_STARTUP_OBJECTS}
    windows_export_hygiene_test.c
  )
  target_link_libraries(windows_export_hygiene_test PRIVATE crt_build_flags c)
  target_link_libraries(windows_export_hygiene_test PRIVATE crt_compiler_rt_builtins)
  target_link_options(windows_export_hygiene_test PRIVATE
    -nostdlib
    -nostartfiles
    -nodefaultlibs
    -Wl,/entry:mainCRTStartup
    -Wl,/subsystem:console
    -Wl,/OPT:REF
  )
  target_link_libraries(windows_export_hygiene_test PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
  crt_link_startup_end_objects(windows_export_hygiene_test)
  add_dependencies(windows_export_hygiene_test c crt1 c_shared m_shared dl_shared cxx_shared)
  add_test(NAME windows_export_hygiene_test_runs
    COMMAND windows_export_hygiene_test
      "$<TARGET_FILE:c_shared>"
      "$<TARGET_FILE:m_shared>"
      "$<TARGET_FILE:dl_shared>"
      "$<TARGET_FILE:cxx_shared>"
  )
  set_tests_properties(windows_export_hygiene_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_export_hygiene_test: ok"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS windows_export_hygiene_test_runs)

  # Permanent regression test for libc/src/arch/windows/common/
  # pseudo_reloc.c's _pei386_runtime_relocator() -- see that file's own
  # comment and HISTORY.md's dated entry for the full story (found while
  # re-verifying the official port-test-libffi recipe test's shared
  # variant: linking against libffi.dll.a failed with "output image has
  # runtime pseudo relocations, but the function _pei386_runtime_
  # relocator is missing", since libffi's own ffi.h relies on GNU ld's
  # auto-import extension for its exported ffi_type_* globals rather
  # than an explicit dllimport annotation). This exercises the exact
  # same mechanism directly, without needing to download/build
  # libffi -- windows_pseudo_reloc_dll.c/consumer.c are small,
  # project-owned sources reproducing the same "plain global exported
  # from a DLL, referenced with no dllimport annotation" pattern.
  #
  # Deliberately NOT built through CMake's own native
  # add_executable()/add_library(SHARED) path: this project's CMake-
  # native builds default to the MSVC ABI (see the top-level
  # CMakeLists.txt's own comment), which has no auto-import/pseudo-
  # relocation concept at all -- an unannotated cross-DLL data
  # reference there is just a hard link error, not something this
  # mechanism could ever be exercised through. Only tools/crt-cc's GNU-
  # ABI (--target=*-w64-mingw32) path -- the same one every third-party
  # port build (xz, libffi, ...) uses -- can actually trigger this, so
  # this test builds through it directly via add_custom_command,
  # mirroring (a deliberately minimal, no-recipe-system-needed subset
  # of) how tools/crt-port-build.py invokes it for real port tests: the
  # same mksh.exe interpreter (tools/crt-cc has a #! shebang line,
  # which the OS itself can't run directly on Windows), the same
  # CRT_SYSROOT/CRT_TARGET_OS/CRT_TARGET_ARCH/CRT_WINDOWS_SYSTEM_LIBS
  # environment tools/crt-cc itself reads. CRT_TARGET_ARCH must be the
  # normalized "x86_64"/"aarch64" tools/crt-cc's own --target=*-w64-
  # mingw32 triple construction expects, not whatever raw
  # CRT_EFFECTIVE_ARCH_FOR_FLAGS happens to hold ("AMD64"/"ARM64" from
  # CMAKE_SYSTEM_PROCESSOR on a host build) -- tools/crt-cc uses
  # CRT_TARGET_ARCH completely verbatim, with no normalization of its
  # own, unlike crt-port-build.py (which does this same normalization
  # in Python before ever invoking crt-cc).
  if(CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(arm64|ARM64|aarch64)$")
    set(CRT_PSEUDO_RELOC_TEST_ARCH "aarch64")
  else()
    set(CRT_PSEUDO_RELOC_TEST_ARCH "x86_64")
  endif()
  # tools/crt-cc is a POSIX shell script that expands $libs (and thus
  # $CRT_WINDOWS_SYSTEM_LIBS, folded into it) UNQUOTED -- an embedded
  # space in a real Windows SDK path ("...\Windows Kits\..." /
  # "Program Files (x86)\...") silently word-splits into multiple,
  # broken arguments. tools/crt-port-build.py works around the identical
  # problem for every real port build via GetShortPathNameW()
  # (windows_short_path()) -- NOT reused here, deliberately: confirmed
  # directly that this breaks on at least one real CI runner, where NTFS
  # 8.3 short-name generation is disabled system-wide (a common Windows
  # Server/cloud-image hardening default: GetShortPathNameW() then just
  # returns the original, still-space-containing path unchanged, with no
  # error). Sidestepped entirely instead: copy just the two needed .lib
  # files into a build-tree-local directory at configure time (CMake's
  # own binary dir is never itself under a spaced path on any host this
  # project targets, unlike the fixed OS-controlled SDK install
  # location), then reference those copies.
  set(CRT_PSEUDO_RELOC_TEST_SDK_LIBDIR "${CMAKE_CURRENT_BINARY_DIR}/windows_sdk_libs")
  file(MAKE_DIRECTORY "${CRT_PSEUDO_RELOC_TEST_SDK_LIBDIR}")
  file(COPY "${CRT_WINDOWS_KERNEL32_LIB}" "${CRT_WINDOWS_SYNCHRONIZATION_LIB}"
    DESTINATION "${CRT_PSEUDO_RELOC_TEST_SDK_LIBDIR}"
  )
  get_filename_component(CRT_WINDOWS_KERNEL32_LIB_NAME "${CRT_WINDOWS_KERNEL32_LIB}" NAME)
  get_filename_component(CRT_WINDOWS_SYNCHRONIZATION_LIB_NAME "${CRT_WINDOWS_SYNCHRONIZATION_LIB}" NAME)
  set(CRT_WINDOWS_KERNEL32_LIB_SHORT "${CRT_PSEUDO_RELOC_TEST_SDK_LIBDIR}/${CRT_WINDOWS_KERNEL32_LIB_NAME}")
  set(CRT_WINDOWS_SYNCHRONIZATION_LIB_SHORT "${CRT_PSEUDO_RELOC_TEST_SDK_LIBDIR}/${CRT_WINDOWS_SYNCHRONIZATION_LIB_NAME}")
  # tools/crt-cc defaults CC to the bare name "clang", relying on PATH --
  # mksh's own rootfs environment doesn't carry this host's LLVM install
  # directory, so it must be set explicitly. Unlike $libs above, every
  # use of $cc in tools/crt-cc is individually double-quoted ("$cc"), so
  # POSIX word-splitting never applies to it regardless of embedded
  # spaces -- confirmed directly against a real verbose invocation trace
  # -- and it can safely be passed as-is, no copy/short-path needed.
  find_program(CRT_PSEUDO_RELOC_TEST_CLANG NAMES clang.exe clang)
  set(CRT_HOST_CC_SHORT "${CRT_PSEUDO_RELOC_TEST_CLANG}")
  set(CRT_PSEUDO_RELOC_TEST_DIR "${CMAKE_CURRENT_BINARY_DIR}/windows_pseudo_reloc_test")
  set(CRT_PSEUDO_RELOC_TEST_DLL "${CRT_PSEUDO_RELOC_TEST_DIR}/libpseudoreloc_regress.dll")
  set(CRT_PSEUDO_RELOC_TEST_IMPLIB "${CRT_PSEUDO_RELOC_TEST_DIR}/libpseudoreloc_regress.dll.a")
  set(CRT_PSEUDO_RELOC_TEST_EXE "${CRT_PSEUDO_RELOC_TEST_DIR}/windows_pseudo_reloc_test.exe")
  set(CRT_PSEUDO_RELOC_TEST_ENV
    "${CMAKE_COMMAND}" -E env
    "CRT_SYSROOT=${CRT_SYSROOT}"
    "CRT_TARGET_OS=windows"
    "CRT_TARGET_ARCH=${CRT_PSEUDO_RELOC_TEST_ARCH}"
    "CRT_WINDOWS_SYSTEM_LIBS=-Wl,${CRT_WINDOWS_KERNEL32_LIB_SHORT} -Wl,${CRT_WINDOWS_SYNCHRONIZATION_LIB_SHORT}"
    "CRT_HOST_CC=${CRT_HOST_CC_SHORT}"
  )
  # DEPENDS below lists the "rootfs"/"sysroot" TARGETS directly (not just
  # via add_dependencies() on the aggregate target further down) --
  # deliberately, after a real CI failure this masked locally: this
  # session's own dev machine already had a fully-built out/ directory
  # (rootfs/sysroot both already up to date) from earlier work, so
  # add_dependencies() on the aggregate target alone was never actually
  # exercised against a genuinely clean tree. On a truly fresh checkout
  # (every CI run), that only orders "rootfs"/"sysroot" before the
  # AGGREGATE target's own completion -- NOT before these two sibling
  # add_custom_command()s specifically, which are independent DAG nodes
  # Ninja is otherwise free to run in parallel with (or before)
  # "rootfs"/"sysroot", racing the mksh.exe/CRT_SYSROOT/lib/* files they
  # actually consume. Listing the targets directly here closes that gap.
  add_custom_command(
    OUTPUT "${CRT_PSEUDO_RELOC_TEST_DLL}" "${CRT_PSEUDO_RELOC_TEST_IMPLIB}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CRT_PSEUDO_RELOC_TEST_DIR}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      -shared "${CMAKE_CURRENT_SOURCE_DIR}/windows_pseudo_reloc_dll.c"
      -o "${CRT_PSEUDO_RELOC_TEST_DLL}"
      "-Wl,--out-implib,${CRT_PSEUDO_RELOC_TEST_IMPLIB}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_pseudo_reloc_dll.c"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_pseudo_reloc_test's regression DLL (GNU ABI, via tools/crt-cc)"
  )
  add_custom_command(
    OUTPUT "${CRT_PSEUDO_RELOC_TEST_EXE}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_pseudo_reloc_consumer.c"
      "${CRT_PSEUDO_RELOC_TEST_IMPLIB}"
      -o "${CRT_PSEUDO_RELOC_TEST_EXE}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_pseudo_reloc_consumer.c"
      "${CRT_PSEUDO_RELOC_TEST_DLL}" "${CRT_PSEUDO_RELOC_TEST_IMPLIB}"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_pseudo_reloc_test's regression consumer (GNU ABI, via tools/crt-cc)"
  )
  add_custom_target(windows_pseudo_reloc_test ALL
    DEPENDS "${CRT_PSEUDO_RELOC_TEST_EXE}"
  )
  add_dependencies(windows_pseudo_reloc_test rootfs sysroot)
  add_test(NAME windows_pseudo_reloc_test_runs
    COMMAND "${CRT_PSEUDO_RELOC_TEST_EXE}"
  )
  set_tests_properties(windows_pseudo_reloc_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_pseudo_reloc_test: ok"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS windows_pseudo_reloc_test_runs)

  # Permanent regression test for tools/crt-cc's Windows shared-library
  # link order -- see that file's own Windows/shared_mode comment and
  # windows_dll_symbol_priority_dll.c/_middle.c/consumer.c's own
  # comments for the full story (found chasing an intermittent hang in
  # curl's own Windows port: libcurl-4.dll's own read() calls were
  # silently resolving to a stale, re-exported copy embedded in
  # libmbedcrypto.dll instead of this project's real, current c.lib,
  # because mbedtls's own import library appeared before c.lib on
  # curl's own link line). Three artifacts, chained DLL-to-DLL-to-EXE
  # to match the real bug's shape exactly (an EXE-to-DLL version of
  # this same fixture was tried first and did NOT reproduce the bug --
  # lld-link resolves that shape correctly regardless of link order;
  # only a DLL's *own* link, importing from another DLL that also
  # happens to export a same-named symbol, is affected):
  #   dll.c    ("mbedtls" stand-in)   -> libdllpriority_regress.dll
  #   middle.c ("libcurl" stand-in)   -> libdllpriority_middle.dll
  #                                      (links the fixture DLL's own
  #                                      import library)
  #   consumer.c (the test binary)   -> links only the middle DLL
  # Reuses the same tools/crt-cc-via-mksh.exe build technique (and the
  # same CRT_PSEUDO_RELOC_TEST_ENV/_ARCH/_SDK_LIBDIR-style setup
  # already established just above) rather than CMake's own native
  # add_library(SHARED)/add_executable() path, for the same reason:
  # this needs the real GNU-ABI (--target=*-w64-mingw32) shared-library
  # link tools/crt-cc drives for every actual port build, not this
  # project's own CMake-native MSVC-ABI default.
  #
  # The fixture DLL's own build below passes
  # "-Wl,--exclude-symbols=read"/"-Wl,--exclude-symbols=__crt_sys_read"
  # (one flag per symbol -- clang's "-Wl,A,B" splits on commas into
  # separate linker arguments, so a single comma-joined flag silently
  # mis-parses the second name as a file path). This keeps the fixture's
  # own deliberate read() out of its export table. That makes the
  # permanent regression here about the exclusion
  # mechanism itself continuing to hold (lld-link's --exclude-symbols
  # keeps the fixture DLL from re-exporting read() at all, so the
  # middle DLL's own read() call can only resolve to the real libc
  # definition), not a standing demonstration of the raw bug -- the raw
  # bug is exercised once, by hand, when this fixture is changed.
  set(CRT_DLL_PRIORITY_TEST_DIR "${CMAKE_CURRENT_BINARY_DIR}/windows_dll_symbol_priority_test")
  set(CRT_DLL_PRIORITY_TEST_DLL "${CRT_DLL_PRIORITY_TEST_DIR}/libdllpriority_regress.dll")
  set(CRT_DLL_PRIORITY_TEST_IMPLIB "${CRT_DLL_PRIORITY_TEST_DIR}/libdllpriority_regress.dll.a")
  set(CRT_DLL_PRIORITY_TEST_MIDDLE_DLL "${CRT_DLL_PRIORITY_TEST_DIR}/libdllpriority_middle.dll")
  set(CRT_DLL_PRIORITY_TEST_MIDDLE_IMPLIB "${CRT_DLL_PRIORITY_TEST_DIR}/libdllpriority_middle.dll.a")
  set(CRT_DLL_PRIORITY_TEST_EXE "${CRT_DLL_PRIORITY_TEST_DIR}/windows_dll_symbol_priority_test.exe")
  add_custom_command(
    OUTPUT "${CRT_DLL_PRIORITY_TEST_DLL}" "${CRT_DLL_PRIORITY_TEST_IMPLIB}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CRT_DLL_PRIORITY_TEST_DIR}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      -shared "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_dll.c"
      -o "${CRT_DLL_PRIORITY_TEST_DLL}"
      "-Wl,--exclude-symbols=read"
      "-Wl,--exclude-symbols=__crt_sys_read"
      "-Wl,--out-implib,${CRT_DLL_PRIORITY_TEST_IMPLIB}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_dll.c"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_dll_symbol_priority_test's regression DLL (GNU ABI, via tools/crt-cc)"
  )
  add_custom_command(
    OUTPUT "${CRT_DLL_PRIORITY_TEST_MIDDLE_DLL}" "${CRT_DLL_PRIORITY_TEST_MIDDLE_IMPLIB}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      -shared "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_middle.c"
      "${CRT_DLL_PRIORITY_TEST_IMPLIB}"
      -o "${CRT_DLL_PRIORITY_TEST_MIDDLE_DLL}"
      "-Wl,--out-implib,${CRT_DLL_PRIORITY_TEST_MIDDLE_IMPLIB}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_middle.c"
      "${CRT_DLL_PRIORITY_TEST_DLL}" "${CRT_DLL_PRIORITY_TEST_IMPLIB}"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_dll_symbol_priority_test's regression middle DLL (GNU ABI, via tools/crt-cc)"
  )
  add_custom_command(
    OUTPUT "${CRT_DLL_PRIORITY_TEST_EXE}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_consumer.c"
      "${CRT_DLL_PRIORITY_TEST_MIDDLE_IMPLIB}"
      -o "${CRT_DLL_PRIORITY_TEST_EXE}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dll_symbol_priority_consumer.c"
      "${CRT_DLL_PRIORITY_TEST_MIDDLE_DLL}" "${CRT_DLL_PRIORITY_TEST_MIDDLE_IMPLIB}"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_dll_symbol_priority_test's regression consumer (GNU ABI, via tools/crt-cc)"
  )
  add_custom_target(windows_dll_symbol_priority_test ALL
    DEPENDS "${CRT_DLL_PRIORITY_TEST_EXE}"
  )
  add_dependencies(windows_dll_symbol_priority_test rootfs sysroot)
  add_test(NAME windows_dll_symbol_priority_test_runs
    COMMAND "${CRT_DLL_PRIORITY_TEST_EXE}"
  )
  set_tests_properties(windows_dll_symbol_priority_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_dll_symbol_priority_test: ok"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${CMAKE_BINARY_DIR}/bin"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS windows_dll_symbol_priority_test_runs)

  # A DLL built by tools/crt-cc -shared imports the CRT from libc.dll and must
  # not re-export it. The middle DLL above calls libc and is linked with no
  # --exclude-symbols flag of its own, so it must export its one function and
  # nothing else. This replaces the hand-maintained per-symbol exclude list
  # mbedtls.json carried while -shared links still embedded libc.a.
  find_program(CRT_LLVM_READOBJ NAMES llvm-readobj REQUIRED)
  add_test(NAME windows_dll_crt_export_test_runs
    COMMAND "${CMAKE_COMMAND}"
      "-DREADOBJ=${CRT_LLVM_READOBJ}"
      "-DDLL=${CRT_DLL_PRIORITY_TEST_MIDDLE_DLL}"
      "-DEXPECTED=windows_dll_symbol_priority_check"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/check_dll_exports.cmake"
  )
  set_tests_properties(windows_dll_crt_export_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "check_dll_exports: ok"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS windows_dll_crt_export_test_runs)

  # Permanent regression test for libc/src/arch/windows/common/
  # dwarf_unwind_safety_net.c -- see that file's own top comment (TODO.md
  # item 7 / docs/design/cxx_runtime.md's "Known cost: DWARF-compiled code has
  # zero Windows-native unwind info") for the full empirical background,
  # and windows_dwarf_unwind_safety_net_test.c/_victim.c's own comments
  # for this test's own shape. The victim needs an explicit
  # -fdwarf-exceptions flag on the compile line (tools/crt-cc's own
  # common_flags only adds that for tools/crt-c++'s C++ compiles, not
  # plain C) -- reuses the same CRT_PSEUDO_RELOC_TEST_ENV/_ARCH/
  # CRT_HOST_CC_SHORT setup already established just above rather than
  # re-deriving it a third time in this file.
  set(CRT_DWARF_SAFETY_NET_TEST_DIR "${CMAKE_CURRENT_BINARY_DIR}/windows_dwarf_unwind_safety_net_test")
  set(CRT_DWARF_SAFETY_NET_VICTIM_EXE "${CRT_DWARF_SAFETY_NET_TEST_DIR}/windows_dwarf_unwind_safety_net_victim.exe")
  add_custom_command(
    OUTPUT "${CRT_DWARF_SAFETY_NET_VICTIM_EXE}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CRT_DWARF_SAFETY_NET_TEST_DIR}"
    COMMAND ${CRT_PSEUDO_RELOC_TEST_ENV}
      "${CMAKE_BINARY_DIR}/rootfs/system/bin/mksh.exe" "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      -fdwarf-exceptions
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dwarf_unwind_safety_net_victim.c"
      -o "${CRT_DWARF_SAFETY_NET_VICTIM_EXE}"
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/windows_dwarf_unwind_safety_net_victim.c"
      "${CMAKE_SOURCE_DIR}/tools/crt-cc"
      rootfs sysroot
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building windows_dwarf_unwind_safety_net_test's victim (GNU ABI, -fdwarf-exceptions, via tools/crt-cc)"
  )
  add_custom_target(windows_dwarf_unwind_safety_net_victim ALL
    DEPENDS "${CRT_DWARF_SAFETY_NET_VICTIM_EXE}"
  )
  add_dependencies(windows_dwarf_unwind_safety_net_victim rootfs sysroot)

  add_crt_test(windows_dwarf_unwind_safety_net_test windows_dwarf_unwind_safety_net_test.c)
  add_dependencies(windows_dwarf_unwind_safety_net_test windows_dwarf_unwind_safety_net_victim)
  # add_crt_test()'s own internal add_test() takes no extra COMMAND args
  # (see its own definition above) and set_tests_properties() has no
  # "COMMAND" property to override afterward -- the victim's path is
  # passed as a compile-time string define instead of an argv, sidestepping
  # both restrictions without touching the shared add_crt_test() helper.
  target_compile_definitions(windows_dwarf_unwind_safety_net_test PRIVATE
    "CRT_DWARF_SAFETY_NET_VICTIM_EXE=\"${CRT_DWARF_SAFETY_NET_VICTIM_EXE}\""
  )
  set_tests_properties(windows_dwarf_unwind_safety_net_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_dwarf_unwind_safety_net_test: ok"
  )
endif()

if(WIN32)
  add_crt_test(windows_path_list_test windows_path_list_test.c)
  set_tests_properties(windows_path_list_test_runs PROPERTIES
    PASS_REGULAR_EXPRESSION "windows_path_list_test: ok"
    TIMEOUT 60
  )
endif()

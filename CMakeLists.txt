cmake_minimum_required(VERSION 3.25)

set(CRT_TARGET_OS "macos" CACHE STRING "Target OS personality")
set(CRT_TARGET_ARCH "host" CACHE STRING "Target architecture")
set(CRT_DIST_ROOT "${CMAKE_BINARY_DIR}/dist" CACHE PATH "Cumulative staged CRT distributions")
set(CRT_STAGE_SOURCE_ROOT "${CMAKE_BINARY_DIR}/stage-sources" CACHE PATH "Generated source-stage assets and recipes")
# CRT_RELEASE_TAG: the one token baked into the stage-source recipes' download
# URLs and asset names, every SDK's VERSION file, and the archive names
# (crt-<tag>-<os>-<arch>-<stage>). "development" is the local-build default; a
# release build passes the real tag (e.g. v0.4.0-preview.1) and must come from
# a clean git tree -- --allow-dirty is only ever added for "development".
set(CRT_RELEASE_TAG "development" CACHE STRING "Release tag for stage-source recipes, SDK VERSION files and archive names")
# The git tag of the GitHub release that serves the stage-source assets. It is part of their download URL only. It
# differs from CRT_RELEASE_TAG for the per-host releases: version v0.6.0, tag v0.6.0+linux.x64.
set(CRT_RELEASE_DOWNLOAD_TAG "" CACHE STRING "Git tag serving the stage-source assets (empty: CRT_RELEASE_TAG)")
if(CRT_RELEASE_DOWNLOAD_TAG STREQUAL "")
  set(CRT_EFFECTIVE_DOWNLOAD_TAG "${CRT_RELEASE_TAG}")
else()
  set(CRT_EFFECTIVE_DOWNLOAD_TAG "${CRT_RELEASE_DOWNLOAD_TAG}")
endif()
if(CRT_RELEASE_TAG STREQUAL "development")
  set(CRT_STAGE_SOURCE_DIRTY_ARGS --allow-dirty)
else()
  set(CRT_STAGE_SOURCE_DIRTY_ARGS)
endif()
set(CRT_SYSROOT "${CRT_DIST_ROOT}/01-c" CACHE PATH "C-stage sysroot used by wrappers and porting tests")
set(CRT_LIBCXX_SYSROOT "${CRT_DIST_ROOT}/02-cxx" CACHE PATH "C++-stage cumulative sysroot")

if(CRT_TARGET_OS STREQUAL "windows")
  set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "" CACHE STRING "MSVC runtime library selection" FORCE)
  set(CMAKE_C_STANDARD_LIBRARIES "" CACHE STRING "C standard libraries" FORCE)
  set(CMAKE_CXX_STANDARD_LIBRARIES "" CACHE STRING "C++ standard libraries" FORCE)

  # *-w64-mingw32 (Itanium/GNU C++ ABI, matching tools/crt-cc/tools/crt-c++'s
  # own long-established target for every "port"/GN-driven build in this
  # project -- libunwind, libc++abi, libc++, and now Skia) for *every*
  # Windows CMake target, not just the cross-arch case below -- previously
  # this branch left CMAKE_C_COMPILER_TARGET/CMAKE_CXX_COMPILER_TARGET
  # entirely unset for a same-arch ("host") build, which meant Clang's own
  # bare, no-explicit-target default took over: *-pc-windows-msvc, the MSVC
  # C++ ABI (MSVC-style name mangling, SEH-shaped exception tables) instead
  # of Itanium. Confirmed for real (2026-08-23) this was a genuine, load-
  # bearing mismatch, not a cosmetic one: crtgfx_skia_raster_smoke.cc
  # (built under the old default, -pc-windows-msvc) failed to *link*
  # against libskia.a (built via tools/crt-cc.cmd/crt-c++.cmd's own
  # -w64-mingw32) with `undefined symbol: SkPaint::SkPaint()` and friends
  # -- confirmed via llvm-nm that libskia.a genuinely defines those exact
  # symbols, just under Itanium mangling (`_ZN7SkPaintC1Ev`), which the
  # linker's own MSVC-demangled error text (`public: __cdecl
  # SkPaint::SkPaint(void)`) never matches. This was not a deliberate
  # architectural choice in the first place -- it was Clang's own bare
  # default going unquestioned, and it directly contradicted this
  # project's own already-documented policy (docs/design/cxx_runtime.md's own
  # "ABI Policy" section: "CRT-targeted C++ code should use the Bionic/
  # Itanium C++ ABI lane. Windows-native C++ DLL interoperability should
  # be handled by a *separate* MSVC ABI bridge lane" -- deliberately kept
  # as a distinct, narrower, later addition, not this project's own
  # regular C++ build's default target). This project's own code never
  # branches on __GNUC__ vs _MSC_VER the way third-party autoconf ports
  # do (confirmed by grep, zero hits across libc/, libstdc++/, libcrtgfx/,
  # include/), so nothing here is put at risk by the GNU-compatible macro
  # set -w64-mingw32 predefines -- this project simply never reads them.
  # Must be set via CMAKE_<LANG>_COMPILER_TARGET *before* project()/
  # enable_language() for Clang to honor it.
  if(CRT_TARGET_ARCH STREQUAL "host")
    if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
      message(FATAL_ERROR "CRT_TARGET_OS=windows with CRT_TARGET_ARCH=host requires a Windows host (cross-OS is intentionally deferred).")
    endif()
    # CMAKE_HOST_SYSTEM_PROCESSOR is NOT safe for this check -- confirmed for
    # real (2026-08-23) on GitHub Actions' own "windows-11-arm" CI runner
    # (genuine ARM64 hardware): it reported the *emulated* architecture
    # ("AMD64") whenever the running cmake.exe itself happens to be an x64
    # binary executing under Windows-on-ARM's x64 emulation layer, not the
    # true host CPU -- this silently selected x86_64-w64-mingw32 on a real
    # ARM64 machine (`clang: error: unsupported option '-ffixed-x18' for
    # target 'x86_64-w64-mingw32'`, that flag being ARM64-only, applied
    # further below based on this same variable). PROCESSOR_ARCHITEW6432 is
    # the standard, documented Windows environment-variable escape hatch for
    # exactly this: set only when the *current process* is running under
    # some form of architecture emulation, and always holding the *true*
    # native host architecture in that case; PROCESSOR_ARCHITECTURE alone is
    # only trustworthy when PROCESSOR_ARCHITEW6432 is unset (meaning the
    # process is already running natively). This project's own separate,
    # already-working CRT_WINDOWS_SDK_ARCH detection (this file, further
    # below) sidesteps the same trap differently -- it reads CMAKE_SYSTEM_
    # PROCESSOR, only available *after* project() has actually run and
    # resolved the real compiler/ABI, which is exactly what this block
    # cannot wait for (CMAKE_C_COMPILER_TARGET/CMAKE_CXX_COMPILER_TARGET
    # must be set *before* project() for Clang to honor them at all -- see
    # this whole if(CRT_TARGET_OS STREQUAL "windows")'s own top comment).
    if(DEFINED ENV{PROCESSOR_ARCHITEW6432} AND NOT "$ENV{PROCESSOR_ARCHITEW6432}" STREQUAL "")
      set(CRT_WINDOWS_HOST_ARCH_ENV "$ENV{PROCESSOR_ARCHITEW6432}")
    else()
      set(CRT_WINDOWS_HOST_ARCH_ENV "$ENV{PROCESSOR_ARCHITECTURE}")
    endif()
    if(CRT_WINDOWS_HOST_ARCH_ENV MATCHES "^(ARM64|arm64|aarch64)$")
      set(CRT_WINDOWS_COMPILER_TARGET "aarch64-w64-mingw32")
    else()
      set(CRT_WINDOWS_COMPILER_TARGET "x86_64-w64-mingw32")
    endif()
  else()
    # Same-OS cross-arch build: e.g. -DCRT_TARGET_ARCH=x86_64 from a
    # Windows aarch64 host (or vice versa). Clang is a genuine cross-
    # compiler needing no separate per-arch install, so this just means
    # telling it (and, transitively, its -fuse-ld=lld backend) a
    # different target triple.
    if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
      message(FATAL_ERROR "CRT_TARGET_OS=windows with an explicit CRT_TARGET_ARCH override still requires a Windows host (same-OS cross-arch only; cross-OS is intentionally deferred, same as the CRT_TARGET_ARCH=host case above).")
    endif()
    if(CRT_TARGET_ARCH MATCHES "^(x86_64|AMD64|x64)$")
      set(CRT_WINDOWS_COMPILER_TARGET "x86_64-w64-mingw32")
    elseif(CRT_TARGET_ARCH MATCHES "^(arm64|ARM64|aarch64)$")
      set(CRT_WINDOWS_COMPILER_TARGET "aarch64-w64-mingw32")
    else()
      message(FATAL_ERROR "Unsupported CRT_TARGET_ARCH for a Windows cross-arch build: ${CRT_TARGET_ARCH} (expected x86_64 or arm64/aarch64).")
    endif()
  endif()
  set(CMAKE_C_COMPILER_TARGET "${CRT_WINDOWS_COMPILER_TARGET}" CACHE STRING "Clang target triple")
  set(CMAKE_CXX_COMPILER_TARGET "${CRT_WINDOWS_COMPILER_TARGET}" CACHE STRING "Clang++ target triple")
  set(CMAKE_ASM_COMPILER_TARGET "${CRT_WINDOWS_COMPILER_TARGET}" CACHE STRING "Clang assembler target triple")
elseif(CRT_TARGET_OS STREQUAL "linux")
  # This project's C++ runtime direction is libc++ specifically (README.md's
  # "Stack" section; the CMAKE_CXX_COMPILE_OBJECT rule override just below
  # already assumes libc++'s own include_next relationship with this
  # project's Bionic-shaped C headers), not GNU libstdc++ -- but unlike
  # Apple Clang on macOS, where libc++ is simply the unconditional default,
  # a real Linux Clang install picks whichever standard library the host
  # distro's toolchain defaults to, which is GNU libstdc++ on a stock
  # Debian/Ubuntu system (confirmed directly: `clang++ -E -x c++ -v
  # /dev/null` resolves to /usr/include/c++/13 there, not libc++'s
  # <llvm-prefix>/include/c++/v1, even with libc++-dev installed --
  # ``-stdlib=libc++`` genuinely has to be requested, installing the
  # package alone does not change Clang's own default). GNU libstdc++
  # cannot work here even with a fully correct include path: its own
  # header wrappers (<cstdlib> et al) pull in real glibc-internal headers
  # (<features.h> and friends) this project deliberately never exposes,
  # since it owns its own Bionic-compatible libc, not glibc -- confirmed
  # directly by a real build on a real Ubuntu/Debian aarch64 host, which
  # got exactly that "'features.h' file not found" failure once the
  # (separately real and still-needed) GNU-libstdc++ multiarch-include-dir
  # gap right below was fixed. Setting this here, before project()/
  # enable_language(CXX), is what makes CMake's own compiler-ABI detection
  # (CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES, consumed by crt_cxx_build_
  # flags below) see libc++'s real headers in the first place -- setting
  # it any later (e.g. only on crt_cxx_build_flags's own target_compile_
  # options) would be too late for that one-time detection pass, and this
  # project's real per-target compiles already separately pass
  # -stdlib=libc++ implicitly by using the exact same clang++ invocation
  # style tools/crt-c++ does. Requires libc++-dev (matching the active
  # Clang major version, e.g. `apt install libc++-18-dev libc++abi-18-dev`
  # on Ubuntu) to be installed; if it is not, this still resolves to GNU
  # libstdc++'s own paths (Clang's own fallback behavior for a
  # -stdlib=libc++ request with nothing installed to satisfy it), so the
  # underlying "features.h not found" failure surfaces as before with a
  # clear signal to install it, rather than a new, more confusing failure
  # mode.
  set(CMAKE_CXX_FLAGS "-stdlib=libc++" CACHE STRING "C++ flags" FORCE)
endif()

# The oldest macOS the SDK supports. Without it clang records the build host's version in every image
# (LC_BUILD_VERSION minos). tools/crt-cc, tools/crt-c++ and tools/crt_macho.py carry the same value
# (tools/test_macos_deployment_target.py keeps them equal). An explicit -DCMAKE_OSX_DEPLOYMENT_TARGET wins.
if(CRT_TARGET_OS STREQUAL "macos" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Oldest supported macOS" FORCE)
endif()

project(crt LANGUAGES C CXX ASM)

if(CRT_TARGET_OS STREQUAL "linux")
  # Only needed to steer the one-time CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES
  # detection just above (already complete by the time project() returns --
  # see "Detecting CXX compiler ABI info" in the configure log) towards
  # libc++ instead of Clang's own Linux default of GNU libstdc++. Every real
  # per-target C++ compile below already gets its own explicit -isystem/
  # -nostdinc++ flags from crt_cxx_build_flags, with no further use for
  # -stdlib= itself -- left in CMAKE_CXX_FLAGS (which every CXX compile
  # picks up via the CMAKE_CXX_COMPILE_OBJECT rule below), Clang's own
  # -Werror,-Wunused-command-line-argument rejects it on every compile-only
  # (-c) translation unit, since -nostdinc++ already fully determines header
  # search there. Reset back to empty now that its one job is done.
  set(CMAKE_CXX_FLAGS "" CACHE STRING "C++ flags" FORCE)
endif()

# CMake's default C++ rule writes target include paths before target compile
# options. That reverses libc++'s required include_next relationship with our
# Bionic-shaped C headers. Keep the C rule untouched, but place C++ flags
# first so crt_cxx_build_flags can establish the same ordering as crt-c++.
set(CMAKE_CXX_COMPILE_OBJECT
  "<CMAKE_CXX_COMPILER> <DEFINES> <FLAGS> <INCLUDES> -o <OBJECT> -c <SOURCE>")

if(CRT_TARGET_ARCH STREQUAL "host")
  if(CRT_TARGET_OS STREQUAL "macos" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    message(FATAL_ERROR "CRT_TARGET_OS=macos can only be used on a macOS host in the current host-build profile. Reconfigure with --preset linux-host-ninja-debug on Linux, or clear the stale build cache.")
  elseif(CRT_TARGET_OS STREQUAL "linux" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "CRT_TARGET_OS=linux can only be used on a Linux host in the current host-build profile. Reconfigure with the matching host preset, or clear the stale build cache.")
  elseif(CRT_TARGET_OS STREQUAL "windows" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    message(FATAL_ERROR "CRT_TARGET_OS=windows can only be used on a Windows host in the current host-build profile. Cross-build support is intentionally deferred.")
  endif()
endif()

if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "CRT requires Clang as the C compiler because the build uses Clang-specific freestanding ABI flags. Reconfigure with a preset that sets CMAKE_C_COMPILER=clang, or clear the stale build cache.")
endif()

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "CRT requires Clang++ as the C++ compiler because the build uses Clang-specific freestanding ABI flags. Reconfigure with a preset that sets CMAKE_CXX_COMPILER=clang++, or clear the stale build cache.")
endif()

if(CRT_TARGET_OS STREQUAL "windows")
  set(CMAKE_C_STANDARD_LIBRARIES "")
  set(CMAKE_CXX_STANDARD_LIBRARIES "")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

message(STATUS "CRT long double ABI follows the compiler target default; no -mlong-double override is applied")

option(CRT_ENABLE_CXX_RUNTIME "Prepare C++ runtime integration points" ON)
option(CRT_USE_COMPILER_RT "Link compiler-rt builtins when the compiler exposes them" ON)

include(GNUInstallDirs)
find_package(Python3 COMPONENTS Interpreter QUIET)
enable_testing()

if(Python3_Interpreter_FOUND)
  add_test(NAME crt_verify_dist_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_verify_dist.py"
  )
  add_test(NAME crt_libc_exports_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_check_libc_exports.py"
  )
  set(CRT_LIBC_EXPORT_CHECK_ARGS
    --target-os "${CRT_TARGET_OS}" --shared "$<TARGET_FILE:c_shared>" --static "$<TARGET_FILE:c>"
    --include "${CMAKE_SOURCE_DIR}/include" --cc "${CMAKE_C_COMPILER}" --nm "${CMAKE_NM}")
  if(CMAKE_C_COMPILER_TARGET)
    list(APPEND CRT_LIBC_EXPORT_CHECK_ARGS --target "${CMAKE_C_COMPILER_TARGET}")
  endif()
  if(CRT_TARGET_OS STREQUAL "linux")
    list(APPEND CRT_LIBC_EXPORT_CHECK_ARGS --manifest "${CMAKE_SOURCE_DIR}/libc/libc.map.txt")
  endif()
  add_test(NAME crt_libc_exports_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/check_libc_exports.py" ${CRT_LIBC_EXPORT_CHECK_ARGS}
  )
  add_test(NAME crt_elf_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_crt_elf.py"
  )
  add_test(NAME crt_libcxx_predecessor_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_libcxx_predecessor.py"
  )
  add_test(NAME crt_libcxx_fetch_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_libcxx_fetch.py"
  )
  add_test(NAME crt_binary_dependencies_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_binary_dependencies.py"
  )
  add_test(NAME crtweb_stage_distribution_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_stage_06_web.py"
  )
  add_test(NAME crt_webkit_host_generators_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_webkit_host_generators.py"
  )
  add_test(NAME crt_link_rpath_first_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_link_rpath_first.py"
  )
  add_test(NAME crt_wayland_build_graph_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_wayland_build_graph.py"
  )
  add_test(NAME crt_runtime_notices_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_crt_runtime_notices.py"
  )
  add_test(NAME crtgfx_gpu_backend_boundary_unit_runs
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_crtgfx_gpu_backend_boundary.py"
  )
  set_tests_properties(
    crt_verify_dist_unit_runs
    crt_elf_unit_runs
    crt_libcxx_predecessor_unit_runs
    crt_libcxx_fetch_unit_runs
    crt_binary_dependencies_unit_runs
    crt_link_rpath_first_unit_runs
    crt_wayland_build_graph_unit_runs
    crt_runtime_notices_unit_runs
    crtweb_stage_distribution_unit_runs
    crt_webkit_host_generators_unit_runs
    crtgfx_gpu_backend_boundary_unit_runs
    PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  )
  set(CRT_DIST_TOOL_ARGS
    --cc "${CMAKE_C_COMPILER}"
    --cxx "${CMAKE_CXX_COMPILER}"
    --ar "${CMAKE_AR}"
    --ranlib "${CMAKE_RANLIB}"
  )
  if(CMAKE_C_COMPILER_TARGET)
    list(APPEND CRT_DIST_TOOL_ARGS --target-triple "${CMAKE_C_COMPILER_TARGET}")
  endif()
  list(APPEND CRT_DIST_TOOL_ARGS --release-version "${CRT_RELEASE_TAG}")
  add_custom_target(check-import-manifest
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/check_import_manifest.py"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Checking Bionic import manifest"
  )
endif()

add_library(crt_build_flags INTERFACE)
target_compile_options(crt_build_flags INTERFACE
  -ffreestanding
  -fno-builtin
  -Xclang
  -fwchar-type=int
  -fPIC
  -ffunction-sections
  -fdata-sections
  -Wall
  -Wextra
  -Werror
)
target_include_directories(crt_build_flags INTERFACE
  "$<$<COMPILE_LANGUAGE:C>:${CMAKE_SOURCE_DIR}/include>"
)
if(CRT_TARGET_OS STREQUAL "macos")
  target_compile_definitions(crt_build_flags INTERFACE CRT_TARGET_OS_MACOS=1)
elseif(CRT_TARGET_OS STREQUAL "linux")
  target_compile_definitions(crt_build_flags INTERFACE CRT_TARGET_OS_LINUX=1)
elseif(CRT_TARGET_OS STREQUAL "windows")
  target_compile_definitions(crt_build_flags INTERFACE CRT_TARGET_OS_WINDOWS=1)
  # thread_local/__thread lower to __emutls_get_address() (compiler-rt, on Win32 TLS
  # slots) because the freestanding startup has no PE TLS directory (_tls_index);
  # the same strategy tools/crt-cc applies to every port, so in-tree code and tests
  # see the same TLS semantics (found by pthread_native_tls_test on Windows).
  target_compile_options(crt_build_flags INTERFACE -femulated-tls)
  # Narrow strings are UTF-8 on Windows (docs/design/windows_narrow_strings.md): every in-tree executable (mksh, toybox,
  # awk, make, the tests) embeds the SDK's active-code-page manifest, so it sees the same argv/environment/path encoding as
  # a program linked through tools/crt-cc. Executables only: a DLL cannot choose the process code page.
  add_link_options("$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-Wl,/manifest:embed>"
                   "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-Wl,/manifestinput:${CMAKE_SOURCE_DIR}/tools/crt-windows-utf8.manifest>")
endif()

# CRT_ENABLE_DEBUG_MALLOC (introduced 2026-09-14 diagnosing the Skia/SkSL
# heap-corruption bug in HISTORY.md's dated entry; made a permanent,
# supported diagnostic build mode 2026-09-16 by TODO.md's "Allocator
# baseline validation before Upper Runtime" tranche 6 -- not temporary
# investigation-only scaffolding, given the upcoming FFmpeg/QuickJS
# allocation-heavy paths tranche 6's own writeup calls out). Three
# independent, cheap checks in libc/src/malloc.c, each guarded by this
# same macro (that file's own CRT_DEBUG_MALLOC comments have the full
# mechanism for each), each with real expected-fault regression coverage
# (libc/tests/malloc_fault_test.c, added by the same tranche -- spawns a
# deliberately-crashing victim per fault kind and confirms CRT_DEBUG_
# MALLOC actually trapped it):
#   - Cross-instance owner mismatch: this project's own hand-rolled
#     allocator has no way today to tell "a real allocation from *this*
#     compiled instance" apart from "a real allocation from a *different*
#     instance of the same allocator" -- and this project's usual hybrid
#     linkage genuinely produces more than one instance in the same process
#     (a statically-linked libc.a copy inside an executable, plus a
#     separate copy inside the shared libc.so any dynamically-loaded
#     consumer like libc++.so.1 resolves through). A per-block owner tag
#     traps immediately on a cross-instance free/realloc instead of
#     silently corrupting the wrong instance's free-list under the wrong
#     instance's own lock.
#   - Double free: free_unlocked() today just re-sets an already-free
#     block's `free` flag with no check at all.
#   - Canary padding: align_size() already rounds every allocation up to the
#     allocator's max_align_t payload alignment, so real, unused slack sits
#     between a request's own size and its block's rounded size; filling it
#     with a fixed byte pattern and checking it at free()/realloc() time
#     catches many heap-buffer-overflow shapes that write past the
#     requested size but stay within that already-allocated slack.
# All three turn "corrupts something else, crashes much later and
# elsewhere" into "traps at the exact call that reveals the corruption" --
# cheap enough to try before reaching for a heavier guard-page allocator or
# AddressSanitizer (the latter hit a hard wall trying to replace libc.so's
# own allocator: its runtime's own .preinit_array section is not allowed in
# a shared library at all).
option(CRT_ENABLE_DEBUG_MALLOC "Diagnostic build: detect cross-instance frees, double frees, and heap-buffer-overflow-into-slack via this project's own allocator" OFF)
if(CRT_ENABLE_DEBUG_MALLOC)
  target_compile_definitions(crt_build_flags INTERFACE CRT_DEBUG_MALLOC=1)
endif()

add_library(crt_cxx_build_flags INTERFACE)
target_link_libraries(crt_cxx_build_flags INTERFACE crt_build_flags)
set(CRT_CXX_STANDARD_INCLUDE_DIRS)
if(NOT CRT_TARGET_OS STREQUAL "windows")
  foreach(CRT_CXX_IMPLICIT_INCLUDE_DIR IN LISTS CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)
    # The first pattern used to be anchored to "include/c++" (e.g. plain
    # "/usr/include/c++/13"), which is what a from-source/non-multiarch GCC or
    # Clang install looks like -- but real Debian/Ubuntu GCC installs split
    # libstdc++ headers into that generic directory *plus* a second,
    # target-triple-specific one carrying the machine-generated
    # bits/c++config.h (e.g. "/usr/include/aarch64-linux-gnu/c++/13" on
    # aarch64, "/usr/include/x86_64-linux-gnu/c++/13" on x86_64), which does
    # not contain the literal substring "include/c++" at all and so was
    # silently dropped -- confirmed directly via `clang++ -E -x c++ -v
    # /dev/null` and CMakeCXXCompiler.cmake's own CMAKE_CXX_IMPLICIT_INCLUDE_
    # DIRECTORIES, both of which do list it. Missing it meant any C++
    # translation unit that reached <cstdlib> (or any other libstdc++ header
    # that itself #includes <bits/c++config.h>) failed with "'bits/c++config.h'
    # file not found" on exactly this class of real Linux host. Broadened to
    # match a "c++" path *component* anywhere (still requiring the trailing
    # version/backward directory or end-of-string, so it doesn't also grab
    # unrelated paths that merely contain the two characters "c++"). macOS
    # goes through this same Linux-shaped path too (both reach here only via
    # the top-of-file -stdlib=libc++ one-time-detection trick, and neither
    # is ever *-pc-windows-msvc/-*-w64-mingw32, so no Windows-specific
    # pattern is needed on this branch at all -- see the Windows-specific
    # skip just below this whole if() for why.
    if(CRT_CXX_IMPLICIT_INCLUDE_DIR MATCHES "/c[+][+](/|$)" OR
       CRT_CXX_IMPLICIT_INCLUDE_DIR MATCHES "/c[+][+]/v1$")
      list(APPEND CRT_CXX_STANDARD_INCLUDE_DIRS "${CRT_CXX_IMPLICIT_INCLUDE_DIR}")
    endif()
  endforeach()
  if(NOT CRT_CXX_STANDARD_INCLUDE_DIRS)
    message(FATAL_ERROR "CRT could not locate the Clang C++ standard-library include directory")
  endif()
endif()
# Windows deliberately never runs the block above at all (not merely "finds
# nothing" -- confirmed for real, 2026-08-23, this is an active, harmful
# difference, not just a historical CMake-detection gap): CMAKE_CXX_
# IMPLICIT_INCLUDE_DIRECTORIES/`clang++ -E -x c++ -v`'s own search-path
# listing on this project's now-unified --target=*-w64-mingw32 build (see
# this file's own top-level Windows target-selection block) reflect
# whatever real MinGW-w64 GCC install clang's own mingw-target driver mode
# auto-detects on the *build host* -- on a plain dev machine with no such
# install, that list is empty or harmless (just Clang's own bundled
# resource-dir), but GitHub Actions' own `windows-latest` runner image
# ships a real one preinstalled at C:\mingw64 (msys2-based, per GitHub's
# own documented Windows runner software list) -- and both this loop's own
# "/c[+][+]" pattern (matching real GCC libstdc++ path shapes just as
# happily as libc++'s "/c++/v1") and the old Windows-only "/include$"
# catch-all it used to carry (removed here) picked that real host GCC
# install's own C++ headers straight up, unconditionally re-adding them as
# explicit -isystem flags. This project's own bootstrap `cxx`/`cxx_shared`
# ABI shim (libstdc++/src/new_delete.cc etc) failed to build on CI as a
# direct result: `error: use of undeclared identifier 'malloc'`, `free` --
# reaching a real, host GNU libstdc++ (not this project's own libc, and
# not even the *right* C++ standard library family for an Itanium-ABI,
# imported-libc++-oriented build) before this project's own libc/include
# ever got a chance. The VC/Tools/MSVC/*.include$ patterns this loop used
# to also carry (for the *old*, pre-unification -pc-windows-msvc default)
# are dead for the identical reason in the other direction: that target is
# never selected on Windows anymore at all. -nostdinc++ (below, now applied
# to Windows too, no longer just Linux/macOS) is what actually keeps any
# of this from mattering going forward -- it suppresses Clang's own
# implicit/default C++ header search *at the compiler level*, independent
# of whatever this file's own CMake logic does or doesn't re-derive from
# CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES -- so Windows C++ code now relies
# purely on this project's own headers (line ~299 below) and, when real
# STL support is needed, this project's own imported libc++ (${CRT_SYSROOT}
# /include/c++/v1, wired explicitly per-consumer in libcrtgfx/CMakeLists.
# txt), exactly like Linux/macOS already did -- never a host substitute.
if(CMAKE_CROSSCOMPILING AND CRT_USE_IMPORTED_LIBCXX AND
   EXISTS "${CRT_LIBCXX_SYSROOT}/include/c++/v1/__config")
  # Compiler identification can discover a host STL even for a foreign
  # target. Upper runtime objects must use the target SDK's ABI headers.
  set(CRT_CXX_STANDARD_INCLUDE_DIRS "${CRT_LIBCXX_SYSROOT}/include/c++/v1")
endif()
set(CRT_CXX_STANDARD_INCLUDE_FLAGS)
foreach(CRT_CXX_STANDARD_INCLUDE_DIR IN LISTS CRT_CXX_STANDARD_INCLUDE_DIRS)
  list(APPEND CRT_CXX_STANDARD_INCLUDE_FLAGS "-isystem${CRT_CXX_STANDARD_INCLUDE_DIR}")
endforeach()
execute_process(
  COMMAND "${CMAKE_CXX_COMPILER}" -print-resource-dir
  OUTPUT_VARIABLE CRT_CXX_RESOURCE_DIR
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
if(CRT_CXX_RESOURCE_DIR AND EXISTS "${CRT_CXX_RESOURCE_DIR}/include")
  list(APPEND CRT_CXX_STANDARD_INCLUDE_FLAGS "-isystem${CRT_CXX_RESOURCE_DIR}/include")
endif()
# libc++ C++ wrappers use include_next for their companion C headers. Keep the
# standard headers before the Bionic-compatible C surface and make both system
# paths, so a CMake C++ target follows tools/crt-c++'s include ordering.
# -nostdinc++ now applies on Windows too (previously excluded, back when
# Windows regular CMake C++ code intentionally relied on a real MSVC STL --
# see this file's own top-level Windows target-selection block and the
# CRT_CXX_STANDARD_INCLUDE_DIRS comment above for why that's no longer true
# post-mingw32-unification): this is what actually suppresses Clang's own
# implicit/default C++ header search at the compiler level, independent of
# whatever CRT_CXX_STANDARD_INCLUDE_DIRS itself did or didn't re-derive --
# confirmed for real (2026-08-23) to be the actual load-bearing fix, not
# just the CRT_CXX_STANDARD_INCLUDE_DIRS restructure above: without it,
# Clang's own mingw-target driver mode still auto-detects and searches
# whatever real MinGW-w64 GCC install exists on the build host (this
# project's own explicit -isystem flags don't suppress the *compiler's*
# separate implicit search).
target_compile_options(crt_cxx_build_flags INTERFACE
  $<$<COMPILE_LANGUAGE:CXX>:-nostdinc>
  $<$<COMPILE_LANGUAGE:CXX>:-nostdinc++>
  $<$<COMPILE_LANGUAGE:CXX>:${CRT_CXX_STANDARD_INCLUDE_FLAGS}>
  $<$<COMPILE_LANGUAGE:CXX>:-isystem${CMAKE_SOURCE_DIR}/include>
)
target_compile_options(crt_cxx_build_flags INTERFACE
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)
if(CRT_TARGET_OS STREQUAL "windows")
  target_compile_options(crt_cxx_build_flags INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
  )
  # _NO_CRT_STDIO_INLINE: the real Windows SDK's own ucrt/stdio.h is
  # reachable on the -isystem chain just above -- deliberately so, for
  # libc++'s own internal include_next needs -- but any C++ translation
  # unit that transitively reaches a *real* MSVC STL header (also on that
  # same chain, for the identical reason) can pull it in too, even when
  # nothing in this project's own code names it directly. Confirmed for
  # real (2026-08-23): libcrtgfx's own tests/skia_raster_smoke.cc's plain
  # `#include <stdio.h>` was a red herring -- `-E` preprocessing showed
  # some Skia header reaching <limits> -> the real MSVC <cwchar> -> the
  # real MSVC <cstdio> -> #include_next's own way into ucrt's real
  # stdio.h, which by default *defines* (not just declares) `printf` as
  # an inline wrapper -- confirmed by reading ucrt/stdio.h directly (line
  # ~948). That collided at link time with this project's own real
  # printf() in c.lib: `lld-link: error: duplicate symbol: printf`.
  # _NO_CRT_STDIO_INLINE is ucrt/stdio.h's own real, documented escape
  # hatch for exactly this situation (confirmed by reading the same
  # header: every one of its own inline function bodies is wrapped in
  # `#if defined _NO_CRT_STDIO_INLINE ; #else { ... } #endif`) -- defining
  # it makes ucrt/stdio.h emit plain declarations instead, so no inline
  # definition ever gets compiled into a client's own object file
  # regardless of which downstream C++ header happens to reach it. Applied
  # project-wide (not scoped to the one test that surfaced it) since any
  # future C++ code transitively reaching the same real-MSVC-STL chain
  # would hit the identical clash.
  target_compile_definitions(crt_cxx_build_flags INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:_NO_CRT_STDIO_INLINE>
  )
endif()

function(crt_configure_shared_runtime target_name)
  target_link_options(${target_name} PRIVATE
    -nostdlib
    -nodefaultlibs
  )
  if(CRT_TARGET_OS STREQUAL "macos")
    set_target_properties(${target_name} PROPERTIES
      BUILD_WITH_INSTALL_RPATH TRUE
      INSTALL_RPATH ""
    )
    target_link_libraries(${target_name} PRIVATE System)
  elseif(CRT_TARGET_OS STREQUAL "windows")
    target_link_options(${target_name} PRIVATE
      -fuse-ld=lld
      -Wl,/entry:crtDllMainCRTStartup
      -Wl,/OPT:REF
    )
    if(NOT target_name STREQUAL "c_shared")
      # MinGW auto-export can otherwise re-export libc.dll's imported
      # __emutls_get_address thunk from every consumer DLL. A later DLL
      # then sees both that accidental export and libc's canonical import,
      # defeating the one-runtime boundary (and often producing a duplicate
      # definition). Only libc.dll owns/exports these names.
      target_link_options(${target_name} PRIVATE
        -Wl,--exclude-symbols=__emutls_get_address
        -Wl,--exclude-symbols=__imp___emutls_get_address)
    endif()
    target_link_libraries(${target_name} PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
    if(TARGET crt1_pseudo_reloc)
      # dllcrt.c's crtDllMainCRTStartup() now calls _pei386_runtime_
      # relocator() on DLL_PROCESS_ATTACH (see that file's own comment);
      # the symbol itself lives in this OBJECT library, already linked
      # into every executable via CRT_STARTUP_OBJECTS (libc/CMakeLists.
      # txt) but never into a CMake-built shared target until now.
      # Confirmed for real: "lld-link: error: undefined symbol:
      # _pei386_runtime_relocator" building c_shared the first time
      # dllcrt.c's own call was added.
      target_link_libraries(${target_name} PRIVATE $<TARGET_OBJECTS:crt1_pseudo_reloc>)
    endif()
    if(TARGET crt1_dwarf_safety_net)
      # dllcrt.c's crtDllMainCRTStartup() also calls
      # _crt_install_dwarf_unwind_safety_net() on DLL_PROCESS_ATTACH now
      # (see that file's own comment and dwarf_unwind_safety_net.c's own
      # top comment) -- same reasoning and same wiring as
      # crt1_pseudo_reloc above.
      target_link_libraries(${target_name} PRIVATE $<TARGET_OBJECTS:crt1_dwarf_safety_net>)
    endif()
  elseif(CRT_TARGET_OS STREQUAL "linux")
    target_link_options(${target_name} PRIVATE
      -Wl,--gc-sections
    )
    # $ORIGIN RPATH: a real, confirmed bug (2026-09-13), found packaging
    # this exact .so into the 03-gfx-simple -> 04-gfx-media isolated
    # stage and rebuilding examples/gfx-gpu genuinely externally against
    # it for the first time. This library's own NEEDED entries (libc.so/
    # libm.so/libdl.so/libc++.so) carry no RPATH/RUNPATH of their own at
    # all (confirmed via `readelf -d`), so any consumer executable's own
    # RUNPATH -- which is NOT transitive, unlike the older, deprecated
    # RPATH -- never helps resolve *this* library's own dependencies,
    # only the consumer's own direct ones. Without this, ld.so falls
    # through to the ordinary system search for `libc++.so` specifically
    # and can land on an unrelated, incompatible same-named file already
    # on the host (confirmed for real: a real Ubuntu/llvm-18 host's own
    # `/lib/aarch64-linux-gnu/libc++.so`, itself an ABI linker script --
    # not a real ELF -- failing to even load: "file too short"). `$ORIGIN`
    # is the standard, portable fix for a self-contained shared-library
    # distribution: it resolves relative to *this .so's own* install
    # location at runtime, so it keeps working correctly wherever this
    # exact file is copied to (the in-tree build directory, or any
    # packaged distribution stage), matching every sibling CRT runtime
    # library (libc.so/libm.so/libdl.so/libc++.so/libc++abi.so.1/
    # libunwind.so) already living in the same directory at every one of
    # those locations. CMake passes the literal string through
    # unexpanded (it recognizes `$ORIGIN` specially, rather than treating
    # it as a CMake variable reference) -- confirmed via `readelf -d`
    # after this change.
    set_target_properties(${target_name} PROPERTIES
      BUILD_RPATH "$ORIGIN"
      INSTALL_RPATH "$ORIGIN"
    )
  endif()
endfunction()

# CRT_STARTUP_END_OBJECTS (crt1_ctors_end.o, Windows-only -- see libc/
# CMakeLists.txt's own comment and libc/src/arch/windows/common/
# ctors_begin.c's own comment for the full ".ctors"/".dtors" story) must be
# the LAST .ctors/.dtors contributor on an executable's whole link line.
# Every call site used to fold it straight into add_executable()'s own
# SOURCES list, after the real source file(s), expecting Ninja to honor
# that position. Confirmed for real (2026-08-23, chasing init_array_test's
# silent post-mingw32-unification failure -- its own constructor stopped
# running at all): inspecting the generated build.ninja link command for
# an affected executable shows CMake does NOT actually preserve that
# interleaving -- every $<TARGET_OBJECTS:...> source (crt1.o, ctors_begin.
# o, ..., ctors_end.o) gets grouped together and placed as one block
# *ahead of* the target's own directly-compiled source objects,
# regardless of where in the SOURCES list each was listed. That left
# ctors_end.o linked *before* the real source object contributing the
# actual constructor/destructor, defeating its whole purpose: its own
# ".ctors"/".dtors" slot (the walk's own end sentinel) landed adjacent to
# ctors_begin.o's, with the real function pointer sitting just outside
# the walked range, so it was silently never called (still a clean exit,
# no crash -- the test only caught this because it deliberately checks
# for its own required "ok" line rather than just a zero exit code).
#
# target_link_libraries() calls, unlike SOURCES-list entries, DO append in
# real call order onto the link line, after the target's own primary
# object files -- this project already relied on that same distinction
# for crt1_pseudo_reloc/crt1_dwarf_safety_net in
# crt_configure_shared_runtime() above. Call this as the last statement
# touching a given executable target (after every other target_link_
# libraries()/target_link_options() call for it) instead of listing
# CRT_STARTUP_END_OBJECTS in that executable's own add_executable()
# SOURCES.
function(crt_link_startup_end_objects target_name)
  if(CRT_STARTUP_END_OBJECTS)
    target_link_libraries(${target_name} PRIVATE ${CRT_STARTUP_END_OBJECTS})
  endif()
endfunction()

if(CRT_TARGET_ARCH STREQUAL "host")
  set(CRT_EFFECTIVE_ARCH_FOR_FLAGS "${CMAKE_SYSTEM_PROCESSOR}")
else()
  set(CRT_EFFECTIVE_ARCH_FOR_FLAGS "${CRT_TARGET_ARCH}")
endif()

# Match the installed wrappers: no __tls_get_addr/explicit ld.so dependency.
if(CRT_TARGET_OS STREQUAL "linux" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(x86_64|amd64|AMD64)$")
  target_compile_options(crt_build_flags INTERFACE
    $<$<COMPILE_LANGUAGE:C,CXX>:-mtls-dialect=gnu2>
  )
endif()

if(CRT_TARGET_OS STREQUAL "linux" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(arm64|ARM64|aarch64)$")
  target_compile_options(crt_build_flags INTERFACE
    $<$<COMPILE_LANGUAGE:C>:-mno-outline-atomics>
  )
endif()

if(CRT_TARGET_OS STREQUAL "windows" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(arm64|ARM64|aarch64)$")
  # Windows ARM64's ABI dedicates X18 as the platform register holding the
  # current thread's TEB pointer (NtCurrentTeb() == __getReg(18)); real
  # Windows system code always treats it as reserved. This build must too,
  # applied to every translation unit (not just the one that reads it),
  # since any function anywhere in the process that treats X18 as an
  # ordinary scratch register corrupts it for the rest of the program's
  # lifetime -- found the hard way while wiring up the memory-copy fork()'s
  # stack-bounds lookup (libc/src/arch/windows/aarch64/fork_memcopy.c),
  # which read garbage, differently-valued "TEB" addresses without this.
  target_compile_options(crt_build_flags INTERFACE -ffixed-x18)
endif()

if(CRT_USE_COMPILER_RT)
  set(CRT_COMPILER_RT_BUILTINS "")
  set(CRT_COMPILER_RT_BUILTINS_OVERRIDE "" CACHE FILEPATH
    "Explicit target compiler-rt builtins archive (for cross toolchains)")
  if(CRT_COMPILER_RT_BUILTINS_OVERRIDE)
    if(NOT EXISTS "${CRT_COMPILER_RT_BUILTINS_OVERRIDE}")
      message(FATAL_ERROR "Target compiler-rt archive is missing: ${CRT_COMPILER_RT_BUILTINS_OVERRIDE}")
    endif()
    set(CRT_COMPILER_RT_BUILTINS "${CRT_COMPILER_RT_BUILTINS_OVERRIDE}")
  elseif(CRT_TARGET_OS STREQUAL "windows")
    # `clang --print-libgcc-file-name` (the general-purpose probe used
    # below for macOS/Linux) is not target-aware here -- execute_process()
    # invokes the raw compiler binary directly, with no knowledge of
    # CMAKE_C_COMPILER_TARGET (that only affects CMake's own generated
    # compile *rules*, not an arbitrary execute_process() call) -- so on
    # Windows it queries clang's own bare default and prints back the
    # unresolved literal "libgcc.a", which EXISTS() correctly rejects.
    # Confirmed for real (2026-08-23): this made crt_compiler_rt_builtins
    # silently resolve to an empty INTERFACE library on every regular
    # (non tools/crt-cc-driven) Windows CMake build so far, invisible until
    # the first thing that actually needed a real compiler-rt builtins
    # symbol linked in -- Skia's own -femulated-tls-lowered thread_local
    # (SkStrikeCache::GlobalStrikeCache()) needing __emutls_get_address
    # (`ld.lld: error: undefined symbol: __emutls_get_address`). Mirrors
    # tools/crt-c++'s own already-proven-working candidate search instead
    # (its CRT_CXX_BUILDING_RUNTIME comment): prefer the real MinGW-target
    # archive, fall back to the MSVC-layout LLVM install's own archive --
    # both verified present under this exact toolchain via direct
    # `-print-resource-dir` inspection.
    execute_process(
      COMMAND "${CMAKE_C_COMPILER}" -print-resource-dir
      OUTPUT_VARIABLE CRT_COMPILER_RT_RESOURCE_DIR
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    # clang -print-resource-dir prints a native Windows, backslash-separated
    # path -- CMake's own string-literal syntax treats a bare backslash as
    # an escape introducer, so embedding this raw into a generated
    # install(FILES ...) call (below, via CRT_COMPILER_RT_BUILTINS) breaks
    # cmake_install.cmake's own parsing at *install* time, not configure
    # time: "Syntax error in cmake code ... when parsing string
    # C:\Program Files\LLVM\lib\clang\22/lib/windows/clang_rt.builtins-
    # x86_64.lib" -- confirmed for real (2026-08-23), the first time this
    # branch ever actually resolved a real path (every earlier Windows
    # configure hit the "not found" fallback instead, per this whole
    # block's own top comment, so this never had real data to break on
    # before). file(TO_CMAKE_PATH ...) normalizes to forward slashes, CMake's
    # own accepted form on every platform including Windows.
    file(TO_CMAKE_PATH "${CRT_COMPILER_RT_RESOURCE_DIR}" CRT_COMPILER_RT_RESOURCE_DIR)
    if(CRT_COMPILER_RT_RESOURCE_DIR)
      # CRT_WINDOWS_COMPILER_TARGET (set earlier, top of this file) is
      # already the correct, normalized "x86_64"/"aarch64" form these
      # candidate paths need -- CRT_EFFECTIVE_ARCH_FOR_FLAGS (computed
      # below, from raw CMAKE_SYSTEM_PROCESSOR) is not: it's "AMD64" on
      # this exact host, which doesn't match either real archive name.
      string(REGEX REPLACE "-w64-mingw32$" "" CRT_COMPILER_RT_ARCH "${CRT_WINDOWS_COMPILER_TARGET}")
      foreach(CRT_COMPILER_RT_CANDIDATE
              "${CRT_COMPILER_RT_RESOURCE_DIR}/lib/${CRT_COMPILER_RT_ARCH}-w64-windows-gnu/libclang_rt.builtins.a"
              "${CRT_COMPILER_RT_RESOURCE_DIR}/lib/windows/clang_rt.builtins-${CRT_COMPILER_RT_ARCH}.lib")
        if(NOT CRT_COMPILER_RT_BUILTINS AND EXISTS "${CRT_COMPILER_RT_CANDIDATE}")
          set(CRT_COMPILER_RT_BUILTINS "${CRT_COMPILER_RT_CANDIDATE}")
        endif()
      endforeach()
    endif()
  else()
    set(CRT_COMPILER_RT_QUERY_FLAGS)
    if(CRT_TARGET_OS STREQUAL "linux")
      # Clang otherwise reports GCC's libgcc.a on distro installations.
      # That is not compiler-rt and cannot be labeled/redistributed as such.
      list(APPEND CRT_COMPILER_RT_QUERY_FLAGS "--rtlib=compiler-rt")
    endif()
    if(CMAKE_C_COMPILER_TARGET)
      list(APPEND CRT_COMPILER_RT_QUERY_FLAGS
        "--target=${CMAKE_C_COMPILER_TARGET}")
    endif()
    execute_process(
      COMMAND "${CMAKE_C_COMPILER}" ${CRT_COMPILER_RT_QUERY_FLAGS} --print-libgcc-file-name
      OUTPUT_VARIABLE CRT_COMPILER_RT_BUILTINS
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
  endif()
  if(CRT_COMPILER_RT_BUILTINS AND EXISTS "${CRT_COMPILER_RT_BUILTINS}")
    if(CRT_TARGET_OS STREQUAL "windows")
      # libc owns the one process-wide emulated-TLS runtime.  Leaving
      # compiler-rt's emutls.c.obj in the general builtins archive lets a
      # consumer DLL acquire a private copy whenever archive ordering puts
      # the builtins before libc.dll's import library.  COFF weak coalescing
      # cannot merge their state.  Publish/use a project-owned filtered copy
      # while retaining every other compiler helper from the vendor archive.
      set(CRT_COMPILER_RT_BUILTINS_SOURCE "${CRT_COMPILER_RT_BUILTINS}")
      set(CRT_COMPILER_RT_FILTER_DIR "${CMAKE_BINARY_DIR}/compiler-rt")
      set(CRT_COMPILER_RT_FILTERED "${CRT_COMPILER_RT_FILTER_DIR}/libclang_rt.builtins.a")
      # eprintf.c.obj is the same kind of problem: it is a GCC-compatibility
      # helper whose object also defines an inline-UCRT `fprintf` and
      # `__local_stdio_printf_options`, which resolves a consumer's `fprintf`
      # ahead of libc.dll's import library (builtins precede it on the link
      # line) and drags `__acrt_iob_func`/`__stdio_common_vfprintf` in.  No
      # builtin helper needs it.
      include(cmake/filter_windows_builtins.cmake)
      crt_filter_windows_builtins("${CRT_COMPILER_RT_BUILTINS_SOURCE}" "${CRT_COMPILER_RT_FILTERED}" "${CMAKE_AR}")
      set(CRT_COMPILER_RT_BUILTINS "${CRT_COMPILER_RT_FILTERED}")
      message(STATUS "compiler-rt builtins (without emutls/eprintf): ${CRT_COMPILER_RT_BUILTINS}")
    else()
      message(STATUS "compiler-rt builtins: ${CRT_COMPILER_RT_BUILTINS}")
    endif()
    add_library(crt_compiler_rt_builtins INTERFACE)
    target_link_libraries(crt_compiler_rt_builtins INTERFACE "${CRT_COMPILER_RT_BUILTINS}")
    if(CRT_TARGET_OS STREQUAL "linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
      # Linux/aarch64 (2026-10-20): the distro compiler-rt archive's
      # outline-atomics member (aarch64.c.o) is built with the stack
      # protector and references __stack_chk_fail.  The builtins trail the
      # link line, after libc.a has been scanned, so nothing in the CRT
      # satisfies it and ld falls through to the host libc.so.6 (reachable
      # when libva.so is linked) -- "DSO missing from command line".
      # Forcing the symbol undefined up front makes libc.a (or c_shared
      # itself) supply it the first time the archive is scanned.  x86_64 has
      # no such member, so it never needed this.
      target_link_options(crt_compiler_rt_builtins INTERFACE "-Wl,-u,__stack_chk_fail")
    endif()
    install(FILES "${CRT_COMPILER_RT_BUILTINS}" DESTINATION lib RENAME libclang_rt.builtins.a COMPONENT crt-c)
  else()
    message(STATUS "compiler-rt builtins not found by ${CMAKE_C_COMPILER}")
    if(CRT_TARGET_OS STREQUAL "linux" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(aarch64|arm64|ARM64)$")
      # Linux/aarch64 long double is IEEE binary128 in software: printf/gdtoa need compiler-rt's
      # __multf3/__netf2/__extenddftf2 family, and nothing else in the CRT provides them.  Without the
      # archive the configure used to succeed and the failure surfaced hundreds of lines later as
      # undefined references while linking shell/sh (a CI leg installed LLVM with
      # --no-install-recommends, which skips the compiler-rt package).  x86_64 uses the x87 format
      # natively and never needed it.
      set(CRT_COMPILER_RT_MISSING_ADVICE
        "Linux/aarch64 needs the compiler-rt builtins archive (libclang_rt.builtins-aarch64.a) for "
        "128-bit long double helpers such as __multf3 and __netf2. Install the compiler-rt package of "
        "the selected LLVM (Debian/Ubuntu: libclang-rt-<N>-dev, which --no-install-recommends skips) or "
        "pass -DCRT_COMPILER_RT_BUILTINS_OVERRIDE=<path to the archive>. The compiler printed: "
        "'${CRT_COMPILER_RT_BUILTINS}' for '${CMAKE_C_COMPILER} --rtlib=compiler-rt --print-libgcc-file-name'.")
      if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        # A native build cannot link without it: fail at configure time with the remedy.
        message(FATAL_ERROR ${CRT_COMPILER_RT_MISSING_ADVICE})
      else()
        # An x86_64-host cross configuration may legitimately only be configured; the archive is
        # still required to link, so say so without blocking the configure.
        message(WARNING ${CRT_COMPILER_RT_MISSING_ADVICE})
      endif()
    endif()
    add_library(crt_compiler_rt_builtins INTERFACE)
  endif()
else()
  add_library(crt_compiler_rt_builtins INTERFACE)
endif()

if(CRT_TARGET_OS STREQUAL "windows")
  if(CRT_TARGET_ARCH STREQUAL "host")
    set(CRT_WINDOWS_SDK_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
  else()
    set(CRT_WINDOWS_SDK_ARCH "${CRT_TARGET_ARCH}")
  endif()

  if(CRT_WINDOWS_SDK_ARCH MATCHES "^(x86_64|AMD64|x64)$")
    set(CRT_WINDOWS_SDK_LIB_ARCH "x64")
  elseif(CRT_WINDOWS_SDK_ARCH MATCHES "^(arm64|ARM64|aarch64)$")
    set(CRT_WINDOWS_SDK_LIB_ARCH "arm64")
  else()
    set(CRT_WINDOWS_SDK_LIB_ARCH "${CRT_WINDOWS_SDK_ARCH}")
  endif()

  set(CRT_WINDOWS_SDK_LIB_CANDIDATES)
  foreach(CRT_WINDOWS_KITS_ROOT
      "$ENV{WindowsSdkDir}"
      "$ENV{ProgramFiles\(x86\)}/Windows Kits/10"
      "$ENV{ProgramFiles}/Windows Kits/10")
    if(CRT_WINDOWS_KITS_ROOT)
      file(GLOB CRT_WINDOWS_SDK_UM_DIRS
        LIST_DIRECTORIES true
        "${CRT_WINDOWS_KITS_ROOT}/Lib/*/um/${CRT_WINDOWS_SDK_LIB_ARCH}")
      list(APPEND CRT_WINDOWS_SDK_LIB_CANDIDATES ${CRT_WINDOWS_SDK_UM_DIRS})
    endif()
  endforeach()
  list(REMOVE_DUPLICATES CRT_WINDOWS_SDK_LIB_CANDIDATES)
  list(SORT CRT_WINDOWS_SDK_LIB_CANDIDATES COMPARE NATURAL ORDER DESCENDING)
  # CRT_MINGW_W64_HEADERS_INCLUDE_ROOT (2026-09-04, the Windows/D3D12
  # Ganesh vertical slice): window_win32.c's own D3D11 code (and every
  # other Windows host adapter in this project) has always hand-declared
  # what it needs specifically to avoid ever depending on real header
  # trees at all, but Skia's own public Ganesh D3D header (include/gpu/
  # ganesh/d3d/GrD3DTypes.h) unconditionally `#include <d3d12.h>`/
  # `<dxgi1_4.h>` -- a real, forced exception (see docs/
  # libcrtgfx_api_policy.md's own "third-party source being ported"
  # Non-Goals clause), not something this project's own code can hand-
  # declare around the way window_win32.c/gpu_win32.c otherwise do.
  #
  # This deliberately does NOT point at the raw Microsoft Windows SDK's
  # own Include/*/um tree (an earlier real attempt this same slice made,
  # since reverted) -- confirmed for real (2026-09-03/04) that raw SDK
  # d3d12.h assumes a full real MSVC compile environment (MSVC-only
  # architecture macros, MSVC-only atomic/fence compiler intrinsics in
  # winnt.h) this project's mingw-target clang cannot satisfy. Instead
  # this points at mingw-w64's own real, complete, clang/gcc-native
  # header set (tools/fetch_mingw_w64_headers.py, wired below as the
  # crtgfx-mingw-w64-headers-fetch target) -- the standard, well-
  # precedented fix every other mingw-target D3D/DirectX project uses
  # for this exact class of problem. Empty (not FATAL_ERROR) on any
  # non-Windows host, or before the fetch target has run -- mirrors
  # CRT_WINDOWS_KERNEL32_LIB's own "warn, let the caller degrade"
  # precedent just below, not a hard requirement for hosts that never
  # build CRTGFX_ENABLE_SKIA with D3D12 in the first place.
  set(CRT_MINGW_W64_HEADERS_DIR "${CMAKE_BINARY_DIR}/mingw-w64-headers")
  set(CRT_MINGW_W64_HEADERS_INCLUDE_ROOT "${CRT_MINGW_W64_HEADERS_DIR}/mingw-w64-headers/include")

  find_file(CRT_WINDOWS_KERNEL32_LIB
    NAMES kernel32.lib
    PATHS ${CRT_WINDOWS_SDK_LIB_CANDIDATES}
    NO_DEFAULT_PATH
  )
  find_file(CRT_WINDOWS_SYNCHRONIZATION_LIB
    NAMES synchronization.lib
    PATHS ${CRT_WINDOWS_SDK_LIB_CANDIDATES}
    NO_DEFAULT_PATH
  )
  if(CRT_WINDOWS_KERNEL32_LIB)
    message(STATUS "Windows kernel32 import library: ${CRT_WINDOWS_KERNEL32_LIB}")
  else()
    message(WARNING "kernel32.lib was not found. Use a Visual Studio Developer shell or set CRT_WINDOWS_KERNEL32_LIB.")
    set(CRT_WINDOWS_KERNEL32_LIB kernel32.lib CACHE FILEPATH "Windows kernel32 import library")
  endif()

  if(CRT_WINDOWS_SYNCHRONIZATION_LIB)
    message(STATUS "Windows synchronization import library: ${CRT_WINDOWS_SYNCHRONIZATION_LIB}")
  else()
    message(WARNING "synchronization.lib was not found. Use a Visual Studio Developer shell or set CRT_WINDOWS_SYNCHRONIZATION_LIB.")
    set(CRT_WINDOWS_SYNCHRONIZATION_LIB synchronization.lib CACHE FILEPATH "Windows synchronization import library")
  endif()

  set(CRT_WINDOWS_SYSTEM_LIBS
    "${CRT_WINDOWS_KERNEL32_LIB}"
    "${CRT_WINDOWS_SYNCHRONIZATION_LIB}"
  )
endif()

# add_crt_test()/add_crt_cxx_test(): shared test-binary helpers, defined
# here at root scope (not inside libc/tests/CMakeLists.txt or
# libstdc++/tests/CMakeLists.txt) because both of those are separate
# add_subdirectory() trees -- a function defined in one is not visible
# to a sibling tree, only to root scope and whatever root processes
# afterward. Every unqualified variable a function body reads (
# CRT_STARTUP_OBJECTS, CRT_WINDOWS_SYSTEM_LIBS, ...) is looked up
# against the *calling* directory's scope at call time, not the
# definition site, so it is safe for these to be defined here and
# called later from libc/tests and libstdc++/tests once
# add_subdirectory(libc) has set CRT_STARTUP_OBJECTS via PARENT_SCOPE.
function(add_crt_test test_name source_file)
  set(CRT_TEST_EXTRA_SOURCES "")
  if(CRT_TARGET_OS STREQUAL "windows" AND CRT_EFFECTIVE_ARCH_FOR_FLAGS MATCHES "^(arm64|ARM64|aarch64|x86_64|AMD64|x64)$")
    # The ctest suite exercises fork() directly (fork_test, fork_signal_test,
    # fork_runtime_reset_test, ...) and needs the startup self-relaunch that
    # memory-copy fork() depends on -- opt in for every test binary rather
    # than auditing which ones call fork() transitively. See that file's own
    # top comment for why this is opt-in rather than linked into every
    # Windows binary.
    set(CRT_TEST_EXTRA_SOURCES "${CMAKE_SOURCE_DIR}/libc/src/arch/windows/common/fork_capable_relaunch.c")
  endif()
  # CRT_STARTUP_END_OBJECTS deliberately not listed here -- see
  # crt_link_startup_end_objects()'s own comment further up this file
  # and this function's own final target_link_libraries() call below.
  add_executable(${test_name}
    ${CRT_STARTUP_OBJECTS}
    ${source_file}
    ${CRT_TEST_EXTRA_SOURCES}
  )
  target_link_libraries(${test_name} PRIVATE crt_build_flags c)
  target_include_directories(${test_name} PRIVATE
    "${CMAKE_SOURCE_DIR}/libc/include"
  )
  if(ARGN)
    target_link_libraries(${test_name} PRIVATE ${ARGN})
  endif()
  target_link_libraries(${test_name} PRIVATE crt_compiler_rt_builtins)
  target_link_options(${test_name} PRIVATE
    -nostdlib
    -nostartfiles
    -nodefaultlibs
  )
  if(CRT_TARGET_OS STREQUAL "macos")
    target_link_options(${test_name} PRIVATE
      -Wl,-e,_start
      -Wl,-dead_strip
    )
    target_link_libraries(${test_name} PRIVATE System)
  elseif(CRT_TARGET_OS STREQUAL "linux")
    # LLD, the project's primary linker (tools/crt-c++ already links with it): GNU ld.bfd
    # leaves an empty-but-present .rela.plt holding one R_X86_64_NONE entry in a PIE that
    # has a PT_TLS segment, which the dynamic loader then rejects at startup
    # ("unexpected PLT reloc type 0x00") -- found by pthread_native_tls_test.
    target_link_options(${test_name} PRIVATE
      -fuse-ld=lld
      -Wl,-e,_start
      -Wl,--gc-sections
    )
  elseif(CRT_TARGET_OS STREQUAL "windows")
    target_link_options(${test_name} PRIVATE
      -Wl,/entry:mainCRTStartup
      -Wl,/subsystem:console
      -Wl,/OPT:REF
    )
    target_link_libraries(${test_name} PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
  endif()
  crt_link_startup_end_objects(${test_name})
  add_dependencies(${test_name} c crt1)
  add_test(NAME ${test_name}_runs COMMAND ${test_name})
  set_tests_properties(${test_name}_runs PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS ${test_name}_runs)
endfunction()

function(add_crt_cxx_test test_name source_file)
  # CRT_STARTUP_END_OBJECTS deliberately not listed here -- see
  # crt_link_startup_end_objects()'s own comment further up this file
  # and this function's own final target_link_libraries() call below.
  add_executable(${test_name}
    ${CRT_STARTUP_OBJECTS}
    ${source_file}
  )
  target_link_libraries(${test_name} PRIVATE crt_cxx_build_flags cxx c)
  target_include_directories(${test_name} PRIVATE
    "${CMAKE_SOURCE_DIR}/libc/include"
  )
  target_link_libraries(${test_name} PRIVATE crt_compiler_rt_builtins)
  target_link_options(${test_name} PRIVATE
    -nostdlib
    -nostartfiles
    -nodefaultlibs
  )
  if(CRT_TARGET_OS STREQUAL "macos")
    target_link_options(${test_name} PRIVATE
      -Wl,-e,_start
      -Wl,-dead_strip
    )
    target_link_libraries(${test_name} PRIVATE System)
  elseif(CRT_TARGET_OS STREQUAL "linux")
    target_link_options(${test_name} PRIVATE
      -Wl,-e,_start
      -Wl,--gc-sections
    )
  elseif(CRT_TARGET_OS STREQUAL "windows")
    target_link_options(${test_name} PRIVATE
      -Wl,/entry:mainCRTStartup
      -Wl,/subsystem:console
      -Wl,/OPT:REF
    )
    target_link_libraries(${test_name} PRIVATE ${CRT_WINDOWS_SYSTEM_LIBS})
  endif()
  crt_link_startup_end_objects(${test_name})
  add_dependencies(${test_name} cxx c crt1)
  add_test(NAME ${test_name}_runs COMMAND ${test_name})
  set_tests_properties(${test_name}_runs PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  )
  set_property(GLOBAL APPEND PROPERTY CRT_REGISTERED_TESTS ${test_name}_runs)
endfunction()

if(Python3_Interpreter_FOUND)
  # Input-hash cache of the stage steps (tools/crt_stage_cache.py, inputs in tools/stage_cache.json): a step is skipped
  # when the sources it depends on (its stage and every stage before it), the configuration keys below and its command
  # line are unchanged since its last successful run. CRT_STAGE_CACHE=off disables skipping; the
  # crt-stage-cache-reset target clears the recorded state.
  set(CRT_STAGE_CACHE_DIR "${CMAKE_BINARY_DIR}/stage-cache")
  set(CRT_STAGE_CACHE_KEYS
    --key "compiler=${CMAKE_C_COMPILER_ID}-${CMAKE_C_COMPILER_VERSION}"
    --key "target=${CRT_TARGET_OS}-${CRT_EFFECTIVE_ARCH_FOR_FLAGS}"
    --key "build_type=${CMAKE_BUILD_TYPE}"
    --key "release_tag=${CRT_RELEASE_TAG}"
    --key "download_tag=${CRT_EFFECTIVE_DOWNLOAD_TAG}"
    --key "imported_libcxx=${CRT_USE_IMPORTED_LIBCXX}"
    --key "skia=${CRTGFX_ENABLE_SKIA}"
    --key "ffmpeg=${CRTMEDIA_ENABLE_FFMPEG}"
    --key "curl=${CRTMEDIA_ENABLE_CURL}"
    --key "lvgl=${CRTUI_ENABLE_LVGL}"
    --key "debug_malloc=${CRT_ENABLE_DEBUG_MALLOC}")
  # crt_add_cached_stage_target(<target> NAME <step> STAGE <stage> [OUTPUTS <paths>] [DEPENDS <targets>]
  #                             COMMAND <cmd> [++ <cmd> ...])     ("++" runs the commands in sequence)
  function(crt_add_cached_stage_target target)
    cmake_parse_arguments(ARG "" "NAME;STAGE" "OUTPUTS;INPUTS;AFTER;DEPENDS;COMMAND" ${ARGN})
    set(crt_cache_outputs)
    if(target MATCHES "^crt-stage-[0-9]+-source$")
      list(GET ARG_OUTPUTS 0 crt_cache_recipe)
      get_filename_component(crt_cache_stage_id "${crt_cache_recipe}" NAME_WE)
      list(APPEND ARG_OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/crt-${CRT_RELEASE_TAG}-${CRT_TARGET_OS}-${crt_cache_stage_id}-source.tar.xz")
    elseif(target MATCHES "-dist$" AND ARG_OUTPUTS)
      list(GET ARG_OUTPUTS 0 crt_cache_sdk)
      get_filename_component(crt_cache_stage_id "${crt_cache_sdk}" NAME)
      string(TOLOWER "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" crt_cache_arch)
      if(crt_cache_arch MATCHES "^(amd64|x64)$")
        set(crt_cache_arch x86_64)
      elseif(crt_cache_arch STREQUAL "arm64")
        set(crt_cache_arch aarch64)
      endif()
      set(crt_cache_archive_ext tar.xz)
      if(CRT_TARGET_OS STREQUAL "windows")
        set(crt_cache_archive_ext zip)
      endif()
      list(APPEND ARG_OUTPUTS "${CRT_DIST_ROOT}/crt-${CRT_RELEASE_TAG}-${CRT_TARGET_OS}-${crt_cache_arch}-${crt_cache_stage_id}.${crt_cache_archive_ext}")
    endif()
    foreach(crt_cache_output IN LISTS ARG_OUTPUTS)
      list(APPEND crt_cache_outputs --output "${crt_cache_output}")
    endforeach()
    set(crt_cache_inputs)
    foreach(crt_cache_input IN LISTS ARG_INPUTS)
      list(APPEND crt_cache_inputs --input "${crt_cache_input}")
    endforeach()
    foreach(crt_cache_dependency IN LISTS ARG_DEPENDS)
      if(TARGET "${crt_cache_dependency}")
        get_target_property(crt_cache_type "${crt_cache_dependency}" TYPE)
        if(crt_cache_type MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|MODULE_LIBRARY)$")
          list(APPEND crt_cache_inputs --input "$<TARGET_FILE:${crt_cache_dependency}>")
        endif()
      endif()
    endforeach()
    foreach(crt_cache_upstream IN LISTS ARG_AFTER)
      list(APPEND crt_cache_inputs --after "${crt_cache_upstream}")
    endforeach()
    foreach(crt_cache_tool IN ITEMS "${CMAKE_C_COMPILER}" "${CMAKE_CXX_COMPILER}"
                                    "${CMAKE_AR}" "${CMAKE_RANLIB}" "${Python3_EXECUTABLE}")
      if(NOT crt_cache_tool STREQUAL "")
        list(APPEND crt_cache_inputs --input "${crt_cache_tool}")
      endif()
    endforeach()
    add_custom_target(${target}
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/crt_stage_cache.py" run
        --root "${CMAKE_SOURCE_DIR}" --state-dir "${CRT_STAGE_CACHE_DIR}"
        --name "${ARG_NAME}" --stage "${ARG_STAGE}" ${CRT_STAGE_CACHE_KEYS} ${crt_cache_outputs}
        --config-file "${CMAKE_BINARY_DIR}/CMakeCache.txt" ${crt_cache_inputs}
        -- ${ARG_COMMAND}
      DEPENDS ${ARG_DEPENDS}
      VERBATIM
      USES_TERMINAL)
  endfunction()
  add_custom_target(crt-stage-cache-reset
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CRT_STAGE_CACHE_DIR}"
    COMMENT "Clearing the stage cache (${CRT_STAGE_CACHE_DIR})"
    VERBATIM)
endif()

add_subdirectory(libc)
add_subdirectory(libm)
add_subdirectory(libdl)
add_subdirectory(libstdc++)
add_subdirectory(shell)
add_subdirectory(libcrtgfx)
add_subdirectory(libcrtmedia)
add_subdirectory(libcrtui)
add_subdirectory(libcrtweb)

# Hoisted ahead of add_subdirectory(libc/tests)/add_subdirectory(
# libstdc++/tests) below, out of the if(Python3_Interpreter_FOUND) block
# further down that otherwise defines it (that block also defines the
# real "rootfs" custom target itself, which genuinely does need targets
# add_subdirectory(shell) just defined above -- only the plain path
# *variable* needs to exist this early, not the target). libc/tests/
# CMakeLists.txt's mksh-interpreter tests (mksh_subshell_status_test.c,
# mksh_shell_smoke_test.c) reference ${CRT_ROOTFS} directly in their own
# set_tests_properties(... ENVIRONMENT ...) calls -- on a from-scratch
# configure (a genuinely fresh clone, not a tree with a CRT_ROOTFS value
# already sitting in CMakeCache.txt from any earlier configure),
# add_subdirectory(tests) used to run before this variable was ever set
# at all, so those tests' own ENVIRONMENT baked in a literal empty
# "CRT_ROOTFS=" and every case failed outright with posix_spawn() ENOENT
# trying to resolve /bin/sh with no rootfs to resolve it against.
# Reproduced directly from a genuine fresh clone (this exact failure is
# also what broke CI, which always starts from a clean checkout) -- a
# locally re-used out/ directory never surfaced it, since CRT_ROOTFS was
# already cached from a much earlier configure. Splitting the former
# tests/ into libc/tests and libstdc++/tests (each its own
# add_subdirectory() tree, physically nested under the library it tests)
# keeps this exact ordering guarantee -- both are still processed here,
# at the same point in this file, not from within libc/CMakeLists.txt or
# libstdc++/CMakeLists.txt themselves (those run earlier, at
# add_subdirectory(libc)/add_subdirectory(libstdc++) above, before
# CRT_ROOTFS below is set).
if(Python3_Interpreter_FOUND)
  set(CRT_ROOTFS "${CMAKE_BINARY_DIR}/rootfs" CACHE PATH "Android-like runtime root filesystem")
endif()

add_subdirectory(libc/tests)
add_subdirectory(libstdc++/tests)

install(DIRECTORY include/ DESTINATION include COMPONENT crt-c)
if(CRT_TARGET_OS STREQUAL "windows")
  # The first source-built make links through the lightweight sysroot before
  # create_dist.py runs. Its wrapper needs the same UTF-8 manifest already
  # installed here, not only in the eventual packaged SDK.
  install(FILES "${CMAKE_SOURCE_DIR}/tools/crt-windows-utf8.manifest"
    DESTINATION share/crt/windows RENAME utf8.manifest COMPONENT crt-c)
endif()

add_custom_target(sysroot
  COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}" --prefix "${CRT_SYSROOT}" --component crt-c
  DEPENDS c c_shared m m_shared dl dl_shared crt1 crt_shell_artifacts
  COMMENT "Installing the C runtime stage into ${CRT_SYSROOT}"
)
if(CRT_TARGET_OS STREQUAL "macos")
  # Match create_dist.py: install-time ranlib timestamps must not change the
  # predecessor fingerprint between lightweight and packaged SDK refreshes.
  set(CRT_MACOS_SYSROOT_ARCHIVES
    "${CRT_SYSROOT}/lib/libc.a" "${CRT_SYSROOT}/lib/libm.a" "${CRT_SYSROOT}/lib/libdl.a")
  if(CRT_USE_COMPILER_RT AND CRT_COMPILER_RT_BUILTINS AND EXISTS "${CRT_COMPILER_RT_BUILTINS}")
    list(APPEND CRT_MACOS_SYSROOT_ARCHIVES "${CRT_SYSROOT}/lib/libclang_rt.builtins.a")
  endif()
  add_custom_command(TARGET sysroot POST_BUILD
    COMMAND "${CMAKE_RANLIB}" -D ${CRT_MACOS_SYSROOT_ARCHIVES}
    VERBATIM)
endif()
if(TARGET crtbegin_so)
  # The install component ships crtbegin_so.o (Linux per-DSO __dso_handle).
  add_dependencies(sysroot crtbegin_so)
endif()
if(TARGET crt-libcxx-configure)
  add_dependencies(crt-libcxx-configure sysroot)
endif()
if(TARGET crtgfx-skia-configure)
  add_dependencies(crtgfx-skia-configure sysroot)
endif()
if(TARGET crtgfx-skia-build)
  add_dependencies(crtgfx-skia-build sysroot)
  if(CRT_USE_IMPORTED_LIBCXX)
    add_dependencies(crtgfx-skia-build crt-libcxx-sysroot)
  endif()
endif()
if(TARGET crtgfx_skia_objects AND TARGET crt-libcxx-sysroot AND
   CRT_USE_IMPORTED_LIBCXX)
  # The former monolithic `crtgfx` target made this edge cyclic because
  # `sysroot` also depended on that same target. Since the staged-distribution
  # split, `sysroot` installs only crt-c and has no crtgfx dependency. Keep the
  # real imported-libc++ prerequisite in the graph so a Skia-enabled build no
  # longer relies on a hand-staged include/c++/v1 directory.
  add_dependencies(crtgfx_skia_objects crt-libcxx-sysroot)
endif()

if(Python3_Interpreter_FOUND)
  # CRT_ROOTFS itself is now set earlier, right after add_subdirectory(shell)
  # above -- see that block's own comment for why. Everything below here
  # still needs this same if(Python3_Interpreter_FOUND) guard.
  # `crt_mksh_rootfs_*_runs` (shell/CMakeLists.txt) are Windows-only ctest
  # entries that exec against this real, on-disk rootfs (not the small
  # self-contained fixtures other tests build). This target has no OUTPUT, so
  # ninja/CMake cannot tell on its own whether it is stale; without ALL, a
  # plain `cmake --build` never regenerates it, and those tests silently run
  # against whatever rootfs happens to already be on disk (or none at all).
  # Windows is the only host where any ctest entry depends on it, so only
  # Windows needs it to build automatically as part of the default target.
  if(CRT_TARGET_OS STREQUAL "windows")
    set(CRT_ROOTFS_ALL_KEYWORD ALL)
  else()
    set(CRT_ROOTFS_ALL_KEYWORD)
  endif()
  add_custom_target(rootfs ${CRT_ROOTFS_ALL_KEYWORD}
    COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
      "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_rootfs.py"
      --dest "${CRT_ROOTFS}"
      --target-os "${CRT_TARGET_OS}"
      --shell "$<TARGET_FILE:crt_tiny_sh>"
      --mksh "$<TARGET_FILE:crt_mksh>"
      --mkshrc "${CMAKE_SOURCE_DIR}/shell/mksh/mkshrc"
      --toybox "$<TARGET_FILE:crt_toybox>"
      --awk "$<TARGET_FILE:crt_awk>"
      --runtime-library "$<TARGET_FILE:c_shared>"
      --runtime-library "$<TARGET_FILE:m_shared>"
      --runtime-library "$<TARGET_FILE:dl_shared>"
    DEPENDS sysroot crt_shell_artifacts
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Creating Android-like CRT rootfs at ${CRT_ROOTFS}"
    USES_TERMINAL
  )
  if(CRT_TARGET_OS STREQUAL "windows" AND TARGET crt-libcxx-configure)
    # Windows only, and only the other direction from the
    # CRT_USE_IMPORTED_LIBCXX=ON case just above (mutually exclusive, to
    # avoid a real dependency cycle: rootfs -> crt-libcxx-sysroot ->
    # crt-cxx-build -> crt-libcxx-configure -> rootfs). Before a
    # successfully staged libc++ is actually in use, crt-libcxx-configure/
    # -build themselves need the rootfs to already exist first --
    # tools/crt-libcxx-build.py launches tools/crt-cc/tools/crt-c++
    # through the *rootfs*'s mksh.exe (see that script's own
    # common_cmake_args() comment for why: the sysroot's own separate
    # mksh.exe copy has no toybox alongside it, so it cannot resolve
    # "printf" and every compile fails outright).
    add_dependencies(crt-libcxx-configure rootfs)
    if(TARGET crt-cxx-build)
      add_dependencies(crt-cxx-build rootfs)
    endif()
  endif()
  if(CRT_TARGET_OS STREQUAL "windows" AND TARGET crtgfx-skia-build)
    # tools/build_skia.py's own --rootfs argument (libcrtgfx/CMakeLists.
    # txt's own CRTGFX_SKIA_BUILD_ARGS) needs the rootfs's mksh.exe to
    # exist -- same reasoning as crt-libcxx-configure/-build just above:
    # GN's own gcc_like toolchain invokes crt-cc.cmd/crt-c++.cmd, which
    # need CRT_MKSH_EXE pointed at a real, already-built mksh.exe.
    add_dependencies(crtgfx-skia-build rootfs)
    if(TARGET crtgfx-skia-configure)
      add_dependencies(crtgfx-skia-configure rootfs)
    endif()
  endif()

  # CRT_BUILD_PRESET_NAME feeds tools/crt-port-build.py's own --preset flag,
  # which that script uses to independently *reconstruct*
  # `root / "out" / preset` on its own (see its own main(), build_dir =
  # (root / "out" / args.preset).resolve()) rather than being told
  # CMAKE_BINARY_DIR directly. A plain get_filename_component(... NAME)
  # (the basename only) worked for every real CMakePresets.json entry --
  # out/<preset-name> is always exactly one path component deep there --
  # but silently breaks for any build directory nested two or more levels
  # under out/, which never happened before a shadow/dedicated build
  # directory (tools/test_crtgfx_wayland_smoke.py's own
  # ${CMAKE_BINARY_DIR}/crtgfx-wayland-smoke, first introduced 2026-08-24)
  # combined a nested directory with a real port-build-*/port-test-*
  # target for the first time: confirmed for real, out/linux-host-ninja-
  # debug/crtgfx-wayland-smoke's own CRT_BUILD_PRESET_NAME came out as just
  # "crtgfx-wayland-smoke", so crt-port-build.py's own build_dir
  # reconstruction silently dropped the "linux-host-ninja-debug/" prefix
  # and looked for already-fetched port sources in the wrong directory
  # entirely ("source not found: .../out/crtgfx-wayland-smoke/port-tests/
  # src/..." instead of the real .../out/linux-host-ninja-debug/crtgfx-
  # wayland-smoke/port-tests/src/...", where port-fetch-<name>'s own,
  # separate CRT_PORT_SOURCE_ROOT-based invocation of tools/fetch_ports.py
  # -- which takes an explicit --dest path, not a --preset name -- had
  # already put it). Fixed generally: compute the real relative path from
  # ${CMAKE_SOURCE_DIR}/out to CMAKE_BINARY_DIR instead of just the
  # basename, so crt-port-build.py's own root/"out"/preset join lands back
  # on the exact same directory this configure is actually running in, at
  # any nesting depth. Falls back to the old basename-only behavior if
  # CMAKE_BINARY_DIR somehow isn't under ${CMAKE_SOURCE_DIR}/out at all
  # (not a real CMakePresets.json shape, but kept as a defensive fallback
  # rather than a hard error).
  string(FIND "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/out/" CRT_BUILD_PRESET_OUT_PREFIX_POS)
  if(CRT_BUILD_PRESET_OUT_PREFIX_POS EQUAL 0)
    file(RELATIVE_PATH CRT_BUILD_PRESET_NAME "${CMAKE_SOURCE_DIR}/out" "${CMAKE_BINARY_DIR}")
  else()
    get_filename_component(CRT_BUILD_PRESET_NAME "${CMAKE_BINARY_DIR}" NAME)
  endif()
  set(CRT_PORT_TEST_ROOT "${CMAKE_BINARY_DIR}/port-tests")
  set(CRT_PORT_SOURCE_ROOT "${CRT_PORT_TEST_ROOT}/src")
  set(CRT_PORT_DOWNLOAD_ROOT "${CRT_PORT_TEST_ROOT}/downloads")
  set(CRT_PORT_RECIPE_ROOT "${CMAKE_SOURCE_DIR}/porting/recipes")
  file(GLOB CRT_PORT_RECIPE_FILES CONFIGURE_DEPENDS "${CRT_PORT_RECIPE_ROOT}/*.json")

  add_custom_target(port-list
    COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
      "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/fetch_ports.py"
      --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
      --list
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Listing CRT porting recipes"
    USES_TERMINAL
  )
  add_custom_target(port-fetch
    COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
      "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/fetch_ports.py"
      --dest "${CRT_PORT_SOURCE_ROOT}"
      --cache "${CRT_PORT_DOWNLOAD_ROOT}"
      --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Fetching and extracting all CRT porting recipe sources into ${CRT_PORT_SOURCE_ROOT}"
    USES_TERMINAL
  )

  function(crt_add_port_recipe_target recipe_name)
    add_custom_target(port-fetch-${recipe_name}
      COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/fetch_ports.py"
        --dest "${CRT_PORT_SOURCE_ROOT}"
        --cache "${CRT_PORT_DOWNLOAD_ROOT}"
        --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
        --port "${recipe_name}"
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Fetching and extracting ${recipe_name} into ${CRT_PORT_SOURCE_ROOT}"
      USES_TERMINAL
    )
  endfunction()

  function(crt_add_build_port_target recipe_name recipe_build_system)
    crt_add_port_recipe_target(${recipe_name})
    set(CRT_PORT_BUILD_DEPENDS sysroot port-fetch-${recipe_name})
    # A C++ port (gperf, ICU, ...) builds against the cumulative 02-cxx sysroot
    # (libc++ headers and runtime), not the C-only 01-c one; its recipe says so
    # with build.sysroot_stage (tools/crt-port-build.py selects the same dist).
    file(READ "${CRT_PORT_RECIPE_ROOT}/${recipe_name}.json" CRT_PORT_RECIPE_TEXT)
    string(JSON CRT_PORT_RECIPE_SYSROOT_STAGE ERROR_VARIABLE CRT_PORT_RECIPE_STAGE_ERROR
      GET "${CRT_PORT_RECIPE_TEXT}" build sysroot_stage)
    if(CRT_PORT_RECIPE_STAGE_ERROR STREQUAL "NOTFOUND" AND
       CRT_PORT_RECIPE_SYSROOT_STAGE STREQUAL "02-cxx" AND TARGET crt-libcxx-sysroot)
      list(APPEND CRT_PORT_BUILD_DEPENDS crt-libcxx-sysroot)
    endif()
    set(CRT_PORT_BUILD_SHELL_ARGS)
    if((recipe_build_system STREQUAL "configure" OR
        recipe_build_system STREQUAL "android_host_tool" OR
        recipe_build_system STREQUAL "amalgamation") AND
       CRT_TARGET_OS STREQUAL "windows")
      # --use-crt-shell (route configure/make/crt-cc invocations through
      # this project's own rootfs mksh instead of the host's shell) is a
      # native-Windows-only workaround: on native Windows,
      # tools/crt-cc/tools/crt-c++ are themselves shebang shell scripts
      # (no .exe), which CreateProcess cannot launch directly (Windows has
      # no shebang interpretation) -- without --use-crt-shell,
      # crt-port-build.py's make_env() hands the bare script path straight
      # to subprocess.run() as argv[0] and it fails to even start. Applies
      # equally to the amalgamation build system (e.g.
      # sqlite-amalgamation): it never runs a configure script, but it
      # still shells out to crt-cc per translation unit the same way.
      #
      # Deliberately NOT set for macOS/Linux, even though those hosts can
      # also pass --use-crt-shell: those hosts already have a real,
      # complete, natively-shebang-capable shell and coreutils
      # (bash/dash + real GNU/BSD awk/grep/sed/...), which is exactly the
      # environment every one of these upstream configure scripts is
      # actually tested against. --use-crt-shell's PATH (rootfs's
      # system/bin ahead of the host PATH) would instead route macOS/
      # Linux configure probes through this project's own toybox
      # applets -- built deliberately minimal for Windows, where no real
      # POSIX userland exists at all -- for no compensating benefit
      # (nothing in any recipe's macos/linux target_overrides needs it;
      # only tools/crt-cc/tools/crt-c++, unconditionally set as CC/CXX
      # either way, carry the sysroot integration). This also removes a
      # real per-process-spawn overhead source from macOS/Linux configure
      # runs, which invoke the compiler-probe/subshell machinery
      # thousands of times over.
      set(CRT_PORT_BUILD_DEPENDS rootfs port-fetch-${recipe_name})
      set(CRT_PORT_BUILD_SHELL_ARGS --use-crt-shell)
    endif()
    # Declared outputs let Ninja order consumers after the port without the files existing at configure time
    # (restat keeps consumers from relinking when the port build changed nothing).
    set(CRT_PORT_INSTALL_LIB "${CRT_PORT_TEST_ROOT}/install/lib")
    set(CRT_PORT_BYPRODUCTS)
    if(recipe_name STREQUAL "freetype")
      set(CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libfreetype.a")
    elseif(recipe_name STREQUAL "zlib")
      set(CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libz.a")
    elseif(recipe_name STREQUAL "mbedtls")
      set(CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libmbedtls.a" "${CRT_PORT_INSTALL_LIB}/libmbedx509.a"
        "${CRT_PORT_INSTALL_LIB}/libmbedcrypto.a")
    elseif(recipe_name STREQUAL "curl")
      set(CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libcurl.a")
      if(CRT_TARGET_OS STREQUAL "linux")
        list(APPEND CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libcurl.so")
      endif()
    elseif(recipe_name STREQUAL "ffmpeg")
      set(CRT_PORT_BYPRODUCTS "${CRT_PORT_INSTALL_LIB}/libavformat.a" "${CRT_PORT_INSTALL_LIB}/libavcodec.a"
        "${CRT_PORT_INSTALL_LIB}/libswresample.a" "${CRT_PORT_INSTALL_LIB}/libavutil.a")
    endif()
    add_custom_target(port-build-${recipe_name}
      BYPRODUCTS ${CRT_PORT_BYPRODUCTS}
      COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/crt-port-build.py"
        --preset "${CRT_BUILD_PRESET_NAME}"
        --target-os "${CRT_TARGET_OS}"
        --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}"
        --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
        --port "${recipe_name}"
        ${CRT_PORT_BUILD_SHELL_ARGS}
        --skip-sysroot-build
      DEPENDS ${CRT_PORT_BUILD_DEPENDS}
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Building ${recipe_name} (${recipe_build_system}) against the CRT sysroot"
      USES_TERMINAL
    )
    add_custom_target(port-rebuild-${recipe_name}
      COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/crt-port-build.py"
        --preset "${CRT_BUILD_PRESET_NAME}"
        --target-os "${CRT_TARGET_OS}"
        --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}"
        --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
        --port "${recipe_name}"
        ${CRT_PORT_BUILD_SHELL_ARGS}
        --rebuild
        --skip-sysroot-build
      DEPENDS ${CRT_PORT_BUILD_DEPENDS}
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Rebuilding ${recipe_name} (${recipe_build_system}) against the CRT sysroot"
      USES_TERMINAL
    )
    add_custom_target(port-test-${recipe_name}
      COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/crt-port-build.py"
        --preset "${CRT_BUILD_PRESET_NAME}"
        --target-os "${CRT_TARGET_OS}"
        --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}"
        --recipe-dir "${CRT_PORT_RECIPE_ROOT}"
        --port "${recipe_name}"
        ${CRT_PORT_BUILD_SHELL_ARGS}
        --test
        --skip-sysroot-build
      DEPENDS port-build-${recipe_name}
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Running ${recipe_name} recipe tests against the CRT sysroot"
      USES_TERMINAL
    )
  endfunction()

  set(CRT_CONFIGURE_PORT_TARGETS)
  set(CRT_CONFIGURE_PORT_REBUILD_TARGETS)
  set(CRT_AUTOMATED_PORT_TARGETS)
  set(CRT_AUTOMATED_PORT_REBUILD_TARGETS)
  set(CRT_AUTOMATED_PORT_TEST_TARGETS)
  foreach(CRT_PORT_RECIPE_FILE IN LISTS CRT_PORT_RECIPE_FILES)
    file(READ "${CRT_PORT_RECIPE_FILE}" CRT_PORT_RECIPE_JSON)
    string(JSON CRT_PORT_RECIPE_NAME GET "${CRT_PORT_RECIPE_JSON}" name)
    string(JSON CRT_PORT_RECIPE_BUILD_SYSTEM GET "${CRT_PORT_RECIPE_JSON}" build system)
    set(CRT_PORT_RECIPE_AUTOMATED "true")
    string(JSON CRT_PORT_RECIPE_AUTOMATED_VALUE
      ERROR_VARIABLE CRT_PORT_RECIPE_AUTOMATED_ERROR
      GET "${CRT_PORT_RECIPE_JSON}" build automated)
    if(NOT CRT_PORT_RECIPE_AUTOMATED_ERROR STREQUAL "NOTFOUND")
      set(CRT_PORT_RECIPE_AUTOMATED_VALUE "true")
    endif()
    # group "web": the 06-web dependency ports (Web Tranche 3B, milestone B2). They get the
    # same port-build/port-test targets but are not part of the automated all-ports sets
    # (the Windows and macOS replays of these recipes are open), and are built as a set with
    # port-build-web / port-test-web.
    string(JSON CRT_PORT_RECIPE_GROUP ERROR_VARIABLE CRT_PORT_RECIPE_GROUP_ERROR
      GET "${CRT_PORT_RECIPE_JSON}" group)
    if(NOT CRT_PORT_RECIPE_GROUP_ERROR STREQUAL "NOTFOUND")
      set(CRT_PORT_RECIPE_GROUP "")
    endif()
    if(CRT_PORT_RECIPE_GROUP STREQUAL "web" AND NOT CRT_TARGET_OS STREQUAL "windows" AND
       (CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "configure" OR CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "cmake"))
      crt_add_build_port_target(${CRT_PORT_RECIPE_NAME} ${CRT_PORT_RECIPE_BUILD_SYSTEM})
      list(APPEND CRT_WEB_PORT_TARGETS port-build-${CRT_PORT_RECIPE_NAME})
      list(APPEND CRT_WEB_PORT_TEST_TARGETS port-test-${CRT_PORT_RECIPE_NAME})
    elseif((CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "configure" OR
        CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "amalgamation" OR
        CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "android_host_tool") AND
       CRT_PORT_RECIPE_AUTOMATED_VALUE)
      crt_add_build_port_target(${CRT_PORT_RECIPE_NAME} ${CRT_PORT_RECIPE_BUILD_SYSTEM})
      list(APPEND CRT_AUTOMATED_PORT_TARGETS port-build-${CRT_PORT_RECIPE_NAME})
      list(APPEND CRT_AUTOMATED_PORT_REBUILD_TARGETS port-rebuild-${CRT_PORT_RECIPE_NAME})
      string(JSON CRT_PORT_RECIPE_TESTS
        ERROR_VARIABLE CRT_PORT_RECIPE_TESTS_ERROR
        GET "${CRT_PORT_RECIPE_JSON}" tests)
      if(CRT_PORT_RECIPE_TESTS_ERROR STREQUAL "NOTFOUND")
        list(APPEND CRT_AUTOMATED_PORT_TEST_TARGETS port-test-${CRT_PORT_RECIPE_NAME})
      endif()
      if(CRT_PORT_RECIPE_BUILD_SYSTEM STREQUAL "configure")
        list(APPEND CRT_CONFIGURE_PORT_TARGETS port-build-${CRT_PORT_RECIPE_NAME})
        list(APPEND CRT_CONFIGURE_PORT_REBUILD_TARGETS port-rebuild-${CRT_PORT_RECIPE_NAME})
      endif()
    else()
      crt_add_port_recipe_target(${CRT_PORT_RECIPE_NAME})
    endif()
  endforeach()
  if(CRT_WEB_PORT_TARGETS)
    add_custom_target(port-build-web DEPENDS ${CRT_WEB_PORT_TARGETS})
    add_custom_target(port-test-web DEPENDS ${CRT_WEB_PORT_TEST_TARGETS})
  endif()

  # Build-time prerequisites of the optional upper-layer features. The presets enable the features on a clean tree, so
  # configure no longer needs the ports, Skia or LVGL to exist; these edges make Ninja fetch/build them first.
  # (Declared here because the subdirectories are processed before the port-build-* targets exist.)
  foreach(crt_feature_target IN ITEMS crtmedia crtmedia_shared crtmedia_backend_objects)
    if(TARGET ${crt_feature_target})
      if(CRTMEDIA_ENABLE_FFMPEG AND TARGET port-build-ffmpeg)
        add_dependencies(${crt_feature_target} port-build-ffmpeg)
      endif()
      if(CRTMEDIA_ENABLE_CURL AND TARGET port-build-curl)
        add_dependencies(${crt_feature_target} port-build-curl)
      endif()
    endif()
  endforeach()
  foreach(crt_feature_target IN ITEMS crtgfx_skia_objects crtgfx_skia crtgfx_skia_shared)
    if(TARGET ${crt_feature_target} AND CRTGFX_ENABLE_SKIA AND TARGET crtgfx-skia-build)
      add_dependencies(${crt_feature_target} crtgfx-skia-build)
    endif()
  endforeach()
  add_custom_target(port-build-configure
    DEPENDS ${CRT_CONFIGURE_PORT_TARGETS}
  )
  add_custom_target(port-rebuild-configure
    DEPENDS ${CRT_CONFIGURE_PORT_REBUILD_TARGETS}
  )
  add_custom_target(port-build-recipes
    DEPENDS ${CRT_AUTOMATED_PORT_TARGETS}
  )
  add_custom_target(port-rebuild-recipes
    DEPENDS ${CRT_AUTOMATED_PORT_REBUILD_TARGETS}
  )
  add_custom_target(port-test-recipes
    DEPENDS ${CRT_AUTOMATED_PORT_TEST_TARGETS}
  )
endif()

# Public stage targets. The default workflow deliberately stops at 01-c;
# later distributions are cumulative and depend on the preceding stage.
# tools/create_dist.py copies wrappers and metadata, never a compiler/linker.
include(cmake/crt_stage_config.cmake)
include(cmake/crt_test_dependencies.cmake)
include(cmake/crt_web_stage.cmake)
include(cmake/crt_sdk_release.cmake)
if(Python3_Interpreter_FOUND)
  add_custom_target(crt-c-build
    DEPENDS c c_shared m m_shared dl dl_shared crt1 crt_shell_artifacts port-build-make
  )

  get_property(CRT_ALL_REGISTERED_TESTS GLOBAL PROPERTY CRT_REGISTERED_TESTS)
  set(CRT_C_TEST_TARGETS)
  foreach(CRT_REGISTERED_TEST IN LISTS CRT_ALL_REGISTERED_TESTS)
    if(NOT CRT_REGISTERED_TEST MATCHES "^(crtgfx_|crtmedia_|crtui_|crtweb_)" AND
       NOT CRT_REGISTERED_TEST MATCHES "cxx")
      string(REGEX REPLACE "_runs$" "" CRT_REGISTERED_TEST_TARGET "${CRT_REGISTERED_TEST}")
      if(TARGET "${CRT_REGISTERED_TEST_TARGET}")
        list(APPEND CRT_C_TEST_TARGETS "${CRT_REGISTERED_TEST_TARGET}")
      endif()
    endif()
  endforeach()
  add_dependencies(crt-c-build ${CRT_C_TEST_TARGETS})
  crt_add_cached_stage_target(crt-c-test NAME c-test STAGE c
    DEPENDS ${CRT_C_TEST_TARGETS} crt_shell_artifacts
    COMMAND "${CMAKE_COMMAND}" -DCRT_BINARY_DIR=${CMAKE_BINARY_DIR}
      -DCRT_CTEST=${CMAKE_CTEST_COMMAND}
      -P "${CMAKE_SOURCE_DIR}/cmake/run_core_tests.cmake")
  # A packaged 01-c SDK must carry the pinned recipe that advances it to
  # 02-cxx. Generate the release-shaped source asset and recipe after fetching
  # the pinned runtime sources; only the recipe is copied into 01-c. The
  # development package permits a dirty meta-toolchain tree because its exact
  # asset bytes are still SHA-256 locked. Formal release generation omits that
  # opt-in and therefore requires a clean tree.
  #
  # --successor-recipe embeds crt-stage-03-source's own already-generated
  # 03-gfx-simple.json *inside* this 02-cxx asset (at stages/recipes/03-gfx-
  # simple.json) -- verify_dist.py requires a packaged 02-cxx SDK to carry
  # it (the cumulative-chain contract: 02-cxx must be able to bootstrap
  # 03-gfx-simple with nothing but a downloaded source asset, no git/CMake
  # at all), and the isolated tools/build_stage_02_cxx.py entrypoint that
  # actually produces a real 02-cxx SDK has no other way to obtain it. A
  # real, confirmed bug (2026-09-11) without this: the documented isolated
  # 01-c -> 02-cxx upgrade failed outright at its own final verify_dist.py
  # step ("distribution is missing: .../stages/recipes/03-gfx-simple.json").
  # DEPENDS crt-stage-03-source (defined just below) for this exact reason
  # -- its own recipe.json must already exist on disk before this runs.
  crt_add_cached_stage_target(crt-stage-02-source NAME stage-02-source STAGE cxx
    OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/02-cxx.json"
    DEPENDS crt-libcxx-fetch crt-stage-03-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_stage_source.py"
      --root "${CMAKE_SOURCE_DIR}" --stage 02-cxx
      --target-os "${CRT_TARGET_OS}"
      --source-root "${CRT_LIBCXX_FETCH_ROOT}"
      --output-dir "${CRT_STAGE_SOURCE_ROOT}"
      --successor-recipe "${CRT_STAGE_SOURCE_ROOT}/03-gfx-simple.json"
      --release-tag "${CRT_RELEASE_TAG}" --download-tag "${CRT_EFFECTIVE_DOWNLOAD_TAG}" ${CRT_STAGE_SOURCE_DIRTY_ARGS})
  set(CRT_STAGE_03_SOURCE_DEPENDS)
  if(CRT_TARGET_OS STREQUAL "linux")
    list(APPEND CRT_STAGE_03_SOURCE_DEPENDS crtgfx-xkbcommon-build)
  endif()
  crt_add_cached_stage_target(crt-stage-03-source NAME stage-03-source STAGE gfx-simple
    OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/03-gfx-simple.json"
    DEPENDS ${CRT_STAGE_03_SOURCE_DEPENDS}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_stage_source.py"
      --root "${CMAKE_SOURCE_DIR}" --stage 03-gfx-simple
      --target-os "${CRT_TARGET_OS}"
      --source-root "${CMAKE_BINARY_DIR}/external"
      --output-dir "${CRT_STAGE_SOURCE_ROOT}"
      --release-tag "${CRT_RELEASE_TAG}" --download-tag "${CRT_EFFECTIVE_DOWNLOAD_TAG}" ${CRT_STAGE_SOURCE_DIRTY_ARGS})
  crt_add_cached_stage_target(crt-stage-04-source NAME stage-04-source STAGE gfx-media
    OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/04-gfx-media.json"
    DEPENDS crt-stage-05-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_stage_source.py"
      --root "${CMAKE_SOURCE_DIR}" --stage 04-gfx-media
      --target-os "${CRT_TARGET_OS}"
      --source-root "${CMAKE_BINARY_DIR}/external"
      --output-dir "${CRT_STAGE_SOURCE_ROOT}"
      --successor-recipe "${CRT_STAGE_SOURCE_ROOT}/05-ui.json"
      --release-tag "${CRT_RELEASE_TAG}" --download-tag "${CRT_EFFECTIVE_DOWNLOAD_TAG}" ${CRT_STAGE_SOURCE_DIRTY_ARGS})
  # (crt-stage-04-source embeds 05-ui.json so the isolated 04 SDK can bootstrap 05-ui with nothing
  # but a downloaded asset, the same contract 02-cxx -> 03-gfx-simple has.)
  # 04-gfx-media -> 05-ui (Tranche 7): crtui, its Skia/MediaView companions and
  # tests build from this asset against the isolated 04 SDK alone; only LVGL is
  # fetched live. No source_root content is bundled (the asset carries project
  # paths only), so the shared external/ root is just a placeholder.
  crt_add_cached_stage_target(crt-stage-05-source NAME stage-05-source STAGE ui
    OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/05-ui.json"
    DEPENDS crt-stage-06-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_stage_source.py"
      --root "${CMAKE_SOURCE_DIR}" --stage 05-ui
      --target-os "${CRT_TARGET_OS}"
      --source-root "${CMAKE_BINARY_DIR}/external"
      --output-dir "${CRT_STAGE_SOURCE_ROOT}"
      --release-tag "${CRT_RELEASE_TAG}" --download-tag "${CRT_EFFECTIVE_DOWNLOAD_TAG}" ${CRT_STAGE_SOURCE_DIRTY_ARGS}
      --successor-recipe "${CRT_STAGE_SOURCE_ROOT}/06-web.json")
  crt_add_cached_stage_target(crt-stage-06-source NAME stage-06-source STAGE web
    OUTPUTS "${CRT_STAGE_SOURCE_ROOT}/06-web.json"
    DEPENDS crt-c-build crt-stage-02-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_stage_source.py"
      --root "${CMAKE_SOURCE_DIR}" --stage 06-web --target-os "${CRT_TARGET_OS}"
      --source-root "${CMAKE_BINARY_DIR}/external" --output-dir "${CRT_STAGE_SOURCE_ROOT}"
      --release-tag "${CRT_RELEASE_TAG}" --download-tag "${CRT_EFFECTIVE_DOWNLOAD_TAG}" ${CRT_STAGE_SOURCE_DIRTY_ARGS})
  crt_add_cached_stage_target(crt-c-dist NAME c-dist STAGE c OUTPUTS "${CRT_DIST_ROOT}/01-c"
    DEPENDS crt-c-build crt-stage-02-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_dist.py"
      --root "${CMAKE_SOURCE_DIR}" --build-dir "${CMAKE_BINARY_DIR}"
      --dest "${CRT_DIST_ROOT}/01-c" --component crt-c
      --port-prefix "${CRT_PORT_TEST_ROOT}/install"
      --stage-recipe "${CRT_STAGE_SOURCE_ROOT}/02-cxx.json"
      --cmake "${CMAKE_COMMAND}" --stage 01-c
      --target-os "${CRT_TARGET_OS}" --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" ${CRT_DIST_TOOL_ARGS} --archive
    ++ "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_dist.py"
      --dist "${CRT_DIST_ROOT}/01-c" --stage 01-c)

  if(TARGET crt-cxx-build)
    # Both publishers write 01-c. Do not fingerprint/read it while crt-c-dist
    # is replacing the lightweight sysroot with its packaged counterpart.
    add_dependencies(crt-libcxx-configure crt-c-dist)
    add_dependencies(crt-libcxx-sysroot crt-c-dist)
    add_custom_target(crt-cxx-test DEPENDS crt-libcxx-smoke)
    # crt-cxx component install (libstdc++/CMakeLists.txt) only installs
    # the bootstrap `cxx`/`cxx_shared` targets' own build output (its own
    # install(TARGETS ...) call is guarded the identical way, `if(NOT
    # CRT_USE_IMPORTED_LIBCXX)`) -- without CRT_USE_IMPORTED_LIBCXX, this
    # dist stage's real content IS that bootstrap ABI shim, not the
    # separate real-Android-libc++ build crt-cxx-build itself produces.
    # Missing this dependency is a real, reproducible bug: `cmake --build
    # --target crt-cxx-dist` from a tree where nothing else happened to
    # build `cxx`/`cxx_shared` first failed outright ("file INSTALL cannot
    # find .../lib/libc++.a") because ninja had no reason to build them at
    # all before running this install step.
    set(CRT_LIBCXX_DIST_DEPENDS crt-c-dist crt-cxx-build)
    if(NOT CRT_USE_IMPORTED_LIBCXX)
      list(APPEND CRT_LIBCXX_DIST_DEPENDS cxx cxx_shared)
    endif()
    crt_add_cached_stage_target(crt-cxx-dist NAME cxx-dist STAGE cxx OUTPUTS "${CRT_DIST_ROOT}/02-cxx"
      INPUTS "${CRT_DIST_ROOT}/01-c" "${CRT_LIBCXX_INSTALL_PREFIX}"
      DEPENDS ${CRT_LIBCXX_DIST_DEPENDS} crt-stage-03-source
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_dist.py"
        --root "${CMAKE_SOURCE_DIR}" --build-dir "${CMAKE_BINARY_DIR}"
        --dest "${CRT_DIST_ROOT}/02-cxx" --base "${CRT_DIST_ROOT}/01-c"
        --component crt-cxx --libcxx-install "${CRT_LIBCXX_INSTALL_PREFIX}"
        --stage-recipe "${CRT_STAGE_SOURCE_ROOT}/03-gfx-simple.json"
        --cmake "${CMAKE_COMMAND}" --stage 02-cxx
        --target-os "${CRT_TARGET_OS}" --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" ${CRT_DIST_TOOL_ARGS} --archive
      ++ "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_dist.py"
        --dist "${CRT_DIST_ROOT}/02-cxx" --stage 02-cxx)
    # Default imported-runtime sysroot is an alias of this sole publisher.
    # The separate diagnostic/bootstrap sysroot still precedes packaging.
    if(NOT CRT_LIBCXX_SYSROOT_USES_DIST)
      add_dependencies(crt-cxx-dist crt-libcxx-sysroot)
    endif()

    if(CRT_USE_IMPORTED_LIBCXX)
      # Web consumers compile/link against dist/02-cxx. When requested beside
      # crt-ui-dist, waiting only for the lightweight sysroot leaves them free
      # to read headers/libraries while crt-cxx-dist replaces that directory.
      # Windows 9A replay reproduced a missing cstddef in the GPU/surface tests.
      foreach(crt_web_consumer IN ITEMS crtweb_web_surface_test crtweb_webview_test crtweb_webview_gpu_test
          crtweb_gpu_worker crtweb_gpu_resource_test crtgfx_skia_shared_image_test
          # The Skia objects read the same headers: a build asking for a consumer and its Skia objects
          # together raced the dist publisher ("cstddef/cctype not found") on Windows (9B replay).
          crtgfx_skia_objects crtui_skia crtui_skia_media)
        if(TARGET ${crt_web_consumer})
          add_dependencies(${crt_web_consumer} crt-cxx-dist)
        endif()
      endforeach()
    endif()

    # Backend-boundary Tranche 6: one bounded, cross-host acceptance entry
    # point for PR CI and local release checks. crt-cxx-dist supplies a
    # freshly generated and verify_dist.py-audited 02-cxx SDK (including
    # binary dependency/import validation); the runner executes the focused
    # ABI/allocator/GPU checks and creates its own clean backend-disabled tree.
    add_custom_target(crtgfx-boundary-acceptance
      COMMAND "${CMAKE_COMMAND}" -E env PYTHONUNBUFFERED=1
        "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/test_crtgfx_boundary_acceptance.py"
        --root "${CMAKE_SOURCE_DIR}"
        --build-dir "${CMAKE_BINARY_DIR}"
        --disabled-build-dir "${CMAKE_BINARY_DIR}/crtgfx-backend-disabled"
        --target-os "${CRT_TARGET_OS}"
        --target-arch "${CRT_TARGET_ARCH}"
        --cmake "${CMAKE_COMMAND}"
        --ctest "${CMAKE_CTEST_COMMAND}"
        --c-compiler "${CMAKE_C_COMPILER}"
        --cxx-compiler "${CMAKE_CXX_COMPILER}"
      DEPENDS
        crt-cxx-dist
        header_abi_test
        host_abi_firewall_test
        host_abi_firewall_fault_test
        crtgfx_window
        crtgfx_window_shared
        crtgfx_gpu
        crtgfx_gpu_shared
        crtgfx_gpu_test
        crtgfx_synthetic_event
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Running bounded libcrtgfx backend-boundary acceptance"
      USES_TERMINAL
    )
  endif()

  # crtgfx_window/crtgfx_window_shared (not the old monolithic crtgfx/
  # crtgfx_shared, superseded by libcrtgfx's own physical window/GPU/Skia
  # split, TODO.md's decided item) -- this is what makes the Simple
  # Graphics stage's own dist actually window-only: no GPU/Skia object
  # code ever gets pulled into this DEPENDS list at all.
  add_custom_target(crt-gfx-build DEPENDS crtgfx_window crtgfx_window_shared crtgfx_window_smoke crtgfx_synthetic_event crtgfx_window_demo)
  crt_add_cached_stage_target(crt-gfx-test NAME gfx-simple-test STAGE gfx-simple
    DEPENDS crt-gfx-build
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure -R "^crtgfx_window_smoke_runs"
    ++ "${CMAKE_CTEST_COMMAND}" --output-on-failure -R "^crtgfx_synthetic_event_runs")
  set(CRT_GFX_SIMPLE_DIST_ARGS)
  set(CRT_GFX_SIMPLE_NATIVE_INPUTS)
  if(CRT_TARGET_OS STREQUAL "linux")
    list(APPEND CRT_GFX_SIMPLE_DIST_ARGS
      --xkbcommon-install "${CRTGFX_XKBCOMMON_INSTALL_PREFIX}"
      --xkbcommon-source "${CRTGFX_XKBCOMMON_ROOT}"
    )
    # Match the configured backend, even before its generated archive exists.
    # crt-gfx-build builds the producer through the backend dependency.
    if(CRTGFX_NATIVE_WAYLAND_ENABLED)
      list(APPEND CRT_GFX_SIMPLE_NATIVE_INPUTS "${CRTGFX_WAYLAND_XDG_SHELL_LIBRARY}")
      if(CRTGFX_WAYLAND_HOST_SCANNER)
        list(APPEND CRT_GFX_SIMPLE_NATIVE_INPUTS "${CRTGFX_WAYLAND_HOST_SCANNER}")
      endif()
      list(APPEND CRT_GFX_SIMPLE_DIST_ARGS
        --wayland-xdg-shell-install "${CRTGFX_WAYLAND_INSTALL_PREFIX}"
        --wayland-build-dir "${CRTGFX_WAYLAND_BUILD_DIR}"
      )
    endif()
  endif()
  crt_add_cached_stage_target(crt-gfx-dist NAME gfx-simple-dist STAGE gfx-simple
    INPUTS "${CRT_DIST_ROOT}/02-cxx" ${CRT_GFX_SIMPLE_NATIVE_INPUTS}
    OUTPUTS "${CRT_DIST_ROOT}/03-gfx-simple"
    DEPENDS crt-cxx-dist crt-gfx-build crt-stage-04-source
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_dist.py"
      --root "${CMAKE_SOURCE_DIR}" --build-dir "${CMAKE_BINARY_DIR}"
      --dest "${CRT_DIST_ROOT}/03-gfx-simple" --base "${CRT_DIST_ROOT}/02-cxx"
      --component crt-gfx-simple --cmake "${CMAKE_COMMAND}" --stage 03-gfx-simple
      --stage-recipe "${CRT_STAGE_SOURCE_ROOT}/04-gfx-media.json"
      ${CRT_GFX_SIMPLE_DIST_ARGS}
      --target-os "${CRT_TARGET_OS}" --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" ${CRT_DIST_TOOL_ARGS} --archive
    ++ "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_dist.py"
      --dist "${CRT_DIST_ROOT}/03-gfx-simple" --stage 03-gfx-simple)

  # crtgfx_gpu/crtgfx_gpu_shared PUBLIC-link crtgfx_window/crtgfx_window_
  # shared transitively, but both are listed explicitly here so `ninja`
  # actually builds every one of these targets, not just whatever crtgfx_
  # gpu_test's own transitive closure happens to need. Deliberately does
  # NOT depend on crtgfx_skia/crtgfx_skia_raster_smoke etc. -- Skia stays
  # opt-in (CRTGFX_ENABLE_SKIA), matching this target's own pre-split
  # scope, which never forced the optional Skia build either.
  # Also DEPENDS crt-gfx-build (not just this stage's own targets):
  # crt-internal-media-gfx-test's own ctest filter below is the broad "^crtgfx_.*_runs",
  # which matches crtgfx_window_smoke_runs/crtgfx_synthetic_event_runs
  # too -- a real, confirmed gap found running `crt-internal-media-gfx-build` alone from
  # a genuinely fresh out/ (2026-09-08): those two tests are registered
  # globally regardless of which aggregate target built them, but nothing
  # in crt-internal-media-gfx-build's own (pre-this-fix) DEPENDS ever built them, so
  # ctest correctly reported them "Not Run" rather than a false pass.
  add_custom_target(crt-internal-media-gfx-build DEPENDS crt-gfx-build crtgfx_window crtgfx_window_shared crtgfx_gpu crtgfx_gpu_shared crtgfx_gpu_test crtgfx_gpu_window_demo)
  crt_add_cached_stage_target(crt-internal-media-gfx-test NAME gfx-test STAGE gfx-simple
    DEPENDS crt-internal-media-gfx-build
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure -R "^crtgfx_.*_runs")
  # crt-internal-media-runtime-test's filter below selects all five always-registered media
  # tests, so its build aggregate must produce their executables as well as
  # the two libraries. A real clean-tree Windows run (2026-09-09) exposed
  # the omission: ctest found all five registrations but reported every one
  # Not Run until the executables were built manually. Keep this symmetric
  # with crt-gfx-build's test-target dependencies above.
  add_custom_target(crt-internal-media-runtime-build DEPENDS
    crtmedia
    crtmedia_shared
    crtmedia_frame_test
    crtmedia_gpu_frame_test
    crtmedia_format_test
    crtmedia_player_test
    crtmedia_audio_sink_test
  )
  if(TARGET crtmedia_player_demo)
    # The FFmpeg-enabled crt-media install ships this executable. A clean
    # cumulative SDK build must produce it before create_dist invokes install.
    add_dependencies(crt-internal-media-runtime-build crtmedia_player_demo)
  endif()
  crt_add_cached_stage_target(crt-internal-media-runtime-test NAME media-test STAGE gfx-media
    DEPENDS crt-internal-media-runtime-build
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure -R "^crtmedia_.*_runs")
  # The media stage's packaged Skia demo consumes CRT_LIBCXX_SYSROOT
  # (dist/02-cxx). Keep the cumulative predecessor ahead of that direct
  # consumer, and do not let either stage-04 aggregate complete before it:
  # even with the two C++ SDK publishers serialized, an unordered consumer can
  # observe their dist/02-cxx replacement while linking. A real macOS
  # Tranche 4 replay exposed exactly that race in
  # crtgfx_skia_gpu_window_demo. add_dependencies provides the required target
  # ordering to Ninja; merely adding crt-gfx-dist to the list below
  # would still leave all list entries eligible to run in parallel.
  add_dependencies(crt-internal-media-gfx-build crt-gfx-dist)
  add_dependencies(crt-internal-media-runtime-build crt-gfx-dist)
  set(CRT_GFX_MEDIA_BUILD_DEPENDS
    crt-internal-media-gfx-build
    crt-internal-media-runtime-build
  )
  if(TARGET crtgfx_skia_gpu_window_demo)
    add_dependencies(crtgfx_skia_gpu_window_demo crt-gfx-dist)
    list(APPEND CRT_GFX_MEDIA_BUILD_DEPENDS crtgfx_skia_gpu_window_demo)
  endif()
  if(TARGET crtgfx_skia_shared)
    # The crt-gfx install component ships both Skia bridge variants, but the
    # window demo above only links the static one.  A clean crt-ui-dist thus
    # reached the stage-04 install without ever producing the shared bridge
    # (Linux Tranche 5 replay, 2026-10-02).  Build every installed artifact
    # explicitly, after the cumulative C++/gfx-simple SDK is complete.
    add_dependencies(crtgfx_skia_shared crt-gfx-dist)
    list(APPEND CRT_GFX_MEDIA_BUILD_DEPENDS crtgfx_skia_shared)
  endif()
  add_custom_target(crt-media-build DEPENDS ${CRT_GFX_MEDIA_BUILD_DEPENDS})
  add_custom_target(crt-media-test DEPENDS crt-internal-media-gfx-test crt-internal-media-runtime-test)
  # The dependency closures the in-tree package publishes: Skia (FreeType and Skia) and/or FFmpeg (with curl,
  # Mbed TLS and zlib). Both is the full package; one is a partial package (PAL-04, Windows/x64 replayed).
  set(CRT_FULL_MEDIA_DIST_ARGS)
  set(CRT_MEDIA_DIST_COMPONENTS)
  if(CRTGFX_ENABLE_SKIA)
    list(APPEND CRT_MEDIA_DIST_COMPONENTS skia)
  endif()
  if(CRTMEDIA_ENABLE_FFMPEG AND CRTMEDIA_ENABLE_CURL)
    list(APPEND CRT_MEDIA_DIST_COMPONENTS ffmpeg)
  endif()
  if(CRT_MEDIA_DIST_COMPONENTS)
    list(APPEND CRT_FULL_MEDIA_DIST_ARGS
      --media-dependency-prefix "${CRTMEDIA_FFMPEG_PORT_PREFIX}"
      --media-source-root "${CMAKE_BINARY_DIR}/port-tests/src")
    if(CRTGFX_ENABLE_SKIA)
      list(GET CRTGFX_SKIA_LIBRARIES 0 CRT_STAGE_SKIA_LIBRARY)
      list(APPEND CRT_FULL_MEDIA_DIST_ARGS
        --skia-source "${CRTGFX_SKIA_ROOT}" --skia-library "${CRT_STAGE_SKIA_LIBRARY}")
    endif()
    string(JOIN "," CRT_MEDIA_DIST_COMPONENT_LIST ${CRT_MEDIA_DIST_COMPONENTS})
    list(APPEND CRT_FULL_MEDIA_DIST_ARGS --media-components "${CRT_MEDIA_DIST_COMPONENT_LIST}")
  endif()
  # PAL-04: the ordinary package publishes the Skia/FFmpeg/curl closure only as a whole (see
  # cmake/crt_media_dist_options.cmake). Refuse a partial combination up front, the way crt-ui-dist
  # refuses CRTUI_ENABLE_LVGL=OFF below; crt-ui-dist depends on this target, so it is refused too.
  # Every host refuses incomplete packages before building (docs/acceptance/crtui_acceptance.md).
  # A single complete closure (Skia-less or FFmpeg-less) is packaged only where its packaging has been replayed:
  # Windows/x64 and macOS/arm64. Linux keeps refusing it until its own replay.
  set(CRT_MEDIA_DIST_OPTION_PROBLEM "")
  set(CRT_MEDIA_DIST_PARTIAL OFF)
  if(CRT_TARGET_OS STREQUAL "windows" OR CRT_TARGET_OS STREQUAL "macos")
    set(CRT_MEDIA_DIST_PARTIAL ON)
  endif()
  include(cmake/crt_media_dist_options.cmake)
  crt_media_dist_option_problem(CRT_MEDIA_DIST_OPTION_PROBLEM
    "${CRTGFX_ENABLE_SKIA}" "${CRTMEDIA_ENABLE_FFMPEG}" "${CRTMEDIA_ENABLE_CURL}" "${CRT_MEDIA_DIST_PARTIAL}")
  if(CRT_MEDIA_DIST_OPTION_PROBLEM)
    add_custom_target(crt-media-dist
      COMMAND "${CMAKE_COMMAND}" "-DCRT_FAIL_MESSAGE=${CRT_MEDIA_DIST_OPTION_PROBLEM}"
        -P "${CMAKE_SOURCE_DIR}/cmake/fail_with_message.cmake"
      VERBATIM
      USES_TERMINAL
    )
  else()
    crt_add_cached_stage_target(crt-media-dist NAME gfx-media-dist STAGE gfx-media
      INPUTS "${CRT_DIST_ROOT}/03-gfx-simple"
      OUTPUTS "${CRT_DIST_ROOT}/04-gfx-media"
      DEPENDS crt-gfx-dist crt-media-build crt-stage-05-source
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_dist.py"
        --root "${CMAKE_SOURCE_DIR}" --build-dir "${CMAKE_BINARY_DIR}"
        --dest "${CRT_DIST_ROOT}/04-gfx-media" --base "${CRT_DIST_ROOT}/03-gfx-simple"
        --component crt-gfx --component crt-media --cmake "${CMAKE_COMMAND}" --stage 04-gfx-media
        ${CRT_FULL_MEDIA_DIST_ARGS}
        --stage-recipe "${CRT_STAGE_SOURCE_ROOT}/05-ui.json"
        --target-os "${CRT_TARGET_OS}" --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" ${CRT_DIST_TOOL_ARGS} --archive
      ++ "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_dist.py"
        --dist "${CRT_DIST_ROOT}/04-gfx-media" --stage 04-gfx-media)
  endif()

  # 05-ui: crtui (Tranche 0 ships the frozen contract and its headless model).
  add_custom_target(crt-ui-build DEPENDS crtui crtui_shared)
  if(TARGET crtui_vector)
    add_dependencies(crt-ui-build crtui_vector)
  endif()
  if(TARGET crtui_window_demo)
    # The crt-ui install component ships the prebuilt sample, and test
    # executables are not part of `all`: build it with the stage.
    add_dependencies(crt-ui-build crtui_window_demo)
  endif()
  if(TARGET crtui_skia)
    add_dependencies(crt-ui-build crtui_skia)
  endif()
  if(TARGET crtui_skia_media)
    add_dependencies(crt-ui-build crtui_skia_media)
  endif()
  crt_add_cached_stage_target(crt-ui-test NAME ui-test STAGE ui
    DEPENDS crt-ui-build crtui_contract_test crtui_layout_test crtui_surface_test crtui_input_test
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure -R "^crtui_.*_runs")
  if(TARGET crtui_render_test)
    add_dependencies(crt-ui-test crtui_render_test)
  endif()
  if(TARGET crtui_surface_compositor_test)
    add_dependencies(crt-ui-test crtui_surface_compositor_test)
  endif()
  if(TARGET crtui_media_view_test)
    add_dependencies(crt-ui-test crtui_media_view_test)
  endif()
  if(TARGET crtui_contract_shared_test)
    add_dependencies(crt-ui-test crtui_contract_shared_test)
  endif()
  # Feature-enabled and host-specific tests extend these CTest filters. Build
  # every registered executable they select, not just the bootstrap subset.
  crt_add_registered_test_dependencies(crt-internal-media-gfx-test "^crtgfx_")
  crt_add_registered_test_dependencies(crt-internal-media-runtime-test "^crtmedia_")
  crt_add_registered_test_dependencies(crt-ui-test "^crtui_")
  if(CRT_MEDIA_DIST_OPTION_PROBLEM)
    # Same refusal as crt-media-dist, without queuing the other crt-ui-dist prerequisites (crtui, the 06-web
    # source stage, ...) that would otherwise keep building for minutes before the build stops.
    add_custom_target(crt-ui-dist
      COMMAND "${CMAKE_COMMAND}" "-DCRT_FAIL_MESSAGE=${CRT_MEDIA_DIST_OPTION_PROBLEM}"
        -P "${CMAKE_SOURCE_DIR}/cmake/fail_with_message.cmake"
      VERBATIM
      USES_TERMINAL
    )
  elseif(NOT CRTUI_ENABLE_LVGL)
    # The 05-ui SDK installs the ui-basic sample, which exists only when crtui's private LVGL
    # renderer is built. Fail up front with the reason instead of building 04-gfx-media and then
    # stopping in verify_dist.py on a missing examples/ui-basic/main.c.
    add_custom_target(crt-ui-dist
      COMMAND "${CMAKE_COMMAND}"
        "-DCRT_FAIL_MESSAGE=crt-ui-dist needs the crtui LVGL renderer. Configure with -DCRTUI_ENABLE_LVGL=ON (run the crtui-lvgl-fetch target first if LVGL is not extracted). This build has CRTUI_ENABLE_LVGL=OFF, so the 05-ui SDK would have no examples/ui-basic."
        -P "${CMAKE_SOURCE_DIR}/cmake/fail_with_message.cmake"
      VERBATIM
      USES_TERMINAL
    )
  else()
    crt_add_cached_stage_target(crt-ui-dist NAME ui-dist STAGE ui OUTPUTS "${CRT_DIST_ROOT}/05-ui"
      INPUTS "${CRT_DIST_ROOT}/04-gfx-media"
      DEPENDS crt-media-dist crt-ui-build crt-stage-06-source
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/create_dist.py"
        --root "${CMAKE_SOURCE_DIR}" --build-dir "${CMAKE_BINARY_DIR}"
        --dest "${CRT_DIST_ROOT}/05-ui" --base "${CRT_DIST_ROOT}/04-gfx-media"
        --component crt-ui --cmake "${CMAKE_COMMAND}" --stage 05-ui
        --stage-recipe "${CRT_STAGE_SOURCE_ROOT}/06-web.json"
        --target-os "${CRT_TARGET_OS}" --target-arch "${CRT_EFFECTIVE_ARCH_FOR_FLAGS}" ${CRT_DIST_TOOL_ARGS} --archive
      ++ "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_dist.py"
        --dist "${CRT_DIST_ROOT}/05-ui" --stage 05-ui)
  endif()
endif()

include(cmake/crt_host_tools.cmake)

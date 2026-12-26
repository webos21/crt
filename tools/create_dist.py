#!/usr/bin/env python3
"""Create one cumulative, externally consumable CRT distribution stage."""

import argparse
import json
import os
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

import crt_runtime_notices
import crt_relink_kit
import crt_source_offer
from create_rootfs import TOYBOX_APPLETS
from crt_dist_prerequisites import external_prerequisites_for
from crt_elf import remove_absolute_runtime_paths
from crt_macho import rpaths as macho_rpaths


# What "ships in every packaged distribution" is, on purpose, a single
# definition. verify_dist.py imports these same three names instead of
# re-declaring its own copy of this list -- before this, the set of files
# copied here and the set of files verify_dist.py required existed as two
# independently maintained tuples in two different files, which is a real
# drift risk (add a file to one, forget the other, and verify_dist.py
# either false-fails a good distribution or silently stops checking a
# real one).
DIST_PORTING_TOOLS = (
    "crt-port-build.py", "fetch_ports.py", "crt-native-tool", "crt-stage-build.py",
    "crt_stage_recipe.py", "crt_dist_prerequisites.py", "crt_elf.py", "crt_text_relocate.py",
    "crt_pe.py", "crt_macho.py", "crt_binary_dependencies.py",
    "crt_dev_profile.py",
    "crt_full_profile.py",
    "crt_file_ops.py",
    "crt_relink_kit.py",
)
DIST_PORTING_DIRS = ("recipes", "tests", "shims")
DIST_WRAPPER_TOOLS = ("crt-cc", "crt-c++", "crt-cc.cmd", "crt-c++.cmd")
# Windows narrow strings are UTF-8 (docs/design/windows_narrow_strings.md): the wrappers embed this manifest in executables.
WINDOWS_UTF8_MANIFEST = ("crt-windows-utf8.manifest", "share/crt/windows/utf8.manifest")


def copy_base(source: Path | None, destination: Path) -> None:
    if destination.exists():
        shutil.rmtree(destination)
    if source:
        if not source.is_dir():
            raise SystemExit(f"base distribution does not exist: {source}")
        shutil.copytree(source, destination, symlinks=True)
    else:
        destination.mkdir(parents=True)


def normalize_macos_archives(destination: Path, ranlib: str) -> None:
    for archive in sorted((destination / "lib").glob("*.a")):
        subprocess.run([ranlib, "-D", str(archive)], check=True)


def install_component(cmake: str, build_dir: Path, destination: Path, component: str,
                      target_os: str = "", ranlib: str = "ranlib") -> None:
    # CMake's Darwin install script runs ranlib after copying each archive.
    # Its symbol-table timestamp must not invalidate an otherwise unchanged
    # predecessor SDK on every consumer build. Preserve full byte hashing.
    subprocess.run(
        [cmake, "--install", str(build_dir), "--prefix", str(destination), "--component", component],
        check=True,
    )
    if target_os == "macos":
        # Apple's install-time ranlib does not honor ZERO_AR_DATE reliably
        # when CMake recopies the archive. -D explicitly normalizes metadata.
        normalize_macos_archives(destination, ranlib)


def copy_libcxx(install: Path, destination: Path, target_os: str) -> None:
    headers = install / "include" / "c++" / "v1"
    libraries = install / "lib"
    if not headers.is_dir() or not libraries.is_dir():
        raise SystemExit("libc++ install is incomplete; run crt-cxx-build first")
    header_dest = destination / "include" / "c++" / "v1"
    if header_dest.exists():
        shutil.rmtree(header_dest)
    shutil.copytree(headers, header_dest)
    (destination / "lib").mkdir(parents=True, exist_ok=True)
    copied = 0
    for item in libraries.iterdir():
        if item.is_file() and item.name.startswith(("libc++", "libunwind", "unwind")):
            copied_item = destination / "lib" / item.name
            if target_os in ("linux", "macos") and item.is_symlink() and "/" not in os.readlink(item):
                # libc++.dylib -> libc++.1.dylib -> libc++.1.0.dylib: a dereferenced copy is a second file
                # with the same install name, which dyld loads as a second image (and a consumer that
                # recorded @rpath/libc++.dylib, like libcrtmedia, then maps two C++ runtimes). Keep the link.
                if copied_item.is_symlink() or copied_item.exists():
                    copied_item.unlink()
                os.symlink(os.readlink(item), copied_item)
                copied += 1
                continue
            shutil.copy2(item, copied_item)
            if target_os == "linux":
                remove_absolute_runtime_paths(copied_item, require_origin=True)
            copied += 1
    runtime_bin = install / "bin"
    if runtime_bin.is_dir():
        (destination / "bin").mkdir(parents=True, exist_ok=True)
        for item in runtime_bin.iterdir():
            if item.is_file() and ("c++" in item.name or item.name.startswith(("libunwind", "unwind"))):
                shutil.copy2(item, destination / "bin" / item.name)
                copied += 1
    if copied == 0:
        raise SystemExit("libc++ install contains no runtime libraries")


def copy_port_tools(port_prefix: Path | None, destination: Path) -> None:
    if not port_prefix:
        return
    source_bin = port_prefix / "bin"
    if not source_bin.is_dir():
        raise SystemExit(f"port tool prefix has no bin directory: {port_prefix}")
    candidates = [item for item in source_bin.iterdir() if item.name in ("make", "make.exe")]
    if not candidates:
        raise SystemExit(f"make was not installed under: {source_bin}")
    target_bin = destination / "system" / "bin"
    target_bin.mkdir(parents=True, exist_ok=True)
    for item in candidates:
        shutil.copy2(item, target_bin / item.name)


def copy_xkbcommon(install: Path | None, source: Path | None, root: Path,
                   destination: Path) -> dict | None:
    """Copy the Linux Simple Graphics source port and its provenance."""
    if not install:
        return None
    headers = install / "include" / "xkbcommon"
    library = install / "lib" / "libxkbcommon.a"
    license_file = source / "LICENSE" if source else None
    if not headers.is_dir() or not library.is_file() or not license_file or not license_file.is_file():
        raise SystemExit("xkbcommon install/source is incomplete for Simple Graphics packaging")
    header_dest = destination / "include" / "xkbcommon"
    if header_dest.exists():
        shutil.rmtree(header_dest)
    shutil.copytree(headers, header_dest)
    (destination / "lib").mkdir(parents=True, exist_ok=True)
    shutil.copy2(library, destination / "lib" / library.name)
    notice = destination / "share" / "licenses" / "xkbcommon" / "LICENSE"
    notice.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(license_file, notice)
    provenance = destination / "share" / "crt" / "dependencies" / "xkbcommon"
    provenance.mkdir(parents=True, exist_ok=True)
    shutil.copy2(root / "libcrtgfx" / "third_party" / "xkbcommon" / "recipe.json",
                 provenance / "recipe.json")
    return {
        "name": "xkbcommon",
        "kind": "private-static-port",
        "headers": ["include/xkbcommon"],
        "link_artifacts": ["lib/libxkbcommon.a"],
        "runtime_artifacts": [],
        "notices": ["share/licenses/xkbcommon/LICENSE"],
        "provenance": "share/crt/dependencies/xkbcommon/recipe.json",
    }


def copy_wayland_xdg_shell(install: Path | None, build_dir: Path | None,
                            destination: Path) -> dict | None:
    """Copy the generated xdg-shell protocol glue archive libcrtgfx's own
    Linux native Wayland backend (window_wayland_native.c) needs at link
    time -- a real, confirmed packaging gap (2026-09-13): libcrtgfx.a's own
    window_wayland_native.c.o carries plain undefined references to
    xdg_surface_interface/xdg_wm_base_interface/... (the generated xdg-shell
    protocol marshaling code libcrtgfx/CMakeLists.txt's own
    CRTGFX_WAYLAND_CLIENT_LIBRARIES links PRIVATE into the real crtgfx_window
    CMake target -- CMake's own PRIVATE-dependency-of-a-STATIC-library
    propagation forwards it onto every real in-tree/in-stage consumer's link
    line automatically), but this generated archive was never copied into
    the packaged SDK's own lib/ directory at all (unlike libxkbcommon.a,
    packaged via copy_xkbcommon() above for the exact same "a real
    crtgfx_window dependency this SDK must redistribute for external
    consumers to link against" reason) -- confirmed for real: examples/
    gfx-gpu's own standalone rebuild against a real packaged SDK failed
    outright with "undefined reference to xdg_surface_interface" once its
    own CMakeLists.txt started explicitly linking it (see that file's own
    comment). Unlike libxkbcommon.a and the real host libwayland-client.so
    itself, this archive is pure generated protocol-marshaling glue with no
    Bionic-vs-glibc ABI sensitivity at all (see libcrtgfx/CMakeLists.txt's
    own CRTGFX_LINUX_WAYLAND_CLIENT_LIB comment for why *that* one must stay
    the real host .so, resolved per-consumer via find_library(), never
    copied here) -- safe to redistribute as a plain static archive exactly
    like libxkbcommon.a."""
    if not install:
        return None
    library = install / "lib" / "libxdg-shell-protocol.a"
    protocols_checkout = build_dir / "xdg-shell-protocols" if build_dir else None
    license_file = protocols_checkout / "COPYING" if protocols_checkout else None
    if not library.is_file() or not license_file or not license_file.is_file():
        raise SystemExit("wayland xdg-shell install/build-dir is incomplete for native Wayland packaging")
    (destination / "lib").mkdir(parents=True, exist_ok=True)
    shutil.copy2(library, destination / "lib" / library.name)
    notice = destination / "share" / "licenses" / "wayland-protocols" / "COPYING"
    notice.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(license_file, notice)
    # No recipes/*.json entry backs this fetch (tools/build_wayland.py pins
    # its own repository/commit as module-level constants, not through the
    # recipe.json/porting system xkbcommon's own provenance doc references
    # above) -- write an equivalent minimal provenance doc here instead of
    # leaving verify_dist.py's own "every redistributed dependency names a
    # real provenance file" check with nothing to point at. `git rev-parse
    # HEAD` against the still-present checkout (tools/build_wayland.py's own
    # ensure_xdg_shell_protocol() leaves it on disk after fetching) records
    # the *actual* commit this specific archive was generated from, rather
    # than trusting the pinned constant never drifted from what was really
    # checked out.
    provenance_dir = destination / "share" / "crt" / "dependencies" / "wayland-protocols-xdg-shell"
    provenance_dir.mkdir(parents=True, exist_ok=True)
    try:
        commit = subprocess.run(
            ["git", "rev-parse", "HEAD"], cwd=protocols_checkout,
            check=True, capture_output=True, text=True,
        ).stdout.strip()
    except (subprocess.CalledProcessError, OSError):
        commit = None
    (provenance_dir / "provenance.json").write_text(
        json.dumps({
            "name": "wayland-protocols-xdg-shell",
            "repository": "https://gitlab.freedesktop.org/wayland/wayland-protocols.git",
            "sparse_path": "stable/xdg-shell",
            "commit": commit,
            "generated_by": "tools/build_wayland.py (wayland-scanner public-code/client-header)",
        }, indent=2) + "\n",
        encoding="utf-8",
    )
    return {
        "name": "wayland-protocols-xdg-shell",
        "kind": "private-static-port",
        "headers": [],
        "link_artifacts": ["lib/libxdg-shell-protocol.a"],
        "runtime_artifacts": [],
        "notices": ["share/licenses/wayland-protocols/COPYING"],
        "provenance": "share/crt/dependencies/wayland-protocols-xdg-shell/provenance.json",
    }


def copy_porting_sdk(root: Path, destination: Path) -> None:
    """Install the optional source-porting workflow, but not upstream sources."""
    tools_dest = destination / "tools"
    tools_dest.mkdir(parents=True, exist_ok=True)
    for name in DIST_PORTING_TOOLS:
        shutil.copy2(root / "tools" / name, tools_dest / name)

    porting_dest = destination / "porting"
    for directory in DIST_PORTING_DIRS:
        target = porting_dest / directory
        if target.exists():
            shutil.rmtree(target)
        shutil.copytree(root / "porting" / directory, target)
    shutil.copy2(root / "porting" / "DISTRIBUTION_README.md",
                 porting_dest / "README.md")


def copy_stage_recipes(recipes: list[Path], destination: Path) -> None:
    if not recipes:
        return
    recipe_dest = destination / "stages" / "recipes"
    recipe_dest.mkdir(parents=True, exist_ok=True)
    for recipe in recipes:
        shutil.copy2(recipe, recipe_dest / recipe.name)


def install_wrapper_applets(destination: Path, target_os: str) -> None:
    """Install every enabled Toybox applet needed by the packaged mksh."""
    suffix = ".exe" if target_os == "windows" else ""
    system_bin = destination / "system" / "bin"
    mksh = system_bin / f"mksh{suffix}"
    if mksh.is_file():
        # shell/CMakeLists.txt's own `install(TARGETS crt_tiny_sh ...)`
        # rule (OUTPUT_NAME "sh", part of the base crt-c component, every
        # platform) always lands directly at system/bin/sh<suffix> --
        # crt_tiny_sh only understands `-c <command>` (see
        # shell/tiny_sh/tiny_sh.c), not being run *as* a script, which is
        # exactly how a "#!/bin/sh" shebang line invokes its interpreter.
        # create_rootfs.py's own in-tree rootfs already gets this right by
        # explicitly aliasing "sh"/"sh.exe" to mksh (a full shell) and
        # keeping the tiny one under a separate "tiny-sh" name -- this
        # packaged/cumulative dist never got the equivalent treatment, so
        # every packaged SDK's own "sh" was silently the tiny, -c-only
        # shell instead, standing unnoticed until /bin/sh's own path
        # resolution got fixed below (see that comment): FreeType's
        # generated `install-sh` (invoked as a real multi-line script via
        # its own "#!/bin/sh" shebang, not as `sh -c ...`) then failed
        # instead with "sh: only -c scripts are supported by crt tiny sh"
        # -- found for real, 2026-09-10, immediately after the /bin/sh
        # path fix let that shebang resolve to a real file at all. Must
        # run before the extensionless-alias loop below, which copies
        # system/bin/sh<suffix> onward from whatever it is at that point.
        shutil.copy2(mksh, system_bin / f"sh{suffix}")
    toybox = system_bin / f"toybox{suffix}"
    if not toybox.is_file():
        raise SystemExit(f"distribution does not contain Toybox: {toybox}")
    if suffix:
        # Keep the dispatcher itself directly runnable by CRT's POSIX-shaped
        # PATH search as well as the individual applet aliases below.
        shutil.copy2(toybox, toybox.with_name("toybox"))
    for name in TOYBOX_APPLETS:
        alias = toybox.with_name(f"{name}{suffix}")
        shutil.copy2(toybox, alias)
        if suffix:
            # The CRT mksh/PAL PATH search does not append PATHEXT. Keep an
            # extensionless PE alias as rootfs creation already does.
            shutil.copy2(toybox, toybox.with_name(name))
    if suffix:
        # CRT's exec/PATH layer deliberately does not emulate PATHEXT.
        # Keep extensionless names for the other packaged shell tools too,
        # matching create_rootfs.py's runnable rootfs layout.
        for name in ("mksh", "sh", "make", "awk"):
            executable = destination / "system" / "bin" / f"{name}.exe"
            if executable.is_file():
                shutil.copy2(executable, executable.with_name(name))
    # Also alias the shell interpreter (and the other tools commonly named
    # in a hardcoded shebang line) into bin/ and usr/bin/, not just
    # system/bin/. This cumulative dist directory is used directly as
    # CRT_ROOTFS -- by activate.sh/activate.cmd above, and by
    # crt-port-build.py's packaged-SDK mode -- and CRT_ROOTFS's whole
    # premise (and its own PATH, "/system/bin:/bin:/usr/bin") is that
    # /bin and /usr/bin resolve too, not just /system/bin. Before this,
    # this dist's own top-level bin/ held only compiled native runtime
    # DLLs (libc.dll etc, from copy_libcxx/install_component in main()),
    # so any script whose shebang is a literal "#!/bin/sh" -- which is
    # how essentially every autoconf/libtool-generated script starts,
    # including libtool's own generated `install-sh` driver -- failed
    # CreateProcessA() with ERROR_FILE_NOT_FOUND every single time,
    # deterministically. Found and root-caused 2026-09-10 chasing
    # FreeType's isolated `make install`'s "can't fork - try again":
    # syscall.c's crt_createprocess_with_retry() (added first, suspecting
    # transient CreateProcessA flakiness under bursty spawn load) logs the
    # exact application_path on each retry, and it was always the same,
    # permanently-nonexistent ".../bin/sh" -- proving this is a real,
    # deterministic packaging gap, not a race. Deliberately narrow (just
    # these four names, not every Toybox applet): the concrete, reproduced
    # failure is /bin/sh specifically, and duplicating the full ~266MB
    # system/bin Toybox-applet set into two more directories per dist
    # stage isn't justified without a concrete case needing it -- add more
    # names here if/when a specific absolute shebang path is found to
    # need one. Mirrors create_rootfs.py's own ROOTFS_DIRS/shell_dir loop
    # over ("system/bin", "bin", "usr/bin") for the in-tree, non-packaged
    # rootfs -- this packaged dist was simply never given the same
    # treatment.
    for alias_dir_name in ("bin", "usr/bin"):
        alias_dir = destination / alias_dir_name
        alias_dir.mkdir(parents=True, exist_ok=True)
        for name in ("mksh", "sh", "make", "awk"):
            for candidate_name in (f"{name}{suffix}", name):
                source = destination / "system" / "bin" / candidate_name
                if source.is_file():
                    shutil.copy2(source, alias_dir / candidate_name)


def remove_absolute_macho_rpaths(path: Path) -> None:
    """install_name_tool -delete_rpath's every absolute LC_RPATH entry out
    of a macOS Mach-O file.

    The Mach-O sibling of crt_elf.py's remove_absolute_runtime_paths(),
    needed for the exact same reason (see this function's own call site
    below): a real, confirmed bug (2026-09-16, found on a genuine clean
    `out/`-deleted macOS build -- this project's own TODO.md Notice
    explicitly warns a long-lived `out/` can hide exactly this class of
    bug) -- `bin/make`/`system/bin/make`/`usr/bin/make` all carried an
    absolute `LC_RPATH` pointing at this checkout's own temporary
    `port-tests/install/lib` (tools/crt-port-build.py's own
    CRT_PORT_RPATH_DIR, unconditionally absolute on every host, appended
    by tools/crt-cc/tools/crt-c++'s own `-Wl,-rpath,${CRT_PORT_RPATH_DIR}`
    to every port link so an actual port-to-port shared-library dependency,
    e.g. libpng.so needing libz.so, can find it at runtime). GNU make
    itself needs no such thing -- confirmed via `otool -L`: its only
    dependency is the real `/usr/lib/libSystem.B.dylib` -- so the RPATH is
    pure dead weight with zero runtime purpose, exactly like the already-
    fixed Linux case below, just never given the macOS half of the same
    fix. Unlike ELF's `DT_RPATH` (rewritable in place within the same
    string-table slot, see crt_elf.py's own function), a Mach-O `LC_RPATH`
    is a fixed-size load command that can only be removed by an actual
    relink-shaped tool -- matches this project's own established
    precedent in tools/build_stage_04_gfx_media.py's own
    rewrite_stale_macho_rpaths(), which shells out to the same tool for
    the same structural reason."""
    for entry in macho_rpaths(path):
        if entry.startswith("/"):
            subprocess.run(["install_name_tool", "-delete_rpath", entry, str(path)],
                            check=True)


def write_posix_activation(destination: Path, target_os: str, target_arch: str) -> None:
    (destination / "activate.sh").write_text(
        """#!/bin/sh
# When sourced by Bash, $0 names the shell rather than this file.  Bash's
# BASH_SOURCE preserves the activation script path; zsh already exposes the
# sourced filename through $0, and direct execution retains the old fallback.
_crt_activate_source=${BASH_SOURCE:-$0}
_crt_dist_root=$(CDPATH= cd -- "$(dirname -- "$_crt_activate_source")" && pwd)
export CRT_SYSROOT="$_crt_dist_root"
export CRT_ROOTFS="$_crt_dist_root"
export CRT_TARGET_OS="__TARGET_OS__"
export CRT_TARGET_ARCH="__TARGET_ARCH__"
export CRT_HOST_CC="${CRT_CC:-${CRT_HOST_CC:-clang}}"
export CRT_HOST_CXX="${CRT_CXX:-${CRT_HOST_CXX:-clang++}}"
if [ -d "$_crt_dist_root/include/c++/v1" ]; then
  export CRT_CXX_STANDARD_INCLUDE_FLAGS="-isystem$_crt_dist_root/include/c++/v1"
fi
export CC="$_crt_dist_root/tools/crt-cc"
export CXX="$_crt_dist_root/tools/crt-c++"
export AR="${CRT_AR:-${AR:-llvm-ar}}"
export RANLIB="${CRT_RANLIB:-${RANLIB:-llvm-ranlib}}"
_crt_activate_host_arch=$CRT_TARGET_ARCH
if [ "$CRT_TARGET_OS" = linux ]; then
  _crt_activate_host_arch=$(uname -m)
  case "$_crt_activate_host_arch" in
    arm64) _crt_activate_host_arch=aarch64 ;;
    amd64|AMD64) _crt_activate_host_arch=x86_64 ;;
  esac
fi
if [ "$CRT_TARGET_OS" = linux ] && [ "$_crt_activate_host_arch" != "$CRT_TARGET_ARCH" ]; then
  # SDK shell/make/toybox are target programs, not build-host tools.
  export PATH="$_crt_dist_root/tools:$PATH"
else
  export PATH="$_crt_dist_root/tools:$_crt_dist_root/system/bin:$PATH"
fi
unset _crt_activate_host_arch
""".replace("__TARGET_OS__", target_os).replace("__TARGET_ARCH__", target_arch),
        encoding="utf-8",
    )
    os.chmod(destination / "activate.sh", 0o755)


def write_sdk_files(root: Path, destination: Path, target_os: str, target_arch: str,
                    target_triple: str, stage: str, tools: dict[str, str],
                    redistributed_dependencies: list[dict],
                    release_version: str = "development") -> None:
    tools_dest = destination / "tools"
    tools_dest.mkdir(parents=True, exist_ok=True)
    for name in DIST_WRAPPER_TOOLS:
        shutil.copy2(root / "tools" / name, tools_dest / name)
    if target_os == "windows":
        source_name, installed = WINDOWS_UTF8_MANIFEST
        (destination / installed).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / "tools" / source_name, destination / installed)
    (tools_dest / "crt-target.sh").write_text(
        f"CRT_SDK_TARGET_OS={target_os}\nCRT_SDK_TARGET_ARCH={target_arch}\n", encoding="utf-8", newline="\n")
    shutil.copy2(root / "LICENSE.md", destination / "LICENSE.md")
    write_posix_activation(destination, target_os, target_arch)
    (destination / "activate.cmd").write_text(
        """@echo off
set "CRT_SYSROOT=%~dp0"
set "CRT_ROOTFS=%CRT_SYSROOT%"
set "CRT_TARGET_OS=__TARGET_OS__"
set "CRT_TARGET_ARCH=__TARGET_ARCH__"
if defined CRT_CC set "CRT_HOST_CC=%CRT_CC%"
if defined CRT_CXX set "CRT_HOST_CXX=%CRT_CXX%"
if not defined CRT_HOST_CC for /f "delims=" %%I in ('where clang.exe 2^>nul') do if not defined CRT_HOST_CC set "CRT_HOST_CC=%%I"
if not defined CRT_HOST_CXX for /f "delims=" %%I in ('where clang++.exe 2^>nul') do if not defined CRT_HOST_CXX set "CRT_HOST_CXX=%%I"
if not defined CRT_HOST_CC set "CRT_HOST_CC=clang"
if not defined CRT_HOST_CXX set "CRT_HOST_CXX=clang++"
set "CRT_HOST_CC=%CRT_HOST_CC:\\=/%"
set "CRT_HOST_CXX=%CRT_HOST_CXX:\\=/%"
if exist "%CRT_SYSROOT%include\\c++\\v1" set "CRT_CXX_STANDARD_INCLUDE_FLAGS=-isystem%CRT_SYSROOT%include/c++/v1"
if not defined CRT_WINDOWS_SDK_LIBPATH if defined WindowsSdkDir if defined WindowsSDKLibVersion set "CRT_WINDOWS_SDK_LIBPATH=%WindowsSdkDir%Lib\\%WindowsSDKLibVersion%um\\__WINDOWS_SDK_ARCH__"
if not defined AR set "AR=llvm-ar"
if defined CRT_AR set "AR=%CRT_AR%"
if not defined RANLIB set "RANLIB=llvm-ranlib"
if defined CRT_RANLIB set "RANLIB=%CRT_RANLIB%"
set "CRT_MKSH_EXE=%CRT_SYSROOT%system\\bin\\mksh.exe"
set "CC=%CRT_SYSROOT%tools\\crt-cc.cmd"
set "CXX=%CRT_SYSROOT%tools\\crt-c++.cmd"
rem %CRT_SYSROOT%bin holds the runtime DLLs (libc.dll, libcrtgfx.dll, ...) that a
rem program rebuilt with this SDK imports; Windows has no RPATH, so PATH is how it
rem finds them. It comes before the host PATH so another toolchain's same-named
rem libc++.dll/libunwind.dll cannot shadow CRT's. Its tools (awk/make/mksh/sh) are
rem byte-identical to the ones in system\\bin, so the order among the two is moot.
set "PATH=%CRT_SYSROOT%tools;%CRT_SYSROOT%system\\bin;%CRT_SYSROOT%bin;%PATH%"
""".replace("__TARGET_OS__", target_os).replace("__TARGET_ARCH__", target_arch).replace(
            "__WINDOWS_SDK_ARCH__", "x64" if target_arch == "x86_64" else "arm64"),
        encoding="utf-8",
    )
    wrapper_suffix = ".cmd" if target_os == "windows" else ""
    toolchain = """# Use with: cmake -S <app> -B <build> -DCMAKE_TOOLCHAIN_FILE=<this-file>
get_filename_component(CRT_DISTRIBUTION_ROOT "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
if("__TARGET_OS__" STREQUAL "linux" AND NOT CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "__TARGET_ARCH__")
  set(CMAKE_SYSTEM_NAME Linux)
  set(CMAKE_SYSTEM_PROCESSOR "__TARGET_ARCH__")
endif()
set(CMAKE_SYSROOT "${CRT_DISTRIBUTION_ROOT}")
set(CMAKE_C_COMPILER "${CRT_DISTRIBUTION_ROOT}/tools/crt-cc__WRAPPER_SUFFIX__" CACHE FILEPATH "CRT C compiler wrapper")
set(CMAKE_CXX_COMPILER "${CRT_DISTRIBUTION_ROOT}/tools/crt-c++__WRAPPER_SUFFIX__" CACHE FILEPATH "CRT C++ compiler wrapper")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_C_STANDARD_LIBRARIES "" CACHE STRING "CRT wrapper supplies the C runtime" FORCE)
set(CMAKE_CXX_STANDARD_LIBRARIES "" CACHE STRING "CRT wrapper supplies the C++ runtime" FORCE)
if(DEFINED ENV{CRT_AR} AND NOT "$ENV{CRT_AR}" STREQUAL "")
  set(CMAKE_AR "$ENV{CRT_AR}" CACHE FILEPATH "External archiver")
endif()
if(DEFINED ENV{CRT_RANLIB} AND NOT "$ENV{CRT_RANLIB}" STREQUAL "")
  set(CMAKE_RANLIB "$ENV{CRT_RANLIB}" CACHE FILEPATH "External ranlib")
endif()
set(CMAKE_C_FLAGS_INIT "-ffreestanding -fno-builtin -nostdinc")
set(CMAKE_CXX_FLAGS_INIT "-ffreestanding -fno-builtin -nostdinc -nostdinc++")
# CMake's own default rpath computation, once CMAKE_SYSROOT is set above,
# treats it as a real target-device filesystem root and strips it from
# any absolute library path found underneath -- appropriate for real
# cross-compilation onto a separate device filesystem, but wrong here:
# CRT_DISTRIBUTION_ROOT is just wherever this SDK happens to be unpacked
# on this same host, not a chroot the consumer executable will actually
# run inside. Confirmed for real (2026-09-09): linking examples/gfx-
# simple against this stage's own installed libcrtgfx.dylib produced a
# real, reproducible "-rpath /lib" (the sysroot prefix silently stripped
# from the real "${CRT_DISTRIBUTION_ROOT}/lib" path) and the resulting
# executable failed to even start -- "dyld: Library not loaded: @rpath/
# libcrtgfx.dylib ... tried: '/lib/libcrtgfx.dylib' (no such file)".
# Setting CMAKE_BUILD_RPATH explicitly overrides that sysroot-relative
# default with the real, absolute lib directory instead, matching how
# this SDK's own wrapper scripts (tools/crt-cc) already reference
# ${CRT_SYSROOT}/lib/... by absolute path throughout.
set(CMAKE_BUILD_RPATH "${CRT_DISTRIBUTION_ROOT}/lib")
set(CMAKE_INSTALL_RPATH "${CRT_DISTRIBUTION_ROOT}/lib")
""".replace("__WRAPPER_SUFFIX__", wrapper_suffix).replace("__TARGET_OS__", target_os).replace("__TARGET_ARCH__", target_arch)
    (destination / "crt-toolchain.cmake").write_text(toolchain, encoding="utf-8")
    manifest = {
        "format": 1,
        "stage": stage,
        "target": {"os": target_os, "arch": target_arch},
        "target_triple": target_triple,
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "compiler_bundled": False,
        "external_tools_used_to_build": {
            name: Path(value).name if value else "" for name, value in tools.items()
        },
        "default_compile_options": ["-ffreestanding", "-fno-builtin", "-nostdinc"],
        # Windows genuinely has no usable bare "clang"/"ar"/"ranlib" (a
        # fresh CMake compiler probe there needs CRT_CC/CRT_CXX explicitly,
        # and the raw Windows SDK import-library path has no other source)
        # -- confirmed for real, HISTORY.md's own "isolated 04 stage" entry,
        # where the first complete Windows 03 -> 04 run got all the way
        # through a multi-hour FreeType/FFmpeg/Skia build before failing at
        # its own standalone CMake configure for exactly this reason. macOS
        # and Linux have no equivalent gap: bare clang/clang++/ar/ranlib
        # already resolve to real, directly usable system tools there (this
        # whole distribution-stage machinery has run repeatedly on macOS
        # this same day without ever setting any of these) -- CRT_CC/
        # CRT_CXX/CRT_AR/CRT_RANLIB stay purely optional overrides on those
        # two hosts (runtime_env() in tools/build_stage_04_gfx_media.py
        # already only *applies* them when present, never requires them).
        # A real, confirmed bug fixed the same day this comment was written
        # (2026-09-11): this list was unconditional for every target_os, so
        # the isolated 03 -> 04 upgrade's very first real macOS attempt
        # failed immediately demanding CRT_WINDOWS_SDK_LIBPATH be set even
        # though the target was macOS.
        "external_toolchain_environment": (
            ["CRT_CC", "CRT_CXX", "CRT_AR", "CRT_RANLIB", "CRT_WINDOWS_SDK_LIBPATH"]
            if target_os == "windows" else []
        ),
        "external_prerequisites": external_prerequisites_for(target_os, stage, target_arch),
        "redistributed_dependencies": redistributed_dependencies,
        "optional_tools": {
            "porting": {
                "included": True,
                "python": {"required": True, "minimum_version": "3.9"},
                "network_required_for_fetch": True,
                "standalone_smoke_ports": ["zlib"],
            }
        },
        "shell_environment": ({
            "provider": "crt-mksh-toybox",
            "external_posix_shell_required": False,
            "crt_shell_default": True,
        } if target_os == "windows" else {
            "provider": "host-posix-shell",
            "external_posix_shell_required": True,
            "crt_shell_default": False,
            "crt_shell_available": True,
        }),
    }
    # Additive provenance, not a new manifest format. Source-stage archives
    # already carry the immutable producer commit outside Git.
    stage_metadata = root / "stage.json"
    source_commit = None
    if stage_metadata.is_file():
        source_commit = json.loads(stage_metadata.read_text()).get("source_commit")
    elif (root / ".git").exists():
        source_commit = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
    if source_commit:
        manifest["source_commit"] = source_commit
    (destination / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    (destination / "VERSION").write_text(release_version + "\n", encoding="utf-8")


SKIA_CLOSURE_FILES = ("include/freetype2", "lib/libfreetype.a")
FFMPEG_CLOSURE_FILES = ("include/libavformat", "include/libavcodec",
                        "include/libswresample", "include/libavutil", "include/curl",
                        "include/mbedtls", "include/psa", "include/zlib.h", "include/zconf.h",
                        "lib/libavformat.a", "lib/libavcodec.a",
                        "lib/libswresample.a", "lib/libavutil.a", "lib/libcurl.a",
                        "lib/libmbedtls.a", "lib/libmbedx509.a", "lib/libmbedcrypto.a", "lib/libz.a")


def copy_media_development_dependencies(root: Path, destination: Path, prefix: Path,
                                      sources: Path, skia_source: Path | None, skia_library: Path | None,
                                      dependencies: list,
                                      components: tuple[str, ...] = ("skia", "ffmpeg")) -> list:
    """Option-ON in-tree SDKs must also be usable as an isolated predecessor.

    Never copy a whole build prefix (which can contain host generators or a
    conflicting OpenSSL curl). Copy only the existing media/Skia contract.
    `components` selects the closures to publish (PAL-04): "skia" is FreeType and Skia, "ffmpeg" is FFmpeg with
    curl, Mbed TLS and zlib. A partial package carries exactly one closure; the default is both.
    """
    skia = "skia" in components
    ffmpeg = "ffmpeg" in components
    for relative in (SKIA_CLOSURE_FILES if skia else ()) + (FFMPEG_CLOSURE_FILES if ffmpeg else ()):
        source = prefix / relative
        if not source.exists():
            raise SystemExit(f"option-ON predecessor dependency missing: {source}")
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        if source.is_dir():
            shutil.copytree(source, target, dirs_exist_ok=True)
        else:
            shutil.copy2(source, target)
    if skia:
        shutil.copy2(skia_library, destination / "lib/libskia.a")
        shutil.copytree(skia_source / "modules/skcms", destination / "include/modules/skcms", dirs_exist_ok=True)
    # Shared networking artifacts and import libraries are part of the SDK
    # on every OS. Windows zlib intentionally uses a PE DLL with a .so name;
    # Mbed TLS installs its DLLs in lib/, curl installs its DLL in bin/.
    for directory, patterns in (
        ("lib", ("libcurl.so*", "libmbed*.so*", "libz.so*", "libcurl*.dylib", "libmbed*.dylib", "libz*.dylib",
                 "libcurl*.dll*", "libmbed*.dll*", "libz*.dll*")),
        ("bin", ("libcurl*.dll", "libmbed*.dll", "libz*.dll")),
    ) if ffmpeg else ():
        for pattern in patterns:
            for source in (prefix / directory).glob(pattern):
                if source.is_file():
                    copied = destination / directory / source.name
                    copied.parent.mkdir(parents=True, exist_ok=True)
                    if copied.is_symlink() or copied.exists():
                        copied.unlink()
                    if source.is_symlink():
                        copied.symlink_to(source.resolve().name)
                    else:
                        shutil.copy2(source, copied)
                        with copied.open("rb") as handle:
                            magic = handle.read(4)
                        if magic == b"\x7fELF":
                            remove_absolute_runtime_paths(copied, require_origin=True)
                        elif sys.platform == "darwin" and copied.suffix == ".dylib":
                            # The port link added the wrapper's absolute SDK rpath (<sdk>/lib); the library keeps its
                            # relative @loader_path entry and resolves siblings from its own directory.
                            remove_absolute_macho_rpaths(copied)
    from build_stage_04_gfx_media import add_redistributed_dependencies, portable_macho_dependency_paths
    if sys.platform == "darwin":
        portable_macho_dependency_paths(destination, (prefix,))
    manifest = {"redistributed_dependencies": dependencies}
    add_redistributed_dependencies(root, destination, sources, skia_source, manifest, components)
    return manifest["redistributed_dependencies"]


def install_media_relink_kit(build, destination, dependencies, target_os, media_installed):
    """Ordinary media SDKs must also be valid isolated-Web predecessors."""
    ffmpeg = next((entry for entry in dependencies if entry.get("name") == "ffmpeg"), None)
    if ffmpeg is None:
        return
    relative = (crt_relink_kit.KIT_RELATIVE / "libcrtmedia").as_posix()
    if media_installed:
        crt_relink_kit.build_kit(build, crt_relink_kit.find_output(build, target_os), destination, "libcrtmedia")
    elif ffmpeg.get("relink_kit") != relative:
        raise SystemExit("inherited media SDK has no relink declaration; rebuild crt-media-dist first")
    problems = crt_relink_kit.check_kit(destination, "libcrtmedia")
    if problems:
        raise SystemExit("libcrtmedia relink kit: " + "; ".join(problems))
    ffmpeg["relink_kit"] = relative


def lvgl_dependency() -> dict:
    """Inventory for the pinned private renderer compiled into crtui."""
    return {
        "name": "lvgl",
        "kind": "private-static-port",
        "headers": [],
        "link_artifacts": [],
        "runtime_artifacts": [],
        "notices": [
            "share/licenses/lvgl/LICENCE.txt",
            "share/licenses/lvgl/qrcode/LICENSE.txt",
            "share/licenses/lvgl/barcode/LICENSE.txt",
            "share/licenses/lvgl/lodepng/LICENSE.txt",
            "share/licenses/lvgl/tjpgd/LICENSE.txt",
            "share/licenses/lvgl/gif/LICENSE",
            "share/licenses/lvgl/thorvg/LICENSE.txt",
            "share/licenses/lvgl/tiny_ttf/LICENSE.txt",
            "share/licenses/lvgl/Montserrat/OFL.txt",
            "share/licenses/lvgl/FontAwesome5/LICENSE.txt",
        ],
        "provenance": "share/crt/dependencies/lvgl/recipe.json",
    }


def crtui_cjk_font_dependency() -> dict:
    return {
        "name": "noto-sans-cjk",
        "kind": "embedded-font",
        "headers": [],
        "link_artifacts": [],
        "runtime_artifacts": [],
        "notices": ["share/licenses/noto-sans-cjk/OFL.txt"],
        "provenance": "share/crt/dependencies/noto-sans-cjk/recipe.json",
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--dest", required=True, type=Path)
    parser.add_argument("--base", type=Path)
    parser.add_argument("--component", action="append", default=[])
    parser.add_argument("--libcxx-install", type=Path)
    parser.add_argument("--port-prefix", type=Path)
    parser.add_argument("--xkbcommon-install", type=Path)
    parser.add_argument("--xkbcommon-source", type=Path)
    parser.add_argument("--wayland-xdg-shell-install", type=Path)
    parser.add_argument("--wayland-build-dir", type=Path)
    parser.add_argument("--stage-recipe", action="append", default=[], type=Path)
    parser.add_argument("--media-dependency-prefix", type=Path)
    parser.add_argument("--media-source-root", type=Path)
    parser.add_argument("--skia-source", type=Path)
    parser.add_argument("--skia-library", type=Path)
    parser.add_argument("--media-components", default="skia,ffmpeg",
                        help="comma-separated dependency closures an in-tree media package publishes (skia, ffmpeg)")
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--stage", required=True)
    parser.add_argument("--target-os", required=True)
    parser.add_argument("--target-arch", required=True)
    parser.add_argument("--target-triple", default="")
    parser.add_argument("--cc", default="")
    parser.add_argument("--cxx", default="")
    parser.add_argument("--ar", default="")
    parser.add_argument("--ranlib", default="")
    parser.add_argument("--archive", action="store_true")
    parser.add_argument(
        "--release-version", default="development",
        help="version token written to VERSION and into the archive name "
             "(crt-<version>-<os>-<arch>-<stage>); 'development' for local builds")
    args = parser.parse_args()

    normalized_arch = {
        "amd64": "x86_64",
        "x64": "x86_64",
        "arm64": "aarch64",
    }.get(args.target_arch.lower(), args.target_arch.lower())

    root = args.root.resolve()
    build_dir = args.build_dir.resolve()
    destination = args.dest.resolve()
    copy_base(args.base.resolve() if args.base else None, destination)
    inherited_dependencies = []
    inherited_manifest = destination / "manifest.json"
    if inherited_manifest.is_file():
        inherited_dependencies = json.loads(
            inherited_manifest.read_text(encoding="utf-8")
        ).get("redistributed_dependencies", [])
    # These are runtime-writable namespace directories, not build outputs.
    # Keep them in every cumulative SDK so the extracted distribution can be
    # used directly as CRT_ROOTFS.  In particular, Windows crt_mksh uses the
    # Android-compatible /data/local default for here-document temporary
    # files; $TMPDIR=/tmp does not override that internal mksh default.
    for relative in ("tmp", "data/local", "data/local/tmp"):
        (destination / relative).mkdir(parents=True, exist_ok=True)
    for component in args.component:
        install_component(args.cmake, build_dir, destination, component, args.target_os, args.ranlib or "ranlib")
    if args.libcxx_install:
        copy_libcxx(args.libcxx_install.resolve(), destination, args.target_os)
        if args.target_os == "macos":
            # copy2 kept the libc++ archives' build-time member dates and owner; every later stage rewrites them
            # deterministically, so an unnormalized 02-cxx (and a Development SDK built on it) never matched the
            # Full SDK byte for byte although every member was identical.
            normalize_macos_archives(destination, args.ranlib or "ranlib")
    copy_port_tools(args.port_prefix.resolve() if args.port_prefix else None, destination)
    redistributed_dependencies = list(inherited_dependencies)
    if (destination / "share/crt/dependencies/lvgl/recipe.json").is_file():
        redistributed_dependencies = [item for item in redistributed_dependencies if item["name"] != "lvgl"]
        redistributed_dependencies.extend((lvgl_dependency(), crtui_cjk_font_dependency()))
    if args.media_dependency_prefix:
        media_components = tuple(name for name in args.media_components.split(",") if name)
        if not media_components or set(media_components) - {"skia", "ffmpeg"}:
            raise SystemExit("--media-components takes skia and/or ffmpeg")
        if not args.media_source_root:
            raise SystemExit("a media SDK needs --media-source-root")
        if "skia" in media_components and not all((args.skia_source, args.skia_library)):
            raise SystemExit("a Skia media SDK needs --skia-source and --skia-library")
        redistributed_dependencies = copy_media_development_dependencies(
            root, destination, args.media_dependency_prefix.resolve(),
            args.media_source_root.resolve(),
            args.skia_source.resolve() if args.skia_source else None,
            args.skia_library.resolve() if args.skia_library else None,
            redistributed_dependencies, media_components)
    mingw_provenance = "share/crt/dependencies/mingw-w64-headers/fetch.json"
    if args.target_os == "windows" and (destination / mingw_provenance).is_file():
        redistributed_dependencies = [item for item in redistributed_dependencies
                                      if item["name"] != "mingw-w64-headers"]
        redistributed_dependencies.append({
            "name": "mingw-w64-headers", "kind": "private-sdk-headers",
            "headers": ["include/crt-mingw-w64-headers"],
            "link_artifacts": [], "runtime_artifacts": [],
            "notices": ["share/licenses/mingw-w64-headers/" + name
                        for name in ("COPYING", "DISCLAIMER", "DISCLAIMER.PD")],
            "provenance": mingw_provenance})
    xkbcommon = copy_xkbcommon(
        args.xkbcommon_install.resolve() if args.xkbcommon_install else None,
        args.xkbcommon_source.resolve() if args.xkbcommon_source else None,
        root, destination,
    )
    if xkbcommon and not any(item.get("name") == "xkbcommon"
                             for item in redistributed_dependencies):
        redistributed_dependencies.append(xkbcommon)
    wayland_xdg_shell = copy_wayland_xdg_shell(
        args.wayland_xdg_shell_install.resolve() if args.wayland_xdg_shell_install else None,
        args.wayland_build_dir.resolve() if args.wayland_build_dir else None,
        destination,
    )
    if wayland_xdg_shell and not any(item.get("name") == "wayland-protocols-xdg-shell"
                                     for item in redistributed_dependencies):
        redistributed_dependencies.append(wayland_xdg_shell)
    # libc/libm/libdl, the shell and the LLVM C++ runtime are redistributed by every stage; their
    # notices and provenance enter the SDK at the stage that first ships them.
    redistributed_dependencies = crt_runtime_notices.add_runtime_dependencies(
        root, destination, args.stage, redistributed_dependencies)
    # FFmpeg is LGPL: a stage that ships it carries the generated source offer (tools/crt_source_offer.py).
    if any(item.get("name") == "ffmpeg" for item in redistributed_dependencies):
        install_media_relink_kit(build_dir, destination, redistributed_dependencies, args.target_os,
                                "crt-media" in args.component)
        offer = crt_source_offer.install_offer(destination, crt_source_offer.render_offer(
            root, crt_source_offer.load_config(root), args.stage, args.release_version,
            crt_source_offer.components_from_root(root, args.stage, True), crt_source_offer.try_commit(root)))
        for item in redistributed_dependencies:
            if item.get("name") == "ffmpeg" and offer not in item["notices"]:
                item["notices"].append(offer)
    copy_porting_sdk(root, destination)
    copy_stage_recipes([recipe.resolve() for recipe in args.stage_recipe], destination)
    install_wrapper_applets(destination, args.target_os)
    if args.target_os in ("linux", "macos"):
        # GNU make is a fully static port in this SDK (no DT_NEEDED entries
        # on Linux; on macOS, confirmed via `otool -L`, only the real
        # /usr/lib/libSystem.B.dylib), but its upstream CMake install still
        # records the temporary port-test prefix as an absolute RUNPATH/
        # RPATH regardless. It has no runtime purpose and must not survive
        # in any of the three packaged shebang/PATH aliases. Linux-only
        # until a real macOS clean-build attempt (2026-09-16) hit the
        # identical gap via the Mach-O absolute-RPATH acceptance gate --
        # see remove_absolute_macho_rpaths()'s own comment for the full
        # story of that half.
        for relative in ("system/bin/make", "bin/make", "usr/bin/make"):
            packaged_make = destination / relative
            if packaged_make.is_file():
                if args.target_os == "linux":
                    remove_absolute_runtime_paths(packaged_make)
                else:
                    remove_absolute_macho_rpaths(packaged_make)
    write_sdk_files(
        root, destination, args.target_os, normalized_arch,
        args.target_triple or f"{normalized_arch}-{args.target_os}", args.stage,
        {"cc": args.cc, "cxx": args.cxx, "ar": args.ar, "ranlib": args.ranlib},
        redistributed_dependencies, args.release_version,
    )
    if args.archive:
        archive_format = "zip" if args.target_os == "windows" else "xztar"
        archive_name = destination.parent / (
            f"crt-{args.release_version}-{args.target_os}-{normalized_arch}-{args.stage}"
        )
        shutil.make_archive(str(archive_name), archive_format,
                            root_dir=destination.parent, base_dir=destination.name)
    print(f"CRT distribution ready: {destination}")


if __name__ == "__main__":
    main()

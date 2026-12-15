#!/usr/bin/env python3
"""Tests for ELF/PE/Mach-O dependency parsing and manifest classification."""

import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from crt_binary_dependencies import mixed_runtime_executables, validate_binary_dependencies
from crt_elf import DT_RPATH, DT_RUNPATH, needed_libraries
from crt_pe import imported_libraries
from crt_macho import (
    dependencies as macho_dependencies,
    dylib_id as macho_dylib_id,
    rpaths as macho_rpaths,
)
from create_stage_source import STAGES, STAGE_VALIDATION_PROJECT_PATHS


def write_elf(path: Path, needed: list[str], executable: bool = False,
              search_path: str = "", search_tag: int = DT_RUNPATH) -> None:
    data = bytearray(768)
    ident = b"\x7fELF" + bytes((2, 1, 1, 0)) + bytes(8)
    struct.pack_into(
        "<16sHHIQQQIHHHHHH", data, 0, ident, 3, 62, 1, 0, 64, 0, 0,
        64, 56, 2, 0, 0, 0,
    )
    strings = bytearray(b"\0")
    offsets = []
    for name in needed:
        offsets.append(len(strings))
        strings.extend(name.encode("utf-8") + b"\0")
    entries = [(5, 0x400200), (10, len(strings))]
    entries.extend((1, offset) for offset in offsets)
    if search_path:
        entries.append((search_tag, len(strings)))
        strings.extend(search_path.encode("utf-8") + b"\0")
        entries[1] = (10, len(strings))
    entries.append((0, 0))
    dynamic_size = len(entries) * 16
    struct.pack_into("<IIQQQQQQ", data, 64, 1, 4, 0, 0x400000, 0, 768, 768, 0x1000)
    struct.pack_into(
        "<IIQQQQQQ", data, 120, 2, 6, 0x100, 0x400100, 0,
        dynamic_size, dynamic_size, 8,
    )
    for index, entry in enumerate(entries):
        struct.pack_into("<QQ", data, 0x100 + index * 16, *entry)
    data[0x200:0x200 + len(strings)] = strings
    if executable:
        interp = b"/lib64/ld-linux-x86-64.so.2\0"
        struct.pack_into("<H", data, 56, 3)
        struct.pack_into("<IIQQQQQQ", data, 176, 3, 4, 0x280, 0x400280, 0, len(interp), len(interp), 1)
        data[0x280:0x280 + len(interp)] = interp
    path.write_bytes(data)


def write_pe(path: Path, imports: list[str], delay_imports: list[str] | None = None,
             dll: bool = False) -> None:
    delay_imports = delay_imports or []
    data = bytearray(0x800)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    coff = 0x84
    struct.pack_into("<HHIIIHH", data, coff, 0x8664, 1, 0, 0, 0, 240, 0x2022 if dll else 0x22)
    optional = coff + 20
    struct.pack_into("<H", data, optional, 0x20B)
    struct.pack_into("<Q", data, optional + 24, 0x140000000)
    struct.pack_into("<I", data, optional + 108, 16)
    if imports:
        struct.pack_into("<II", data, optional + 112 + 8, 0x1000, (len(imports) + 1) * 20)
    if delay_imports:
        struct.pack_into("<II", data, optional + 112 + 13 * 8,
                         0x1100, (len(delay_imports) + 1) * 32)
    section = optional + 240
    data[section:section + 8] = b".rdata\0\0"
    struct.pack_into("<IIII", data, section + 8, 0x600, 0x1000, 0x600, 0x200)

    next_name_rva = 0x1300
    for index, name in enumerate(imports):
        struct.pack_into("<IIIII", data, 0x200 + index * 20, 0, 0, 0,
                         next_name_rva, 0)
        encoded = name.encode("ascii") + b"\0"
        offset = 0x200 + next_name_rva - 0x1000
        data[offset:offset + len(encoded)] = encoded
        next_name_rva += len(encoded)
    for index, name in enumerate(delay_imports):
        struct.pack_into("<IIIIIIII", data, 0x300 + index * 32, 1,
                         next_name_rva, 0, 0, 0, 0, 0, 0)
        encoded = name.encode("ascii") + b"\0"
        offset = 0x200 + next_name_rva - 0x1000
        data[offset:offset + len(encoded)] = encoded
        next_name_rva += len(encoded)
    path.write_bytes(data)


def _pack_macho_dylib_command(cmd: int, name: str) -> bytes:
    fixed_size = 24  # cmd, cmdsize, name offset, timestamp, current/compat version
    encoded = name.encode("utf-8") + b"\0"
    padded = (fixed_size + len(encoded) + 7) // 8 * 8
    payload = bytearray(padded)
    struct.pack_into("<IIIIII", payload, 0, cmd, padded, fixed_size, 0, 0, 0)
    payload[fixed_size:fixed_size + len(encoded)] = encoded
    return bytes(payload)


def _pack_macho_rpath_command(path_str: str) -> bytes:
    fixed_size = 12  # cmd, cmdsize, path offset
    encoded = path_str.encode("utf-8") + b"\0"
    padded = (fixed_size + len(encoded) + 7) // 8 * 8
    payload = bytearray(padded)
    struct.pack_into("<III", payload, 0, 0x8000001c, padded, fixed_size)  # LC_RPATH
    payload[fixed_size:fixed_size + len(encoded)] = encoded
    return bytes(payload)


def write_macho(path: Path, load_dylibs: list[str], id_name: str | None = None,
                 rpaths: list[str] | None = None) -> None:
    """A minimal, real mach_header_64 (arm64, native little-endian) carrying
    one LC_ID_DYLIB (if id_name is given), one LC_RPATH per rpaths entry,
    then one LC_LOAD_DYLIB per load_dylibs entry -- matches crt_macho.py's
    own MH_MAGIC_64 detection and the dylib_command/rpath_command layouts
    its _lc_string() decodes."""
    commands = bytearray()
    ncmds = 0
    if id_name is not None:
        commands += _pack_macho_dylib_command(0xd, id_name)  # LC_ID_DYLIB
        ncmds += 1
    for path_str in (rpaths or []):
        commands += _pack_macho_rpath_command(path_str)
        ncmds += 1
    for name in load_dylibs:
        commands += _pack_macho_dylib_command(0xc, name)  # LC_LOAD_DYLIB
        ncmds += 1
    filetype = 6 if id_name is not None else 2  # MH_DYLIB : MH_EXECUTE
    header = bytearray(32)
    struct.pack_into("<IIIIIIII", header, 0, 0xfeedfacf, 0x0100000c, 0,
                      filetype, ncmds, len(commands), 0, 0)
    path.write_bytes(bytes(header) + bytes(commands))


def manifest(target_os: str, components: list[str]) -> dict:
    return {
        "target": {"os": target_os},
        "external_prerequisites": [{"components": components}],
    }


class BinaryDependencyTests(unittest.TestCase):
    def test_every_stage_asset_carries_validator_import_closure(self) -> None:
        required = set(STAGE_VALIDATION_PROJECT_PATHS)
        for stage, spec in STAGES.items():
            with self.subTest(stage=stage):
                # A stage may bundle the containing tools/ directory rather
                # than naming every validator separately (06-web).
                self.assertTrue(all(any(name == entry or
                    name.startswith(entry.rstrip("/") + "/")
                    for entry in spec["project_paths"]) for name in required))

    def test_static_libc_executable_loading_the_shared_libc_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            (dist / "bin").mkdir()
            (dist / "lib").mkdir()
            write_elf(dist / "lib" / "libc.so", [])
            write_elf(dist / "lib" / "libz.so.1", ["libc.so"])
            write_elf(dist / "lib" / "libcurl.so.4", ["libz.so.1"])
            write_elf(dist / "bin" / "shared", ["libcurl.so.4", "libc.so"], executable=True)
            write_elf(dist / "bin" / "static", ["libwayland-client.so.0"], executable=True)
            validate_binary_dependencies(dist, manifest("linux", ["libwayland-client.so.0"]))
            # curl's former layout: the libc arrives only through the packaged libraries, here two levels down
            write_elf(dist / "bin" / "curl", ["libcurl.so.4"], executable=True)
            self.assertEqual(["bin/curl -> libcurl.so.4"], mixed_runtime_executables(dist, "linux"))
            with self.assertRaisesRegex(SystemExit, "static libc"):
                validate_binary_dependencies(dist, manifest("linux", ["libwayland-client.so.0"]))

    def test_windows_static_libc_executable_loading_libc_dll_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            write_pe(dist / "libc.dll", [], dll=True)
            write_pe(dist / "libcurl.dll", ["LIBC.DLL"], dll=True)
            write_pe(dist / "shared.exe", ["libcurl.dll", "libc.dll"])
            self.assertEqual([], mixed_runtime_executables(dist, "windows"))
            write_pe(dist / "curl.exe", ["LibCurl.dll"])
            self.assertEqual(["curl.exe -> libcurl.dll"], mixed_runtime_executables(dist, "windows"))

    def test_linux_external_soname_does_not_load_an_unreachable_private_copy(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            (dist / "lib").mkdir()
            private = dist / "libexec" / "browser" / "lib"
            private.mkdir(parents=True)
            external = ["libva-drm.so.2"]
            write_elf(dist / "lib" / "libc.so", [])
            write_elf(private / "libva-drm.so.2", ["libc.so"])
            write_elf(dist / "lib" / "libvideo.so", external)
            app = dist / "player"
            private_search = "$ORIGIN/libexec/browser/lib"
            write_elf(app, external, executable=True, search_path="$ORIGIN/lib")
            validate_binary_dependencies(dist, manifest("linux", external))

            write_elf(app, external, executable=True, search_path=private_search)
            with self.assertRaisesRegex(SystemExit, "static libc.*\n  player -> libva-drm.so.2"):
                validate_binary_dependencies(dist, manifest("linux", external))

            write_elf(app, ["libvideo.so"], executable=True, search_path=private_search + ":$ORIGIN/lib")
            validate_binary_dependencies(dist, manifest("linux", external))
            write_elf(app, ["libvideo.so"], executable=True, search_path=private_search + ":$ORIGIN/lib",
                      search_tag=DT_RPATH)
            with self.assertRaisesRegex(SystemExit, "static libc.*\n  player -> libvideo.so"):
                validate_binary_dependencies(dist, manifest("linux", external))

    def test_elf_needed_parser_and_classification(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "bin" / "app"
            app.parent.mkdir()
            write_elf(app, ["libc.so", "libatomic.so.1"])
            write_elf(dist / "libc.so", [])
            self.assertEqual(["libc.so", "libatomic.so.1"], needed_libraries(app))
            validate_binary_dependencies(dist, manifest("linux", ["libatomic.so.1"]))

    def test_pe_normal_and_delay_imports_are_case_insensitive(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "bin" / "app.exe"
            app.parent.mkdir()
            write_pe(app, ["LIBC.DLL", "KERNEL32.dll"], ["D3D12.dll"])
            write_pe(dist / "libc.dll", [])
            self.assertEqual(
                ["LIBC.DLL", "KERNEL32.dll", "D3D12.dll"],
                imported_libraries(app),
            )
            validate_binary_dependencies(
                dist, manifest("windows", ["kernel32.DLL", "d3d12.DLL"]))

    def test_undeclared_and_embedded_path_dependencies_fail(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "app"
            write_elf(app, ["libmissing.so"])
            (dist / "libmissing.so").write_text("not a runtime library", encoding="utf-8")
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("linux", []))
            write_elf(app, ["/checkout/libbad.so"])
            (dist / "libbad.so").write_bytes(b"bundled name must not excuse path")
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("linux", []))

    def test_macho_dependency_parser_and_classification(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "examples" / "bin" / "app"
            app.parent.mkdir(parents=True)
            write_macho(app, [
                "@rpath/libcrtgfx.dylib",
                "/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation",
                "/usr/lib/libobjc.A.dylib",
            ], rpaths=["@loader_path/../../lib"])
            (dist / "lib").mkdir()
            write_macho(dist / "lib" / "libcrtgfx.dylib",
                        ["/usr/lib/libSystem.B.dylib"],
                        id_name="@rpath/libcrtgfx.dylib")
            self.assertEqual(
                [
                    "@rpath/libcrtgfx.dylib",
                    "/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation",
                    "/usr/lib/libobjc.A.dylib",
                ],
                macho_dependencies(app),
            )
            self.assertEqual(["@loader_path/../../lib"], macho_rpaths(app))
            self.assertIsNone(macho_dylib_id(app))
            self.assertEqual("@rpath/libcrtgfx.dylib", macho_dylib_id(dist / "lib" / "libcrtgfx.dylib"))
            validate_binary_dependencies(
                dist, manifest("macos", [
                    "Foundation.framework", "libobjc.A.dylib", "libSystem.B.dylib",
                ]))

    def test_macho_undeclared_dependency_and_leaked_id_path_fail(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "app"
            write_macho(app, ["/System/Library/Frameworks/Metal.framework/Versions/A/Metal"])
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            write_macho(app, ["@rpath/libcrtgfx.dylib"])
            (dist / "libcrtgfx.dylib").write_bytes(b"bundled name must not excuse a leaked path")
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            # A dependency naming a private, non-system absolute path (the
            # real 2026-09-14 libfreetype.6.dylib finding's own shape) fails
            # even when something with that basename happens to be bundled.
            write_macho(app, ["/private/tmp/build/sdk/lib/libcrtgfx.dylib"])
            (dist / "libcrtgfx.dylib").write_bytes(b"bundled name must not excuse a leaked path")
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            # An otherwise-clean dylib whose own LC_ID_DYLIB is an absolute
            # build-time path (not @rpath/...) must fail even though nothing
            # depends on it yet -- exactly the libfreetype.6.dylib bug.
            write_macho(app, [])
            write_macho(dist / "libfreetype.6.dylib", [],
                        id_name="/private/tmp/build/sdk/lib/libfreetype.6.dylib")
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))

    def test_macho_rpath_dependency_needs_a_portable_entry(self) -> None:
        # The real 2026-09-15 bug: crtgfx_skia_gpu_window_demo's only RPATH
        # was the absolute path baked in at publish time, so `mv`-ing the
        # published SDK anywhere else broke it outright even though the
        # dependency itself was properly declared and bundled.
        with tempfile.TemporaryDirectory() as temporary:
            dist = Path(temporary)
            app = dist / "examples" / "bin" / "app"
            app.parent.mkdir(parents=True)
            (dist / "lib").mkdir()
            write_macho(dist / "lib" / "libcrtgfx.dylib", [], id_name="@rpath/libcrtgfx.dylib")
            # Exclusively-absolute RPATH: fails, even though the dependency
            # itself is properly bundled and declared.
            write_macho(app, ["@rpath/libcrtgfx.dylib"], rpaths=["/build/temp/lib"])
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            # A portable entry is sufficient on its own. An absolute fallback
            # is build-tree-only state and must not survive publication.
            write_macho(app, ["@rpath/libcrtgfx.dylib"],
                        rpaths=["@loader_path/../../lib"])
            validate_binary_dependencies(dist, manifest("macos", []))
            write_macho(app, ["@rpath/libcrtgfx.dylib"],
                        rpaths=["@loader_path/../../lib", "/build/temp/lib"])
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            # Prefix lookalikes are not dyld's portable path tokens.
            write_macho(app, ["@rpath/libcrtgfx.dylib"],
                        rpaths=["@loader_path_backup/lib"])
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(dist, manifest("macos", []))
            # No @rpath dependency at all: no portable entry is required, but
            # an unrelated absolute LC_RPATH is still a published path leak.
            write_macho(app, ["/usr/lib/libSystem.B.dylib"], rpaths=["/build/temp/lib"])
            with self.assertRaises(SystemExit):
                validate_binary_dependencies(
                    dist, manifest("macos", ["libSystem.B.dylib"]))
            write_macho(app, ["/usr/lib/libSystem.B.dylib"])
            validate_binary_dependencies(dist, manifest("macos", ["libSystem.B.dylib"]))


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Keep the LVGL embedded in libcrtui.a separate from the public LVGL archive."""

import argparse
import re
import struct
import subprocess
import tempfile
from pathlib import Path

from check_crtui_privacy import tool


SYMBOL = re.compile(r"^(\S+) ([A-Za-z]) [0-9A-Fa-f]+(?: [0-9A-Fa-f]+)?\s*$")


def private_names(nm: str, archive: Path, required_symbol: str) -> dict[str, str]:
    output = subprocess.check_output(
        [nm, "--format=posix", "--extern-only", "--defined-only", archive], text=True
    )
    names = {}
    found_symbol = False
    for line in output.splitlines():
        match = SYMBOL.fullmatch(line)
        if not match:
            continue
        symbol, kind = match.groups()
        if kind.upper() == "A" or symbol.lstrip("_").startswith("crtui_"):
            continue
        # Preserve the leading object-format underscore on Mach-O.
        prefix = "_" if symbol.startswith("_") else ""
        name = symbol[len(prefix):]
        found_symbol |= name == required_symbol
        names[symbol] = prefix + "crtui_private_" + name
    if not found_symbol:
        raise SystemExit(f"renderer archive does not define {required_symbol}: {archive}")
    if required_symbol != "lv_init":
        # The vector companion shares the core renderer's private allocation
        # hooks. Its own namespacing must also redirect those references.
        undefined = subprocess.check_output(
            [nm, "--format=posix", "--undefined-only", archive], text=True
        )
        for line in undefined.splitlines():
            fields = line.split()
            if len(fields) < 2 or fields[1] != "U" or not fields[0].lstrip("_").startswith("lv_"):
                continue
            symbol = fields[0]
            prefix = "_" if symbol.startswith("_") else ""
            names[symbol] = prefix + "crtui_private_" + symbol[len(prefix):]
    return names


AR_MAGIC = b"!<arch>\n"
MACHO64_MAGIC = b"\xcf\xfa\xed\xfe"
LC_SYMTAB = 2


def archive_members(data: bytes):
    """(header, BSD long-name bytes, content) for each member of an ar archive."""
    if not data.startswith(AR_MAGIC):
        raise SystemExit("not an ar archive")
    offset = len(AR_MAGIC)
    while offset + 60 <= len(data):
        header = data[offset:offset + 60]
        size = int(header[48:58])
        body = data[offset + 60:offset + 60 + size]
        name_size = int(header[3:16]) if header.startswith(b"#1/") else 0
        yield header, body[:name_size], body[name_size:]
        offset += 60 + size + (size & 1)


def is_symbol_index(header: bytes, name: bytes) -> bool:
    return (name or header[:16]).startswith(b"__.SYMDEF")


def is_macho_archive(archive: Path) -> bool:
    for header, name, content in archive_members(archive.read_bytes()):
        if not is_symbol_index(header, name):
            return content.startswith(MACHO64_MAGIC)
    return False


def rename_macho_object(content: bytes, names: dict[bytes, bytes]) -> bytes:
    """Rename symbols of a 64-bit little-endian Mach-O relocatable object.

    Relocations refer to symbols by index, so only the string table grows.
    """
    if not content.startswith(MACHO64_MAGIC):
        raise SystemExit("archive member is not a 64-bit Mach-O object")
    command_count = struct.unpack_from("<I", content, 16)[0]
    offset = 32
    for _ in range(command_count):
        command, command_size = struct.unpack_from("<II", content, offset)
        if command == LC_SYMTAB:
            break
        offset += command_size
    else:
        return content
    symoff, symbol_count, stroff, strsize = struct.unpack_from("<IIII", content, offset + 8)
    if any(content[stroff + strsize:]):
        raise SystemExit("Mach-O string table is not at the end of the object")
    result = bytearray(content[:stroff + strsize])
    for index in range(symbol_count):
        entry = symoff + index * 16
        strx, kind = struct.unpack_from("<IB", content, entry)
        if kind & 0xE0 or not strx:  # debugger (stab) entry or unnamed symbol
            continue
        end = content.index(b"\0", stroff + strx)
        new = names.get(content[stroff + strx:end])
        if new is not None:
            struct.pack_into("<I", result, entry, len(result) - stroff)
            result += new + b"\0"
    result += bytes(-len(result) % 8)
    struct.pack_into("<I", result, offset + 20, len(result) - stroff)
    return bytes(result)


def rename_macho_archive(archive: Path, result: Path, names: dict[str, str]) -> None:
    """llvm-objcopy --redefine-syms for Mach-O: Xcode ships no llvm-objcopy."""
    encoded = {old.encode(): new.encode() for old, new in names.items()}
    output = bytearray(AR_MAGIC)
    for header, name, content in archive_members(archive.read_bytes()):
        if is_symbol_index(header, name):
            continue  # ranlib writes a new one
        body = name + rename_macho_object(content, encoded)
        output += header[:48] + b"%-10d" % len(body) + header[58:60] + body
        if len(body) & 1:
            output += b"\n"
    result.write_bytes(output)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--llvm-bin", required=True, type=Path)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--required-symbol", default="lv_init")
    args = parser.parse_args()
    archive = args.archive.resolve()

    nm = tool(args.llvm_bin, "llvm-nm")
    names = private_names(nm, archive, args.required_symbol)
    with tempfile.TemporaryDirectory(dir=archive.parent) as work:
        work = Path(work)
        result = work / archive.name
        if is_macho_archive(archive):
            rename_macho_archive(archive, result, names)
            ranlib = subprocess.check_output(["xcrun", "--find", "ranlib"], text=True).strip()
        else:
            objcopy = tool(args.llvm_bin, "llvm-objcopy")
            ranlib = tool(args.llvm_bin, "llvm-ranlib")
            mapping = work / "names"
            mapping.write_text("".join(f"{old} {new}\n" for old, new in sorted(names.items())),
                               encoding="utf-8")
            subprocess.run([objcopy, "--redefine-syms=" + str(mapping),
                            archive, result], check=True)
        subprocess.run([ranlib, result], check=True)
        result.replace(archive)


if __name__ == "__main__":
    main()

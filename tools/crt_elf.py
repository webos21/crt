#!/usr/bin/env python3
"""Minimal ELF runtime-search-path inspection and in-place rewriting."""

import struct
from pathlib import Path, PurePosixPath, PureWindowsPath


PT_LOAD = 1
PT_DYNAMIC = 2
PT_INTERP = 3
DT_NULL = 0
DT_NEEDED = 1
DT_STRTAB = 5
DT_STRSZ = 10
DT_RPATH = 15
DT_RUNPATH = 29


def _layout(data: bytes):
    if data[:4] != b"\x7fELF":
        return None
    if len(data) < 64:
        raise ValueError("truncated ELF header")
    elf_class, encoding = data[4], data[5]
    if elf_class not in (1, 2) or encoding not in (1, 2):
        raise ValueError("unsupported ELF class or byte order")
    endian = "<" if encoding == 1 else ">"
    if elf_class == 1:
        phoff = struct.unpack_from(endian + "I", data, 28)[0]
        phentsize, phnum = struct.unpack_from(endian + "HH", data, 42)
        ph_format = endian + "IIIIIIII"
        dynamic_format = endian + "II"
    else:
        phoff = struct.unpack_from(endian + "Q", data, 32)[0]
        phentsize, phnum = struct.unpack_from(endian + "HH", data, 54)
        ph_format = endian + "IIQQQQQQ"
        dynamic_format = endian + "QQ"
    if phnum == 0:
        return phoff, phentsize, phnum, ph_format, dynamic_format, elf_class
    if phentsize < struct.calcsize(ph_format):
        raise ValueError("invalid ELF program-header size")
    return phoff, phentsize, phnum, ph_format, dynamic_format, elf_class


def _dynamic_string_slots(data: bytes, wanted_tags: tuple[int, ...]) -> list[tuple[int, int, str]]:
    layout = _layout(data)
    if layout is None:
        return []
    phoff, phentsize, phnum, ph_format, dynamic_format, elf_class = layout
    loads = []
    dynamic = None
    for index in range(phnum):
        offset = phoff + index * phentsize
        if offset + struct.calcsize(ph_format) > len(data):
            raise ValueError("ELF program header is outside the file")
        values = struct.unpack_from(ph_format, data, offset)
        if elf_class == 1:
            kind, file_offset, virtual_address, _, file_size = values[:5]
        else:
            kind, _, file_offset, virtual_address, _, file_size = values[:6]
        if kind == PT_LOAD:
            loads.append((virtual_address, file_offset, file_size))
        elif kind == PT_DYNAMIC:
            dynamic = (file_offset, file_size)
    if dynamic is None:
        return []

    entry_size = struct.calcsize(dynamic_format)
    tags = []
    dynamic_offset, dynamic_size = dynamic
    for offset in range(dynamic_offset, dynamic_offset + dynamic_size, entry_size):
        if offset + entry_size > len(data):
            raise ValueError("ELF dynamic table is outside the file")
        tag, value = struct.unpack_from(dynamic_format, data, offset)
        if tag == DT_NULL:
            break
        tags.append((tag, value))
    strtab_address = next((value for tag, value in tags if tag == DT_STRTAB), None)
    strtab_size = next((value for tag, value in tags if tag == DT_STRSZ), None)
    if strtab_address is None or strtab_size is None:
        return []
    strtab_offset = None
    for virtual_address, file_offset, file_size in loads:
        if virtual_address <= strtab_address < virtual_address + file_size:
            strtab_offset = file_offset + strtab_address - virtual_address
            break
    if strtab_offset is None or strtab_offset + strtab_size > len(data):
        raise ValueError("ELF dynamic string table is outside a load segment")

    slots = []
    for tag, value in tags:
        if tag not in wanted_tags:
            continue
        start = strtab_offset + value
        limit = strtab_offset + strtab_size
        if start >= limit:
            raise ValueError("ELF dynamic string is outside the string table")
        end = data.find(b"\0", start, limit)
        if end < 0:
            raise ValueError("ELF dynamic string is not NUL-terminated")
        slots.append((start, end - start, data[start:end].decode("utf-8")))
    return slots


def _runtime_path_slots(data: bytes) -> list[tuple[int, int, str]]:
    return _dynamic_string_slots(data, (DT_RPATH, DT_RUNPATH))


def _read_elf(path: Path) -> bytes | None:
    with path.open("rb") as stream:
        magic = stream.read(4)
        if magic != b"\x7fELF":
            return None
        return magic + stream.read()


def interpreter(path: Path) -> str | None:
    """Return the actual ELF interpreter; DT_NEEDED alone omits this OS boundary."""
    data = _read_elf(path)
    if data is None:
        return None
    phoff, phentsize, phnum, ph_format, _, elf_class = _layout(data)
    result = None
    for index in range(phnum):
        offset = phoff + index * phentsize
        if offset + struct.calcsize(ph_format) > len(data):
            raise ValueError("ELF program header is outside the file")
        values = struct.unpack_from(ph_format, data, offset)
        if values[0] != PT_INTERP:
            continue
        start, size = (values[1], values[4]) if elf_class == 1 else (values[2], values[5])
        if result is not None or size < 2 or start + size > len(data):
            raise ValueError("invalid ELF interpreter segment")
        value = data[start:start + size]
        if value[-1:] != b"\0" or b"\0" in value[:-1]:
            raise ValueError("invalid ELF interpreter string")
        result = value[:-1].decode("utf-8")
    return result


def machine_id(path: Path) -> int | None:
    """Read ELF e_machine without loading a large WebKit binary into RAM."""
    with path.open("rb") as stream:
        header = stream.read(20)
    if not header.startswith(b"\x7fELF"):
        return None
    if len(header) != 20 or header[5] not in (1, 2):
        raise ValueError(f"invalid ELF header: {path}")
    return int.from_bytes(header[18:20], "little" if header[5] == 1 else "big")


def archive_machine_ids(path: Path) -> set[int]:
    """Audit every ELF member, including GNU/BSD long-name archives.

    Read only archive/member headers; static WebKit archives can exceed a GiB.
    Thin archives and unknown object formats are not self-contained target SDK
    artifacts and deliberately fail instead of following outside filenames.
    """
    machines = set()
    with path.open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError(f"not a self-contained archive: {path}")
        length = path.stat().st_size
        while stream.tell() < length:
            header = stream.read(60)
            if len(header) != 60 or header[58:] != b"`\n":
                raise ValueError(f"invalid archive member header: {path}")
            try:
                size = int(header[48:58])
                name = header[:16].decode("ascii").rstrip()
                filename_size = int(name[3:]) if name.startswith("#1/") else 0
            except (ValueError, UnicodeDecodeError) as error:
                raise ValueError(f"invalid archive member size/name: {path}") from error
            start = stream.tell()
            if size < filename_size or start + size > length:
                raise ValueError(f"truncated archive member: {path}")
            if filename_size:
                name = stream.read(filename_size).rstrip(b"\0").decode("utf-8")
            if name not in ("/", "//", "/SYM64/") and not name.startswith("__.SYMDEF"):
                data = stream.read(min(20, size - filename_size))
                if len(data) != 20 or not data.startswith(b"\x7fELF") or data[5] not in (1, 2):
                    raise ValueError(f"non-ELF member in target archive: {path}: {name}")
                machines.add(int.from_bytes(data[18:20], "little" if data[5] == 1 else "big"))
            stream.seek(start + size + (size & 1))
    if not machines:
        raise ValueError(f"target archive has no ELF members: {path}")
    return machines


def runtime_paths(path: Path, *, tags: tuple[int, ...] = (DT_RPATH, DT_RUNPATH)) -> list[str]:
    """Return DT_RPATH/DT_RUNPATH strings, or an empty list for non-ELF files."""
    data = _read_elf(path)
    if data is None:
        return []
    return [value for _, _, value in _dynamic_string_slots(data, tags)]


def needed_libraries(path: Path) -> list[str]:
    """Return DT_NEEDED names, or an empty list for non-ELF files."""
    data = _read_elf(path)
    if data is None:
        return []
    return [value for _, _, value in _dynamic_string_slots(data, (DT_NEEDED,))]


def is_absolute_runtime_entry(entry: str) -> bool:
    """Recognize both POSIX and Windows absolute paths in an ELF path list."""
    return PurePosixPath(entry).is_absolute() or PureWindowsPath(entry).is_absolute()


def relocate_absolute_runtime_paths(path: Path, replacement: str) -> bool:
    """Replace an all-absolute ELF RPATH/RUNPATH with a portable entry.

    For installed executables whose only runtime path is an absolute directory
    of the temporary build tree (e.g. `bin/curl`, installed by upstream's own
    `make install` with `RUNPATH=<prefix>/lib`): unlike the libraries, they
    carry no `$ORIGIN` entry that remove_absolute_runtime_paths() could keep,
    so it (correctly) refuses them. Rewrites in place without growing the file
    and leaves any slot that already has a non-absolute entry alone.
    """
    contents = _read_elf(path)
    if contents is None:
        return False
    data = bytearray(contents)
    encoded = replacement.encode("utf-8")
    changed = False
    for start, size, value in _runtime_path_slots(data):
        entries = [entry for entry in value.split(":") if entry]
        if not entries or not all(is_absolute_runtime_entry(e) for e in entries):
            continue
        if len(encoded) > size:
            raise ValueError(f"portable runtime path does not fit in {path}")
        data[start:start + len(encoded) + 1] = encoded + b"\0"
        changed = True
    if changed:
        path.write_bytes(data)
    return changed


def set_runtime_paths(path: Path, replacement: str) -> bool:
    """Set an existing ELF RPATH/RUNPATH slot, including mixed origin/absolute paths.

    Packaging knows the final layout. Unlike relocate_absolute_runtime_paths,
    it must not silently retain a mixed build-tree entry; never grows the file.
    """
    contents = _read_elf(path)
    if contents is None:
        return False
    data = bytearray(contents)
    encoded = replacement.encode("utf-8")
    slots = _runtime_path_slots(data)
    if not slots:
        raise ValueError(f"ELF has no runtime path slot: {path}")
    for start, size, _value in slots:
        if len(encoded) > size:
            raise ValueError(f"portable runtime path does not fit in {path}")
        data[start:start + len(encoded) + 1] = encoded + b"\0"
    path.write_bytes(data)
    return True


def remove_absolute_runtime_paths(path: Path, require_origin: bool = False) -> bool:
    """Remove absolute ELF RPATH/RUNPATH entries without growing the file."""
    contents = _read_elf(path)
    if contents is None:
        return False
    data = bytearray(contents)
    changed = False
    for start, size, value in _runtime_path_slots(data):
        entries = value.split(":")
        rewritten = ":".join(entry for entry in entries
                             if entry and not is_absolute_runtime_entry(entry))
        if rewritten == value:
            continue
        if require_origin and "$ORIGIN" not in rewritten.split(":"):
            raise ValueError(f"refusing to remove the only usable runtime path from {path}")
        encoded = rewritten.encode("utf-8")
        if len(encoded) > size:
            raise ValueError(f"rewritten runtime path does not fit in {path}")
        # Replace only the new string and its terminator. Linkers may suffix-
        # share dynamic strings, so zeroing the whole old slot could corrupt a
        # different entry that starts inside the removed absolute fallback.
        data[start:start + len(encoded) + 1] = encoded + b"\0"
        changed = True
    if changed:
        path.write_bytes(data)
    return changed

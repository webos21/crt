#!/usr/bin/env python3
"""Keep the LVGL embedded in libcrtui.a separate from the public LVGL archive."""

import argparse
import re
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


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--llvm-bin", required=True, type=Path)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--required-symbol", default="lv_init")
    args = parser.parse_args()
    archive = args.archive.resolve()

    nm = tool(args.llvm_bin, "llvm-nm")
    objcopy = tool(args.llvm_bin, "llvm-objcopy")
    ranlib = tool(args.llvm_bin, "llvm-ranlib")
    names = private_names(nm, archive, args.required_symbol)
    with tempfile.TemporaryDirectory(dir=archive.parent) as work:
        work = Path(work)
        mapping = work / "names"
        mapping.write_text("".join(f"{old} {new}\n" for old, new in sorted(names.items())),
                           encoding="utf-8")
        result = work / archive.name
        subprocess.run([objcopy, "--redefine-syms=" + str(mapping),
                        archive, result], check=True)
        subprocess.run([ranlib, result], check=True)
        result.replace(archive)


if __name__ == "__main__":
    main()

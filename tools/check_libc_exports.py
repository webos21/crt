#!/usr/bin/env python3
"""Check what the shared libc (libc.so, libc.dylib or libc.dll) exports against the build.

On every host: a function or object that a public header declares and the static libc defines must be exported by the
shared libc. The two have separate source lists, so a static link does not notice such a gap.

On Linux, with --manifest: libc.so exports only what the export list libc/libc.map.txt names. Names listed but not
defined already fail the link (--no-undefined-version).
"""

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

from crt_pe import exported_symbols as pe_exports

VERSION = "CRT_1.0"
# Header trees that describe other platforms' surfaces rather than this libc.
SKIPPED_HEADER_DIRS = {"mach"}


def manifest_names(text):
    """The `global:` names of the version script, in file order."""
    code = re.sub(r"#[^\n]*|/\*.*?\*/", "", text, flags=re.S)
    match = re.fullmatch(r"\s*%s\s*\{\s*global:(.*?)local:\s*\*;\s*\};\s*" % re.escape(VERSION), code, flags=re.S)
    if not match:
        raise ValueError("expected one %s node with global names and 'local: *;'" % VERSION)
    names = [part.strip() for part in match.group(1).split(";") if part.strip()]
    if any(not re.fullmatch(r"[A-Za-z_]\w*", name) for name in names):
        raise ValueError("the manifest lists names one by one; patterns are not allowed")
    return names


def declared_names(tree):
    """External functions and objects declared at file scope in a clang -ast-dump=json translation unit."""
    names = set()
    pending = [(tree, False)]
    while pending:
        node, at_file_scope = pending.pop()
        kind = node.get("kind")
        if at_file_scope and kind in ("FunctionDecl", "VarDecl") and node.get("storageClass") != "static":
            names.add(node.get("mangledName") or node.get("name"))
        inside = kind in ("TranslationUnitDecl", "LinkageSpecDecl")
        pending.extend((child, inside) for child in node.get("inner", []))
    return names


def header_names(cc, include, target=None):
    resource = subprocess.check_output([cc, "-print-resource-dir"], text=True).strip()
    base = [cc, *(["--target=" + target] if target else []), "-nostdinc", "-isystem", str(include), "-isystem", resource + "/include", "-D_GNU_SOURCE",
            "-std=gnu11", "-fsyntax-only", "-x", "c"]
    headers = sorted(path.relative_to(include).as_posix() for path in include.rglob("*.h")
                     if path.relative_to(include).parts[0] not in SKIPPED_HEADER_DIRS)
    source = "".join("#include <%s>\n" % header for header in headers)
    done = subprocess.run(base + ["-Xclang", "-ast-dump=json", "-"], input=source, encoding="utf-8",
                          errors="replace", capture_output=True)
    if done.returncode:
        raise ValueError("the public headers do not compile together:\n" + done.stderr[:4000])
    return declared_names(json.loads(done.stdout))


def c_name(symbol, target_os):
    """The C-level name: without an ELF version, or without the underscore Mach-O puts in front."""
    if target_os == "macos":
        return symbol[1:] if symbol.startswith("_") else symbol
    return symbol.split("@")[0]


def nm_names(nm, path, target_os, dynamic=False):
    options = (["-P", "-g", "-U"] if target_os == "macos" else
               ["--format=posix", "--defined-only", "--extern-only", *(["--dynamic"] if dynamic else [])])
    output = subprocess.check_output([nm, *options, str(path)], text=True, stderr=subprocess.DEVNULL)
    return {c_name(line.split()[0], target_os) for line in output.splitlines() if line and not line.endswith(":")}


def shared_exports(nm, path, target_os):
    # A PE export table needs no external tool, and nm does not list a DLL's exports.
    return set(pe_exports(path)) if target_os == "windows" else nm_names(nm, path, target_os, dynamic=True)


def problems(listed, exported, declared, defined):
    found = []
    for name in sorted(declared & defined - exported):
        found.append("declared by a public header and defined in the static libc, but not exported by the shared one: "
                     + name)
    if listed is None:
        return found
    for name in sorted(exported - set(listed) - {VERSION}):
        found.append("exported by libc.so but not listed in the manifest: " + name)
    for name in sorted({name for name in listed if listed.count(name) > 1}):
        found.append("listed twice in the manifest: " + name)
    return found


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--target-os", required=True, choices=("linux", "macos", "windows"))
    for name in ("shared", "static", "include"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--manifest", type=Path, help="the Linux export list")
    parser.add_argument("--cc", required=True)
    parser.add_argument("--target", help="compiler target triple, when the build sets one")
    parser.add_argument("--nm", required=True)
    args = parser.parse_args(argv)
    listed = manifest_names(args.manifest.read_text(encoding="utf-8")) if args.manifest else None
    exported = shared_exports(args.nm, args.shared, args.target_os)
    declared = header_names(args.cc, args.include, args.target)
    if args.target_os == "macos":
        declared = {c_name(name, "macos") for name in declared}  # clang reports the Mach-O spelling
    defined = nm_names(args.nm, args.static, args.target_os)
    # An empty side would make the comparison vacuously pass.
    if not exported or not declared & defined:
        print("nothing to compare: %d exports, %d declared and defined" % (len(exported), len(declared & defined)),
              file=sys.stderr)
        return 1
    found = problems(listed, exported, declared, defined)
    for line in found:
        print(line, file=sys.stderr)
    print("shared libc exports %d names, %d header-declared definitions checked%s, %d problems" % (
        len(exported - {VERSION}), len(declared & defined),
        "" if listed is None else ", manifest lists %d" % len(listed), len(found)))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the ELF libc.so export manifest (libc/libc.map.txt) against what was built.

Two ways the manifest can go wrong, neither of which a static link notices:

  * a function or object that a public header declares and libc.a defines is missing from libc.so, because it was
    never added to the manifest (or to the shared library's sources);
  * libc.so exports a name the manifest does not list.

Names listed in the manifest but not defined already fail the link (--no-undefined-version).
"""

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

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


def header_names(cc, include):
    resource = subprocess.check_output([cc, "-print-resource-dir"], text=True).strip()
    base = [cc, "-nostdinc", "-isystem", str(include), "-isystem", resource + "/include", "-D_GNU_SOURCE",
            "-std=gnu11", "-fsyntax-only", "-x", "c"]
    headers = sorted(path.relative_to(include).as_posix() for path in include.rglob("*.h")
                     if path.relative_to(include).parts[0] not in SKIPPED_HEADER_DIRS)
    source = "".join("#include <%s>\n" % header for header in headers)
    done = subprocess.run(base + ["-Xclang", "-ast-dump=json", "-"], input=source, text=True, capture_output=True)
    if done.returncode:
        raise ValueError("the public headers do not compile together:\n" + done.stderr[:4000])
    return declared_names(json.loads(done.stdout))


def symbols(nm, *argv):
    output = subprocess.check_output([nm, "--format=posix", "--defined-only", "--extern-only", *argv], text=True,
                                     stderr=subprocess.DEVNULL)
    return {line.split()[0].split("@")[0] for line in output.splitlines() if line and not line.endswith(":")}


def problems(listed, exported, declared, defined):
    found = []
    for name in sorted(declared & defined - exported):
        found.append("declared by a public header and defined in libc.a, but not exported by libc.so: " + name)
    for name in sorted(exported - set(listed) - {VERSION}):
        found.append("exported by libc.so but not listed in the manifest: " + name)
    for name in sorted({name for name in listed if listed.count(name) > 1}):
        found.append("listed twice in the manifest: " + name)
    return found


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("manifest", "libc-so", "libc-a", "include"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--cc", required=True)
    parser.add_argument("--nm", required=True)
    args = parser.parse_args(argv)
    listed = manifest_names(args.manifest.read_text(encoding="utf-8"))
    exported = symbols(args.nm, "--dynamic", str(args.libc_so))
    found = problems(listed, exported, header_names(args.cc, args.include), symbols(args.nm, str(args.libc_a)))
    for line in found:
        print(line, file=sys.stderr)
    print("libc.so exports %d names, manifest lists %d, %d problems" % (len(exported - {VERSION}), len(listed), len(found)))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())

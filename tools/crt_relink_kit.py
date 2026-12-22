#!/usr/bin/env python3
"""Relink kit for a shared library that statically folds in an LGPL library (FFmpeg in libcrtmedia).

LGPL lets a recipient replace the LGPL library inside a combined work only if the rest of the work is delivered in a
form that can be relinked. libcrtmedia's shared object is linked from CRT-owned objects plus FFmpeg's static archives;
this tool captures that link from the build (``ninja -t commands``) and writes a kit into the SDK:

    share/crt/relink/<name>/
        objects/*.obj|*.o       the CRT-side objects, exactly as linked
        support/*               export lists the link needs (.def, version scripts)
        relink.json             the link command with @SDK@/@OBJ@/@SUPPORT@/@OUT@ placeholders
        relink.py               stdlib-only runner (--ffmpeg-libdir DIR replaces the FFmpeg archives)
        README.txt

The link line is taken from the build, not written by hand, and any build-tree path that survives the rewrite fails
the kit instead of shipping a command that cannot work elsewhere.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

import crt_elf

OBJECT_SUFFIXES = (".o", ".obj")
SUPPORT_SUFFIXES = (".def", ".map", ".exp", ".ver", ".lds", ".txt")
# Options whose next token is a plain value (macOS clang/ld64): kept as written, never taken for a link input.
VALUE_OPTIONS = ("-arch", "-isysroot", "-install_name", "-framework", "-target", "-current_version",
                 "-compatibility_version", "-rpath")
FFMPEG_ARCHIVES = ("libavcodec.a", "libavformat.a", "libavutil.a", "libswresample.a")
KIT_RELATIVE = Path("share/crt/relink")

RUNNER = r'''#!/usr/bin/env python3
"""Relink {name} against your own build of the LGPL library. Standard library only.

  python relink.py [--ffmpeg-libdir DIR] [--out DIR] [--cc COMPILER] [--print]

Run it in a shell where the SDK is activated (Windows: call <sdk>\\activate.cmd; elsewhere: . <sdk>/activate.sh).
The SDK root is found from this file's location (share/crt/relink/{name}/) unless --sdk is given.
--ffmpeg-libdir replaces libavcodec.a, libavformat.a, libavutil.a and libswresample.a with the files of the same
names in DIR. Host libraries (the Windows SDK import libraries on Windows) are used from the paths recorded in
relink.json and must exist on this machine.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

KIT = Path(__file__).resolve().parent
FFMPEG = {ffmpeg!r}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sdk", type=Path, default=KIT.parents[3])
    parser.add_argument("--ffmpeg-libdir", type=Path)
    parser.add_argument("--out", type=Path, default=Path.cwd() / "relinked")
    parser.add_argument("--cc", help="compiler driver (default: the recorded one, found on PATH)")
    parser.add_argument("--print", action="store_true", help="show the link command and exit")
    args = parser.parse_args()
    # The compiler runs in the kit directory: every path must be absolute.
    args.sdk, args.out = args.sdk.resolve(), args.out.resolve()
    if args.ffmpeg_libdir is not None:
        args.ffmpeg_libdir = args.ffmpeg_libdir.resolve()
    recipe = json.loads((KIT / "relink.json").read_text(encoding="utf-8"))
    if not args.print and not (args.cc or os.environ.get("CRT_SYSROOT")):
        sys.exit("relink: activate the SDK first (Windows: call <sdk>\\activate.cmd, others: . <sdk>/activate.sh), "
                 "or pass --cc with your own compiler driver")
    command = []
    for item in [args.cc or recipe["compiler"]] + recipe["args"]:
        for name, value in (("@SDK@", args.sdk), ("@OBJ@", KIT / "objects"), ("@SUPPORT@", KIT / "support"),
                            ("@OUT@", args.out)):
            item = item.replace(name, str(value))
        if args.ffmpeg_libdir is not None and Path(item).name in FFMPEG:
            replacement = args.ffmpeg_libdir / Path(item).name
            if not replacement.is_file():
                sys.exit(f"relink: {{replacement}} does not exist")
            item = str(replacement)
        command.append(item)
    if args.print:
        print(subprocess.list2cmdline(command))
        return 0
    args.out.mkdir(parents=True, exist_ok=True)
    status = subprocess.run(command, cwd=KIT).returncode
    output = args.out / recipe["output"]
    if status == 0 and output.is_file() and output.read_bytes()[:4] == b"\x7fELF" and (KIT / "crt_elf.py").is_file():
        # The SDK's own library had its absolute build-time RPATH/RUNPATH entries removed after linking
        # (only $ORIGIN stays); do the same, so the relinked library is a drop-in replacement and does not
        # carry this machine's SDK path or a host library directory.
        sys.path.insert(0, str(KIT))
        import crt_elf
        if crt_elf.remove_absolute_runtime_paths(output, require_origin=True):
            print("relink: removed absolute runtime-path entries from", output)
    return status


if __name__ == "__main__":
    sys.exit(main())
'''

README = """Relink kit: {name}

{output} is linked from CRT-owned objects and the static FFmpeg archives (LGPL). To replace FFmpeg with your own
build and produce a new {output}:

  (activate the SDK first: Windows `call <sdk>\\activate.cmd`, others `. <sdk>/activate.sh`)
  python relink.py --ffmpeg-libdir <your FFmpeg lib directory> --out <output directory>

Build your FFmpeg with the recipe in the corresponding source (porting/recipes/ffmpeg.json) so that its libraries
carry the same names. relink.py --print shows the exact command. The objects here are the ones the SDK's {output}
was linked from (objects/MANIFEST.json has their SHA-256); the host libraries named in relink.json (for example the
Windows SDK import libraries) must exist on your machine. See share/licenses/SOURCE-OFFER.md for the source.
"""


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def installed_input_matches(source: Path, installed: Path) -> bool:
    """Require identical bytes, allowing the CRT/CMake portable ELF RPATH changes.

    Compare the actual install transformation on a disposable copy. Merely
    ignoring runtime-path bytes would also accept unrelated changes or damage
    to suffix-shared dynamic strings. Archives and non-ELF inputs stay exact.
    """
    if sha256(source) == sha256(installed):
        return True
    try:
        paths = crt_elf.runtime_paths(source)
        if len(paths) != 1:
            return False
        portable = ":".join(entry for entry in paths[0].split(":")
                            if entry and not crt_elf.is_absolute_runtime_entry(entry))
        if "$ORIGIN" not in portable.split(":") or crt_elf.runtime_paths(installed) != [portable]:
            return False
        with tempfile.TemporaryDirectory(prefix="crt-relink-input-") as raw:
            work = Path(raw)
            copied = work / source.name
            shutil.copy2(source, copied)
            # Port copies use CRT's suffix-sharing-safe rewrite; CMake's
            # install uses RPATH_CHANGE, which also clears unused padding.
            crt_elf.remove_absolute_runtime_paths(copied, require_origin=True)
            if sha256(copied) == sha256(installed):
                return True
            shutil.copy2(source, copied)
            script = work / "install-rpath.cmake"
            script.write_text('file(RPATH_CHANGE FILE "${INPUT}" OLD_RPATH "${OLD}" NEW_RPATH "${NEW}")\n',
                              encoding="utf-8")
            subprocess.run(["cmake", "-DINPUT=" + str(copied), "-DOLD=" + paths[0],
                            "-DNEW=" + portable, "-P", str(script)],
                           check=True, capture_output=True, text=True)
            return sha256(copied) == sha256(installed)
    except (ValueError, subprocess.CalledProcessError):
        return False


def link_tokens(commands: str, output: str, windows: bool | None = None) -> list:
    """The tokens of the single link command that produces `output` from ``ninja -t commands`` text."""
    windows = os.name == "nt" if windows is None else windows
    last = [line for line in commands.splitlines() if line.strip()][-1].strip()
    if windows and last.lower().startswith("c:\\windows\\system32\\cmd.exe /c"):
        last = last.split("/C", 1)[1].strip()
        if last.startswith('"') and last.endswith('"'):
            last = last[1:-1]
    tokens = shlex.split(last, posix=not windows)
    tokens = [token[1:-1] if len(token) > 1 and token[0] == token[-1] == '"' else token for token in tokens]
    segments, current = [], []
    for token in tokens:
        if token == "&&":
            segments.append(current)
            current = []
        else:
            current.append(token)
    segments.append(current)
    candidates = [segment for segment in segments
                  if segment and segment[0] not in (":", "cd") and any(Path(t.replace(chr(92), "/")).name == Path(output).name or t.endswith(output)
                                                                         for t in segment)]
    if len(candidates) != 1:
        raise SystemExit(f"cannot find the link command for {output} ({len(candidates)} candidates)")
    return candidates[0]


def under_sdk(token: str, roots: list, windows: bool | None = None) -> str:
    """`token` with the SDK location replaced by @SDK@ (separators normalised, case-insensitive on Windows).

    `roots` holds every spelling of the SDK directory (a build may name it through a symlink such as macOS /var)."""
    text = token.replace(chr(92), "/")
    for root in roots:
        root = root.replace(chr(92), "/").rstrip("/")
        position = text.lower().find(root.lower()) if (os.name == "nt" if windows is None else windows) else text.find(root)
        if position >= 0:
            return text[:position] + "@SDK@" + text[position + len(root):]
    return text


# Directories of the host's own toolchain or OS SDK; a kit may name these, never a directory of the build machine.
HOST_LIBRARY_PREFIXES = ("/usr/", "/lib/", "/lib64/", "/system/", "/library/", "/applications/")


def is_host_directory(directory: str) -> bool:
    text = directory.replace(chr(92), "/").lower().rstrip("/") + "/"
    return text.startswith(HOST_LIBRARY_PREFIXES) or "/program files" in text or "/windows kits/" in text


def library_names(name: str) -> tuple:
    """File names `-l<name>` can resolve to, in the order a linker prefers them."""
    return (f"lib{name}.dll.a", f"lib{name}.so", f"lib{name}.dylib", f"lib{name}.a", f"{name}.lib")


def resolve_libraries(tokens: list, build: Path, sdk_roots: list) -> list:
    """Name SDK libraries by their SDK path and drop the build machine's library search directories.

    A recorded `-lcurl` with `-L<build prefix>` links on the build machine only: on a recipient's machine the
    directory is gone and the compiler falls back to whatever the host has."""
    directories, pairs = [], []
    index = 0
    while index < len(tokens):
        token = tokens[index]
        if token == "-L" and index + 1 < len(tokens):
            pairs.append((tokens[index:index + 2], tokens[index + 1]))
            index += 2
        else:
            pairs.append(([token], token[2:] if token.startswith("-L") and len(token) > 2 else None))
            index += 1
    for _, directory in pairs:
        # Host directories are not searched: what the machine happens to have installed there is not an input.
        if directory is not None and "@SDK@" not in under_sdk(directory, sdk_roots) and not is_host_directory(directory):
            path = Path(directory)
            directories.append(path if path.is_absolute() else build / path)
    result = []
    for original, directory in pairs:
        if directory is not None:
            if "@SDK@" in under_sdk(directory, sdk_roots) or is_host_directory(directory):
                result += original
            continue
        token = original[0]
        if token.startswith("-l") and len(token) > 2:
            names = library_names(token[2:])
            found = next((path / name for path in directories for name in names if (path / name).is_file()), None)
            installed = next((path for root in sdk_roots for name in ([found.name] if found else names)
                              if (path := Path(root) / "lib" / name).is_file()), None)
            if installed is not None:
                if found is not None and not installed_input_matches(found.resolve(), installed.resolve()):
                    raise SystemExit(f"installed relink input differs from build: {found.name}")
                result.append("@SDK@/lib/" + installed.name)
                continue
            if found is not None:
                raise SystemExit(f"relink library is not installed in the SDK: {token} ({found})")
        result.append(token)
    return result


def rewrite(tokens: list, build: Path, sdk_roots: list, objects: dict, support: dict) -> list:
    """Placeholders for everything that depends on where the build and the SDK live."""
    result, skip, value_of = [], False, ""
    tokens = resolve_libraries(tokens, build, sdk_roots)
    for index, original in enumerate(tokens):
        if skip:
            skip = False
            continue
        if original == "-Xlinker" and index + 1 < len(tokens) and tokens[index + 1].startswith("--dependency-file="):
            # CMake/Ninja's link-dependency output is build bookkeeping,
            # not an input or a required output of a recipient's relink.
            skip = True
            continue
        if original.startswith("-Wl,-rpath,"):
            # shlex keeps the shell's quoted backslash before $ORIGIN.
            # Do this before under_sdk's Windows separator normalization.
            entries = original[len("-Wl,-rpath,"):].replace("\\$ORIGIN", "$ORIGIN").split(":")
            portable = ":".join(entry for entry in entries
                                if entry and not crt_elf.is_absolute_runtime_entry(entry))
            if portable:
                result.append("-Wl,-rpath," + portable)
            continue
        token = under_sdk(original, sdk_roots)
        if value_of:
            value_of = ""
            result.append(token)
            continue
        if token in VALUE_OPTIONS:
            value_of = token
            result.append(token)
            continue
        if token == "-o":
            result += ["-o", f"@OUT@/{Path(tokens[index + 1].replace(chr(92), '/')).name}"]
            skip = True
            continue
        if token.startswith("-Wl,--out-implib,"):
            result.append("-Wl,--out-implib,@OUT@/" + Path(token.split(",", 2)[2].replace(chr(92), "/")).name)
            continue
        if token.startswith("-") or index == 0 or "@SDK@" in token:
            result.append(token)
            continue
        absolute = token.startswith('/') or bool(re.match(r"^[A-Za-z]:[/\\]", token))
        path = Path(token)
        resolved = path if absolute else build / path
        if token.lower().endswith(OBJECT_SUFFIXES):
            # CMake embeds the whole source path in an object's directory (long, host-specific): keep the file name,
            # and add the owning target's directory only when two objects would collide.
            name = resolved.name
            if name in objects and objects[name] != resolved:
                name = f"{resolved.parent.parent.name}__{name}" if resolved.parent.name != resolved.parent.parent.name else f"{len(objects)}__{name}"
            objects[name] = resolved
            result.append(f"@OBJ@/{name}")
        elif token.lower().endswith(SUPPORT_SUFFIXES) and resolved.is_file():
            support[resolved.name] = resolved
            result.append(f"@SUPPORT@/{resolved.name}")
        elif resolved.is_file() and token.lower().endswith((".a", ".lib", ".so", ".dylib")):
            # Ordinary CMake names build/install-prefix libraries, not the SDK.
            # A matching basename alone never authorizes substitution.
            candidates = [Path(root) / "lib" / resolved.name for root in sdk_roots]
            installed = next((path for path in candidates if path.is_file()), None)
            if installed is not None:
                if not installed_input_matches(resolved, installed):
                    raise SystemExit(f"installed relink input differs from build: {resolved.name}")
                result.append(f"@SDK@/lib/{resolved.name}")
            elif build in resolved.parents and token.lower().endswith(".dll.a"):
                # Retain an ordinary bootstrap import descriptor verbatim as
                # kit support, not as another runtime or a substituted archive.
                support[resolved.name] = resolved
                result.append(f"@SUPPORT@/{resolved.name}")
            elif absolute and build not in resolved.parents:
                result.append(token)
            else:
                raise SystemExit(f"relink library is not installed in the SDK: {original}")
        elif absolute and build not in resolved.parents:
            result.append(token)  # a host library outside the build and the SDK (recorded as such)
        else:
            raise SystemExit(f"link input {original!r} is neither a CRT object, an export list nor in the SDK; "
                             "the kit would not work elsewhere")
    return result


OUTPUT_CANDIDATES = {"windows": ("bin/libcrtmedia.dll",), "linux": ("lib/libcrtmedia.so", "bin/libcrtmedia.so"),
                     "macos": ("lib/libcrtmedia.dylib", "bin/libcrtmedia.dylib")}


def find_output(build: Path, target_os: str, ninja: str = "ninja") -> str:
    targets = subprocess.run([ninja, "-C", str(build), "-t", "targets", "all"], check=True,
                             capture_output=True, text=True).stdout
    names = {line.split(":", 1)[0].strip() for line in targets.splitlines()}
    for candidate in OUTPUT_CANDIDATES[target_os]:
        if candidate in names:
            return candidate
    raise SystemExit(f"no libcrtmedia shared library target in {build} (looked for {OUTPUT_CANDIDATES[target_os]})")


def build_kit(build: Path, output: str, sdk: Path, name: str, ninja: str = "ninja", kit_root: Path | None = None) -> Path:
    commands = subprocess.run([ninja, "-C", str(build), "-t", "commands", output], check=True,
                              capture_output=True, text=True).stdout
    tokens = link_tokens(commands, output)
    objects, support = {}, {}
    args = rewrite(tokens, build.resolve(), sorted({str(sdk), str(sdk.resolve())}), objects, support)
    kit = (kit_root or sdk) / KIT_RELATIVE / name
    if kit.exists():
        shutil.rmtree(kit)
    (kit / "objects").mkdir(parents=True)
    manifest = {}
    for object_name, source in sorted(objects.items()):
        shutil.copy2(source, kit / "objects" / object_name)
        manifest[object_name] = sha256(source)
    if support:
        (kit / "support").mkdir()
        for support_name, source in support.items():
            shutil.copy2(source, kit / "support" / support_name)
        (kit / "support/MANIFEST.json").write_text(json.dumps(
            {name: sha256(source) for name, source in sorted(support.items())}, indent=2) + "\n",
            encoding="utf-8", newline="\n")
    (kit / "objects" / "MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
    recipe = {"format": 1, "name": name, "output": Path(output).name, "compiler": args[0] if "@SDK@" in args[0] else Path(args[0]).name,
              "ffmpeg_archives": list(FFMPEG_ARCHIVES), "args": args[1:]}
    (kit / "relink.json").write_text(json.dumps(recipe, indent=2) + "\n", encoding="utf-8", newline="\n")
    if Path(output).suffix == ".so":
        # ELF: relink.py strips absolute RPATH/RUNPATH entries after linking, as the stage did for the SDK's copy.
        shutil.copy2(Path(__file__).resolve().parent / "crt_elf.py", kit / "crt_elf.py")
    (kit / "relink.py").write_text(RUNNER.format(name=name, ffmpeg=list(FFMPEG_ARCHIVES)), encoding="utf-8", newline="\n")
    (kit / "README.txt").write_text(README.format(name=name, output=Path(output).name), encoding="utf-8", newline="\n")
    return kit


def check_kit(sdk: Path, name: str, kit_root: Path | None = None) -> list:
    """Problems with an installed kit (empty list = fine). Used by verify_dist."""
    kit = (kit_root or sdk) / KIT_RELATIVE / name
    problems = []
    required = ["relink.json", "relink.py", "README.txt", "objects/MANIFEST.json"]
    if (kit / "relink.json").is_file() and json.loads((kit / "relink.json").read_text(encoding="utf-8")).get("output", "").endswith(".so"):
        required.append("crt_elf.py")
    for relative in required:
        if not (kit / relative).is_file():
            problems.append(f"{(KIT_RELATIVE / name / relative).as_posix()} is missing")
    if problems:
        return problems
    recipe = json.loads((kit / "relink.json").read_text(encoding="utf-8"))
    manifest = json.loads((kit / "objects" / "MANIFEST.json").read_text(encoding="utf-8"))
    support_manifest = kit / "support/MANIFEST.json"
    if support_manifest.is_file():
        for filename, digest in json.loads(support_manifest.read_text(encoding="utf-8")).items():
            path = kit / "support" / filename
            if not path.is_file() or sha256(path) != digest:
                problems.append(f"relink kit support {filename} is missing or differs from its manifest")
    if not manifest:
        problems.append("the relink kit has no objects")
    for object_name, digest in manifest.items():
        path = kit / "objects" / object_name
        if not path.is_file() or sha256(path) != digest:
            problems.append(f"relink kit object {object_name} is missing or differs from its manifest")
    previous = ""
    for item in recipe["args"]:
        directory = item if previous == "-L" else item[2:] if item.startswith("-L") else ""
        previous = item
        if directory and "@SDK@" not in directory and not is_host_directory(directory):
            problems.append(f"relink kit searches a build-machine directory: {directory}")
    for item in [recipe["compiler"]] + recipe["args"]:
        if "@OBJ@/" in item and Path(item.split("@OBJ@/", 1)[1]).name not in manifest:
            problems.append(f"relink.json names an object that is not in the kit: {item}")
        if "@SDK@/" in item and not (sdk / item.split("@SDK@/", 1)[1]).is_file():
            problems.append(f"relink.json names an SDK file that is not installed: {item}")
        if "@SUPPORT@/" in item and not (kit / "support" / Path(item).name).is_file():
            problems.append(f"relink.json names a support file that is not in the kit: {item}")
    for archive in recipe["ffmpeg_archives"]:
        if not (sdk / "lib" / archive).is_file():
            problems.append(f"the FFmpeg archive lib/{archive} is not installed")
    return problems


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--output", required=True, help="the linked file as ninja names it, e.g. bin/libcrtmedia.dll")
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--name", default="libcrtmedia")
    parser.add_argument("--ninja", default="ninja")
    parser.add_argument("--kit-root", type=Path, help="write the kit under this directory instead of the SDK (tests)")
    args = parser.parse_args(argv)
    kit = build_kit(args.build_dir, args.output, args.sdk, args.name, args.ninja, args.kit_root)
    problems = check_kit(args.sdk, args.name, args.kit_root)
    if problems:
        print("\n".join(problems), file=sys.stderr)
        return 1
    print(f"relink kit: {kit}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

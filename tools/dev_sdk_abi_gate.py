#!/usr/bin/env python3
"""Fail a Dev SDK candidate whose link surface lost something its published baseline had.

Captures every ELF, Mach-O or PE image, object and archive of both SDKs with the compare_dev_sdk_*_abi.py tools,
then sorts the differences. These fail the gate:

  a removed image or alias, a removed or changed library export or static definition, an added or removed native
  library dependency, and changed load metadata (SONAME, install name, loader, search path, deployment target, ...).

Additions, symbol-level import changes and the exports an executable loses or changes are reported for review and do
not fail: nothing links against the SDK's programs, and their export tables follow whatever libc code they pulled in.
The gate does not decide what is public: every externally visible library name counts. A reviewed difference is listed in the pin file's "accepted" array as
{"host", "path", "kind", "item", "reason"}, or with "items" (a list) in place of "item" when one reason covers
several findings of one path and kind.

The baseline is the signed release pinned in .github/ci/sdk-abi-baselines.json for the candidate's host. Exit status:
0 passed, 1 incompatible differences, 2 the comparison could not be made.
"""

import argparse
import json
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tarfile
import zipfile

import ci_sdk_cli_smoke as signed
import compare_dev_sdk_elf_abi as elf
import compare_dev_sdk_macho_abi as macho
import compare_dev_sdk_pe_abi as pe

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
PINS = ROOT / ".github/ci/sdk-abi-baselines.json"

# Any other difference that is not a symbol set, a dependency list or a toolchain version stamp is load metadata and
# fails, so a newly captured field cannot pass unnoticed.
SYMBOL_SETS = {"exports": "export", "static_symbols": "definition"}
LISTED_IN_MARKDOWN = 50


class GateError(Exception):
    pass


def dependencies(image):
    """Native libraries an image loads: DT_NEEDED or Mach-O dylibs, or the DLLs named by PE imports."""
    if "needed" in image:
        return list(image["needed"])
    return sorted({row[0] for row in image.get("imports", []) if len(row) == 2})


def is_executable(image):
    """A program rather than a library: ELF ET_EXEC or with a loader, otherwise the captured Mach-O or PE type."""
    return image.get("file_type") == "execute" or image.get("elf_type") == 2 or bool(image.get("interpreter"))


def classify(old, new):
    """Split the differences of two capture() snapshots into (incompatible, for review)."""
    delta = elf.compare(old, new)
    breaking, review = [], []

    def add(rows, path, kind, item):
        rows.append({"path": path, "kind": kind, "item": item})

    for path in delta["removed_images"]:
        add(breaking, path, "image-removed", path)
    for path in delta["added_images"]:
        add(review, path, "image-added", path)
    for path, change in delta["changed_aliases"].items():
        if change["before"] is None:
            add(review, path, "alias-added", change["after"])
        else:
            add(breaking, path, "alias-removed" if change["after"] is None else "alias-changed", change["before"])
    for path, fields in delta["changed_metadata"].items():
        before, after = old["binaries"][path], new["binaries"][path]
        libraries, current = dependencies(before), dependencies(after)
        for name in sorted(set(libraries) - set(current)):
            add(breaking, path, "dependency-removed", name)
        for name in sorted(set(current) - set(libraries)):
            add(breaking, path, "dependency-added", name)
        for field, change in fields.items():
            if field in SYMBOL_SETS:
                kind = SYMBOL_SETS[field]
                remaining = {row[0] for row in after.get(field, [])}
                lost = set()
                program = field == "exports" and is_executable(before) and is_executable(after)
                for row in change["removed"]:
                    lost.add(row[0])
                    suffix = "-changed" if row[0] in remaining else "-removed"
                    if program:
                        add(review, path, "executable-export" + suffix, list(row))
                    else:
                        add(breaking, path, kind + suffix, list(row))
                for row in change["added"]:
                    if row[0] not in lost:
                        add(review, path, kind + "-added", list(row))
            elif field == "imports":
                for side in ("removed", "added"):
                    for row in change[side]:
                        add(review, path, "import-" + side, list(row))
            elif field == "needed":
                if set(libraries) == set(current):
                    add(review, path, "dependency-order", change["after"])
            elif field == "sdk":
                add(review, path, "build-sdk-changed", change)
            elif field == "dylib_versions":
                # Mach-O: the loader enforces the compatibility version; the current version follows the build SDK.
                for name in sorted(set(change["before"] or {}) | set(change["after"] or {})):
                    left, right = (change["before"] or {}).get(name), (change["after"] or {}).get(name)
                    if left == right:
                        continue
                    same = left and right and left["compatibility"] == right["compatibility"]
                    add(review if same else breaking, path,
                        "dylib-current-version" if same else "load-metadata-changed",
                        {"field": name, "before": left, "after": right})
            else:
                add(breaking, path, "load-metadata-changed", {"field": field, **change})
    return breaking, review


def apply_accepted(breaking, accepted, host):
    """Move reviewed findings out of the failures. Returns (still failing, accepted, entries that matched nothing).

    Each reviewed name is its own entry here, so a stale name inside an "items" list is reported as unused too.
    """
    entries = []
    for entry in accepted:
        if entry["host"] != host:
            continue
        if not entry.get("reason"):
            raise GateError("every accepted entry needs a reason")
        shared = {key: value for key, value in entry.items() if key not in ("item", "items")}
        entries.extend({**shared, "item": item} for item in (entry["items"] if "items" in entry else [entry["item"]]))
    failing, allowed, used = [], [], set()
    for finding in breaking:
        for index, entry in enumerate(entries):
            if all(entry[key] == finding[key] for key in ("path", "kind", "item")):
                allowed.append({**finding, "reason": entry["reason"]})
                used.add(index)
                break
        else:
            failing.append(finding)
    return failing, allowed, [entry for index, entry in enumerate(entries) if index not in used]


def extract(archive, destination):
    destination.mkdir()
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as bundle:
            for name in bundle.namelist():
                parts = PurePosixPath(name.replace("\\", "/")).parts
                if not parts or parts[0] == "/" or ".." in parts or ":" in parts[0]:
                    raise GateError("unsafe path in the baseline archive: " + name)
            bundle.extractall(destination)
    else:
        if not hasattr(tarfile, "data_filter"):
            raise GateError("this Python lacks tarfile extraction filters")
        with tarfile.open(archive) as bundle:
            bundle.extractall(destination, filter="data")
    if (destination / "manifest.json").is_file():
        return destination
    roots = [path.parent for path in destination.glob("*/manifest.json")]
    if len(roots) != 1:
        raise GateError("expected exactly one SDK in the baseline archive")
    return roots[0]


def fetch_baseline(pins, host, work, from_dir):
    """Download (or copy) the pinned release, check size, digest and publisher signature, then extract it."""
    pin = pins["hosts"][host]
    openssl = shutil.which("openssl")
    if not openssl:
        raise GateError("openssl is required to check the publisher signature")
    key = ROOT / pins["publisher"]["key_file"]
    if signed.spki_fingerprint(openssl, key) != pins["publisher"]["key_spki_sha256"]:
        raise GateError("the publisher key file does not match the pinned SPKI fingerprint")
    download = work / "baseline-download"
    download.mkdir()
    archive, signature = download / pin["asset"], download / pin["signature"]["name"]
    for target in (archive, signature):
        if from_dir:
            shutil.copyfile(Path(from_dir) / target.name, target)
        else:
            signed.download("%s%s/%s" % (pins["release_base"], pin["release"], target.name), target)
    signed.check_pinned("the baseline archive", archive, pin["size"], pin["sha256"])
    signed.check_pinned("the baseline signature", signature, pin["signature"]["size"], pin["signature"]["sha256"])
    signed.verify_signature(openssl, key, signature, archive)
    return extract(archive, work / "baseline")


def capturer(target_os, args):
    """The per-format capture function with its native inspection tools resolved."""
    wanted = {"linux": (("readelf", "readelf"), ("nm", "llvm-nm")),
              "macos": (("nm", "nm"), ("otool", "otool"), ("lipo", "lipo")),
              "windows": (("readobj", "llvm-readobj"), ("nm", "llvm-nm"))}[target_os]
    tools = []
    for option, default in wanted:
        name = getattr(args, option) or default
        path = shutil.which(name)
        if not path:
            raise GateError("missing inspection tool: " + name)
        tools.append(path)
    module = {"linux": elf, "macos": macho, "windows": pe}[target_os]
    return lambda root: module.capture(root, *tools)


def markdown(report):
    lines = ["### Dev SDK ABI gate (%s): %s" % (report["host"], "PASSED" if report["passed"] else "FAILED"), "",
             "Baseline %s (`%s`), candidate %s (`%s`)." % (
                 report["baseline"]["version"], report["baseline"]["producer_source_commit"][:12],
                 report["candidate"]["version"], report["candidate"]["producer_source_commit"][:12]),
             "%d images and archives in the baseline, %d in the candidate, %d with different bytes." % (
                 report["baseline"]["images"], report["candidate"]["images"], report["changed_binaries"])]
    for title, key in (("Incompatible", "incompatible"), ("Accepted", "accepted"), ("For review", "review")):
        rows = report[key]
        lines += ["", "#### %s: %d" % (title, len(rows))]
        for kind in sorted({row["kind"] for row in rows}):
            matching = [row for row in rows if row["kind"] == kind]
            lines += ["", "%s (%d)" % (kind, len(matching)), ""]
            lines += ["- `%s`: `%s`" % (row["path"], json.dumps(row["item"])) for row in matching[:LISTED_IN_MARKDOWN]]
            if len(matching) > LISTED_IN_MARKDOWN:
                lines.append("- ... %d more in report.json" % (len(matching) - LISTED_IN_MARKDOWN))
    if report["unused_accepted"]:
        lines += ["", "%d accepted names matched nothing and can be removed." % len(report["unused_accepted"])]
    return "\n".join(lines) + "\n"


def run(args):
    candidate, work = args.candidate.resolve(), args.output.resolve()
    if work.is_relative_to(candidate):
        raise GateError("the output directory must be outside the candidate SDK")
    target = json.loads((candidate / "manifest.json").read_text(encoding="utf-8"))["target"]
    host = "%s-%s" % (target["os"], target["arch"])
    pins = json.loads(args.pins.read_text(encoding="utf-8"))
    if host not in pins["hosts"]:
        raise GateError("no baseline is pinned for " + host)
    capture = capturer(target["os"], args)
    work.mkdir(parents=True)
    subprocess.run([sys.executable, TOOLS / "verify_dist.py", "--dist", candidate, "--stage", "02-cxx",
                    "--profile", "dev"], check=True, timeout=600)
    # The published baseline is authenticated by its signature, not re-judged by today's profile rules.
    baseline = fetch_baseline(pins, host, work, args.baseline_from)
    old, new = capture(baseline), capture(candidate)
    if any(old[key] != new[key] for key in ("target", "target_triple")):
        raise GateError("the baseline is for another native target")
    delta = elf.compare(old, new)
    breaking, review = classify(old, new)
    failing, allowed, unused = apply_accepted(breaking, pins["accepted"], host)
    summary = lambda state: {**{key: state[key] for key in ("version", "producer_source_commit", "content_sha256")},
                             "images": len(state["binaries"])}
    report = {"host": host, "passed": not failing, "release": pins["hosts"][host]["release"],
              "baseline": summary(old), "candidate": summary(new),
              "changed_binaries": len(delta["changed_binary_bytes"]),
              "incompatible": failing, "accepted": allowed, "unused_accepted": unused, "review": review}
    for name, value in (("baseline", old), ("candidate", new), ("comparison", delta), ("report", report)):
        elf.write(work / (name + ".json"), value)
    (work / "report.md").write_text(markdown(report), encoding="utf-8")
    print("ABI gate %s: %s; %d incompatible, %d accepted, %d for review. See %s" % (
        host, "passed" if report["passed"] else "FAILED", len(failing), len(allowed), len(review), work / "report.md"))
    return 0 if report["passed"] else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--candidate", required=True, type=Path, help="extracted Dev SDK to judge")
    parser.add_argument("--output", required=True, type=Path, help="new directory for the baseline and the report")
    parser.add_argument("--baseline-from", type=Path, help="directory holding the pinned archive and .sig (no download)")
    parser.add_argument("--pins", type=Path, default=PINS)
    for option in ("readelf", "nm", "readobj", "otool", "lipo"):
        parser.add_argument("--" + option, help="inspection tool for the formats that use it")
    try:
        return run(parser.parse_args(argv))
    except (GateError, signed.SmokeError, ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        print("ABI gate could not compare: %s: %s" % (type(error).__name__, error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Full SDK (cumulative 06-web) profile sidecar.

It identifies an installed Full SDK for a consumer the way ``crt_dev_profile``
does for the Development SDK. The Full SDK carries the same utility ports
(``crt_utility_ports``), so it declares the Development capabilities and the
upper-stage ones.
"""

import argparse
import json
from pathlib import Path
import subprocess
import sys

import crt_dev_profile as dev

SIDECAR = "share/crt/contracts/full.json"
CAPABILITIES = dev.CAPABILITIES + ["crtgfx-1", "crtmedia-1", "crtui-1", "crtweb-1"]
REQUIRED = ("include/crt/platform.h", "include/crtgfx", "include/crtmedia", "include/crtui", "include/crtweb",
            "libexec/crtweb", "share/crt/cmake/crt_upper_imports.cmake")
TLS_TRUST = {"mode": "explicit-ca-file", "bundled": False}


def load(sdk, name):
    return json.loads((sdk / name).read_text(encoding="utf-8"))


def write(sdk, commit, dirty):
    """Add the sidecar to a 06-web SDK. ``commit``/``dirty`` describe the packaging tree."""
    manifest = load(sdk, "manifest.json")
    if manifest.get("stage") != "06-web":
        raise ValueError("the Full profile requires a cumulative 06-web SDK")
    if (sdk / SIDECAR).exists():
        raise ValueError("the SDK already has a Full profile; a candidate is never updated in place")
    target_os = manifest["target"]["os"]
    source = manifest["source_commit"]
    dev.apply_persona_shims(sdk, target_os)
    data = {"format": 1, "profile": "full", "capabilities": CAPABILITIES, "target": manifest["target"],
            "version": (sdk / "VERSION").read_text().strip(),
            # The consumer binds these to manifest.source_commit. A profile written by another tree is marked dirty,
            # so that it is not taken for the producer's own output.
            "producer_source_commit": source, "base_source_commit": source,
            "producer_working_tree_dirty": dirty or commit != source,
            "compile_provenance": {"source_commit": source, "working_tree_dirty": False},
            "runtime_sha256": dev.runtime_digests(sdk), "tls_trust": TLS_TRUST,
            "consumer_compile_options": dev.consumer_options(target_os),
            "public_header_personas": dev.persona_records(sdk, target_os)}
    sidecar = sdk / SIDECAR
    sidecar.parent.mkdir(parents=True, exist_ok=True)
    sidecar.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def check(sdk, manifest):
    try:
        profile = load(sdk, SIDECAR)
    except (OSError, ValueError):
        return ["Full SDK profile sidecar missing or invalid"]
    problems = []
    if (profile.get("format") != 1 or profile.get("profile") != "full" or manifest.get("stage") != "06-web"
            or profile.get("target") != manifest.get("target")
            or profile.get("version") != (sdk / "VERSION").read_text().strip()
            or profile.get("producer_source_commit") != manifest.get("source_commit")):
        problems.append("Full SDK profile/manifest/version identity mismatch")
    if profile.get("capabilities") != CAPABILITIES:
        problems.append("Full SDK capability list differs from the profile")
    if profile.get("tls_trust") != TLS_TRUST:
        problems.append("Full SDK must require consumer-supplied explicit CA trust")
    target_os = manifest.get("target", {}).get("os")
    if profile.get("consumer_compile_options") != dev.consumer_options(target_os):
        problems.append("Full SDK consumer compile options must be empty")
    try:
        if profile.get("public_header_personas") != dev.persona_records(sdk, target_os):
            problems.append("Full SDK public-header persona record does not match the installed shim headers")
    except (OSError, ValueError) as error:
        problems.append("Full SDK public-header persona shims invalid: %s" % error)
    observed = dev.runtime_digests(sdk)
    if not observed or profile.get("runtime_sha256") != observed:
        problems.append("Full SDK runtime digest mismatch")
    problems.extend(dev.port_problems(sdk, manifest, "Full SDK"))
    problems.extend(f"Full SDK is missing {name}" for name in REQUIRED if not (sdk / name).exists())
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="extracted 06-web SDK to add the profile to")
    args = parser.parse_args(argv)
    root = Path(__file__).resolve().parents[1]

    def git(*command):
        return subprocess.check_output(["git", "-C", str(root), *command], text=True).strip()

    try:
        sdk = args.sdk.resolve(strict=True)
        write(sdk, git("rev-parse", "HEAD"), bool(git("status", "--porcelain")))
        problems = check(sdk, load(sdk, "manifest.json"))
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        problems = [str(error)]
    for problem in problems:
        print("FULL PROFILE FAIL:", problem, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

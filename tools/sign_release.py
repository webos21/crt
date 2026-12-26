#!/usr/bin/env python3
"""Sign every staged Full SDK draft of one version with the offline publisher key.

For each host this finds the staging receipt, downloads the draft payload,
checks it against the receipt, writes one <asset>.sig per file, verifies the
signatures with the pinned public key and, with --upload, attaches them to the
draft. It never publishes: it prints the finalizer commands instead.

Run it on the machine that holds the private key. The key is only handed to
openssl; --plan needs no key and downloads no payload.
"""

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import release_signing as rs

ROOT = Path(__file__).resolve().parents[1]
PUBLIC_KEY = ROOT / "docs/security/crt-release-publisher.pub"
HOSTS = ("linux.x64", "linux.arm64", "macos.arm64", "windows.x64", "windows.arm64")
WORKFLOW = "sdk-full-release.yml"


def receipts(repo):
    """Finalization receipts of successful staging runs, newest first."""
    runs = rs.json.loads(rs.gh("run", "list", "--repo", repo, "--workflow", WORKFLOW, "--status", "success",
                               "--limit", "40", "--json", "databaseId"))
    for run in runs:
        with tempfile.TemporaryDirectory(prefix="crt-receipt-") as temp:
            try:
                yield rs.stage_receipt(repo, run["databaseId"], Path(temp) / "receipt")
            except rs.SigningError as error:  # rehearsal or expired receipt
                print(f"note: run {run['databaseId']} skipped: {error}", file=sys.stderr)


def find_drafts(repo, version, hosts):
    """Return {host: (receipt, live view)} for the newest staged release of each host."""
    pattern = re.compile(rf"v{re.escape(version)}\+full\.({'|'.join(map(re.escape, hosts))})(\.[0-9]+)?")
    found = {}
    for receipt in receipts(repo):
        match = pattern.fullmatch(receipt["draft"]["tag"])
        if not match or match.group(1) in found:
            continue
        try:
            view = rs.release_view(repo, receipt["release_id"])
        except rs.SigningError:  # the draft was deleted and staged again
            continue
        found[match.group(1)] = (receipt, view)
        if len(found) == len(hosts):
            break
    missing = [host for host in hosts if host not in found]
    rs.require(not missing, f"no staged release for: {', '.join(missing)}")
    return {host: found[host] for host in hosts}


def check_draft(receipt, view):
    """The live draft must still be exactly what the staging run verified, plus signatures."""
    staged = receipt["draft"]
    tag, payload = staged["tag"], staged["assets"]
    rs.require(view["draft"] is True, f"{tag}: already published")
    rs.require(payload and all(rs.ASSET.fullmatch(name) and not name.endswith(".sig") for name in payload),
               f"{tag}: invalid staged asset names")
    rs.require({**view, "assets": {name: view["assets"].get(name) for name in payload}} == staged,
               f"{tag}: draft differs from its staging receipt")
    extra = set(view["assets"]) - set(payload) - {name + ".sig" for name in payload}
    rs.require(not extra, f"{tag}: unexpected assets: {', '.join(sorted(extra))}")
    return payload


def fetch(repo, tag, directory, payload):
    """Download only what is missing or stale, then check every payload byte."""
    directory.mkdir(parents=True, exist_ok=True)
    for name, item in sorted(payload.items()):
        path = directory / name
        if path.is_file() and path.stat().st_size == item["size"] and rs.sha256(path) == item["sha256"]:
            continue
        print(f"  download {name} ({item['size'] / 1e6:.1f} MB)", flush=True)
        rs.gh("release", "download", tag, "--repo", repo, "--dir", directory, "--pattern", name, "--clobber")
        rs.require(path.is_file() and path.stat().st_size == item["size"] and rs.sha256(path) == item["sha256"],
                   f"{tag}: {name}: downloaded bytes differ from the staged asset")


def signature_ok(directory, name, public_key):
    try:
        rs.verify_signatures(directory, [name], public_key)
    except (rs.SigningError, OSError):
        return False
    return True


def sign(directory, payload, key, public_key):
    for name in sorted(payload):
        if signature_ok(directory, name, public_key):
            continue
        # Not captured: openssl may ask for the key passphrase.
        result = subprocess.run(["openssl", "dgst", "-sha256", "-sign", str(key), *rs.PSS,
                                 "-out", str(directory / (name + ".sig")), str(directory / name)])
        rs.require(result.returncode == 0, f"{name}: signing failed")
    rs.verify_signatures(directory, payload, public_key)


def upload(repo, receipt, directory):
    staged = receipt["draft"]
    tag, payload = staged["tag"], staged["assets"]
    check_draft(receipt, rs.release_view(repo, receipt["release_id"]))
    signatures = [directory / (name + ".sig") for name in sorted(payload)]
    rs.gh("release", "upload", tag, "--repo", repo, "--clobber", *signatures)
    view = rs.release_view(repo, receipt["release_id"])
    check_draft(receipt, view)
    for path in signatures:
        rs.require(view["assets"].get(path.name, {}).get("sha256") == rs.sha256(path),
                   f"{tag}: {path.name}: uploaded signature differs from the local file")


def process(args):
    drafts = find_drafts(args.repo, args.version, args.host or HOSTS)
    # Check every draft before the first signature is made.
    for receipt, view in drafts.values():
        payload = check_draft(receipt, view)
        print(f"{receipt['draft']['tag']}: stage run {receipt['run_id']}, {len(payload)} assets, "
              f"{sum(item['size'] for item in payload.values()) / 1e6:.0f} MB, "
              f"{len(view['assets']) - len(payload)} signatures attached")
    if args.plan:
        return
    for receipt, _ in drafts.values():
        tag, payload = receipt["draft"]["tag"], receipt["draft"]["assets"]
        directory = args.work / tag
        print(f"{tag}:", flush=True)
        fetch(args.repo, tag, directory, payload)
        sign(directory, payload, args.key, args.public_key)
        print(f"  {len(payload)} signatures verified in {directory}")
        if args.upload:
            upload(args.repo, receipt, directory)
            print("  signatures attached to the draft")
    if args.upload:
        print("\nTo publish, run each finalizer and approve its release job:")
        for receipt, _ in drafts.values():
            print(f"gh workflow run finalize-release.yml --repo {args.repo} --ref main "
                  f"-f stage_run_id={receipt['run_id']}")
    else:
        print("\nNothing was uploaded. Run again with --upload to attach the signatures.")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--version", required=True, help="for example 0.6.0")
    parser.add_argument("--repo", default="webos21/crt")
    parser.add_argument("--host", action="append", choices=HOSTS, help="repeatable; default: all five")
    parser.add_argument("--key", type=Path, default=os.environ.get("CRT_RELEASE_KEY"),
                        help="private key (default: $CRT_RELEASE_KEY)")
    parser.add_argument("--public-key", type=Path, default=PUBLIC_KEY)
    parser.add_argument("--work", type=Path, help="default: out/release-signing/v<version>")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--plan", action="store_true", help="list and check the drafts only")
    mode.add_argument("--upload", action="store_true", help="attach the verified signatures to the drafts")
    args = parser.parse_args(argv)
    if not args.plan and not (args.key and args.key.is_file()):
        parser.error("--key or CRT_RELEASE_KEY must name the private key file")
    args.work = args.work or ROOT / "out/release-signing" / f"v{args.version}"
    try:
        process(args)
    except (rs.SigningError, OSError, ValueError, KeyError, TypeError) as error:
        print(f"SIGNING FAIL: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

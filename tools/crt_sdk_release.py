#!/usr/bin/env python3
"""Assemble local Development or Full SDK release assets. Never upload."""
import argparse
import json
import lzma
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

import ci_sdk_release as verify
import crt_dev_profile as dev
import crt_full_sdk_install as full_install
import crt_macho
import crt_sdk_install_metadata as install_metadata
import prepare_release_assets as release
from crt_web_stage import run

ROOT = Path(__file__).resolve().parent.parent


def check_pair(development, full, version):
    profile = json.loads((development / dev.SIDECAR).read_text())
    manifest = json.loads((development / "manifest.json").read_text())
    full_manifest = json.loads((full / "manifest.json").read_text())
    problems = dev.check(development, manifest)
    if problems:
        raise release.ReleaseError("; ".join(problems))
    full_commit = full_manifest.get("source_commit")
    if full_manifest.get("stage") == "06-web":
        # web-source-correspondence.source_commit is WebKit's product pin,
        # NOT the CRT producer commit. Bind the overlay recipe to the inherited
        # CRT runtime identity instead of comparing unrelated repositories.
        recipe = json.loads((full / "stages/recipes/06-web.json").read_text())
        source = recipe.get("source", {})
        if (source.get("source_commit") != full_commit
                or source.get("sha256") != full_manifest.get("built_from", {}).get("source_sha256")):
            raise release.ReleaseError("Full SDK Web overlay recipe does not match its CRT source identity")
    if (not full_commit or profile.get("producer_source_commit") != full_commit
            or profile.get("base_source_commit") != full_commit or profile.get("producer_working_tree_dirty") is not False
            or profile.get("compile_provenance") != {"source_commit": full_commit, "working_tree_dirty": False}):
        raise release.ReleaseError("Development/Full SDK need the same known clean source commit; rebuild stale predecessors")
    if manifest.get("target") != full_manifest.get("target"):
        raise release.ReleaseError("Development/Full target mismatch")
    if any((sdk / "VERSION").read_text().strip() != version for sdk in (development, full)):
        raise release.ReleaseError("Development/Full VERSION must equal the SDK release version")
    if dev.runtime_digests(development) != dev.runtime_digests(full):
        raise release.ReleaseError("Development/Full inherited runtime bytes differ")


def check_full_source(full, source_assets):
    """New Full collectors require known clean Web source-asset provenance.

    Existing assets remain usable for local SDK replay. Missing legacy state
    is unknown, never upgraded just because the collector's checkout is clean.
    """
    recipe = json.loads((full / "stages/recipes/06-web.json").read_text())
    source = recipe["source"]
    archive = (source_assets / source["archive"]).resolve()
    if (archive.parent != source_assets.resolve() or archive.stat().st_size != source["size"]
            or dev.digest(archive) != source["sha256"]):
        raise release.ReleaseError("Full SDK source asset does not match its pinned recipe")
    with tarfile.open(archive, "r:xz") as stream:
        member = stream.getmember("stage.json")
        if not member.isfile() or member.size > 1048576:
            raise release.ReleaseError("invalid Full SDK source metadata")
        metadata = json.loads(stream.extractfile(member).read())
    if metadata.get("source_commit") != source["source_commit"] or metadata.get("working_tree_dirty") is not False:
        raise release.ReleaseError("Full SDK source asset needs known clean creation provenance; regenerate legacy/dirty assets")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", required=True, choices=("dev", "full"))
    parser.add_argument("--cli-installable", action="store_true", help="require install metadata for a Full SDK candidate")
    parser.add_argument("--version", required=True)
    parser.add_argument("--download-tag", help="Git tag serving stage sources (default: SDK version)")
    parser.add_argument("--development-sdk", required=True, type=Path)
    parser.add_argument("--full-sdk", required=True, type=Path)
    parser.add_argument("--source-assets", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args(argv)
    if args.cli_installable and args.profile != "full":
        parser.error("--cli-installable applies only to Full SDK candidates")
    release.validate_version(args.version)  # reject the local 'development' tag first
    args.download_tag = release.validate_download_tag(args.version, args.download_tag)
    dirty = subprocess.check_output(["git", "-C", str(ROOT), "status", "--porcelain"], text=True).strip()
    if dirty:
        raise release.ReleaseError("release requires a clean producer tree")
    development, full = args.development_sdk.resolve(), args.full_sdk.resolve()
    check_pair(development, full, args.version)
    commit = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip()
    if json.loads((development / dev.SIDECAR).read_text())["producer_source_commit"] != commit:
        raise release.ReleaseError("release collector checkout must match the SDK producer commit")
    output = args.output_dir.resolve()
    if output.exists():
        raise release.ReleaseError("release output already exists; choose a fresh output root instead of replacing an identity")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".crt-release-", dir=output.parent) as scratch:
        args.output_dir = Path(scratch) / "assets"
        assemble(args, development, full)
        args.output_dir.rename(output)
    print("Release assets prepared locally; nothing uploaded")
    return 0


def toolchain_contract(extracted, archive, install):
    """Export the host-independent native toolchain contract of the tree the archive extracts to.

    It is made from the extracted bytes (not the build tree) and bound to the archive by its content identity, so a
    consumer that installs the archive can store it beside the SDK and select the SDK without any other input."""
    name = archive.name
    for suffix in (".tar.xz", ".zip"):
        if name.endswith(suffix):
            name = name[:-len(suffix)]
    contract = archive.parent / (name + "-toolchain.json")
    run([sys.executable, ROOT / "tools/export_cli_toolchain.py", "--portable", "--sdk-root", extracted,
         "--output", contract])
    document = json.loads(contract.read_text(encoding="utf-8"))
    if document.get("sdk_content_sha256") != install["content_sha256"]:
        raise release.ReleaseError("toolchain contract identity differs from the archive's install metadata")
    if "external_os_sdk" in document:
        raise release.ReleaseError("toolchain contract names a machine path; it must be portable")
    if install.get("profile") != "full":
        check_linux_c_provider(extracted, contract, document)
        check_windows_c_provider(extracted, contract, document)
        check_macos_deployment_target(extracted, document)
    return contract


def attach_full_install(output, manifest):
    """Add the contract only after checking the final archive, not the build directory."""
    archives = [entry for entry in manifest["assets"] if entry["kind"] == "sdk"]
    if len(archives) != 1 or archives[0].get("stage") != full_install.STAGE:
        raise release.ReleaseError("CLI-installable Full SDK requires one 06-web archive")
    entry = archives[0]
    archive = output / entry["name"]
    full_install.check_asset(archive, entry)
    # Keep the Windows extraction path short; the SDK includes deep headers.
    with tempfile.TemporaryDirectory(prefix="crt-fi-") as temp:
        problems = verify.Problems()
        if not verify.extract(archive, Path(temp), full_install.STAGE, problems,
                              max_entries=full_install.MAX_ENTRIES, max_bytes=full_install.MAX_BYTES,
                              max_file_bytes=full_install.MAX_FILE_BYTES):
            raise release.ReleaseError("Full SDK extraction failed: " + "; ".join(problems))
        sdk = Path(temp) / full_install.STAGE
        run([sys.executable, ROOT / "tools/verify_dist.py", "--dist", sdk, "--stage", full_install.STAGE,
             "--profile", "full"])
        install = install_metadata.install_metadata(sdk, full_install.archive_format(archive.name))
        install["profile_sidecar"] = full_install.profile_pin(sdk)
        contract = toolchain_contract(sdk, archive, install)
        entry.update(install=install, contract=contract.name)
        manifest.update(profile="full", target=manifest["host"], source_commit=manifest["commit"])
        manifest["assets"].append({"name": contract.name, "kind": full_install.CONTRACT_KIND,
                                   "size": contract.stat().st_size, "sha256": dev.digest(contract)})
        full_install.verify_tree(sdk, manifest, archive.name, contract)
    manifest["assets"].sort(key=lambda asset: asset["name"])
    target = manifest["target"]
    os_name, arch = target["os"], target["arch"]
    (output / release.checksum_file_name(os_name, arch)).write_text(
        release.format_sha256sums([(asset["name"], asset["sha256"]) for asset in manifest["assets"]]),
        encoding="utf-8", newline="\n")
    (output / f"release-manifest-{os_name}-{arch}.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")


def version_tuple(text):
    parts = [int(part) for part in text.split(".")]
    return tuple(parts + [0] * (3 - len(parts)))


def archive_minimum_versions(path, otool="otool"):
    """The minimum macOS versions the arm64 members of a static archive declare."""
    text = subprocess.check_output([otool, "-arch", "arm64", "-l", path], text=True, timeout=300)
    found, command = set(), None
    for line in text.splitlines():
        words = line.split()
        if len(words) == 2 and words[0] == "cmd":
            command = words[1]
        elif len(words) == 2 and ((command == "LC_BUILD_VERSION" and words[0] == "minos") or
                                  (command == "LC_VERSION_MIN_MACOSX" and words[0] == "version")):
            found.add(words[1])
    return found


def check_macos_deployment_target(extracted, document, archive_versions=archive_minimum_versions):
    """The shipped macOS SDK must run on, and build for, the supported minimum.

    Every linked image and object declares exactly the target, no static archive member declares a newer one, and
    every exported compile and link command names it, so a consumer's program gets the same minimum whatever
    macOS it is built on."""
    if document.get("target", {}).get("os") != "macos":
        return
    target = crt_macho.MACOS_DEPLOYMENT_TARGET
    flag = "-mmacos-version-min=" + target
    problems = []
    for group_name, group in (("commands", document.get("commands", {})), *document.get("modes", {}).items()):
        for name, vector in group.items():
            if name != "archive" and flag not in vector:
                problems.append(f"policy {group_name}/{name} lacks {flag}")
    images = 0
    for path in sorted(extracted.rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        relative = path.relative_to(extracted).as_posix()
        if path.suffix == ".a":
            newer = sorted(v for v in archive_versions(path) if version_tuple(v) > version_tuple(target))
            if newer:
                problems.append(f"{relative}: archive members require macOS {', '.join(newer)}")
            continue
        if crt_macho._read_macho(path) is None:
            continue
        images += 1
        declared = crt_macho.minimum_os(path)
        if declared != target:
            problems.append(f"{relative}: declares minimum macOS {declared}, expected {target}")
    if not images:
        problems.append("no Mach-O image found")
    if problems:
        raise release.ReleaseError("macOS deployment target check failed: " + "; ".join(problems[:20])
                                   + (f" (+{len(problems) - 20} more)" if len(problems) > 20 else ""))


def check_linux_c_provider(extracted, contract, document):
    """Qualify the exported C policy, not just the wrapper's intent."""
    if document.get("target", {}).get("os") != "linux":
        return
    evidence = Path(tempfile.mkdtemp(prefix="crt C provider "))
    try:
        run([sys.executable, ROOT / "tools/test_c_shared_provider.py", "--sdk-root", extracted,
             "--contract", contract, "--contract-sha256", dev.digest(contract),
             "--output", evidence / "result"])
        result = json.loads((evidence / "result/result.json").read_text())
        expected = {"static-sdk-static", "shared-sdk-static", "shared-sdk-shared",
                    "shared-project-dso", "shared-explicit-provider"}
        cases = result.get("cases", [])
        if (result.get("passed") is not True or result.get("sdk_unchanged") is not True
                or result.get("target") != document["target"]
                or result.get("sdk_content_sha256") != document["sdk_content_sha256"]
                or result.get("contract_sha256") != dev.digest(contract)
                or len(cases) != len(expected) or {case.get("name") for case in cases} != expected
                or any(case.get("passed") is not True or not case.get("executions") for case in cases)):
            raise release.ReleaseError("Linux C provider qualification is incomplete or mismatched")
    except Exception:
        print(f"Linux C provider failure evidence retained: {evidence}", file=sys.stderr)
        raise
    else:
        shutil.rmtree(evidence)


def check_windows_c_provider(extracted, contract, document):
    """Qualify the exported Windows C runtime policy: static control, shared libc.dll and a project DLL."""
    if document.get("target", {}).get("os") != "windows":
        return
    os_sdk = os.environ.get("CRT_WINDOWS_SDK_LIBPATH")
    if not os_sdk:
        raise release.ReleaseError("Windows C provider qualification needs CRT_WINDOWS_SDK_LIBPATH")
    evidence = Path(tempfile.mkdtemp(prefix="crt C provider "))
    try:
        run([sys.executable, ROOT / "tools/test_c_shared_provider_windows.py", "--sdk-root", extracted,
             "--contract", contract, "--contract-sha256", dev.digest(contract),
             "--output", evidence / "result", "--os-sdk", os_sdk])
        result = json.loads((evidence / "result/result.json").read_text())
        expected = {"project-dll-build", "static-runtime", "shared-runtime", "shared-project-dll"}
        cases = result.get("cases", [])
        if (result.get("passed") is not True or result.get("sdk_unchanged") is not True
                or result.get("target") != document["target"]
                or result.get("sdk_content_sha256") != document["sdk_content_sha256"]
                or result.get("contract_sha256") != dev.digest(contract)
                or len(cases) != len(expected) or {case.get("name") for case in cases} != expected
                or any(case.get("passed") is not True for case in cases)):
            raise release.ReleaseError("Windows C provider qualification is incomplete or mismatched")
    except Exception:
        print(f"Windows C provider failure evidence retained: {evidence}", file=sys.stderr)
        raise
    else:
        shutil.rmtree(evidence)


def assemble(args, development, full):
    run([sys.executable, ROOT / "tools/verify_dist.py", "--dist", development, "--stage", "02-cxx", "--profile", "dev"])
    if args.profile == "full":
        if json.loads((full / "manifest.json").read_text()).get("stage") != "06-web":
            raise release.ReleaseError("Full release requires 06-web")
        check_full_source(full, args.source_assets)
        # Canonical extraction name without modifying a replay SDK.
        with tempfile.TemporaryDirectory(prefix="crt full release ") as temp:
            canonical = Path(temp) / "06-web"
            shutil.copytree(full, canonical, symlinks=True)
            manifest = release.prepare(args.source_assets.parent / "dist", args.version, args.output_dir,
                                       ("06-web",), {"06-web": canonical}, args.source_assets, False, False,
                                       download_tag=args.download_tag)
        if getattr(args, "cli_installable", False):
            attach_full_install(args.output_dir, manifest)
    else:
        # Reuse the ordinary recipe/asset gate without pretending dev is a
        # cumulative stage or weakening the Full 02-cxx/06-web release gates.
        _, sources = release.check_sdk(development, "02-cxx", args.version, args.source_assets,
                                       download_tag=args.download_tag)
        target = json.loads((development / "manifest.json").read_text())["target"]
        args.output_dir.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="crt dev release ") as temp:
            canonical = Path(temp) / "dev"
            shutil.copytree(development, canonical, symlinks=True)
            archive = release.archive_directory(canonical, "dev", args.version, target["os"], target["arch"], args.output_dir)
        with tempfile.TemporaryDirectory(prefix="crt dev extracted ") as temp:
            shutil.unpack_archive(str(archive), temp)
            install = install_metadata.install_metadata(Path(temp) / "dev", "zip" if archive.suffix == ".zip" else "tar.xz")
            run([sys.executable, ROOT / "tools/verify_dist.py", "--dist", Path(temp) / "dev",
                 "--stage", "02-cxx", "--profile", "dev"])
            contract = toolchain_contract(Path(temp) / "dev", archive, install)
        files = [archive, contract]
        for source in sources:
            destination = args.output_dir / source.name
            shutil.copy2(source, destination)
            files.append(destination)
        assets = [{"name": p.name, "size": p.stat().st_size, "sha256": dev.digest(p)} for p in files]
        assets[0]["install"] = install  # describes the tree the archive extracts to (crt_sdk_install_metadata.py)
        assets[0]["contract"] = contract.name  # the asset holding the host-independent toolchain contract of that tree
        suffix = target["os"] + "-" + target["arch"]
        (args.output_dir / ("SHA256SUMS-dev-" + suffix)).write_text(release.format_sha256sums(
            [(entry["name"], entry["sha256"]) for entry in assets]), encoding="utf-8")
        (args.output_dir / ("release-manifest-dev-" + suffix + ".json")).write_text(json.dumps({
            "profile": "dev", "version": args.version, "target": target,
            "source_commit": json.loads((development / dev.SIDECAR).read_text())["producer_source_commit"],
            "assets": assets}, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (release.ReleaseError, OSError, ValueError, KeyError, tarfile.TarError,
            lzma.LZMAError, zipfile.BadZipFile) as error:
        print(f"crt-sdk-release: {error}", file=sys.stderr)
        sys.exit(1)

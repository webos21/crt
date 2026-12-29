#!/usr/bin/env python3
"""Verify native Full SDK CI artifacts and stage a protected release draft."""
import argparse
from dataclasses import dataclass
import hashlib
import io
import json
import lzma
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import zipfile

import ci_sdk_publish as sdk_publish
import ci_sdk_release as sdk_verify
from crt_dev_profile import SIDECAR
import crt_full_sdk_install as full_install
import crt_pe
import crt_source_offer
import prepare_release_assets as release
import release_signing as signing

ROOT = Path(__file__).resolve().parent.parent
STAGE = "06-web"
SOURCE_STAGES = ("02-cxx", "03-gfx-simple", "04-gfx-media", "05-ui", STAGE)
HOSTS = ("linux-x64", "linux-arm64", "macos-arm64", "windows-x64", "windows-arm64")
CI_PATH = ".github/workflows/sdk-full-ci.yml"
RECEIPT = "full-sdk-verification.json"
NATIVE_CHECKS = ["crtui-render", "crtweb-browser"]
MAX_RECEIPT_BYTES = 1024 * 1024
ARTIFACT_NAME = re.compile(r"full-sdk-(assets|verified)-(" + "|".join(HOSTS) + r")-([1-9][0-9]{0,2})")


@dataclass(frozen=True)
class ArtifactPair:
    producer_attempt: int
    verification_attempt: int
    assets_id: int
    verified_id: int
    verified_sha256: str


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def identity(host, serial, version, *, cli_installable=False):
    signing.require(host in HOSTS, "unsupported native Full SDK host")
    dev = sdk_publish.names(host, serial)
    release.validate_version(version)
    signing.require(version == dev["version"] or version.startswith(dev["version"] + "-full.ci."),
                    "unsupported Full SDK version")
    tag = dev["tag"].replace("+", "+full.", 1) if version == dev["version"] else version
    release.validate_download_tag(version, tag)
    os_name, arch = dev["os"], dev["arch"]
    result = {
        "host": host, "version": version, "tag": tag, "target": {"os": os_name, "arch": arch},
        "archive": release.archive_base_name(version, os_name, arch, STAGE) + release.archive_suffix(os_name),
        "manifest": f"release-manifest-{os_name}-{arch}.json",
        "sums": release.checksum_file_name(os_name, arch),
    }
    if cli_installable:
        signing.require(version != "v0.6.0" or str(serial) != "1",
                        "CLI-installable Full SDK must use a new serial, not the original public tag")
        result["contract"] = full_install.contract_name(result["archive"])
    return result


def expected_assets(info):
    version, os_name = info["version"], info["target"]["os"]
    return {
        info["archive"]: "sdk",
        **({info["contract"]: full_install.CONTRACT_KIND} if "contract" in info else {}),
        crt_source_offer.bundle_name(version): "corresponding-source",
        **{f"crt-{version}-{os_name}-{stage}-source.tar.xz": "stage-source" for stage in SOURCE_STAGES},
    }


def byte_inventory(assets, info, commit):
    """Derive the exact publishable inventory independently of the upload step."""
    kinds = expected_assets(info)
    paths = {path.name: path for path in assets.iterdir()}
    signing.require(paths.keys() == kinds.keys() | {info["manifest"], info["sums"]},
                    "unexpected Full SDK release file set")
    for path in paths.values():
        signing.require(path.is_file() and not path.is_symlink(), f"{path.name}: expected a regular file")
    manifest = read_json(paths[info["manifest"]])
    signing.require(manifest["host"] == info["target"] and manifest["version"] == info["version"]
                    and manifest["commit"] == commit and manifest["working_tree_dirty"] is False,
                    "Full SDK manifest has the wrong target, version or clean producer commit")
    if info["version"] == sdk_publish.SDK_VERSION:
        signing.require(manifest["web_release"]["development_candidate"] is False,
                        "the Web payload is still a development candidate")
    entries = {item["name"]: item for item in manifest["assets"]}
    signing.require(entries.keys() == kinds.keys() and len(entries) == len(manifest["assets"]),
                    "Full SDK manifest asset set differs from the expected set")
    sdk = entries[info["archive"]]
    signing.require(sdk.get("stage") == STAGE and all(sdk.get(key) == value for key, value in info["target"].items()),
                    "release manifest must identify one native 06-web SDK")
    if "contract" in info:
        full_install.describe(manifest, info["archive"])
    else:
        signing.require(manifest.get("profile") is None and "contract" not in sdk and "install" not in sdk,
                        "legacy Full SDK cannot carry CLI install metadata")
    problems = sdk_verify.Problems()
    sums = sdk_verify.parse_sums(paths[info["sums"]], problems)
    signing.require(not problems and sums.keys() == kinds.keys(), "SHA256SUMS differs from the asset set")
    result = {}
    for name, path in sorted(paths.items()):
        pin = {"size": path.stat().st_size, "sha256": sdk_verify.sha256_file(path)}
        if name in kinds:
            entry = entries[name]
            signing.require(entry.get("kind") == kinds[name] and entry.get("size") == pin["size"]
                            and entry.get("sha256") == sums[name] == pin["sha256"],
                            f"{name}: manifest, checksums and file bytes differ")
        result[name] = pin
    return result


def archive_json(archive, name, *, first=False):
    # Source-stage metadata is its first entry. Avoid decompressing the source
    # payload a second time just to read that record.
    with tarfile.open(archive, "r|xz") as bundle:
        for member in bundle:
            if member.name == name:
                signing.require(member.isfile() and member.size <= (1 << 20),
                                f"{archive.name}: invalid {name}")
                return json.load(bundle.extractfile(member))
            if first:
                break
    raise signing.SigningError(f"{archive.name}: {name} is missing")


def verify_extracted(sdk, assets, info, commit):
    manifest, sources = release.check_sdk(sdk, STAGE, info["version"], assets, download_tag=info["tag"])
    signing.require(manifest["target"] == info["target"] and manifest.get("source_commit") == commit
                    and not (sdk / SIDECAR).exists(),
                    "extracted SDK does not identify the expected Full producer and target")
    expected_source_names = {name for name, kind in expected_assets(info).items() if kind == "stage-source"}
    signing.require({path.name for path in sources} == expected_source_names, "incomplete Full stage-source chain")
    config = crt_source_offer.load_config(ROOT)
    for stage in SOURCE_STAGES:
        recipe = read_json(sdk / "stages" / "recipes" / f"{stage}.json")
        source = recipe["source"]
        expected = f"crt-{info['version']}-{info['target']['os']}-{stage}-source.tar.xz"
        expected_url = f"{config['repository_url']}/releases/download/{info['tag']}/{expected}"
        signing.require(recipe["output_stage"] == stage and recipe["target"] == {"os": info["target"]["os"]}
                        and source["archive"] == expected and source["url"] == expected_url
                        and source["source_commit"] == commit, f"{stage}: inconsistent source recipe")
        metadata = archive_json(assets / expected, "stage.json", first=True)
        signing.require(metadata["stage"] == stage and metadata["target"] == recipe["target"]
                        and metadata["source_commit"] == commit and metadata["working_tree_dirty"] is False,
                        f"{stage}: source asset must come from the same clean producer commit")
        if stage == STAGE:
            signing.require(source["sha256"] == manifest["built_from"]["source_sha256"],
                            "06-web does not identify the source archive it was built from")
    version = info["version"]
    bundle = archive_json(assets / crt_source_offer.bundle_name(version),
                          f"crt-{version}/CORRESPONDING-SOURCE.json")
    release_url = crt_source_offer.release_url(config, info["tag"])
    signing.require(bundle["version"] == version and bundle["commit"] == commit and bundle["release"] == release_url
                    and bundle["repository"] == config["repository_url"]
                    and release_url in (sdk / crt_source_offer.OFFER_RELATIVE).read_text(encoding="utf-8"),
                    "corresponding source bundle and SDK offer must identify this release")
    components = crt_source_offer.components_from_sdk(sdk, STAGE)
    signing.require(components == crt_source_offer.components_from_root(ROOT, STAGE, True),
                    "the extracted dependency pins differ from the producer's recipes")
    installed_pins = {item["name"]: (item["version"], item["archive"]) for item in components}
    bundle_pins = {item["name"]: (item["version"], {key: item.get(key) for key in ("url", "sha256", "size")})
                   for item in bundle["upstream_archives"]}
    signing.require(installed_pins.keys() == {"FFmpeg", "WPE WebKit"} and installed_pins == bundle_pins,
                    "corresponding source upstream pins differ from the installed SDK")
    web = manifest["web_runtime"]
    correspondence = read_json(sdk / "share/crt/web-source-correspondence.json")
    product = next(item for item in components if item["name"] == "WPE WebKit")
    signing.require(correspondence["source_commit"] == product["commit"]
                    and correspondence["stage_source_sha256"] == manifest["built_from"]["source_sha256"],
                    "Web source correspondence differs from the product commit or 06-web source archive")
    package_decision = read_json(assets / info["manifest"])["web_release"]
    signing.require(package_decision == {
        "development_candidate": web["development_candidate"],
        "reasons": web["release_decision"]["reasons"], "approval": web["release_decision"]["approval"],
    }, "Web release decision differs from the extracted SDK")


def windows_arm64_images(root):
    """Reject foreign PE images even on a runner that can emulate them."""
    count = 0
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.is_symlink():
            continue
        machine = crt_pe.machine_id(path)
        if machine is not None or path.suffix.lower() in (".exe", ".dll"):
            signing.require(machine == 0xAA64, f"expected ARM64 PE image: {path.relative_to(root)}")
            count += 1
    signing.require(count > 0, "Windows ARM64 SDK has no PE images")
    return count


def native_smoke(sdk, work, target):
    from build_stage_05_ui import runtime_env

    raw_machine = platform.machine().lower()
    machine = {"amd64": "x86_64", "arm64": "aarch64"}.get(raw_machine, raw_machine)
    system = {"darwin": "macos", "win32": "windows"}.get(sys.platform, sys.platform)
    signing.require(target == {"os": system, "arch": machine}, "native smoke must run on the SDK target")
    work.mkdir()
    ui = work / "ui"
    ui.mkdir()
    for name in ("render_test.c", "encoded_images.h"):
        shutil.copyfile(ROOT / "libcrtui/tests" / name, ui / name)
    env = runtime_env(sdk, read_json(sdk / "manifest.json"))
    windows = system == "windows"
    wrapper = sdk / "tools" / ("crt-cc.cmd" if windows else "crt-cc")
    program = ui / ("render.exe" if windows else "render")
    with (ui / "build.log").open("w") as log:
        subprocess.run([str(wrapper), "render_test.c", str(sdk / "lib/libcrtui.a"),
                        "-o", str(program)], cwd=ui, env=env, stdout=log, stderr=subprocess.STDOUT,
                       timeout=120, check=True)
    if windows and machine == "aarch64":
        signing.require(crt_pe.machine_id(program) == 0xAA64, "CRTUI consumer must be ARM64 PE")
    with (ui / "run.log").open("w") as log:
        subprocess.run([str(program)], cwd=ui, env=env, stdout=log, stderr=subprocess.STDOUT,
                       timeout=120, check=True)
    signing.require("crtui_render_test: ok pixels=pass" in (ui / "run.log").read_text(encoding="utf-8"),
                    "CRTUI smoke did not report rendered pixels")
    web_build = work / "browser"
    with (work / "browser-build.log").open("w") as log:
        subprocess.run(["cmake", "-S", str(sdk / "examples/web-browser"), "-B", str(web_build),
                        "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={(sdk / 'crt-toolchain.cmake').as_posix()}"],
                       cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=120, check=True)
        subprocess.run(["cmake", "--build", str(web_build), "--parallel", "2"],
                       cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=240, check=True)
    browser = web_build / ("crtweb_browser.exe" if windows else "crtweb_browser")
    if windows and machine == "aarch64":
        signing.require(crt_pe.machine_id(browser) == 0xAA64, "CRT-Web consumer must be ARM64 PE")
    subprocess.run([sys.executable, str(ROOT / "tools/test_stage_06_browser.py"), "--sdk-root", str(sdk),
                    "--program", str(browser), "--output", str(work / "web")],
                   cwd=work, env=env, timeout=240, check=True)


def build_receipt(args):
    commit = sdk_publish.require_commit(args.commit)
    info = identity(args.host, args.serial, args.version, cli_installable=getattr(args, "cli_installable", False))
    files = byte_inventory(args.assets, info, commit)
    bounds = {"max_entries": full_install.MAX_ENTRIES, "max_bytes": full_install.MAX_BYTES,
              "max_file_bytes": full_install.MAX_FILE_BYTES}
    if "contract" in info:
        manifest = read_json(args.assets / info["manifest"])
        install, _ = full_install.describe(manifest, info["archive"])
        bounds.update(max_entries=install["entries"], max_bytes=install["uncompressed_bytes"],
                      max_file_bytes=install["max_file_bytes"])
    args.work.mkdir(parents=True)
    problems = sdk_verify.Problems()
    signing.require(sdk_verify.extract(args.assets / info["archive"], args.work, STAGE, problems, **bounds),
                    "Full SDK extraction failed: " + "; ".join(problems))
    sdk = args.work / STAGE
    inventory = sdk_verify.inventory(sdk)
    binding = {}
    if "contract" in info:
        binding["install_binding"] = full_install.verify_tree(
            sdk, manifest, info["archive"], args.assets / info["contract"], inventory)
    verify_extracted(sdk, args.assets, info, commit)
    if info["target"] == {"os": "windows", "arch": "aarch64"}:
        inventory["arm64_pe_images"] = windows_arm64_images(sdk)
        print(f"Windows ARM64 PE images: {inventory['arm64_pe_images']}")
    native_smoke(sdk, args.work / "smoke", info["target"])
    receipt = {
        "format": 1, "profile": "full", "stage": STAGE, "identity": info, "commit": commit,
        "run_id": signing.number(args.run_id, "CI run ID"),
        "attempt": signing.number(args.attempt, "CI attempt"),
        "native_checks": NATIVE_CHECKS, "assets": files, **inventory, **binding,
    }
    with args.receipt.open("x", encoding="utf-8") as stream:
        json.dump(receipt, stream, indent=2)
        stream.write("\n")
    print(f"{info['host']}: verified 06-web archive, source assets and native UI/Web consumers")
    print(f"Full SDK content SHA-256: {receipt['content_sha256']}")


def trusted_run(run, repo, run_id):
    path, _, ref = run["path"].partition("@")
    signing.require(run["id"] == run_id and path == CI_PATH and ref in ("", "main", "refs/heads/main")
                    and run["head_repository"]["full_name"] == repo and run["head_branch"] == "main"
                    and run["event"] == "workflow_dispatch",
                    "expected a Full SDK CI dispatch from this repository's main")
    return sdk_publish.require_commit(run["head_sha"])


def download_receipt(repo, artifact_id, artifact):
    size = signing.number(artifact["size_in_bytes"], "verification artifact byte count")
    digest = artifact["digest"]
    signing.require(size <= MAX_RECEIPT_BYTES and re.fullmatch(r"sha256:[0-9a-f]{64}", str(digest)),
                    "invalid verification artifact size or digest")
    data = signing.gh("api", f"repos/{repo}/actions/artifacts/{artifact_id}/zip")
    signing.require(len(data) == size and "sha256:" + hashlib.sha256(data).hexdigest() == digest,
                    "verification artifact bytes differ from the GitHub digest")
    with zipfile.ZipFile(io.BytesIO(data)) as bundle:
        signing.require(bundle.namelist() == [RECEIPT], "missing or unexpected Full SDK verification receipt")
        info = bundle.getinfo(RECEIPT)
        signing.require(0 < info.file_size <= MAX_RECEIPT_BYTES and not (info.flag_bits & 1),
                        "invalid Full SDK verification receipt ZIP entry")
        raw = bundle.read(info)
    return json.loads(raw.decode("utf-8")), hashlib.sha256(raw).hexdigest()


def artifact_catalog(repo, run_id, attempt):
    pages = signing.api(repo, f"actions/runs/{run_id}/artifacts?per_page=100", "--paginate", "--slurp")
    catalog, ids = {}, set()
    for page in pages:
        for item in page["artifacts"]:
            match = ARTIFACT_NAME.fullmatch(item["name"])
            if not match:
                continue
            kind, host, number = match.groups()
            number = int(number)
            if number > attempt:
                continue
            key = kind, host, number
            artifact_id = signing.number(item["id"], "artifact ID")
            signing.require(key not in catalog and artifact_id not in ids, "duplicate Full SDK CI artifact name or ID")
            ids.add(artifact_id)
            catalog[key] = artifact_id, item
    return catalog


def available_artifact(catalog, kind, host, attempt):
    name = f"full-sdk-{kind}-{host}-{attempt}"
    entry = catalog.get((kind, host, attempt))
    signing.require(entry is not None and not entry[1]["expired"], f"{name}: missing or expired artifact")
    return entry


def require_upload(repo, run_id, commit, jobs, attempt, name, upload_step):
    if attempt not in jobs:
        pages = signing.api(repo, f"actions/runs/{run_id}/attempts/{attempt}/jobs?per_page=100",
                            "--paginate", "--slurp")
        jobs[attempt] = [job for page in pages for job in page["jobs"]]
    matches = [job for job in jobs[attempt] if job["name"] == name]
    signing.require(len(matches) == 1 and matches[0]["run_id"] == run_id
                    and matches[0]["run_attempt"] == attempt and matches[0]["head_sha"] == commit
                    and matches[0]["status"] == "completed" and matches[0]["conclusion"] == "success"
                    and any(step["name"] == upload_step and step["conclusion"] == "success"
                            for step in matches[0]["steps"]),
                    f"{name}: no successful {upload_step!r} in CI attempt {attempt}")


def producer_artifact(repo, run_id, host, commit, through_attempt):
    run_id = signing.number(run_id, "CI run ID")
    through_attempt = signing.number(through_attempt, "latest selectable CI attempt")
    commit = sdk_publish.require_commit(commit)
    signing.require(host in HOSTS, "unsupported native Full SDK host")
    catalog = artifact_catalog(repo, run_id, through_attempt)
    attempt = max((number for kind, target, number in catalog if kind == "assets" and target == host), default=0)
    signing.require(attempt > 0, f"{host}: missing producer artifact in CI run {run_id} through attempt {through_attempt}")
    artifact_id, _ = available_artifact(catalog, "assets", host, attempt)
    require_upload(repo, run_id, commit, {}, attempt, f"Build 06-web ({host})", "Upload the Full SDK release files")
    return attempt, artifact_id


def output_producer(args):
    attempt, artifact_id = producer_artifact(args.repo, args.ci_run, args.host, args.commit, args.through_attempt)
    print(f"{args.host}: CI run {args.ci_run}, producer attempt {attempt}, artifact {artifact_id}")
    with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as stream:
        print(f"producer_attempt={attempt}\nassets_id={artifact_id}", file=stream)


def qualified_artifacts(repo, run_id, serial, ci_attempt=None):
    run_id = signing.number(run_id, "CI run ID")
    run = signing.api(repo, f"actions/runs/{run_id}")
    commit = trusted_run(run, repo, run_id)
    latest = signing.number(run["run_attempt"], "latest CI attempt")
    attempt = signing.number(ci_attempt, "qualification CI attempt") if ci_attempt is not None else latest
    signing.require(attempt <= latest, "qualification CI attempt does not exist")
    qualified = run if attempt == latest else signing.api(repo, f"actions/runs/{run_id}/attempts/{attempt}")
    signing.require(trusted_run(qualified, repo, run_id) == commit and qualified["run_attempt"] == attempt
                    and qualified["status"] == "completed" and qualified["conclusion"] == "success",
                    "expected a successful Full SDK CI qualification attempt at the same producer commit")

    catalog = artifact_catalog(repo, run_id, attempt)
    jobs = {}
    pairs = {}
    for host in HOSTS:
        verification_attempt = max((number for kind, target, number in catalog
                                    if kind == "verified" and target == host), default=0)
        signing.require(verification_attempt > 0, f"{host}: missing verification artifact in the selected CI run")
        verified_id, artifact = available_artifact(catalog, "verified", host, verification_attempt)
        require_upload(repo, run_id, commit, jobs, verification_attempt, f"Verify extracted 06-web ({host})",
                       "Keep the native qualification receipt")
        receipt, receipt_sha256 = download_receipt(repo, verified_id, artifact)
        producer_attempt = signing.number(receipt["attempt"], "producer CI attempt")
        signing.require(producer_attempt <= verification_attempt, f"{host}: verification predates its payload")
        info = identity(host, serial, sdk_publish.SDK_VERSION, cli_installable=True)
        validate_receipt(receipt, info, commit, run_id, producer_attempt)
        assets_id, _ = available_artifact(catalog, "assets", host, producer_attempt)
        require_upload(repo, run_id, commit, jobs, producer_attempt, f"Build 06-web ({host})",
                       "Upload the Full SDK release files")
        pairs[host] = ArtifactPair(producer_attempt, verification_attempt, assets_id, verified_id, receipt_sha256)
    return commit, attempt, pairs


def publication_inputs(args):
    info = identity(args.host, args.serial, sdk_publish.SDK_VERSION, cli_installable=True)
    commit, attempt, pairs = qualified_artifacts(args.repo, args.ci_run, args.serial, args.ci_attempt)
    subprocess.run(["git", "merge-base", "--is-ancestor", commit, "refs/remotes/origin/main"],
                   cwd=ROOT, check=True)
    notes_path = sdk_publish.require_notes_path(args.notes_file)
    notes = signing.run("git", "-C", ROOT, "show", f"{commit}:{notes_path}").decode("utf-8")
    return info, commit, attempt, pairs[args.host], notes


def output_plan(args):
    info, commit, attempt, pins, template = publication_inputs(args)
    signing.require_approval(args.repo)
    signing.require(all(token in template for token in sdk_publish.NOTES_TOKENS),
                    "reviewed Full SDK notes must contain all release note tokens")
    with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as stream:
        for key, value in {"commit": commit, "ci_attempt": attempt, "tag": info["tag"],
                           **vars(pins)}.items():
            print(f"{key}={value}", file=stream)
    print(f"Stage `{info['tag']}` from `{commit}`, Full SDK CI run `{args.ci_run}` qualification attempt `{attempt}`.")
    print(f"Producer attempt `{pins.producer_attempt}` / asset `{pins.assets_id}`; "
          f"verification attempt `{pins.verification_attempt}` / receipt `{pins.verified_id}`.")


def read_receipt(directory, info, commit, run_id, attempt, verified_sha256):
    signing.require({path.name for path in directory.iterdir()} == {RECEIPT},
                    "missing or unexpected Full SDK verification receipt")
    path = directory / RECEIPT
    signing.require(path.is_file() and not path.is_symlink(), "expected a regular Full SDK verification receipt")
    signing.require(signing.sha256(path) == verified_sha256, "downloaded Full SDK verification receipt digest differs")
    return validate_receipt(read_json(path), info, commit, run_id, attempt)


def validate_receipt(receipt, info, commit, run_id, attempt):
    fixed = {"format": 1, "profile": "full", "stage": STAGE, "identity": info, "commit": commit,
             "run_id": signing.number(run_id, "CI run ID"), "attempt": attempt,
             "native_checks": NATIVE_CHECKS}
    signing.require(all(receipt.get(key) == value for key, value in fixed.items())
                    and signing.SHA.fullmatch(receipt.get("content_sha256", "")),
                    "receipt must describe the final Full SDK and both native checks for this CI attempt")
    assets = receipt.get("assets", {})
    signing.require(isinstance(assets, dict) and assets.keys() == expected_assets(info).keys() | {info["manifest"], info["sums"]}
                    and all(isinstance(pin, dict) and type(pin.get("size")) is int and pin["size"] > 0
                            and signing.SHA.fullmatch(str(pin.get("sha256"))) for pin in assets.values()),
                    "qualified CI receipt has an incomplete asset inventory")
    if "contract" in info:
        binding = receipt.get("install_binding", {})
        signing.require(isinstance(binding, dict) and binding.get("content_sha256") == receipt["content_sha256"]
                        and signing.SHA.fullmatch(str(binding.get("profile_sha256")))
                        and signing.SHA.fullmatch(str(binding.get("toolchain_sha256")))
                        and binding["toolchain_sha256"] == assets[info["contract"]]["sha256"],
                        "receipt is missing the qualified Full SDK install binding")
    return receipt


def stage_draft(args):
    info, commit, attempt, pins, template = publication_inputs(args)
    approved = ArtifactPair(args.producer_attempt, args.verification_attempt, args.assets_id,
                            args.verified_id, args.verified_sha256)
    signing.require((commit, attempt, pins) == (args.commit, args.ci_attempt, approved),
                    "the approved CI artifact selection has changed")
    receipt = read_receipt(args.verified, info, commit, args.ci_run, pins.producer_attempt, pins.verified_sha256)
    files = byte_inventory(args.assets, info, commit)
    signing.require(receipt["assets"] == files, "downloaded release bytes differ from the qualified CI receipt")
    if "contract" in info:
        manifest = read_json(args.assets / info["manifest"])
        install, contract = full_install.describe(manifest, info["archive"])
        signing.require(receipt["install_binding"] == {
            "content_sha256": install["content_sha256"], "profile_sha256": install["profile_sidecar"]["sha256"],
            "toolchain_sha256": contract["sha256"]}, "qualified CI install binding differs from the release manifest")
    signing.require(sdk_publish.gh("release", "view", info["tag"], "--repo", args.repo, check=False).returncode != 0,
                    "release already exists; choose an unused serial and qualify it in CI")
    tag, target = info["tag"], info["target"]
    rendered = sdk_publish.render_notes(
        template, tag=tag, commit=commit, manifest=files[info["manifest"]],
        content_sha256=receipt["content_sha256"], assets=[{"name": name, **pin} for name, pin in files.items()],
        target=f"{target['os']}/{target['arch']}",
    )
    notes = args.work.parent / "full-release-notes.md"
    notes.write_text(rendered, encoding="utf-8")
    signing.stage(args.repo, tag, commit, f"CRT Full SDK {info['version']} ({target['os']}/{target['arch']})",
                  notes, [args.assets / name for name in files], args.work, args.receipt, args.dry_run,
                  prerelease=False)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    verify = commands.add_parser("verify")
    select = commands.add_parser("select-producer")
    plan = commands.add_parser("plan")
    stage = commands.add_parser("stage")
    for command in (verify, plan, stage):
        command.add_argument("--host", required=True, choices=HOSTS)
        command.add_argument("--serial", default="1")
    for command in (verify, stage):
        command.add_argument("--assets", required=True, type=Path)
        command.add_argument("--work", required=True, type=Path)
        command.add_argument("--receipt", required=True, type=Path)
        command.add_argument("--commit", required=True)
    verify.add_argument("--attempt", required=True, type=int)
    verify.add_argument("--version", required=True)
    verify.add_argument("--cli-installable", action="store_true", help="require archive/profile/toolchain binding")
    verify.add_argument("--run-id", required=True)
    select.add_argument("--host", required=True, choices=HOSTS)
    select.add_argument("--commit", required=True)
    select.add_argument("--through-attempt", required=True, type=int)
    select.add_argument("--repo", required=True)
    select.add_argument("--ci-run", required=True)
    for command in (plan, stage):
        command.add_argument("--repo", required=True)
        command.add_argument("--ci-run", required=True)
        command.add_argument("--notes-file", required=True)
        command.add_argument("--ci-attempt", type=int, required=command is stage)
    stage.add_argument("--verified", required=True, type=Path)
    stage.add_argument("--producer-attempt", required=True, type=int)
    stage.add_argument("--verification-attempt", required=True, type=int)
    stage.add_argument("--assets-id", required=True, type=int)
    stage.add_argument("--verified-id", required=True, type=int)
    stage.add_argument("--verified-sha256", required=True)
    stage.add_argument("--dry-run", action="store_true")
    try:
        args = parser.parse_args(argv)
        for name in ("assets", "work", "receipt", "verified"):
            if hasattr(args, name):
                setattr(args, name, getattr(args, name).resolve())
        {"verify": build_receipt, "select-producer": output_producer,
         "plan": output_plan, "stage": stage_draft}[args.command](args)
    except (signing.SigningError, sdk_publish.ReleaseError, release.ReleaseError, OSError,
            ValueError, KeyError, TypeError, subprocess.SubprocessError,
            tarfile.TarError, zipfile.BadZipFile, lzma.LZMAError) as error:
        print(f"Full SDK {args.command}: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

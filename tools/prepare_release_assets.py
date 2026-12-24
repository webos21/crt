#!/usr/bin/env python3
"""Collect, verify, and checksum the release assets for one CRT host.

The build system bakes the release version into SDK ``VERSION`` files and
archive names (``-DCRT_RELEASE_TAG=<version>``). Stage-source recipes use
the actual GitHub download tag (``-DCRT_RELEASE_DOWNLOAD_TAG``, defaulting to
the version). This tool does not change any bytes; it
gathers what was built, refuses anything that is not release-grade, and writes
the files a maintainer uploads:

* the four stage SDK archives ``crt-<tag>-<os>-<arch>-<stage>.{zip,tar.xz}``
  (found in ``--dist-root``; a stage can instead be given as an extracted
  directory with ``--sdk STAGE=DIR``, which is how the isolated option-ON
  ``04-gfx-media`` build -- it emits a directory, not an archive -- is added),
* every stage-source asset the packaged recipes point at, byte-identical (a
  recipe pins the asset's size and SHA-256),
* ``SHA256SUMS-<os>-<arch>`` and ``release-manifest-<os>-<arch>.json`` (named per
  host so the outputs of the Linux, Windows, and macOS runs can share one
  GitHub release without colliding).

Checks, each one release-blocking:

1. built from a clean git tree (``--allow-dirty`` only for rehearsals);
2. the extracted SDK's ``VERSION`` equals the version and ``verify_dist.py`` passes
   on the *extracted archive* (the published bytes, not the build directory);
3. ``04-gfx-media`` is the isolated option-ON stage with FreeType, FFmpeg, and
   Skia -- the ordinary cumulative ``dist`` target shares that label but keeps
   them OFF, and would silently omit the headline capabilities;
4. every ``stages/recipes/*.json`` points at ``/releases/download/<tag>/`` and
   its asset exists here with the recorded size and SHA-256.

Nothing is uploaded or published.  Publishing is a separate, deliberate step.
"""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from urllib.parse import unquote, urlsplit

REPO_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

import crt_source_offer  # noqa: E402  (LGPL corresponding-source bundle)

#: Stages a release can carry.  ``05-ui`` and ``06-web`` are offered with their own
#: release-grade checks below; ``06-web`` additionally follows the owner's decision recorded in
#: ``third_party/crt-runtime/release.json`` (``tools/crt_web_release.py``): a final tag needs a
#: public decision, a prerelease tag may carry the stage as a flagged development candidate.
RELEASE_STAGES = ("01-c", "02-cxx", "03-gfx-simple", "04-gfx-media", "05-ui", "06-web")

#: Dependencies a genuine option-ON 04-gfx-media must redistribute.
OPTION_ON_DEPENDENCIES = ("freetype", "ffmpeg", "skia")

#: Files whose presence separates the option-ON payload from the default-OFF
#: cumulative ``04-gfx-media`` (mirrors verify_dist.py's isolated-stage check).
OPTION_ON_FILES = (
    "lib/libskia.a",
    "lib/libfreetype.a",
    "lib/libavformat.a",
    "lib/libavcodec.a",
    "lib/libswresample.a",
    "lib/libavutil.a",
    "include/crtgfx/skia.h",
)

#: Dependencies and files a genuine option-ON 05-ui must carry (LVGL ON: the default-OFF
#: cumulative publisher has neither the dependency nor the ui-basic example).
UI_DEPENDENCIES = ("lvgl", "freetype", "ffmpeg", "skia")
UI_FILES = ("lib/libcrtui.a", "include/crtui/api.h", "examples/ui-basic/main.c")

#: Files a 06-web SDK must carry for the release gates (verify_dist.py checks the rest).
WEB_RUNTIME_KEYS = ("sbom", "security", "source_correspondence", "source_offer", "release_decision")

VERSION_PATTERN = re.compile(r"^v\d+\.\d+\.\d+(-[0-9A-Za-z][0-9A-Za-z.]*)?$")


class ReleaseError(Exception):
    """A release-blocking condition, reported without a traceback."""


def validate_version(version: str) -> str:
    if not VERSION_PATTERN.fullmatch(version):
        raise ReleaseError(
            f"invalid release version {version!r}: expected vMAJOR.MINOR.PATCH "
            "with an optional -prerelease suffix, e.g. v0.4.0-preview.1")
    return version


def validate_download_tag(version: str, download_tag: str | None) -> str:
    if download_tag is None or download_tag == version:
        return version
    base, sep, suffix = download_tag.partition("+")
    if base != version or not sep or not re.fullmatch(r"[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*", suffix):
        raise ReleaseError(f"invalid download tag {download_tag!r}: expected {version} "
                           f"or a tag such as {version}+linux.x64.99")
    return download_tag


def archive_base_name(version: str, target_os: str, arch: str, stage: str) -> str:
    return f"crt-{version}-{target_os}-{arch}-{stage}"


def archive_suffix(target_os: str) -> str:
    return ".zip" if target_os == "windows" else ".tar.xz"


def checksum_file_name(target_os: str, arch: str) -> str:
    return f"SHA256SUMS-{target_os}-{arch}"


def find_archive(dist_root: Path, version: str, stage: str) -> Path:
    """The release-tagged archive of ``stage`` built into ``dist_root``."""
    matches = sorted(
        path for path in dist_root.glob(f"crt-{version}-*-{stage}.*")
        if path.name.endswith((".zip", ".tar.xz")))
    if not matches:
        raise ReleaseError(
            f"{stage}: no crt-{version}-*-{stage} archive in {dist_root}; build it "
            f"with -DCRT_RELEASE_TAG={version} (or pass --sdk {stage}=<directory>)")
    if len(matches) > 1:
        raise ReleaseError(f"{stage}: several archives match: "
                           + ", ".join(path.name for path in matches))
    return matches[0]


def release_grade_problems(stage: str, manifest: dict, dist: Path, version: str = "") -> list[str]:
    """Return every reason ``dist`` must not be published as ``stage``."""
    problems: list[str] = []
    if manifest.get("stage") != stage:
        problems.append(
            f"manifest stage is {manifest.get('stage')!r}, expected {stage!r}")
    if manifest.get("compiler_bundled") is not False:
        problems.append("manifest does not declare compiler_bundled=false")
    for relative in ("tmp", "data/local/tmp"):
        leftovers = sorted(path.relative_to(dist).as_posix() for path in (dist / relative).rglob("*"))
        if leftovers:
            problems.append(f"{relative}/ must be empty, found {', '.join(leftovers[:3])}")
    target = manifest.get("target") or {}
    if not target.get("os") or not target.get("arch"):
        problems.append("manifest has no target os/arch")
    if stage == "04-gfx-media":
        built_from = (manifest.get("built_from") or {}).get("stage")
        if built_from != "03-gfx-simple":
            problems.append(
                "this 04-gfx-media was not produced by the isolated option-ON "
                "stage build (no built_from.stage == '03-gfx-simple'); the "
                "ordinary cumulative dist target keeps Skia and FFmpeg OFF "
                "(build it with tools/crt-stage-build.py, see docs/guides/release_preview.md)")
        declared = {item.get("name") for item in
                    manifest.get("redistributed_dependencies", [])}
        for name in OPTION_ON_DEPENDENCIES:
            if name not in declared:
                problems.append(f"04-gfx-media does not declare its {name} dependency")
        for relative in OPTION_ON_FILES:
            if not (dist / relative).exists():
                problems.append(f"04-gfx-media is missing {relative}")
    if stage == "05-ui":
        declared = {item.get("name") for item in manifest.get("redistributed_dependencies", [])}
        for name in UI_DEPENDENCIES:
            if name not in declared:
                problems.append(f"05-ui does not declare its {name} dependency "
                                "(build with LVGL ON: -DCRTUI_ENABLE_LVGL=ON)")
        for relative in UI_FILES:
            if not (dist / relative).exists():
                problems.append(f"05-ui is missing {relative}")
    if stage == "06-web":
        problems += web_problems(manifest, dist, version)
    return problems


def web_problems(manifest: dict, dist: Path, version: str) -> list[str]:
    """Release-grade checks of a 06-web SDK beyond verify_dist.py (which validates its internals)."""
    problems: list[str] = []
    built_from = manifest.get("built_from") or {}
    if built_from.get("stage") != "05-ui":
        problems.append("06-web was not produced by the isolated 05-ui -> 06-web stage build")
    elif built_from.get("predecessor_version") != version:
        problems.append(f"06-web was built from a {built_from.get('predecessor_version')!r} 05-ui, "
                        f"not the release {version!r}")
    runtime = manifest.get("web_runtime") or {}
    for key in WEB_RUNTIME_KEYS:
        if key not in runtime:
            problems.append(f"web_runtime.{key} is missing")
    decision = runtime.get("release_decision") or {}
    if runtime.get("development_candidate") is not False and "-" not in version:
        problems.append(
            f"06-web is only a development candidate ({'; '.join(decision.get('reasons', ['no recorded reason']))}) "
            f"and {version} is a final tag: use a prerelease tag (e.g. {version}-preview.1), or record the "
            "owner's approval in third_party/crt-runtime/release.json (web_public_release)")
    return problems


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def recipe_problems(sdk: Path, download_tag: str,
                    stage_source_dir: Path) -> tuple[list[str], list[Path]]:
    """Check that the recipes point at the configured release and exact assets.

    Returns (problems, stage-source assets to publish alongside the SDKs).
    """
    problems: list[str] = []
    assets: list[Path] = []
    for recipe_path in sorted((sdk / "stages" / "recipes").glob("*.json")):
        source = json.loads(recipe_path.read_text(encoding="utf-8")).get("source", {})
        url = source.get("url", "")
        archive = source.get("archive", "")
        if not isinstance(archive, str) or archive in (".", "..") or not re.fullmatch(r"[0-9A-Za-z._+-]+", archive):
            problems.append(f"{recipe_path.name}: invalid stage-source archive name {archive!r}")
            continue
        try:
            parsed = urlsplit(url) if isinstance(url, str) else None
        except ValueError:
            parsed = None
        if (not parsed or parsed.scheme not in ("http", "https") or not parsed.netloc
                or parsed.query or parsed.fragment
                or [unquote(segment) for segment in parsed.path.rsplit("/", 4)[-4:]]
                != ["releases", "download", download_tag, archive]):
            problems.append(
                f"{recipe_path.name}: source URL {url!r} does not point at release "
                f"{download_tag} asset {archive!r} (rebuild with "
                f"-DCRT_RELEASE_DOWNLOAD_TAG={download_tag})")
            continue
        asset = stage_source_dir / archive
        if not asset.is_file():
            problems.append(f"{recipe_path.name}: stage-source asset {asset.name} "
                            f"is missing from {stage_source_dir}")
            continue
        if asset.stat().st_size != source.get("size"):
            problems.append(f"{asset.name}: size {asset.stat().st_size} != recipe "
                            f"{source.get('size')}")
        elif sha256_file(asset) != source.get("sha256"):
            problems.append(f"{asset.name}: SHA-256 does not match its recipe")
        else:
            assets.append(asset)
    return problems, assets


def format_sha256sums(entries: list[tuple[str, str]]) -> str:
    """``sha256sum -c`` compatible text: '<hex>  <name>' per asset, sorted."""
    return "".join(f"{digest}  {name}\n" for name, digest in sorted(entries))


def git_state(root: Path) -> tuple[str, bool]:
    def run(*args: str) -> str:
        return subprocess.run(["git", *args], cwd=root, check=True,
                              capture_output=True, text=True).stdout.strip()
    return run("rev-parse", "HEAD"), bool(run("status", "--porcelain"))


def run_verify(dist: Path, stage: str) -> None:
    result = subprocess.run(
        [sys.executable, str(REPO_ROOT / "tools" / "verify_dist.py"),
         "--dist", str(dist), "--stage", stage],
        capture_output=True, text=True)
    if result.returncode != 0:
        raise ReleaseError(
            f"verify_dist.py rejected {dist}:\n{result.stdout}{result.stderr}")


def check_sdk(sdk: Path, stage: str, version: str,
              stage_source_dir: Path, *, download_tag: str | None = None) -> tuple[dict, list[Path]]:
    """Every release check on an extracted SDK tree; returns (manifest, assets)."""
    manifest_path = sdk / "manifest.json"
    if not manifest_path.is_file():
        raise ReleaseError(f"{stage}: {sdk} has no manifest.json")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    problems = release_grade_problems(stage, manifest, sdk, version)
    recorded = (sdk / "VERSION").read_text(encoding="utf-8").strip() \
        if (sdk / "VERSION").is_file() else ""
    if recorded != version:
        problems.append(f"VERSION is {recorded!r}, expected {version!r} "
                        f"(build with -DCRT_RELEASE_TAG={version})")
    recipe_issues, assets = recipe_problems(
        sdk, validate_download_tag(version, download_tag), stage_source_dir)
    problems += recipe_issues
    if problems:
        raise ReleaseError(f"{stage} is not release-grade:\n  - " + "\n  - ".join(problems))
    run_verify(sdk, stage)
    return manifest, assets


def archive_directory(sdk: Path, stage: str, version: str, target_os: str,
                      arch: str, output_dir: Path) -> Path:
    """Archive an extracted SDK directory byte-for-byte under its release name."""
    base = output_dir / archive_base_name(version, target_os, arch, stage)
    if target_os == "windows":
        from crt_file_ops import atomic_replace, filesystem_path
        output = base.with_name(base.name + ".zip")
        # Pinned source assets intentionally use epoch timestamps. ZIP cannot
        # represent dates before 1980 (or after 2107): clamp archive metadata,
        # never touch SDK bytes/mtimes or retimestamp the source checkout.
        with tempfile.TemporaryDirectory(prefix=".crt-zip-", dir=output_dir) as directory:
            candidate = Path(directory) / output.name
            with zipfile.ZipFile(candidate, "w", compression=zipfile.ZIP_DEFLATED,
                                 strict_timestamps=False) as archive:
                for path in [sdk, *sorted(sdk.rglob("*"))]:
                    archive.write(filesystem_path(path), path.relative_to(sdk.parent).as_posix())
            atomic_replace(candidate, output)
        return output
    return Path(shutil.make_archive(str(base), "xztar", root_dir=sdk.parent,
                                    base_dir=sdk.name))


def prepare(dist_root: Path, version: str, output_dir: Path,
            stages: tuple[str, ...], sdk_dirs: dict[str, Path],
            stage_source_dir: Path, allow_dirty: bool, dry_run: bool,
            *, download_tag: str | None = None) -> dict:
    validate_version(version)
    download_tag = validate_download_tag(version, download_tag)
    commit, dirty = git_state(REPO_ROOT)
    if dirty and not allow_dirty:
        raise ReleaseError(
            "the working tree has uncommitted changes; release from a clean "
            "commit (or pass --allow-dirty for a rehearsal)")
    for stage in stages:
        if stage not in RELEASE_STAGES:
            raise ReleaseError(f"stage {stage!r} is not part of the preview "
                               f"(publishable: {', '.join(RELEASE_STAGES)})")

    if not dry_run:
        output_dir.mkdir(parents=True, exist_ok=True)
    assets: dict[str, dict] = {}
    hosts: set[tuple[str, str]] = set()
    stage_sources: dict[str, Path] = {}
    web_release: dict | None = None
    with tempfile.TemporaryDirectory(prefix="crt release ") as scratch:
        for stage in stages:
            if stage in sdk_dirs:
                sdk = sdk_dirs[stage]
                if sdk.name != stage:
                    raise ReleaseError(
                        f"--sdk {stage}: the directory must be named '{stage}' "
                        f"(got '{sdk.name}') so the archive extracts to '{stage}/'")
                archive = None
                print(f"[release] {stage}: checking directory {sdk}", flush=True)
            else:
                archive = find_archive(dist_root, version, stage)
                print(f"[release] {stage}: checking {archive.name}", flush=True)
                extract_root = Path(scratch) / stage
                shutil.unpack_archive(str(archive), str(extract_root))
                sdk = extract_root / stage
                if not sdk.is_dir():
                    raise ReleaseError(f"{archive.name} does not extract to '{stage}/'")
            manifest, sources = check_sdk(sdk, stage, version, stage_source_dir,
                                          download_tag=download_tag)
            target_os, arch = manifest["target"]["os"], manifest["target"]["arch"]
            if stage == "06-web":
                runtime = manifest.get("web_runtime") or {}
                decision = runtime.get("release_decision") or {}
                web_release = {"development_candidate": runtime.get("development_candidate") is not False,
                               "reasons": decision.get("reasons", []), "approval": decision.get("approval")}
                if web_release["development_candidate"]:
                    print(f"[release] 06-web is a DEVELOPMENT CANDIDATE ({'; '.join(web_release['reasons'])}): "
                          "publish this release as a GitHub pre-release and say so in the notes", flush=True)
            hosts.add((target_os, arch))
            for asset in sources:
                stage_sources[asset.name] = asset
            if dry_run:
                continue
            if archive is None:
                archive = archive_directory(sdk, stage, version, target_os, arch,
                                            output_dir)
            else:
                shutil.copy2(archive, output_dir / archive.name)
                archive = output_dir / archive.name
            assets[archive.name] = {"name": archive.name, "kind": "sdk",
                                    "stage": stage, "os": target_os, "arch": arch}
    if len(hosts) > 1:
        raise ReleaseError(f"stages target different hosts: {sorted(hosts)}")

    if not dry_run:
        for name, source in sorted(stage_sources.items()):
            shutil.copy2(source, output_dir / name)
            assets[name] = {"name": name, "kind": "stage-source"}
        # FFmpeg (04-gfx-media onwards, WebKit in 06-web) is LGPL: the release carries the bundle that the
        # generated share/licenses/SOURCE-OFFER.md of those SDKs points to (the upstream archives are named
        # there by address and SHA-256, not copied in).
        if any(stage in stages for stage in ("04-gfx-media", "05-ui", "06-web")):
            bundle_stage = "06-web" if "06-web" in stages else "04-gfx-media"
            bundle = crt_source_offer.build_bundle(
                REPO_ROOT, crt_source_offer.load_config(REPO_ROOT), version, output_dir,
                crt_source_offer.components_from_root(REPO_ROOT, bundle_stage, True), allow_dirty,
                download_tag=download_tag)
            assets[bundle.name] = {"name": bundle.name, "kind": "corresponding-source"}
        for entry in assets.values():
            path = output_dir / entry["name"]
            entry["size"] = path.stat().st_size
            entry["sha256"] = sha256_file(path)
    release = {
        "version": version, "commit": commit, "working_tree_dirty": dirty,
        "created_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "assets": sorted(assets.values(), key=lambda entry: entry["name"]),
    }
    if web_release is not None:
        release["web_release"] = web_release
    if not dry_run:
        host_os, host_arch = next(iter(hosts))
        release["host"] = {"os": host_os, "arch": host_arch}
        (output_dir / checksum_file_name(host_os, host_arch)).write_text(
            format_sha256sums([(a["name"], a["sha256"]) for a in release["assets"]]),
            encoding="utf-8", newline="\n")
        (output_dir / f"release-manifest-{host_os}-{host_arch}.json").write_text(
            json.dumps(release, indent=2) + "\n", encoding="utf-8", newline="\n")
    return release


def parse_sdk_overrides(values: list[str]) -> dict[str, Path]:
    overrides: dict[str, Path] = {}
    for value in values:
        stage, separator, directory = value.partition("=")
        if not separator or stage not in RELEASE_STAGES:
            raise ReleaseError(f"--sdk expects STAGE=DIR with STAGE one of "
                               f"{', '.join(RELEASE_STAGES)}, got {value!r}")
        overrides[stage] = Path(directory).resolve()
    return overrides


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Collect, verify, and checksum CRT release assets for one host "
                    "(nothing is uploaded or published).")
    parser.add_argument("--dist-root", required=True, type=Path,
                        help="a built out/<preset>/dist directory holding the "
                             "release-tagged archives")
    parser.add_argument("--version", required=True,
                        help="SDK version, e.g. v0.4.0-preview.1")
    parser.add_argument("--download-tag", help="Git tag serving stage sources (default: SDK version)")
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--stage-source-dir", type=Path,
                        help="stage-source assets (default: <dist-root>/../stage-sources)")
    parser.add_argument("--stages", nargs="+", default=list(RELEASE_STAGES),
                        metavar="STAGE")
    parser.add_argument("--sdk", action="append", default=[], metavar="STAGE=DIR",
                        help="use an extracted SDK directory for a stage instead of "
                             "an archive (e.g. the isolated option-ON 04-gfx-media)")
    parser.add_argument("--allow-dirty", action="store_true",
                        help="permit a dirty git tree (rehearsals only)")
    parser.add_argument("--dry-run", action="store_true",
                        help="run every check but write nothing")
    args = parser.parse_args(argv)
    dist_root = args.dist_root.resolve()
    stage_source_dir = (args.stage_source_dir or dist_root.parent / "stage-sources").resolve()
    try:
        release = prepare(dist_root, args.version, args.output_dir.resolve(),
                          tuple(args.stages), parse_sdk_overrides(args.sdk),
                          stage_source_dir, args.allow_dirty, args.dry_run,
                          download_tag=args.download_tag)
    except ReleaseError as error:
        print(f"prepare_release_assets: {error}", file=sys.stderr)
        return 1
    for asset in release["assets"]:
        print(f"[release] {asset['sha256']}  {asset['name']} "
              f"({asset['size'] / 1048576:.1f} MB)")
    print("[release] done" + (" (dry run)" if args.dry_run else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())

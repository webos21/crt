#!/usr/bin/env python3
"""Verify the structural and toolchain-boundary invariants of a CRT stage."""

import argparse
from datetime import datetime, timezone, timedelta
import json
import re
import sys
from pathlib import Path, PurePosixPath, PureWindowsPath

from create_dist import DIST_PORTING_TOOLS, DIST_PORTING_DIRS, DIST_WRAPPER_TOOLS
from crt_binary_dependencies import validate_binary_dependencies
from crt_dist_prerequisites import external_prerequisites_for
from crt_elf import is_absolute_runtime_entry, runtime_paths
import audit_macos_bindings
import crt_relink_kit
import crt_source_offer
import crt_web_release
import crt_dev_profile
import crt_full_profile
from crt_stage_recipe import recipe_filename_for_stage, validate_recipe


BANNED_TOOLS = {
    "clang", "clang.exe", "clang++", "clang++.exe", "lld", "lld.exe",
    "ld.lld", "ld.lld.exe", "gcc", "gcc.exe", "g++", "g++.exe",
}

SUPPORTED_STAGES = (
    "01-c", "02-cxx", "03-gfx-simple", "04-gfx-media", "05-ui", "06-web",
)
SUPPORTED_TARGET_OSES = {"linux", "macos", "windows"}
EXTERNAL_PREREQUISITE_KINDS = {
    "device-driver", "host-library", "os-framework", "os-runtime",
    "runtime-service",
}


def require(path: Path) -> None:
    if not path.exists():
        raise SystemExit(f"distribution is missing: {path}")


def require_any(directory: Path, patterns: tuple[str, ...], description: str) -> None:
    if not any(path.is_file() for pattern in patterns for path in directory.glob(pattern)):
        raise SystemExit(f"distribution is missing {description} under {directory}")


def require_string(value: object, description: str) -> str:
    if not isinstance(value, str) or not value:
        raise SystemExit(f"manifest {description} must be a non-empty string")
    return value


def require_string_list(value: object, description: str) -> list[str]:
    if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
        raise SystemExit(f"manifest {description} must be a string list")
    return value


_ABSOLUTE = r"(?:/|[A-Za-z]:[/\\])"
_SYSTEM_DIRS = ("/usr/", "/lib/", "/System/", "/Library/", "/opt/homebrew/")


def validate_text_paths(dist: Path) -> None:
    """Reject staging/build paths baked into installed text files.

    Autotools and pkg-config write the install prefix into `*.la`, `*.pc` and
    `bin/*-config`. An isolated stage installs into a temporary directory, so an
    unrelocated file points at a path that no longer exists
    (tools/crt_text_relocate.py makes them relocatable).
    """
    problems: list[str] = []
    for path in sorted(dist.rglob("*")):
        if path.is_symlink() or not path.is_file():
            continue
        relative = path.relative_to(dist).as_posix()
        if path.suffix == ".la":
            problems.append(f"{relative}: libtool archive (holds absolute paths)")
            continue
        if path.suffix != ".pc" and not (relative.startswith("bin/") and path.stat().st_size < 1_000_000):
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            continue
        if path.suffix == ".pc":
            for number, line in enumerate(text.splitlines(), 1):
                if re.match(r"\s*\w+\s*=\s*" + _ABSOLUTE, line):
                    problems.append(f"{relative}:{number}: absolute variable value")
                for flag in re.findall(r"-[IL](" + _ABSOLUTE + r"\S*)", line):
                    if not flag.startswith(_SYSTEM_DIRS):
                        problems.append(f"{relative}:{number}: absolute path {flag}")
        elif text.startswith("#!"):
            for number, line in enumerate(text.splitlines(), 1):
                if re.match(r"\s*(?:exec_)?prefix=['\"]?" + _ABSOLUTE, line):
                    problems.append(f"{relative}:{number}: absolute install prefix")
    if problems:
        raise SystemExit("installed text files embed build/staging paths:\n  " +
                         "\n  ".join(problems[:20]))


def validate_elf_runtime_paths(dist: Path) -> None:
    """Reject checkout/build paths embedded in packaged Linux ELF files."""
    for path in dist.rglob("*"):
        if not path.is_file():
            continue
        try:
            paths = runtime_paths(path)
        except (OSError, UnicodeDecodeError, ValueError) as exc:
            raise SystemExit(f"cannot inspect ELF runtime path in {path}: {exc}") from exc
        for value in paths:
            absolute = [entry for entry in value.split(":")
                        if is_absolute_runtime_entry(entry)]
            if absolute:
                relative = path.relative_to(dist)
                raise SystemExit(
                    f"distribution ELF {relative} contains absolute RPATH/RUNPATH: "
                    + ", ".join(absolute))


def validate_manifest_schema(manifest: object, expected_stage: str) -> dict:
    """Validate host-independent manifest structure before stage policy."""
    if not isinstance(manifest, dict):
        raise SystemExit("manifest root must be an object")
    if expected_stage not in SUPPORTED_STAGES:
        raise SystemExit(f"unsupported distribution stage: {expected_stage}")
    if manifest.get("format") != 1:
        raise SystemExit("manifest format must be 1")
    stage = require_string(manifest.get("stage"), "stage")
    if stage not in SUPPORTED_STAGES or stage != expected_stage:
        raise SystemExit("manifest stage does not match the requested stage")
    if manifest.get("compiler_bundled") is not False:
        raise SystemExit("manifest compiler_bundled must be false")

    target = manifest.get("target")
    if not isinstance(target, dict):
        raise SystemExit("manifest target must be an object")
    target_os = require_string(target.get("os"), "target.os")
    if target_os not in SUPPORTED_TARGET_OSES:
        raise SystemExit(f"manifest target.os is unsupported: {target_os}")
    require_string(target.get("arch"), "target.arch")
    require_string(manifest.get("target_triple"), "target_triple")
    require_string(manifest.get("created_utc"), "created_utc")

    tools = manifest.get("external_tools_used_to_build")
    if not isinstance(tools, dict):
        raise SystemExit("manifest external_tools_used_to_build must be an object")
    for name in ("cc", "cxx", "ar", "ranlib"):
        require_string(tools.get(name), f"external_tools_used_to_build.{name}")
    require_string_list(manifest.get("default_compile_options"),
                        "default_compile_options")
    require_string_list(manifest.get("external_toolchain_environment"),
                        "external_toolchain_environment")
    return manifest


def dependency_path(dist: Path, name: str, field: str, relative: str) -> Path:
    """Resolve one portable manifest path and keep it inside the SDK root."""
    posix = PurePosixPath(relative)
    windows = PureWindowsPath(relative)
    if (not relative or "\\" in relative or posix.is_absolute() or
            windows.is_absolute() or windows.drive or
            posix.as_posix() != relative or ".." in posix.parts):
        raise SystemExit(
            f"redistributed dependency {name}.{field} has an unsafe path: {relative!r}")
    candidate = dist / Path(*posix.parts)
    try:
        candidate.resolve().relative_to(dist.resolve())
    except ValueError as exc:
        raise SystemExit(
            f"redistributed dependency {name}.{field} escapes the distribution: "
            f"{relative!r}") from exc
    return candidate


# Inherited runtime components a stage's SDK must redistribute (registry:
# third_party/crt-runtime/components.json; first stage that ships each one).
RUNTIME_COMPONENTS_BY_STAGE = {
    "01-c": ("crt-libc", "mksh", "toybox", "onetrue-awk"),
    "02-cxx": ("llvm-runtimes",),
}


def validate_runtime_components(stage: str, dependencies: dict[str, dict]) -> None:
    """Every cumulative stage declares the runtime notices of itself and its predecessors."""
    for earlier in SUPPORTED_STAGES[:SUPPORTED_STAGES.index(stage) + 1]:
        for name in RUNTIME_COMPONENTS_BY_STAGE.get(earlier, ()):
            item = dependencies.get(name)
            if item is None or item.get("kind") != "crt-runtime":
                raise SystemExit(f"stage {stage} does not declare the inherited runtime component {name}")
            if not item.get("notices"):
                raise SystemExit(f"inherited runtime component {name} carries no notice file")


def validate_source_offer(dist: Path, stage: str, dependencies: dict[str, dict]) -> None:
    """A stage that ships FFmpeg (and 06-web: WebKit) carries the generated, fully resolved LGPL source offer."""
    if "ffmpeg" not in dependencies:
        return
    version = (dist / "VERSION").read_text(encoding="utf-8").strip()
    problems = crt_source_offer.check_installed_offer(
        dist, stage, version, crt_source_offer.components_from_sdk(dist, stage))
    if problems:
        raise SystemExit("LGPL source offer: " + "; ".join(problems))


def validate_macos_bindings(dist: Path, manifest: dict) -> None:
    """On a macOS host, no CRT image may bind a CRT libc symbol to Apple's libSystem (tools/audit_macos_bindings.py)."""
    if manifest.get("target", {}).get("os") != "macos" or sys.platform != "darwin":
        return
    if not (dist / "lib" / "libc.dylib").is_file():
        return
    problems = audit_macos_bindings.problems(audit_macos_bindings.collect(dist))
    if problems:
        raise SystemExit("macOS binding audit: " + "; ".join(problems))


def validate_relink_kit(dist: Path, manifest: dict, dependencies: dict[str, dict]) -> None:
    """The isolated stage build of an SDK that ships FFmpeg also ships the kit to relink the shared libcrtmedia."""
    if "ffmpeg" not in dependencies:
        return
    if "built_from" not in manifest and "relink_kit" not in dependencies["ffmpeg"]:
        return  # legacy in-tree developer SDK; not a valid isolated-Web predecessor
    if dependencies["ffmpeg"].get("relink_kit") != "share/crt/relink/libcrtmedia":
        raise SystemExit("the FFmpeg dependency does not declare its libcrtmedia relink kit")
    problems = crt_relink_kit.check_kit(dist, "libcrtmedia")
    if problems:
        raise SystemExit("libcrtmedia relink kit: " + "; ".join(problems))


def validate_redistributed_dependencies(dist: Path, manifest: dict) -> dict[str, dict]:
    """Validate every declared dependency without hardcoding its file layout."""
    dependencies = manifest.get("redistributed_dependencies", [])
    if not isinstance(dependencies, list):
        raise SystemExit("manifest redistributed_dependencies must be a list")
    by_name: dict[str, dict] = {}
    for item in dependencies:
        if not isinstance(item, dict):
            raise SystemExit("redistributed dependency entries must be objects")
        name = require_string(item.get("name"), "redistributed dependency name")
        if name in by_name:
            raise SystemExit(f"redistributed dependency is declared twice: {name}")
        require_string(item.get("kind"), f"redistributed dependency {name}.kind")
        for field in ("headers", "link_artifacts", "runtime_artifacts", "notices"):
            paths = require_string_list(item.get(field),
                                        f"redistributed dependency {name}.{field}")
            for relative in paths:
                require(dependency_path(dist, name, field, relative))
        provenance = require_string(item.get("provenance"),
                                    f"redistributed dependency {name}.provenance")
        require(dependency_path(dist, name, "provenance", provenance))
        by_name[name] = item
    return by_name


def validate_external_prerequisites(manifest: dict) -> dict[str, dict]:
    """Require the canonical cumulative, non-redistributed runtime contract."""
    prerequisites = manifest.get("external_prerequisites")
    if not isinstance(prerequisites, list):
        raise SystemExit("manifest external_prerequisites must be a list")
    by_id: dict[str, dict] = {}
    for item in prerequisites:
        if not isinstance(item, dict):
            raise SystemExit("external prerequisite entries must be objects")
        prerequisite_id = require_string(item.get("id"),
                                         "external prerequisite id")
        if prerequisite_id in by_id:
            raise SystemExit(
                f"external prerequisite is declared twice: {prerequisite_id}")
        kind = require_string(item.get("kind"),
                              f"external prerequisite {prerequisite_id}.kind")
        if kind not in EXTERNAL_PREREQUISITE_KINDS:
            raise SystemExit(
                f"external prerequisite {prerequisite_id}.kind is unsupported: {kind}")
        if item.get("bundled") is not False:
            raise SystemExit(
                f"external prerequisite {prerequisite_id}.bundled must be false")
        if not require_string_list(
                item.get("required_for"),
                f"external prerequisite {prerequisite_id}.required_for"):
            raise SystemExit(
                f"external prerequisite {prerequisite_id}.required_for must not be empty")
        if not require_string_list(
                item.get("components"),
                f"external prerequisite {prerequisite_id}.components"):
            raise SystemExit(
                f"external prerequisite {prerequisite_id}.components must not be empty")
        by_id[prerequisite_id] = item

    target_os = manifest["target"]["os"]
    stage = manifest["stage"]
    expected = external_prerequisites_for(target_os, stage, manifest.get("target", {}).get("arch"))
    expected_by_id = {item["id"]: item for item in expected}
    if by_id.keys() != expected_by_id.keys():
        missing = sorted(expected_by_id.keys() - by_id.keys())
        unexpected = sorted(by_id.keys() - expected_by_id.keys())
        raise SystemExit(
            "manifest external_prerequisites do not match the target/stage contract; "
            f"missing={missing}, unexpected={unexpected}")
    for prerequisite_id, expected_item in expected_by_id.items():
        if by_id[prerequisite_id] != expected_item:
            raise SystemExit(
                f"external prerequisite contradicts the target/stage contract: "
                f"{prerequisite_id}")
    return by_id


def validate_optional_payload_closure(dist: Path, redistributed: dict, target_os: str = "") -> None:
    """A package that ships Skia or FFmpeg payload must also ship what it needs (PAL-04).

    The ordinary option-OFF package ships neither and is untouched. A package with the Skia bridge/example or the
    FFmpeg-backed media-player sample but without the matching dependency records and link artifacts (a partial
    in-tree option combination, or a hand-assembled tree) would pass every other check and then fail to rebuild its
    own examples, so it is refused here. The binary-dependency audit separately catches an undeclared DT_NEEDED."""
    def present(directory: str, patterns: tuple[str, ...]) -> list[Path]:
        return [path for pattern in patterns for path in (dist / directory).glob(pattern)] \
            if (dist / directory).is_dir() else []

    skia_payload = [relative for relative in ("include/crtgfx/skia.h", "examples/gfx-skia")
                    if (dist / relative).exists()]
    skia_payload += [path.relative_to(dist).as_posix() for path in
                     present("lib", ("*crtgfx_skia*", "*crtui_skia*")) + present("bin", ("*crtgfx_skia*",))]
    if skia_payload:
        missing = [name for name in ("skia", "freetype") if name not in redistributed]
        absent = [relative for relative in ("lib/libskia.a", "lib/libfreetype.a") if not (dist / relative).is_file()]
        if missing or absent:
            raise SystemExit(
                "package ships Skia payload (" + ", ".join(skia_payload[:3]) + ") without its Skia dependency: "
                "the skia and freetype dependency records and lib/libskia.a, lib/libfreetype.a are required"
                + (" (missing records: " + ", ".join(missing) + ")" if missing else "")
                + (" (missing files: " + ", ".join(absent) + ")" if absent else "")
                + "; configure a supported Skia/FFmpeg/curl combination (docs/guides/distribution.md)")
        if target_os == "windows":
            missing_headers = [relative for relative in (
                "include/crt-win32-shim/mingw_w64_compat.h",
                "include/crt-mingw-w64-headers/_mingw.h",
                "include/crt-mingw-w64-headers/windows.h",
                "include/crt-mingw-w64-headers/d3d12.h")
                if not (dist / relative).is_file()]
            if missing_headers:
                raise SystemExit("Windows Skia consumer headers missing: " + ", ".join(missing_headers))
    ffmpeg_payload = [relative for relative in ("examples/media-player",) if (dist / relative).exists()]
    ffmpeg_payload += [path.relative_to(dist).as_posix() for path in present("examples/bin", ("crtmedia_player_demo*",))]
    if ffmpeg_payload:
        missing = [name for name in ("ffmpeg", "curl", "mbedtls", "zlib") if name not in redistributed]
        if missing:
            raise SystemExit(
                "package ships FFmpeg-backed payload (" + ", ".join(ffmpeg_payload[:2]) + ") without its dependency "
                "record(s): " + ", ".join(missing) + "; configure a supported Skia/FFmpeg/curl combination "
                "(docs/guides/distribution.md)")


def validate_ui_stage(dist: Path, manifest: dict, redistributed: dict, suffix: str) -> None:
    """Checks specific to the 05-ui SDK (in-tree and isolated); split out of main()
    so tools/test_verify_dist.py can exercise it on a small fake tree."""
    # crtui: the public header and both libraries. No LVGL header may leak
    # into the installed SDK (LVGL is a private dependency, docs/acceptance/crtui_
    # acceptance.md), so its absence is checked too.
    for header in ("ui.h", "api.h", "crtgfx.h"):
        require(dist / "include" / "crtui" / header)
    # The installed application sample: source, standalone project, binary.
    # It must be a pure crtui/crtgfx consumer -- naming LVGL in it would mean
    # the private dependency leaked into the application-facing surface.
    for relative in ("main.c", "CMakeLists.txt"):
        require(dist / "examples" / "ui-basic" / relative)
    require(dist / "examples" / "bin" / f"crtui_window_demo{suffix}")
    for relative in ("main.c", "CMakeLists.txt"):
        sample = (dist / "examples" / "ui-basic" / relative).read_text(encoding="utf-8")
        code = re.sub(r"/\*.*?\*/", "", sample, flags=re.DOTALL)
        if re.search(r"\blv_[a-z0-9_]+|\bLV_[A-Z0-9_]+|#\s*include\s*[<\"][^>\"]*lvgl", code, re.IGNORECASE):
            raise SystemExit(f"examples/ui-basic/{relative} references LVGL; it must use crtui/crtgfx only")
    require_any(dist / "lib", ("libcrtui.a",), "static crtui")
    require_any(dist / "lib", ("*crtui*dll*", "libcrtui.so*", "libcrtui.dylib"), "shared crtui")
    for leaked in ("include/lvgl", "include/lvgl.h", "include/lv_conf.h", "include/crtgfx/lvgl.h",
                   "examples/lvgl-basic"):
        if (dist / leaked).exists():
            raise SystemExit(f"LVGL payload leaked into the public SDK: {leaked}")
    for directory in ("lib", "bin"):
        for leaked in sorted((dist / directory).glob("*lvgl*")):
            raise SystemExit(f"LVGL library leaked into the public SDK: {leaked.relative_to(dist)}")
    lvgl = redistributed.get("lvgl")
    if lvgl is not None and any(lvgl.get(key) for key in ("headers", "link_artifacts", "runtime_artifacts")):
        raise SystemExit("lvgl must be declared as a private crtui dependency")
    if (dist / "include/crtui/vector.h").is_file():
        require(dist / "lib/libcrtui_vector.a")
        require(dist / "share/licenses/lvgl/thorvg/LICENSE.txt")
        require(dist / "share/licenses/lvgl/gif/LICENSE")
    if (dist / "lib/libcrtui_skia_media.a").is_file():
        require(dist / "include/crtgfx/skia_media.h")
    # The ordinary in-tree package installs crtui/skia*.h unconditionally but
    # the companion libraries only when Skia/FFmpeg are enabled, so nothing is
    # required of them here; the isolated option-ON stage requires them.
    if manifest.get("built_from", {}).get("stage") == "04-gfx-media":
        # The isolated transition is option-ON, like 04's: both companions
        # exist, LVGL is declared as the private static dependency it is, and
        # its MIT notice and pinned recipe are packaged even though no LVGL
        # header or library is installed.
        for header in ("skia.h", "skia_media.h"):
            require(dist / "include" / "crtui" / header)
        for library in ("libcrtui_skia.a", "libcrtui_skia_media.a"):
            require(dist / "lib" / library)
        if "lvgl" not in redistributed:
            raise SystemExit("isolated 05-ui does not declare its lvgl dependency")
        require(dist / "share" / "licenses" / "lvgl" / "LICENCE.txt")
        require(dist / "share" / "crt" / "dependencies" / "lvgl" / "recipe.json")
        # The predecessor's own isolated-04 artifacts must still be here.
        for name in ("freetype", "ffmpeg", "skia", "curl", "mbedtls", "zlib"):
            if name not in redistributed:
                raise SystemExit(
                    f"isolated 05-ui lost the 04-gfx-media {name} dependency record")


def validate_web_stage(dist: Path, manifest: dict, redistributed: dict, suffix: str) -> None:
    """06-web development-candidate closure; never infer release approval."""
    if manifest.get("built_from", {}).get("stage") != "05-ui":
        raise SystemExit("06-web must record the installed 05-ui predecessor")
    if not re.fullmatch(r"[0-9a-f]{64}", manifest["built_from"].get("predecessor_content_sha256", "")):
        raise SystemExit("06-web must record the predecessor content identity")
    for relative in (
        "include/crtweb/crtweb.h", "include/crtweb/webview.h", "include/crtweb/gpu_surface.h",
        "include/crtweb/crtweb_surface_wire.h", "include/crtweb/crtweb_gpu_wire.h",
        "examples/web-browser/main.cc", "examples/web-browser/CMakeLists.txt",
        "share/crt/cmake/crt_upper_imports.cmake", "share/crt/web-sbom.spdx.json",
        "share/crt/web-security.json", "share/crt/web-source-correspondence.json",
        "share/crt/web-host-tools.json",
    ):
        require(dist / relative)
    for name in ("crtweb_host", "WebProcess", "NetworkProcess", "crtweb_gpu_worker"):
        require(dist / "libexec/crtweb" / (name + suffix))
    require(dist / "examples/bin" / ("crtweb_browser" + suffix))
    require_any(dist / "lib", ("libcrtweb.so", "libcrtweb.dylib", "*crtweb*dll*"), "shared crtweb")
    if "webkit" not in redistributed or not redistributed["webkit"]["notices"]:
        raise SystemExit("06-web must declare WebKit provenance and license notices")
    for directory in ("webkit", "wpe", "glib-2.0"):
        if (dist / "include" / directory).exists():
            raise SystemExit(f"private web dependency headers leaked: {directory}")
    runtime = manifest.get("web_runtime", {})
    correspondence = json.loads((dist / "share/crt/web-source-correspondence.json").read_text())
    if correspondence.get("predecessor", {}).get("content_sha256") != manifest["built_from"]["predecessor_content_sha256"]:
        raise SystemExit("Web source correspondence names a different predecessor")
    security = json.loads((dist / "share/crt/web-security.json").read_text())
    recipe = json.loads((dist / redistributed["webkit"]["provenance"]).read_text())
    if security.get("passed") is not True or security.get("version") != recipe["version"]:
        raise SystemExit("WebKit security evidence is failed or for another pin")
    try:
        checked = datetime.fromisoformat(security["checked_utc"])
        age = datetime.fromisoformat(manifest["created_utc"]) - checked
    except (ValueError, TypeError, KeyError) as error:
        raise SystemExit("invalid WebKit security check time") from error
    if age < timedelta(minutes=-5) or age > timedelta(days=7):
        raise SystemExit("WebKit security evidence was stale or from the future at packaging")
    advisories = security.get("advisories", [])
    if not advisories or any(item.get("affected") is not False for item in advisories):
        raise SystemExit("WebKit advisory evidence is missing or affected")
    if security.get("public_release_allowed") is not False:
        raise SystemExit("an advisory snapshot cannot grant public-release approval")
    decision_problems = crt_web_release.check_recorded(runtime, correspondence, security)
    if decision_problems:
        raise SystemExit("06-web release decision: " + "; ".join(decision_problems))
    from check_webkit_security import version
    for advisory in advisories:
        try:
            if any(version(recipe["version"]) < version(bound) for bound in advisory["fixed_versions"]):
                raise SystemExit("security evidence contradicts its affected-version bounds")
        except (KeyError, TypeError, ValueError) as error:
            raise SystemExit("invalid advisory fixed-version evidence") from error
    sbom = json.loads((dist / "share/crt/web-sbom.spdx.json").read_text())
    if sbom.get("spdxVersion") != "SPDX-2.3" or not sbom.get("packages"):
        raise SystemExit("06-web is missing its SPDX 2.3 dependency composition")
    for name in ("gperf", "icupkg", "genrb", "pkgdata", "python", "perl", "ruby"):
        if (dist / "bin" / (name + suffix)).exists():
            raise SystemExit(f"build-host tool leaked into target SDK: {name}")
    if manifest["target"] == {"os": "linux", "arch": "aarch64"}:
        if runtime.get("build_host") != manifest["target"]:
            evidence_path = runtime.get("cross_build_evidence")
            if evidence_path != "share/crt/web-cross-build.json":
                raise SystemExit("Linux/aarch64 06-web requires x86_64-host cross-build evidence")
            evidence = json.loads((dist / evidence_path).read_text())
            if (evidence.get("passed") is not True or
                    evidence.get("build_host") != {"os": "linux", "arch": "x86_64"} or
                    evidence.get("target") != {"os": "linux", "arch": "aarch64"}):
                raise SystemExit("Linux/aarch64 host/target split evidence is invalid")
            if set(evidence.get("host_generators", {})) != {"gperf", "perl", "python", "ruby", "genrb", "icupkg", "pkgdata"}:
                raise SystemExit("Linux/aarch64 cross-build evidence is missing a host generator")
            if set(evidence.get("target_artifacts", {})) != {"icu", "libc++", "JavaScriptCore", "WebCore", "WebKit"}:
                raise SystemExit("Linux/aarch64 cross-build evidence is missing a target artifact")
            for collection, expected in (("host_generators", "x86_64"),
                                         ("target_artifacts", "aarch64")):
                for name, record in evidence[collection].items():
                    if record.get("machines") != [expected] or not re.fullmatch(r"[0-9a-f]{64}", record.get("sha256", "")):
                        raise SystemExit(f"invalid cross-build architecture/hash: {collection}/{name}")
            fontconfig = evidence.get("fontconfig_generator", {})
            if (fontconfig.get("path") != evidence["host_generators"]["gperf"].get("path") or
                    not re.fullmatch(r"[0-9a-f]{64}", fontconfig.get("makefile_sha256", ""))):
                raise SystemExit("fontconfig generator is not bound to the build-host gperf")
        elif "cross_build_evidence" in runtime:
            raise SystemExit("native Linux/aarch64 06-web cannot carry cross-build evidence")
        from crt_elf import archive_machine_ids, machine_id
        for file in dist.rglob("*"):
            if file.is_file() and not file.is_symlink():
                if machine_id(file) not in (None, 183):
                    raise SystemExit(f"foreign ELF in Linux/aarch64 SDK: {file}")
                if file.suffix == ".a" and archive_machine_ids(file) != {183}:
                    raise SystemExit(f"foreign archive member in Linux/aarch64 SDK: {file}")
    if manifest["target"]["os"] == "windows":
        from crt_pe import exported_symbols
        owned = set((dist / "share/crt/crtmedia_public_symbols.txt").read_text().split())
        exported = set(exported_symbols(dist / "bin/libcrtmedia.dll"))
        if exported != owned:
            raise SystemExit(f"crtmedia DLL export boundary: extra={sorted(exported - owned)}, missing={sorted(owned - exported)}")
    elif manifest["target"]["os"] == "linux":
        for name in ("libWebKit.so", "libcrtmedia.so", "libva.so.2", "libva-drm.so.2"):
            require(dist / "libexec/crtweb/lib" / name)
        for name in ("libva.so.2", "libva-drm.so.2"):
            if (dist / "lib" / name).exists():
                raise SystemExit("browser VA stubs must not replace the SDK hardware media backend")
        for name in ("libc++", "libc++abi", "libunwind"):
            plain = dist / "lib" / (name + ".so")
            soname = dist / "lib" / (name + ".so.1")
            require(plain)
            require(soname)
            if not plain.samefile(soname):
                raise SystemExit(f"duplicate C++ runtime images: {plain.name}/{soname.name}")
    elif manifest["target"]["os"] == "macos":
        for name in ("libWebKit.dylib", "libcrtmedia.dylib"):
            require(dist / "libexec/crtweb/lib" / name)
        for name in ("libc++", "libc++abi"):
            plain = dist / "lib" / (name + ".dylib")
            versioned = dist / "lib" / (name + ".1.dylib")
            require(plain)
            require(versioned)
            if not plain.samefile(versioned):
                raise SystemExit(f"duplicate C++ runtime images: {plain.name}/{versioned.name}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dist", required=True, type=Path)
    parser.add_argument("--stage", required=True)
    parser.add_argument("--profile", choices=("dev", "full"), help="require the selected SDK packaging profile")
    args = parser.parse_args()
    dist = args.dist.resolve()

    for relative in ("manifest.json", "VERSION", "LICENSE.md", "crt-toolchain.cmake"):
        require(dist / relative)
    for name in DIST_WRAPPER_TOOLS:
        require(dist / "tools" / name)
    manifest = validate_manifest_schema(
        json.loads((dist / "manifest.json").read_text(encoding="utf-8")),
        args.stage)
    if manifest["target"]["os"] == "windows":
        # Narrow strings are UTF-8 on Windows (docs/design/windows_narrow_strings.md): the wrappers embed this file.
        utf8_manifest = dist / "share/crt/windows/utf8.manifest"
        require(utf8_manifest)
        text = utf8_manifest.read_text(encoding="utf-8")
        if "<activeCodePage" not in text or ">UTF-8</activeCodePage>" not in text:
            raise SystemExit("share/crt/windows/utf8.manifest must set activeCodePage to UTF-8")
    has_dev = (dist / crt_dev_profile.SIDECAR).exists()
    has_full = (dist / crt_full_profile.SIDECAR).exists()
    if has_dev and has_full:
        raise SystemExit("distribution must not have both Development and Full SDK profiles")
    if args.profile == "dev" or has_dev:
        problems = crt_dev_profile.check(dist, manifest)
        if problems:
            raise SystemExit("Development SDK: " + "; ".join(problems))
    if args.profile == "full" or has_full:
        problems = crt_full_profile.check(dist, manifest)
        if problems:
            raise SystemExit("Full SDK: " + "; ".join(problems))
    validate_external_prerequisites(manifest)
    redistributed = validate_redistributed_dependencies(dist, manifest)
    validate_runtime_components(args.stage, redistributed)
    validate_source_offer(dist, args.stage, redistributed)
    validate_relink_kit(dist, manifest, redistributed)
    validate_macos_bindings(dist, manifest)
    porting = manifest.get("optional_tools", {}).get("porting", {})
    if porting.get("included") is not True or porting.get("python", {}).get("required") is not True:
        raise SystemExit("manifest does not describe the optional packaged porting tools")
    shell = manifest.get("shell_environment", {})
    if manifest.get("target", {}).get("os") == "windows":
        if (shell.get("provider") != "crt-mksh-toybox" or
                shell.get("external_posix_shell_required") is not False or
                shell.get("crt_shell_default") is not True):
            raise SystemExit("Windows manifest does not declare the CRT-owned shell environment")
    elif (shell.get("provider") != "host-posix-shell" or
          shell.get("external_posix_shell_required") is not True or
          shell.get("crt_shell_default") is not False):
        raise SystemExit("Linux/macOS manifest does not declare the host-shell policy")
    for name in DIST_PORTING_TOOLS:
        require(dist / "tools" / name)
    for directory in DIST_PORTING_DIRS:
        target = dist / "porting" / directory
        require(target)
        if not any(target.iterdir()):
            raise SystemExit(f"porting/{directory} was packaged empty")
    for relative in (
            "porting/README.md",
            "porting/recipes/zlib.json", "porting/recipes/make.json",
            "porting/tests/zlib_roundtrip.c"):
        require(dist / relative)
    if args.stage in ("01-c", "02-cxx"):
        recipe_path = dist / "stages" / "recipes" / recipe_filename_for_stage(args.stage)
        require(recipe_path)
        recipe = json.loads(recipe_path.read_text(encoding="utf-8"))
        try:
            validate_recipe(recipe)
        except ValueError as exc:
            raise SystemExit(f"{args.stage} contains an invalid successor recipe: {exc}") from exc
        if (recipe["input_stage"] != args.stage or
                recipe["target"]["os"] != manifest.get("target", {}).get("os")):
            raise SystemExit(f"{args.stage} contains a successor recipe for the wrong stage or OS")
    make_recipe = json.loads((dist / "porting" / "recipes" / "make.json").read_text(encoding="utf-8"))
    make_source = make_recipe.get("source", {})
    # A real sha256 pin is preferred, but porting/recipes/make.json's own
    # notes document a genuine exception: its source is a Gitiles
    # `+archive` tarball, and Gitiles does not produce byte-stable gzip
    # output for the same commit across separate downloads (confirmed for
    # real, 2026-09-09 -- pinning a sha256 here broke the very next fresh
    # fetch with a real mismatch, same extracted content, different
    # archive bytes). The commit hash already embedded in the pinned
    # `.../+archive/<40-hex-chars>.tar.gz` URL is this recipe's own
    # equivalent integrity anchor -- the content is cryptographically tied
    # to that immutable git commit regardless of the archive container's
    # own byte instability -- so accept either form here rather than
    # forcing a checksum this one source genuinely cannot supply.
    commit_pinned_url = re.search(r"/[0-9a-f]{40}\.tar\.gz(?:\?|$)", make_source.get("url", ""))
    if not make_source.get("sha256") and not commit_pinned_url:
        raise SystemExit("packaged make recipe pins neither its source archive SHA-256 nor a commit-locked URL")
    bundled = sorted(path for path in dist.rglob("*") if path.is_file() and path.name.lower() in BANNED_TOOLS)
    if bundled:
        raise SystemExit("compiler/linker executable was bundled: " + ", ".join(map(str, bundled)))
    if manifest.get("target", {}).get("os") == "linux":
        validate_elf_runtime_paths(dist)
    validate_text_paths(dist)
    validate_binary_dependencies(dist, manifest)

    require(dist / "include" / "stdio.h")
    require(dist / "system" / "bin")
    # An extracted SDK is also the Windows CRT_ROOTFS.  Both general POSIX
    # temporary-file users (/tmp) and crt_mksh heredocs (/data/local) need
    # their writable namespace present before any configure script runs.
    for relative in ("tmp", "data/local", "data/local/tmp"):
        require(dist / relative)
    if not any((dist / "system" / "bin").glob("make*")):
        raise SystemExit("C stage does not contain make")
    if not any((dist / "lib").glob("libc.a")):
        raise SystemExit("C stage does not contain the static libc archive")
    suffix = ".exe" if manifest.get("target", {}).get("os") == "windows" else ""
    for tool in ("mksh", "sh", "make", "awk", "toybox"):
        require(dist / "system" / "bin" / f"{tool}{suffix}")
        if suffix:
            require(dist / "system" / "bin" / tool)
    for applet in ("printf", "sed", "uname"):
        require(dist / "system" / "bin" / f"{applet}{suffix}")
        if suffix:
            require(dist / "system" / "bin" / applet)

    if args.stage >= "02-cxx":
        require(dist / "include" / "c++" / "v1")
        if not any((dist / "lib").glob("libc++*")):
            raise SystemExit("C++ stage does not contain libc++")
    if args.stage >= "03-gfx-simple":
        require(dist / "include" / "crtgfx" / "window.h")
        require(dist / "examples" / "README.md")
        require(dist / "examples" / "gfx-simple" / "main.c")
        require(dist / "examples" / "gfx-simple" / "CMakeLists.txt")
        require(dist / "examples" / "bin" / f"crtgfx_window_demo{suffix}")
        if manifest.get("target", {}).get("os") == "linux":
            if "xkbcommon" not in redistributed:
                raise SystemExit("Linux Simple Graphics does not declare its xkbcommon port")
            for relative in (
                    "include/xkbcommon/xkbcommon.h",
                    "lib/libxkbcommon.a",
                    "share/licenses/xkbcommon/LICENSE",
                    "share/crt/dependencies/xkbcommon/recipe.json"):
                require(dist / relative)
    if args.stage == "03-gfx-simple":
        if (dist / "include" / "crtgfx" / "gpu.h").exists() or (dist / "include" / "crtgfx" / "skia.h").exists():
            raise SystemExit("Simple Graphics unexpectedly exposes GPU/Skia headers")
        advanced_libraries = [
            path for directory in (dist / "lib", dist / "bin", dist / "examples") if directory.is_dir()
            for path in directory.rglob("*") if path.is_file()
            if "crtgfx_gpu" in path.name.lower() or "crtgfx_skia" in path.name.lower() or
               "gfx-gpu" in path.as_posix().lower() or "gfx-skia" in path.as_posix().lower()
        ]
        if advanced_libraries:
            raise SystemExit("Simple Graphics contains advanced libraries: " +
                             ", ".join(map(str, advanced_libraries)))
    if args.stage >= "04-gfx-media":
        require(dist / "include" / "crtgfx" / "gpu.h")
        require(dist / "include" / "crtmedia")
        require(dist / "examples" / "gfx-gpu" / "main.c")
        require(dist / "examples" / "gfx-gpu" / "CMakeLists.txt")
        require(dist / "examples" / "bin" / f"crtgfx_gpu_window_demo{suffix}")
        if (dist / "include" / "crtgfx" / "skia.h").exists():
            require(dist / "examples" / "gfx-skia" / "main.cc")
            require(dist / "examples" / "gfx-skia" / "CMakeLists.txt")
            require(dist / "examples" / "gfx-skia" / "skia_reference_scene.h")
            require(dist / "examples" / "bin" / f"crtgfx_skia_gpu_window_demo{suffix}")
        if manifest.get("built_from", {}).get("stage") == "03-gfx-simple":
            # The isolated transition is deliberately option-ON, unlike the
            # ordinary cumulative packaging target that shares this stage
            # label and remains default-OFF for Skia/FFmpeg.
            for name in ("freetype", "ffmpeg", "skia", "curl", "mbedtls", "zlib"):
                if name not in redistributed:
                    raise SystemExit(
                        f"isolated 04-gfx-media does not declare its {name} dependency")
            for relative in (
                    "include/freetype2",
                    "include/libavformat/avformat.h",
                    "include/libavcodec/avcodec.h",
                    "include/libswresample/swresample.h",
                    "include/libavutil/avutil.h",
                    "include/include/core/SkSurface.h",
                    "include/modules/skcms/skcms.h",
                    "include/modules/skcms/src/skcms_public.h",
                    "lib/libfreetype.a",
                    "lib/libavformat.a", "lib/libavcodec.a",
                    "lib/libswresample.a", "lib/libavutil.a",
                    "lib/libskia.a",
                    "include/crtgfx/skia.h",
                    # Networking & Streaming Tranche 6: crtmedia's HTTP(S)
                    # transport chain and its public TLS-policy header.
                    "include/curl/curl.h", "include/mbedtls/ssl.h",
                    "include/crtmedia/tls.h",
                    "lib/libcurl.a", "lib/libmbedtls.a",
                    "lib/libmbedx509.a", "lib/libmbedcrypto.a", "lib/libz.a"):
                require(dist / relative)
            # FFmpeg is present here, so the playback example that needs it
            # must ship too (source, clip, standalone project, prebuilt
            # binary). The default-OFF cumulative 04-gfx-media has no FFmpeg
            # and no media-player, so this is confined to the isolated stage.
            for relative in ("CMakeLists.txt", "main.c", "test_video.mp4"):
                require(dist / "examples" / "media-player" / relative)
            require(dist / "examples" / "bin" / f"crtmedia_player_demo{suffix}")
            # The installed HTTP(S) streaming consumer (source + project).
            for relative in ("CMakeLists.txt", "main.c"):
                require(dist / "examples" / "media-stream" / relative)
            require_any(dist / "lib", ("libcrtgfx_gpu.a",), "static crtgfx_gpu")
            require_any(dist / "lib", ("libcrtgfx_skia.a",), "static crtgfx_skia")
            require_any(dist / "lib", ("libcrtmedia.a",), "static crtmedia")
            require_any(dist / "lib", ("*crtgfx_gpu*dll*", "libcrtgfx_gpu.so*",
                                        "libcrtgfx_gpu.dylib"), "shared crtgfx_gpu")
            require_any(dist / "lib", ("*crtgfx_skia*dll*", "libcrtgfx_skia.so*",
                                        "libcrtgfx_skia.dylib"), "shared crtgfx_skia")
            require_any(dist / "lib", ("*crtmedia*dll*", "libcrtmedia.so*",
                                        "libcrtmedia.dylib"), "shared crtmedia")
    if args.stage >= "04-gfx-media":
        validate_optional_payload_closure(dist, redistributed, manifest["target"]["os"])
    if args.stage >= "05-ui":
        validate_ui_stage(dist, manifest, redistributed, suffix)
    if args.stage == "06-web":
        validate_web_stage(dist, manifest, redistributed, suffix)
        from crt_web_exports import audit_exports
        result = audit_exports(dist, manifest["target"]["os"])
        if not result["passed"]:
            raise SystemExit("Web SDK export/private-dependency boundary failed: " + json.dumps(result))
    print(f"CRT distribution verified: {dist}")


if __name__ == "__main__":
    main()

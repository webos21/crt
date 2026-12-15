#!/usr/bin/env python3
"""Every private project header a stage-source asset's sources #include must be
bundled in that asset.

tools/create_stage_source.py lists, per stage and OS, exactly which repository
files go into the pinned source asset a packaged SDK builds the next stage from.
Nothing else from the checkout is available there.  When a source gains a new
private ``#include "..."`` and this list is not extended, the mistake stays
invisible until an isolated stage build (hours long) reaches that compile --
which is how ``gpu_test_control.h``, ``gpu_win32_test.h`` and
``codec_test_control.h`` went missing from ``04-gfx-media`` for several days.

This is a static, textual include-closure check.  It cannot see preprocessor
conditions, so a header that is only included under, say, ``#if
defined(CRT_TARGET_OS_LINUX)`` is a false positive for the other OSes and is
listed in CONDITIONAL_ON_OTHER_OSES below with the reason.
"""

import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import create_stage_source as stage_source

ROOT = Path(__file__).resolve().parents[1]
BACKSLASH = chr(92)

#: Directories quoted includes may resolve against, besides the including file's.
INCLUDE_DIRS = tuple(ROOT / path for path in (
    "libcrtgfx/src", "libcrtgfx/include", "libcrtmedia/src", "libcrtmedia/include",
    "libc/include", "libcrtgfx/tests", "libcrtmedia/tests", "libcrtui/include"))

#: (stage, os) -> {header: reason} for includes guarded so the OS never compiles them.
CONDITIONAL_ON_OTHER_OSES = {
    ("04-gfx-media", "windows"): {
        "libcrtgfx/src/arch/linux/gpu_vulkan_test.h":
            "tests/gpu_test.c includes it under CRT_TARGET_OS_LINUX && CRTGFX_HAVE_VULKAN"},
    ("04-gfx-media", "macos"): {
        "libcrtgfx/src/arch/linux/gpu_vulkan_test.h":
            "tests/gpu_test.c includes it under CRT_TARGET_OS_LINUX && CRTGFX_HAVE_VULKAN"},
}

#: stage -> repository prefixes whose headers the *predecessor SDK* installs, so the
#: stage asset must not (and need not) bundle them. 05-ui compiles against the
#: installed 04-gfx-media SDK's include/crtgfx and include/crtmedia (stage 04
#: installs both trees with install(DIRECTORY ...); the test below checks that).
PREDECESSOR_SDK_HEADERS = {
    "05-ui": ("libcrtgfx/include/", "libcrtmedia/include/"),
    "06-web": ("libcrtgfx/include/", "libcrtmedia/include/", "libcrtui/include/"),
}

QUOTED_INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)
SOURCE_SUFFIXES = (".c", ".cc", ".cpp", ".h", ".m")


def relative(path: Path) -> str:
    return str(path.relative_to(ROOT)).replace(BACKSLASH, "/")


def expand(paths) -> set:
    files = set()
    for entry in paths:
        target = ROOT / entry
        if target.is_dir():
            files.update(f.resolve() for f in target.rglob("*") if f.is_file())
        elif target.is_file():
            files.add(target.resolve())
    return files


def unbundled_project_headers(stage: str, target_os: str) -> dict:
    """{header: including file} for project headers reached but not bundled."""
    spec = stage_source.STAGES[stage]
    bundled = expand(list(spec["project_paths"]) +
                     list(spec.get("project_paths_by_os", {}).get(target_os, ())))
    missing: dict = {}
    seen: set = set()
    pending = [f for f in bundled if f.suffix in SOURCE_SUFFIXES]
    while pending:
        current = pending.pop()
        if current in seen:
            continue
        seen.add(current)
        text = current.read_text(encoding="utf-8", errors="replace")
        for name in QUOTED_INCLUDE.findall(text):
            candidates = [current.parent / name] + [d / name for d in INCLUDE_DIRS]
            found = next((c.resolve() for c in candidates if c.is_file()), None)
            if found is None:
                continue  # system or third-party header
            try:
                found.relative_to(ROOT)
            except ValueError:
                continue
            if "third_party" in found.relative_to(ROOT).parts:
                continue
            if relative(found).startswith(PREDECESSOR_SDK_HEADERS.get(stage, ())):
                continue
            if found in bundled:
                if found not in seen:
                    pending.append(found)
                continue
            missing.setdefault(relative(found), relative(current))
    return missing


class StageSourceClosure(unittest.TestCase):
    def test_06_bundles_linux_shared_loader_preflight_sources(self):
        spec = stage_source.STAGES["06-web"]
        bundled = expand(stage_source.required_project_paths(spec, "linux"))
        for source in (ROOT / "libstdc++/tests").glob("shared_loader_*.cc"):
            with self.subTest(source=source.name):
                self.assertIn(source.resolve(), bundled)

    def test_02_bundles_all_imported_runtime_smoke_sources(self):
        spec = stage_source.STAGES["02-cxx"]
        for target_os in ("linux", "macos", "windows"):
            bundled = expand(stage_source.required_project_paths(spec, target_os))
            for source in (ROOT / "libstdc++/tests").glob("imported_libcxx*.cc"):
                with self.subTest(os=target_os, source=source.name):
                    self.assertIn(source.resolve(), bundled)

    def test_04_shared_skia_target_sources_are_bundled(self):
        text = (ROOT / "libcrtgfx/cmake/crtgfx_skia_targets.cmake").read_text(encoding="utf-8")
        names = re.findall(r'\$\{CRTGFX_ROOT\}/(src/[\w./]+\.(?:cc|c))"', text)
        self.assertGreaterEqual(len(names), 3)
        for target_os in ("linux", "macos", "windows"):
            bundled = expand(stage_source.required_project_paths(stage_source.STAGES["04-gfx-media"], target_os))
            for name in names:
                if "/arch/" in name and f"/arch/{target_os}/" not in name:
                    continue
                self.assertIn((ROOT / "libcrtgfx" / name).resolve(), bundled, (target_os, name))

    def test_every_stage_bundles_the_private_headers_its_sources_include(self):
        for stage in sorted(stage_source.STAGES):
            spec = stage_source.STAGES[stage]
            systems = set(spec.get("project_paths_by_os", {})) or {"windows", "linux", "macos"}
            for target_os in sorted(systems):
                allowed = CONDITIONAL_ON_OTHER_OSES.get((stage, target_os), {})
                missing = {header: includer for header, includer
                           in unbundled_project_headers(stage, target_os).items()
                           if header not in allowed}
                with self.subTest(stage=stage, os=target_os):
                    self.assertEqual(
                        missing, {},
                        f"{stage} ({target_os}) source asset lacks project headers "
                        "its bundled sources include; add them to "
                        "tools/create_stage_source.py")

    def test_every_stage_bundles_the_python_modules_verify_dist_imports(self):
        # An isolated stage runs its own verify_dist.py at the very end, after hours of building. When
        # verify_dist.py (or a tool it imports) gained `import crt_web_release` and the asset did not
        # carry it, the stage failed there with ModuleNotFoundError on every host.
        tools = ROOT / "tools"
        # Module-level imports only: function-level ones (06-web-only paths) are loaded lazily.
        import_line = re.compile(r"^(?:import|from)\s+([A-Za-z_][\w]*)", re.M)
        closure, pending = set(), ["verify_dist"]
        while pending:
            name = pending.pop()
            if name in closure or not (tools / (name + ".py")).is_file():
                continue
            closure.add(name)
            pending.extend(import_line.findall((tools / (name + ".py")).read_text(encoding="utf-8")))
        self.assertIn("crt_web_release", closure)
        for stage in sorted(stage_source.STAGES):
            spec = stage_source.STAGES[stage]
            for target_os in ("windows", "linux", "macos"):
                bundled = {relative(path) for path in expand(
                    stage_source.required_project_paths(spec, target_os)) if path.suffix == ".py"}
                missing = sorted(name for name in closure if "tools/" + name + ".py" not in bundled)
                with self.subTest(stage=stage, os=target_os):
                    self.assertEqual(missing, [], f"{stage} ({target_os}) asset lacks tool modules verify_dist.py imports")

    def test_predecessor_sdk_headers_are_really_installed_by_the_predecessor_stage(self):
        # 05-ui relies on the 04-gfx-media SDK for crtgfx/crtmedia headers. If that
        # stage ever stopped installing them, the isolated 05-ui build would only
        # find out hours later.
        text = (ROOT / "distribution/stages/04-gfx-media/CMakeLists.txt").read_text(encoding="utf-8")
        text += (ROOT / "distribution/stages/05-ui/CMakeLists.txt").read_text(encoding="utf-8")
        for stage, prefixes in PREDECESSOR_SDK_HEADERS.items():
            for prefix in prefixes:
                directory = prefix.rstrip("/")
                root_variable = {"libcrtgfx": "CRTGFX_ROOT", "libcrtmedia": "CRTMEDIA_ROOT", "libcrtui": "CRTUI_ROOT"}[
                    directory.split("/")[0]]
                with self.subTest(stage=stage, prefix=prefix):
                    self.assertRegex(
                        text,
                        r'install\(DIRECTORY "\$\{' + root_variable + r'\}/include/" DESTINATION include(?: PATTERN "\.gitkeep" EXCLUDE)?\)')

    def test_05_ui_bundles_every_source_the_shared_crtui_list_names(self):
        # libcrtui/cmake/crtui_sources.cmake is the one list both the in-tree
        # build and the isolated 05-ui stage compile from. Every file it names
        # must exist and ride in the 05-ui asset, or the isolated build only
        # finds out after fetching LVGL.
        text = (ROOT / "libcrtui/cmake/crtui_sources.cmake").read_text(encoding="utf-8")
        names = re.findall(r"^\s+(src/[\w./]+)\s*$", text, re.M)
        self.assertGreaterEqual(len(names), 5, names)
        spec = stage_source.STAGES["05-ui"]
        for target_os in ("windows", "linux", "macos"):
            bundled = expand(stage_source.required_project_paths(spec, target_os))
            for name in names:
                with self.subTest(os=target_os, source=name):
                    path = (ROOT / "libcrtui" / name).resolve()
                    self.assertTrue(path.is_file(), name)
                    self.assertIn(path, bundled, name)

    def test_the_headers_that_once_went_missing_are_bundled(self):
        for header in ("libcrtgfx/src/gpu_test_control.h",
                       "libcrtmedia/src/codec_test_control.h"):
            for target_os in ("windows", "linux", "macos"):
                spec = stage_source.STAGES["04-gfx-media"]
                bundled = expand(list(spec["project_paths"]) +
                                 list(spec["project_paths_by_os"][target_os]))
                self.assertIn((ROOT / header).resolve(), bundled, (header, target_os))
        windows = expand(stage_source.STAGES["04-gfx-media"]["project_paths_by_os"]["windows"])
        self.assertIn((ROOT / "libcrtgfx/src/arch/windows/gpu_win32_test.h").resolve(), windows)
        linux = expand(stage_source.STAGES["04-gfx-media"]["project_paths_by_os"]["linux"])
        self.assertIn((ROOT / "libcrtgfx/src/arch/linux/gpu_vulkan_test.h").resolve(), linux)

    def test_the_stage_links_every_macos_framework_the_in_tree_build_does(self):
        # The isolated 04-gfx-media project keeps its own copy of the macOS
        # framework list.  CoreFoundation was added only to libcrtmedia's copy,
        # so the release tag could not link libcrtmedia.dylib on macOS.
        def frameworks(relative_path: str) -> set:
            text = (ROOT / relative_path).read_text(encoding="utf-8")
            block = re.search(r"set\(CRTMEDIA_MACOS_FRAMEWORKS\b(.*?)\)", text, re.S)
            self.assertIsNotNone(block, relative_path)
            return set(re.findall(r'"-framework (\w+)"', block.group(1)))

        in_tree = frameworks("libcrtmedia/CMakeLists.txt")
        stage = frameworks("distribution/stages/04-gfx-media/CMakeLists.txt")
        self.assertIn("CoreFoundation", in_tree)
        self.assertEqual(in_tree - stage, set(),
                         "distribution/stages/04-gfx-media/CMakeLists.txt is missing "
                         "macOS frameworks that libcrtmedia/CMakeLists.txt links")

    def test_the_stage_links_every_linux_vaapi_lib_the_in_tree_build_does(self):
        # The identical "stage project keeps its own copy" gap as the macOS
        # framework test above, found the same way (2026-09-22): the isolated
        # 04-gfx-media project's own crtmedia_player_demo failed to link with
        # undefined vaInitialize/vaCreateContext/... once porting/recipes/
        # ffmpeg.json started enabling --enable-vaapi unconditionally on
        # Linux, because libva/libva-drm were only wired into libcrtmedia's
        # own CMakeLists.txt, not this stage's own copy.
        def vaapi_libs(relative_path: str) -> set:
            text = (ROOT / relative_path).read_text(encoding="utf-8")
            return set(re.findall(r"find_library\(CRTMEDIA_LINUX_VAAPI(?:_DRM)?_LIB\s+([\w-]+)", text))

        in_tree = vaapi_libs("libcrtmedia/CMakeLists.txt")
        stage = vaapi_libs("distribution/stages/04-gfx-media/CMakeLists.txt")
        self.assertEqual(in_tree, {"va", "va-drm"})
        self.assertEqual(in_tree - stage, set(),
                         "distribution/stages/04-gfx-media/CMakeLists.txt is missing "
                         "Linux VA-API libraries that libcrtmedia/CMakeLists.txt links")

    def test_the_allowlist_only_names_headers_that_really_are_unbundled(self):
        # A stale allowlist entry would hide a future genuine miss.
        for (stage, target_os), allowed in CONDITIONAL_ON_OTHER_OSES.items():
            missing = unbundled_project_headers(stage, target_os)
            for header in allowed:
                with self.subTest(stage=stage, os=target_os, header=header):
                    self.assertIn(header, missing)


if __name__ == "__main__":
    unittest.main()

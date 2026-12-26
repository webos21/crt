#!/usr/bin/env python3
"""Create a reproducible CRT source-stage asset and its pinned recipe."""

import argparse
import hashlib
import io
import json
import lzma
import stat
import subprocess
import tarfile
from pathlib import Path, PurePosixPath

from crt_stage_recipe import STAGE_SUCCESSORS, validate_recipe
from crt_libcxx_sources import canonical_runtime_sources


STAGE_VALIDATION_PROJECT_PATHS = (
    "tools/create_dist.py",
    "tools/create_rootfs.py",
    "tools/verify_dist.py",
    "tools/crt_stage_recipe.py",
    "tools/crt_dist_prerequisites.py",
    "tools/crt_elf.py",
    "tools/crt_text_relocate.py",
    "tools/crt_pe.py",
    "tools/crt_macho.py",
    "tools/crt_binary_dependencies.py",
    "tools/crt_dev_profile.py",
    "tools/crt_full_profile.py",
    "tools/crt_file_ops.py",
    # create_dist.py imports it; the registry is read only for the stage that introduces a component.
    "tools/crt_runtime_notices.py",
    "third_party/crt-runtime/components.json",
    # The LGPL source offer (stages that ship FFmpeg) and its release-time values.
    "tools/crt_source_offer.py",
    # Relink kit of the shared libcrtmedia (FFmpeg is LGPL); written by the 04-gfx-media stage, checked by verify_dist.
    "tools/crt_relink_kit.py",
    "tools/crt_web_release.py",
    "tools/audit_macos_bindings.py",
    "third_party/crt-runtime/release.json",
    "third_party/crt-runtime/SOURCE-OFFER.template.md",
)


STAGES = {
    "02-cxx": {
        "input_stage": "01-c",
        "entrypoint": "tools/build_stage_02_cxx.py",
        "project_paths": (
            "LICENSE.md",
            "tools/build_stage_02_cxx.py",
            "tools/crt-libcxx-build.py",
            "tools/crt_libcxx_sources.py",
            "tools/install_libcxx_runtimes.py",
            "tools/test_libcxx_runtime.py",
            "tools/test_crt_cxx_shared_loader.py",
            "libstdc++/tests/shared_loader_import_test.cc",
            "libstdc++/tests/shared_loader_tls.cc",
            "libstdc++/tests/shared_loader_unresolved.cc",
            # verify_dist.py imports DIST_PORTING_TOOLS/DIST_PORTING_DIRS/
            # DIST_WRAPPER_TOOLS from create_dist.py (added the same day as
            # this stage-source packaging itself, e400ad9 "chained sdk") --
            # a real, confirmed bug (2026-09-09) when this list didn't also
            # carry create_dist.py: the packaged 02-cxx stage's own
            # standalone verify_dist.py run failed outright with
            # "ModuleNotFoundError: No module named 'create_dist'", since
            # nothing else in a real end-user SDK (no full repo checkout)
            # would ever put create_dist.py next to it on sys.path.
            # create_dist.py itself imports TOYBOX_APPLETS from
            # create_rootfs.py, one more transitive hop -- confirmed by
            # actually reading create_dist.py's own imports rather than
            # fixing this one file at a time and hitting the next
            # ModuleNotFoundError on the next run.
            *STAGE_VALIDATION_PROJECT_PATHS,
            "tools/crt-cc",
            "tools/crt-c++",
            "tools/crt-cc.cmd",
            "tools/crt-c++.cmd",
            "tools/crt-windows-utf8.manifest",
            "libstdc++/third_party",
            "libstdc++/tests/imported_libcxx_test.cc",
            "libstdc++/tests/imported_libcxx_string_sdk.cc",
            "libstdc++/tests/imported_libcxx_string_abi_test.cc",
            "libstdc++/tests/imported_libcxx_iostream_test.cc",
            "libstdc++/tests/imported_libcxx_eh_registers_test.cc",
        ),
        "source_paths": ("libcxx", "libcxxabi", "libunwind", "cmake", "runtimes", "libc"),
    },
    "03-gfx-simple": {
        "input_stage": "02-cxx",
        "entrypoint": "tools/build_stage_03_gfx_simple.py",
        "project_paths": (
            "LICENSE.md",
            "distribution/stages/03-gfx-simple/CMakeLists.txt",
            "tools/build_stage_03_gfx_simple.py",
            "tools/build_xkbcommon.py",
            *STAGE_VALIDATION_PROJECT_PATHS,
            "tools/crt-cc",
            "tools/crt-c++",
            "tools/crt-cc.cmd",
            "tools/crt-c++.cmd",
            "tools/crt-windows-utf8.manifest",
            "libcrtgfx/cmake/crtgfx_window_sources.cmake",
            "libcrtgfx/include/crtgfx/window.h",
            "libcrtgfx/src/window.c",
            "libcrtgfx/src/wayland_weston.c",
            "libcrtgfx/src/wayland_weston_internal.h",
            "libcrtgfx/tests/window_smoke_test.c",
            "libcrtgfx/tests/synthetic_event_test.c",
            "libcrtgfx/tools/window_demo.c",
            "examples/README.md",
            "examples/gfx-simple/CMakeLists.txt",
        ),
        "project_paths_by_os": {
            "windows": (
                "libcrtgfx/src/arch/windows/window_win32.c",
                "libcrtgfx/src/arch/windows/window_win32_gpu.h",
                "libcrtgfx/src/arch/windows/window_win32_ime.c",
                "libcrtgfx/src/arch/windows/window_win32_ime.h",
                "libcrtgfx/tests/windows_text_input_test.c",
            ),
            "macos": (
                "libcrtgfx/src/arch/macos/window_cocoa.c",
                "libcrtgfx/src/arch/macos/window_cocoa_ime.c",
                "libcrtgfx/src/arch/macos/window_cocoa_ime.h",
                "libcrtgfx/src/arch/macos/window_cocoa_gpu.h",
                "libcrtgfx/tests/macos_text_input_test.c",
            ),
            "linux": (
                "libcrtgfx/src/arch/linux/window_wayland.c",
                # Optional native-Wayland predecessor bootstrap: the
                # standalone project enables this only with an explicit
                # CRT_STAGE_WAYLAND_PREFIX and target OS library.
                "libcrtgfx/src/arch/linux/window_wayland_native.c",
                # The legacy backend dispatches through this shared interface
                # even when the native Vulkan/Wayland implementation itself
                # is intentionally excluded from the Simple Graphics stage.
                "libcrtgfx/src/arch/linux/window_wayland_native.h",
                "libcrtgfx/third_party/xkbcommon/recipe.json",
                "libcrtgfx/third_party/xkbcommon/generated",
            ),
        },
        "source_paths": (),
        "source_paths_by_os": {"linux": ("xkbcommon/src",)},
    },
    "04-gfx-media": {
        "input_stage": "03-gfx-simple",
        "entrypoint": "tools/build_stage_04_gfx_media.py",
        "project_paths": (
            "LICENSE.md",
            "distribution/stages/04-gfx-media/CMakeLists.txt",
            "tools/build_stage_04_gfx_media.py",
            "tools/build_skia.py",
            "tools/fetch_skia.py",
            "tools/fetch_mingw_w64_headers.py",
            *STAGE_VALIDATION_PROJECT_PATHS,
            # build_skia.py's GN arguments invoke these from --root. They
            # must come from the verified stage asset, not a full checkout.
            "tools/crt-cc",
            "tools/crt-c++",
            "tools/crt-ar",
            "tools/crt-cc.cmd",
            "tools/crt-c++.cmd",
            "tools/crt-windows-utf8.manifest",
            "tools/crt-ar.cmd",
            "tools/crt-native-tool",
            "libcrtgfx/cmake/crtgfx_gpu_sources.cmake",
            "libcrtgfx/cmake/crtgfx_gpu_targets.cmake",
            "libcrtgfx/cmake/crtgfx_skia_targets.cmake",
            "libcrtgfx/include",
            "libcrtgfx/src/gpu.c",
            "libcrtgfx/src/gpu_internal.h",
            # Private test-control surface gpu.c #includes (2026-09-17, the
            # backend-boundary tranche). The 04 stage entry was last updated
            # before it existed, so the first isolated run since then failed
            # with "'gpu_test_control.h' file not found" (2026-09-21).
            "libcrtgfx/src/gpu_test_control.h",
            # All three per-OS window_*_gpu.h/window_wayland_native.h headers
            # below #include this shared internal header (despite its name,
            # it is not Linux/Wayland-specific -- see the matching
            # "03-gfx-simple" entry, which already got this right).
            "libcrtgfx/src/wayland_weston_internal.h",
            "libcrtgfx/src/skia_bridge.cc",
            "libcrtgfx/src/skia_shared.cc",
            "libcrtgfx/tests/gpu_test.c",
            "libcrtgfx/tests/skia_raster_smoke.cc",
            "libcrtgfx/tests/skia_media_lifecycle_test.cc",
            "libcrtgfx/tests/skia_reference_scene.h",
            "libcrtgfx/tools/gpu_window_demo.c",
            "libcrtgfx/tools/skia_gpu_window_demo.cc",
            "libcrtgfx/tools/skia_media_window_demo.cc",
            "libcrtgfx/assets/fonts",
            "libcrtgfx/third_party/skia",
            "libcrtmedia/cmake/crtmedia_targets.cmake",
            "libcrtmedia/cmake/crtmedia_exports.cmake",
            "libcrtmedia/cmake/crtmedia_public_symbols.txt",
            "libcrtmedia/cmake/crtmedia_exports_macos.txt",
            "libcrtmedia/include",
            "libcrtmedia/src/runtime.c",
            "libcrtmedia/src/frame.c",
            "libcrtmedia/src/frame_convert.c",
            "libcrtmedia/src/audio.c",
            "libcrtmedia/src/format.c",
            "libcrtmedia/src/player.c",
            "libcrtmedia/src/gpu_frame.c",
            "libcrtmedia/src/capture.c",
            "libcrtmedia/src/capture_internal.h",
            # Portable MF ring ownership helpers are also tested by frame_test
            # on every host; bundle the private header for all stage assets.
            "libcrtmedia/src/arch/windows/capture_mf_queue.h",
            "libcrtmedia/src/capture_v4l2_test_control.h",
            # capture_avfoundation.c's own private test hook header (Tranche
            # 4A) -- same real gap the comment on the tests list further
            # down explains; found for real by tools/test_stage_source_
            # closure.py itself once capture_avfoundation.c was added.
            "libcrtmedia/src/capture_avfoundation_test_control.h",
            # Networking & Streaming Tranches 1-3 (docs/acceptance/crtmedia_networking_
            # acceptance.md): found missing here for real (2026-09-29,
            # verifying Tranche 3 on macOS) the same way every other
            # networking/encode-capture gap in this registry was found --
            # tools/test_stage_source_closure.py failed on all three hosts
            # because extractor.c/muxer.c now #include "http_avio.h"/
            # "http_upload.h" unconditionally (the header/API surface always
            # compiles; only the .c implementation and actual behavior are
            # gated on CRTMEDIA_ENABLE_CURL -- see cmake/crtmedia_
            # targets.cmake's own comment). transport_queue.c is core, never
            # gated at all (Tranche 1). The three http_*.c implementation
            # files are bundled unconditionally too, matching capture_mf.c/
            # capture_avfoundation.c's own "bundle now, an isolated stage's
            # own CMake decides whether to actually compile it" precedent --
            # no isolated stage passes --enable-curl yet (that wiring is
            # Networking Tranche 6's own job), so these are currently inert
            # there, not yet exercised.
            "libcrtmedia/src/transport_queue.c",
            "libcrtmedia/src/transport_queue.h",
            "libcrtmedia/src/http_avio.c",
            "libcrtmedia/src/http_avio.h",
            "libcrtmedia/src/http_transport.c",
            "libcrtmedia/src/http_transport.h",
            "libcrtmedia/src/http_upload.c",
            "libcrtmedia/src/http_upload.h",
            "libcrtmedia/src/demux.c",
            "libcrtmedia/src/extractor.c",
            "libcrtmedia/src/codec.c",
            "libcrtmedia/src/muxer.c",
            # codec.c's private, non-installed hardware-decode diagnostics
            # header (2026-09-18, hardware-decode Tranche 2).
            "libcrtmedia/src/codec_test_control.h",
            # Windows zero-copy D3D11 texture/array-slice indirection used
            # privately by codec.c and skia_bridge.cc (Tranche 2).
            "libcrtmedia/src/gpu_frame_d3d11.h",
            # Linux zero-copy VA-API export (Tranche 3, 2026-09-24).
            "libcrtmedia/src/gpu_frame_vaapi.c",
            "libcrtmedia/src/gpu_frame_vaapi.h",
            "libcrtmedia/tests/frame_test.c",
            "libcrtmedia/tests/gpu_frame_test.c",
            "libcrtmedia/tests/format_test.c",
            "libcrtmedia/tests/player_test.c",
            "libcrtmedia/tests/audio_sink_test.c",
            "libcrtmedia/tests/capture_conversion_test.c",
            "libcrtmedia/tests/capture_v4l2_test.c",
            "libcrtmedia/tests/demux_decode_test.c",
            "libcrtmedia/tests/zero_copy_test.c",
            # "Encode and capture" roadmap tests (Tranches 1-6): this
            # registry had not been updated since before that roadmap began,
            # so every one of these was silently missing from every isolated
            # stage build -- found for real (2026-09-28) while closing
            # Tranche 6, after confirming capture_mf.c itself (Tranche 5,
            # already committed) was *also* absent from a freshly generated
            # 04-gfx-media source archive. Per-host tests are bundled
            # unconditionally here (not project_paths_by_os), matching
            # capture_v4l2_test.c's own precedent just above: CMake's own
            # per-CRT_TARGET_OS if() blocks decide which ones actually get
            # built, so packaging all of them plainly is correct and simpler
            # than mirroring that same per-OS gate a second time here.
            "libcrtmedia/tests/encode_mux_test.c",
            "libcrtmedia/tests/encode_vaapi_test.c",
            "libcrtmedia/tests/capture_avfoundation_test.c",
            "libcrtmedia/tests/encode_videotoolbox_test.c",
            "libcrtmedia/tests/encode_mf_test.c",
            "libcrtmedia/tests/capture_mf_test.c",
            "libcrtmedia/tests/timing_discontinuity_test.c",
            "libcrtmedia/tests/capture_encode_lifecycle_test.c",
            # Networking & Streaming Tranches 1-3 test files -- same
            # bundle-unconditionally precedent as the block just above.
            "libcrtmedia/tests/transport_queue_test.c",
            "libcrtmedia/tests/http_input_range_test.c",
            "libcrtmedia/tests/http_input_chunked_test.c",
            "libcrtmedia/tests/http_output_test.c",
            "libcrtmedia/tests/http_reconnect_test.c",
            "libcrtmedia/tests/https_test.c",
            "libcrtmedia/tests/http_lifecycle_test.c",
            "libcrtmedia/tests/tls_test_server.c",
            "libcrtmedia/tests/tls_test_server.h",
            "libcrtmedia/tests/test_socket_flags.h",
            "libcrtmedia/tests/http_test_server.c",
            "libcrtmedia/tests/http_test_server.h",
            "libcrtmedia/tests/http_upload_test_server.c",
            "libcrtmedia/tests/http_upload_test_server.h",
            "libcrtmedia/assets/test_tone.wav",
            # examples/media-player: the playback demo (installed as its
            # main.c), its clip, and the standalone example project.
            "libcrtmedia/tools/media_player_demo.c",
            "libcrtmedia/assets/test_video.mp4",
            "porting/recipes/freetype.json",
            "porting/recipes/ffmpeg.json",
            # Networking & Streaming Tranche 6: the curl -> mbedTLS -> zlib
            # chain crtmedia's HTTP(S) transport links. The stage script
            # fingerprints these and records them as dependency provenance;
            # found missing for real by the first isolated run (FileNotFound
            # on curl.json), the same class of registry gap as the earlier
            # capture_mf.c / videotoolbox-shim ones.
            "porting/recipes/curl.json",
            "porting/recipes/mbedtls.json",
            "porting/recipes/zlib.json",
            "porting/recipes/make.json",
            "examples/README.md",
            "examples/gfx-gpu/CMakeLists.txt",
            "examples/gfx-skia/CMakeLists.txt",
            "examples/media-player/CMakeLists.txt",
            "examples/media-stream/CMakeLists.txt",
            "examples/media-stream/main.c",
        ),
        "project_paths_by_os": {
            "windows": (
                "libcrtgfx/src/arch/windows/gpu_win32.c",
                "libcrtgfx/src/arch/windows/skia_shared_d3d12.cc",
                # libcrtgfx/src/gpu.c #includes this directly; missing here
                # produced "file not found" isolated-stage build failures
                # (2026-09-11) -- see the matching "03-gfx-simple" entry,
                # which already got this right.
                "libcrtgfx/src/arch/windows/window_win32_gpu.h",
                # gpu_win32.c's private test hooks (see gpu_test_control.h).
                "libcrtgfx/src/arch/windows/gpu_win32_test.h",
                "libcrtmedia/src/arch/windows/audio_sink_wasapi.c",
                # Encode & Capture Tranche 5/6 (2026-09-28) -- same real gap
                # as the tests list comment above: missing here since the
                # file's own first commit, never caught because no isolated
                # stage build had been run since.
                "libcrtmedia/src/arch/windows/capture_mf.c",
                # The whole shim is required: Skia's D3D include chain uses
                # its forwarding windows.h plus exclusive excpt/malloc/etc.
                "libstdc++/third_party/win32_shim",
            ),
            "macos": (
                "libcrtgfx/src/arch/macos/gpu_metal.c",
                "libcrtgfx/src/arch/macos/skia_shared_metal.cc",
                "libcrtgfx/src/arch/macos/metal_shared_native.cc",
                "libcrtgfx/src/arch/macos/metal_shared_native.h",
                "libcrtgfx/src/arch/macos/metal_share_transport.c",
                # libcrtgfx/src/gpu.c #includes this directly; missing here
                # produced "file not found" isolated-stage build failures
                # (2026-09-11) -- see the matching "03-gfx-simple" entry,
                # which already got this right.
                "libcrtgfx/src/arch/macos/window_cocoa_gpu.h",
                "libcrtmedia/src/arch/macos/audio_sink_coreaudio.c",
                # Encode & Capture Tranche 4A (2026-09-27) -- same real gap
                # as capture_mf.c's own comment in the windows tuple above:
                # missing since the file's own first commit.
                "libcrtmedia/src/arch/macos/capture_avfoundation.c",
                # Encode & Capture Tranche 4B (2026-09-28): porting/recipes/
                # ffmpeg.json's own macOS target_overrides references this
                # shim by its real repo-relative path (@ROOT@-substituted,
                # tools/crt-port-build.py) from a Makefile CFLAGS patch's
                # own `-include $(CRT_FFMPEG_VTENC_SHIM)` -- an isolated
                # stage's own copy of ffmpeg.json needs the same file
                # present at that same path, or its own videotoolboxenc.o
                # build fails with a real "file not found" the same way
                # capture_avfoundation.c's own comment above already
                # documents for a missing arch source file. The generic
                # "porting/recipes/*.json" entries above cover the recipe
                # itself but not this shim, since create_stage_source.py has
                # no mechanism that parses a recipe's own Makefile-patch
                # text for further file references -- found for real
                # (2026-09-28) while replaying Tranche 6 on macOS, the same
                # way capture_mf.c's own gap was found on Windows: neither
                # is caught by tools/test_stage_source_closure.py, which
                # only scans bundled C sources' own #include directives, not
                # a JSON recipe's patch strings.
                "porting/shims/macos/ffmpeg_videotoolboxenc_pthread_dlfcn_compat.h",
                "libstdc++/third_party/libcxx/libc++.unexported.exp",
            ),
            "linux": (
                "libcrtgfx/src/arch/linux/gpu_vulkan.c",
                "libcrtgfx/src/arch/linux/skia_shared_vulkan.cc",
                # libcrtgfx/src/gpu.c #includes this directly; missing here
                # produced "file not found" isolated-stage build failures
                # (2026-09-11) -- see the matching "03-gfx-simple" entry,
                # which already got this right.
                "libcrtgfx/src/arch/linux/window_wayland_native.h",
                # gpu_vulkan.c and tests/gpu_test.c include this (Linux only).
                "libcrtgfx/src/arch/linux/gpu_vulkan_test.h",
                "libcrtmedia/src/arch/linux/audio_sink_linux.c",
                "libcrtmedia/src/arch/linux/capture_v4l2.c",
            ),
        },
        # Skia, FreeType, FFmpeg, and the Windows D3D headers are fetched by
        # pinned live mechanisms in the entrypoint; no large upstream source
        # tree is duplicated into this release asset.
        "source_paths": (),
    },
    "06-web": {
        "input_stage": "05-ui",
        "entrypoint": "tools/build_stage_06_web.py",
        "project_paths": (
            "LICENSE.md", "tools", "libcrtweb", "third_party/crt-runtime",
            "porting/recipes", "porting/tests", "porting/shims",
            "examples/web-browser", "distribution/stages/06-web",
            "libcrtgfx/assets/fonts",
            "libstdc++/tests/shared_loader_import_test.cc",
            "libstdc++/tests/shared_loader_tls.cc",
            "libstdc++/tests/shared_loader_unresolved.cc",
            # Public SDK link interfaces, not predecessor implementation sources.
            "distribution/stages/05-ui/crt_upper_imports.cmake",
            # tools/test_stage_06_web.py validates that the installed media DLL
            # export manifest still matches its public declarations and builds
            # a fixture through the same export-list generator. Keep the source
            # asset self-verifying instead of relying on the repository copy.
            "libcrtmedia/include",
            "libcrtmedia/cmake/crtmedia_exports.cmake",
            "libcrtmedia/cmake/crtmedia_public_symbols.txt",
            "libcrtgfx/src/gpu_test_control.h",
            "libcrtgfx/src/arch/linux/gpu_vulkan_test.h",
            "libcrtgfx/src/arch/windows/gpu_win32_test.h",
        ),
        "source_paths": (),
    },
    "05-ui": {
        "input_stage": "04-gfx-media",
        "entrypoint": "tools/build_stage_05_ui.py",
        "project_paths": (
            "LICENSE.md",
            "distribution/stages/05-ui/CMakeLists.txt",
            "distribution/stages/05-ui/crt_upper_imports.cmake",
            "tools/build_stage_05_ui.py",
            # The pinned LVGL release is fetched live (like Skia in 04); only
            # its recipe and the fetcher travel in the asset.
            "tools/fetch_lvgl.py",
            "tools/fetch_crtui_font.py",
            "libcrtui/third_party/noto-sans-cjk",
            "libcrtui/third_party/lvgl",
            "tools/check_crtui_privacy.py",
            *STAGE_VALIDATION_PROJECT_PATHS,
            # Everything the isolated project compiles. crtgfx/crtmedia
            # headers, Skia and the C runtime come from the installed 04 SDK,
            # not from the asset.
            "tools/namespace_crtui_lvgl.py",
            "libcrtui/cmake",
            "libcrtui/include",
            "libcrtui/src",
            "libcrtui/tests",
            "libcrtui/tools/window_demo.c",
            # media_view_test.cc decodes this clip; the in-tree test reads the
            # same file by repository path.
            "libcrtmedia/assets/test_video.mp4",
            "examples/ui-basic/CMakeLists.txt",
        ),
        "source_paths": (),
    },
}


def required_source_paths(root: Path, spec: dict, target_os: str) -> tuple:
    """Filters spec["source_paths"] down to the ones this target_os actually
    needs -- e.g. libunwind (tools/crt-libcxx-build.py's own libstdc++/
    third_party/libunwind/recipe.json) is deliberately never fetched on
    macOS at all (Darwin's own libSystem unwinder is used instead; see
    that recipe.json's own notes), so requiring "sources/libunwind" to
    exist there is a real, confirmed bug (2026-09-09) -- it can never
    exist on a real macOS build, only ever on Linux/Windows. A source_
    paths entry with no matching libstdc++/third_party/<name>/recipe.json
    (cmake/runtimes/libc -- plain sparse-checkout subtrees of the same
    upstream monorepo, not their own separately-gated component) is
    always required, unchanged from before this function existed."""
    required = []
    candidates = tuple(spec.get("source_paths", ())) + tuple(
        spec.get("source_paths_by_os", {}).get(target_os, ())
    )
    for name in candidates:
        recipe_path = root / "libstdc++" / "third_party" / name / "recipe.json"
        if recipe_path.exists():
            recipe = json.loads(recipe_path.read_text(encoding="utf-8"))
            allowed = recipe.get("target_os")
            if allowed is not None and target_os not in allowed:
                continue
        required.append(name)
    return tuple(required)


def required_project_paths(spec: dict, target_os: str) -> tuple:
    return tuple(spec["project_paths"]) + tuple(
        spec.get("project_paths_by_os", {}).get(target_os, ())
    )


def git(root: Path, *args: str) -> str:
    result = subprocess.run(
        ["git", *args], cwd=root, text=True, capture_output=True, check=True
    )
    return result.stdout.strip()


def add_path(tar: tarfile.TarFile, source: Path, archive: PurePosixPath, overrides=None, modes=None) -> None:
    """Add one tree with stable ordering and metadata."""
    overrides = overrides or {}
    modes = modes or {}
    paths = [source]
    if source.is_dir():
        paths.extend(sorted(
            (path for path in source.rglob("*")
             if not any(part in (".git", ".hg", ".svn", "__pycache__")
                        for part in path.relative_to(source).parts)),
            key=lambda p: p.as_posix(),
        ))
    paths.extend(path for path in overrides if path.is_relative_to(source) and path not in paths)
    paths.sort(key=lambda path: path.as_posix())
    for path in paths:
        relative = path.relative_to(source)
        name = archive if relative == Path(".") else archive / PurePosixPath(relative.as_posix())
        info = tarfile.TarInfo(name.as_posix())
        info.uid = info.gid = 0
        info.uname = info.gname = ""
        info.mtime = 0
        if path.is_symlink():
            raise SystemExit(f"stage source packages do not accept symlinks: {path}")
        if path.is_dir():
            info.type = tarfile.DIRTYPE
            info.mode = 0o755
            tar.addfile(info)
        elif path.is_file() or path in overrides:
            payload = overrides.get(path)
            info.size = len(payload) if payload is not None else path.stat().st_size
            executable = (path.exists() and bool(path.stat().st_mode & stat.S_IXUSR)) or path.suffix in (".sh",)
            info.mode = modes.get(path, 0o755 if executable else 0o644)
            with io.BytesIO(payload) if payload is not None else path.open("rb") as stream:
                tar.addfile(info, stream)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--stage", required=True, choices=sorted(STAGES))
    parser.add_argument("--target-os", required=True, help="linux/windows/macos -- gates which source_paths entries this build actually needs (see required_source_paths())")
    parser.add_argument("--source-root", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--release-tag", required=True)
    parser.add_argument("--download-tag",
                        help="git tag of the GitHub release that serves the assets, when it differs from "
                             "--release-tag (the version in the asset names); defaults to --release-tag")
    parser.add_argument("--repository-url", default="https://github.com/webos21/crt")
    parser.add_argument("--allow-dirty", action="store_true")
    # verify_dist.py requires a packaged 01-c/02-cxx SDK to carry the
    # pinned recipe.json that advances it one stage further (the "cumulative
    # chain" contract: each stage's own dist output can bootstrap the next
    # one with no other input than a downloaded source asset). The *main*
    # CMake-driven pipeline satisfies this via create_dist.py's own
    # --stage-recipe (copying an already-generated <successor>.json
    # straight into that dist output), entirely outside this script -- but
    # the *isolated*, standalone stage-build path (crt-stage-build.py ->
    # tools/build_stage_0N_*.py, meant to run with only a previous stage's
    # packaged SDK and a downloaded asset, no git checkout or CMake at all)
    # has no equivalent, and never did: a real, confirmed bug (2026-09-11),
    # found running the documented end-user upgrade from a real packaged
    # dist/01-c -- verify_dist.py failed outright ("distribution is
    # missing: .../stages/recipes/03-gfx-simple.json") the first time
    # 01-c -> 02-cxx was exercised this way, since build_stage_02_cxx.py's
    # own output never carried it. Fixed by optionally embedding an
    # already-generated successor recipe (produced the identical way the
    # main pipeline already does, via this same script one stage further
    # out) inside *this* stage's own source asset, at stages/recipes/
    # <successor>.json -- the isolated build_stage_0N_*.py entrypoint then
    # only needs to copy it into its own output, no git/CMake required.
    parser.add_argument("--successor-recipe", type=Path, default=None,
        help="path to an already-generated <successor-stage>.json recipe to embed at stages/recipes/<successor-stage>.json inside this stage's own asset")
    args = parser.parse_args()

    root = args.root.resolve()
    source_root = args.source_root.resolve()
    output_dir = args.output_dir.resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    spec = STAGES[args.stage]
    project_paths = required_project_paths(spec, args.target_os)
    source_paths = required_source_paths(root, spec, args.target_os)
    commit = git(root, "rev-parse", "HEAD")
    working_tree_dirty = bool(git(root, "status", "--porcelain"))
    if not args.allow_dirty and working_tree_dirty:
        raise SystemExit("refusing to create a release source asset from a dirty worktree; use --allow-dirty only for local testing")

    missing = [path for path in project_paths if not (root / path).exists()]
    missing += [f"sources/{path}" for path in source_paths if not (source_root / path).exists()]
    if missing:
        raise SystemExit("stage source inputs are missing: " + ", ".join(missing))

    successor_stage = None
    successor_overrides = {}
    if args.successor_recipe is not None:
        successor_stage = STAGE_SUCCESSORS.get(args.stage)
        if successor_stage is None:
            raise SystemExit(f"--successor-recipe given but stage {args.stage!r} has no successor")
        if not args.successor_recipe.is_file():
            raise SystemExit(f"--successor-recipe file not found: {args.successor_recipe}")
        successor = json.loads(args.successor_recipe.read_text(encoding="utf-8"))
        validate_recipe(successor)
        source = successor["source"]
        expected_name = f"crt-{args.release_tag}-{args.target_os}-{successor_stage}-source.tar.xz"
        if (successor["output_stage"] != successor_stage or successor["target"]["os"] != args.target_os
                or source["source_commit"] != commit or source["archive"] != expected_name):
            raise SystemExit("successor recipe does not match the candidate version/OS/stage/source commit")
        successor_asset = args.successor_recipe.parent / source["archive"]
        if (not successor_asset.is_file() or successor_asset.stat().st_size != source["size"]
                or hashlib.sha256(successor_asset.read_bytes()).hexdigest() != source["sha256"]):
            raise SystemExit("successor recipe does not match its actual local source archive")
        if args.stage == "02-cxx" and args.download_tag and args.download_tag != args.release_tag:
            # The 02 archive is common to all architectures. The stage launcher
            # resolves this asset name beside the pinned 02 URL before building.
            source["url"] = source["archive"]
            successor_overrides[args.successor_recipe] = (json.dumps(successor, indent=2) + "\n").encode("utf-8")

    asset_name = f"crt-{args.release_tag}-{args.target_os}-{args.stage}-source.tar.xz"
    asset = output_dir / asset_name
    recipe_path = output_dir / f"{args.stage}.json"
    # A named candidate is immutable. Repetition belongs in a new output
    # directory, where its bytes can be compared without replacing evidence.
    if args.release_tag != "development" and (asset.exists() or recipe_path.exists()):
        raise SystemExit(f"source candidate already exists: {asset} or {recipe_path}")
    overrides, source_modes, source_inputs = {}, {}, None
    if args.stage == "02-cxx":
        canonical, source_inputs = canonical_runtime_sources(root, source_root, args.target_os)
        overrides = {source_root / name: data for name, data in canonical.items()}
        source_modes = {source_root / entry['path']: entry['mode'] for entry in source_inputs['files']}
    metadata = {
        "format": 2,
        "stage": args.stage,
        "input_stage": spec["input_stage"],
        "target": {"os": args.target_os},
        "source_commit": commit,
        "working_tree_dirty": working_tree_dirty,
        "entrypoint": spec["entrypoint"],
    }
    with lzma.open(asset, "wb", preset=9) as compressed:
        with tarfile.open(fileobj=compressed, mode="w", format=tarfile.PAX_FORMAT) as tar:
            payload = (json.dumps(metadata, indent=2, sort_keys=True) + "\n").encode("utf-8")
            info = tarfile.TarInfo("stage.json")
            info.size = len(payload)
            info.mode = 0o644
            info.mtime = 0
            tar.addfile(info, io.BytesIO(payload))
            if source_inputs is not None:
                payload = (json.dumps(source_inputs, indent=2, sort_keys=True) + "\n").encode("utf-8")
                info = tarfile.TarInfo("source-inputs.json")
                info.size, info.mode, info.mtime = len(payload), 0o644, 0
                tar.addfile(info, io.BytesIO(payload))
            for relative in project_paths:
                add_path(tar, root / relative, PurePosixPath(relative))
            for relative in source_paths:
                add_path(tar, source_root / relative, PurePosixPath("sources") / relative, overrides, source_modes)
            if successor_stage is not None:
                add_path(tar, args.successor_recipe,
                          PurePosixPath("stages") / "recipes" / f"{successor_stage}.json",
                          successor_overrides)

    digest = hashlib.sha256(asset.read_bytes()).hexdigest()
    recipe = {
        "schema_version": 2,
        "input_stage": spec["input_stage"],
        "output_stage": args.stage,
        "target": {"os": args.target_os},
        "source": {
            "url": f"{args.repository_url.rstrip('/')}/releases/download/{args.download_tag or args.release_tag}/{asset_name}",
            "archive": asset_name,
            "size": asset.stat().st_size,
            "sha256": digest,
            "source_commit": commit,
        },
        "build": {"entrypoint": spec["entrypoint"]},
    }
    recipe_path.write_text(json.dumps(recipe, indent=2) + "\n", encoding="utf-8")
    print(f"CRT stage source asset: {asset}")
    print(f"CRT stage recipe: {recipe_path}")
    print(f"SHA-256: {digest}")


if __name__ == "__main__":
    main()

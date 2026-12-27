"""Installed Full SDK link and deployment policy for native consumers."""

import json
from pathlib import PurePosixPath

import crt_full_profile


# Consumer-facing archives and DSOs, not whatever happens to be in WebKit's
# private runtime directory. Order is dependents before their dependencies.
UPPER = ("crtgfx", "crtgfx_gpu", "crtgfx_skia", "crtmedia", "crtui")
COMPANIONS = ("crtui_vector", "crtui_skia", "crtui_skia_media")
SKIA = ("skia", "freetype")
MEDIA = ("avformat", "avcodec", "swresample", "avutil", "curl",
         "mbedtls", "mbedx509", "mbedcrypto", "z")
LINUX_LIBS = {"crtgfx": ("libwayland-client.so.0",), "crtgfx_gpu": ("libvulkan.so.1",),
              "crtmedia": ("libva.so.2", "libva-drm.so.2")}
MAC_FRAMEWORKS = {
    "crtgfx": ("Foundation", "AppKit", "QuartzCore", "CoreGraphics"),
    "crtgfx_gpu": ("Metal", "IOSurface"),
    "crtgfx_skia": ("CoreVideo",),
    "crtmedia": ("AudioToolbox", "VideoToolbox", "CoreMedia", "CoreVideo",
                 "CoreFoundation", "AVFoundation", "Foundation"),
}
WINDOWS_IMPORTS = {
    "crtgfx": ("user32", "gdi32", "d3d11", "dxgi"),
    "crtgfx_gpu": ("d3d12",),
    "crtgfx_skia": ("d3dcompiler", "uuid"),
    "crtmedia": ("ole32", "d3d11", "dxgi", "mfuuid", "strmiids",
                 "mfplat", "mfreadwrite", "mf", "uuid"),
}
WEB_DIR = "libexec/crtweb"
WEB_WORKERS = ("crtweb_host", "WebProcess", "NetworkProcess", "crtweb_gpu_worker")
FONT_DIR = "share/fonts/crtweb"


def installed_path(sdk, name, *, directory=False):
    """Return an SDK-relative reference, refusing missing or escaping paths."""
    if not isinstance(name, str) or not name or ":" in name or "\\" in name:
        raise ValueError(f"invalid Full SDK path: {name!r}")
    relative = PurePosixPath(name)
    if relative.is_absolute() or ".." in relative.parts or relative.as_posix() != name or name == ".":
        raise ValueError(f"invalid Full SDK path: {name!r}")
    path = sdk / relative
    if not (path.is_dir() if directory else path.is_file()):
        raise ValueError(f"missing Full SDK {'directory' if directory else 'file'}: {name}")
    if not path.resolve().is_relative_to(sdk):
        raise ValueError(f"Full SDK path escapes the SDK: {name}")
    return name


def library_paths(sdk, target_os):
    result = {}
    for name in (*UPPER, *COMPANIONS, "crtweb"):
        base = f"lib/lib{name}"
        choices = {}
        if name != "crtweb":
            choices["static"] = installed_path(sdk, base + ".a")
        if name not in COMPANIONS:
            if target_os == "windows":
                choices["shared"] = installed_path(sdk, base + ("_dll" if name != "crtweb" else "") + ".dll.a")
                choices["shared_runtime"] = installed_path(sdk, f"bin/lib{name}.dll")
            else:
                choices["shared"] = installed_path(sdk, base + (".dylib" if target_os == "macos" else ".so"))
                choices["shared_runtime"] = choices["shared"]
        result[name] = choices
    return result


def component_policy(sdk, target_os, libraries):
    # Matches the installed crt_upper_imports.cmake, isolated stages and
    # examples. The Skia companions can use a shared CRT/UI/GFX/media
    # closure; vector needs private LVGL allocator symbols from libcrtui.a.
    gfx = ("crtgfx",)
    gpu = ("crtgfx_gpu", *gfx)
    skia = ("crtgfx_skia", *gpu)
    ui = ("crtui",)
    ui_skia = ("crtui_skia", *ui, *skia)
    interfaces = {
        "crtgfx": gfx, "crtgfx_gpu": gpu, "crtgfx_skia": skia,
        "crtmedia": ("crtmedia",), "crtui": ui, "crtui_vector": ("crtui_vector", *ui),
        "crtui_skia": ui_skia, "crtui_skia_media": ("crtui_skia_media", *ui_skia, "crtmedia"),
        "crtweb": ("crtweb",), "crtweb_view": (),  # header-only, launches crtweb_host out of process
    }
    backend = {"linux": "VULKAN", "macos": "METAL", "windows": "D3D12"}[target_os]
    static_archive = {name: "@SDK@/" + installed_path(sdk, f"lib/lib{name}.a")
                      for name in (*SKIA, *MEDIA, *(("xkbcommon", "xdg-shell-protocol") if target_os == "linux" else ()))}
    result = {}
    for component, closure in interfaces.items():
        uses_skia = "crtgfx_skia" in closure
        compile_cxx = ["-std=c++17"] if uses_skia or component == "crtweb_view" else []
        if uses_skia:
            installed_path(sdk, "include/include/core/SkSurface.h")
            compile_cxx.append("-DCRTGFX_HAVE_" + backend)
            if target_os == "windows":
                for path in ("include/crt-win32-shim/mingw_w64_compat.h", "include/crt-mingw-w64-headers/_mingw.h"):
                    installed_path(sdk, path)
                compile_cxx += ["-DSK_BUILD_FOR_UNIX", "-I@SDK@/include/crt-win32-shim",
                                "-I@SDK@/include/crt-mingw-w64-headers",
                                "-include", "@SDK@/include/crt-win32-shim/mingw_w64_compat.h"]
        choices = {}
        for linkage in ("static", "shared"):
            if ((component == "crtweb" and linkage == "static")
                    or (component == "crtui_vector" and linkage == "shared")):
                continue
            archives, system, runtime = [], [], []
            for name in closure:
                selected = "static" if name in COMPANIONS else linkage
                archives.append("@SDK@/" + libraries[name][selected])
                if selected == "shared":
                    runtime.append(libraries[name]["shared_runtime"])
                if name == "crtgfx_skia":
                    # Direct Skia C++ calls need these even with the shared bridge.
                    archives.extend(static_archive[item] for item in SKIA)
                if selected == "static" and name == "crtmedia":
                    archives.extend(static_archive[item] for item in MEDIA)
                if selected == "static" and name == "crtgfx" and target_os == "linux":
                    archives.extend(static_archive[item] for item in ("xkbcommon", "xdg-shell-protocol"))
            if target_os == "linux":
                if linkage == "static" and archives:
                    # The wrapper adds its own C/C++ CRT archive group after these.
                    archives = ["-Wl,--start-group", *archives, "-Wl,--end-group"]
                if closure:
                    system += ["-Wl,-rpath-link,@HOST_LIBDIR@"]
                if linkage == "static":
                    if closure:
                        system += ["-Wl,--exclude-libs,ALL"]
                    system += ["@HOST_LIBDIR@/" + soname for name in closure for soname in LINUX_LIBS.get(name, ())]
                elif closure:
                    system += ["-Wl,-rpath-link,@SDK@/lib"]
                    if component == "crtweb":
                        system += ["-Wl,-rpath-link,@SDK@/" + WEB_DIR + "/lib"]
            elif linkage == "static" or (target_os == "windows" and uses_skia):
                # Windows' direct Skia archives need these imports even if the
                # CRT bridge is shared. Dylibs on macOS carry their own imports.
                names = closure if linkage == "static" else ("crtgfx_gpu", "crtgfx_skia")
                if target_os == "macos":
                    for name in dict.fromkeys(f for item in names for f in MAC_FRAMEWORKS.get(item, ())):
                        system += ["-framework", name]
                    if system:
                        system.append("-lobjc")
                else:
                    system = ["-Wl," + name + ".lib" for name in dict.fromkeys(
                        lib for item in names for lib in WINDOWS_IMPORTS.get(item, ()))]
            choices[linkage] = {"link_argv": archives, "system_link_argv": system,
                                "shared_runtime": runtime}
            if target_os == "windows" and component == "crtweb":
                # The public DLL imports WebKit's private PE dependencies at
                # process load time, before application code can set PATH.
                choices[linkage]["dll_search"] = [WEB_DIR + "/lib", "bin"]
        result[component] = {
            # Vector's public header is C, but ThorVG owns C++ objects.
            "link_driver": "cxx" if uses_skia or component in ("crtui_vector", "crtweb_view")
            else "source-language",
            "compile_cxx": compile_cxx, "linkage": choices,
        }
    return result


def full_policy(sdk, manifest, profile, libraries):
    if (manifest.get("stage") != "06-web" or profile.get("target") != manifest.get("target")
            or profile.get("capabilities") != crt_full_profile.CAPABILITIES):
        raise ValueError("Full toolchain requires the matching 06-web profile")
    sdk = sdk.resolve()
    target_os = manifest["target"]["os"]
    dependencies = {item["name"]: item for item in manifest.get("redistributed_dependencies", [])}
    web = dependencies.get("webkit", {})
    fonts = dependencies.get("crtweb-fonts", {})
    if not web.get("notices") or not fonts.get("notices") or not web.get("runtime_artifacts"):
        raise ValueError("Full SDK requires its Web runtime and WebKit/font notices")
    font_recipe = installed_path(sdk, fonts.get("provenance"))
    font_files = json.loads((sdk / font_recipe).read_text(encoding="utf-8")).get("files", {})
    if not isinstance(font_files, dict) or not font_files:
        raise ValueError("Full SDK requires its Web font inventory")
    windows = target_os == "windows"
    runtime = manifest.get("web_runtime", {})
    prerequisites = manifest.get("external_prerequisites", [])
    if not prerequisites:
        raise ValueError("Full SDK requires its external OS prerequisite declarations")
    result = {
        "profile": "full", "profile_path": installed_path(sdk, crt_full_profile.SIDECAR),
        "stage": "06-web", "components": component_policy(sdk, target_os, libraries),
        "external_prerequisites": prerequisites,
        "shared_runtime_search": ({"kind": "windows-dll-search", "sdk_directory": "bin"} if windows else
                                  {"kind": "runpath", "sdk_directory": "lib"}),
        "tls_trust": dict(crt_full_profile.TLS_TRUST),
        "notices": [installed_path(sdk, name) for name in sorted(
            {"LICENSE.md"} | {name for dep in dependencies.values() for name in dep.get("notices", [])})],
        "web_runtime": {
            "process_directory": installed_path(sdk, WEB_DIR, directory=True),
            "workers": {name: installed_path(sdk, f"{WEB_DIR}/{name}" + (".exe" if windows else ""))
                        for name in WEB_WORKERS},
            "private_library_directory": installed_path(sdk, WEB_DIR + "/lib", directory=True),
            "manifest_runtime_artifacts": [installed_path(sdk, path) for path in web["runtime_artifacts"]],
            "font_directory": installed_path(sdk, FONT_DIR, directory=True),
            "font_files": [installed_path(sdk, f"{FONT_DIR}/{name}") for name in sorted(font_files)],
            "fontconfig": installed_path(sdk, "share/crt/web-fonts.conf"),
            "worker_dll_search": [WEB_DIR + "/lib", "bin"] if windows else [],
            "notices": [installed_path(sdk, path) for path in sorted(set(web["notices"] + fonts["notices"]))],
            "records": {name: installed_path(sdk, runtime.get(name))
                        for name in ("sbom", "security", "source_correspondence", "source_offer")},
        },
    }
    if target_os == "linux":
        triplet = {"x86_64": "x86_64-linux-gnu", "aarch64": "aarch64-linux-gnu"}[manifest["target"]["arch"]]
        result["host_library_directory"] = {"placeholder": "@HOST_LIBDIR@", "multiarch": triplet}
    return result

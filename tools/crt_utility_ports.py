#!/usr/bin/env python3
"""cJSON, nlohmann/json and xz (liblzma): the utility ports of the Development and Full SDKs."""

from pathlib import Path
import sys

import build_stage_04_gfx_media as media

PORTS = ("cjson", "nlohmann-json", "xz")


def records(staged, asset, sources):
    """Manifest dependency records, with each port's notice and recipe copied into the SDK."""
    result = []
    for name, notice, headers, links, patterns in (
            ("cjson", "LICENSE", ["include/cJSON.h"], ["lib/libcjson.a"],
             ("lib/libcjson*.so*", "lib/libcjson*.dylib", "lib/cjson.dll")),
            ("nlohmann-json", "LICENSE.MIT", ["include/nlohmann"], [], ()),
            # liblzma only (the recipe disables the xz tool family): the decoder behind the tar.xz SDK archives.
            ("xz", "COPYING", ["include/lzma.h", "include/lzma"], ["lib/liblzma.a"],
             ("lib/liblzma*.so*", "lib/liblzma*.dylib", "bin/liblzma-*.dll", "lib/lzma.dll.lib"))):
        source = next(sources.glob(name + "-*"))
        entry = media.copy_dependency_record(staged, name, asset / "porting/recipes" / (name + ".json"),
                                            source / notice, headers, links, media.existing_relative_files(staged, patterns))
        entry["kind"] = "public-port" if links else "header-only-port"
        result.append(entry)
    return result


def build(asset, staged, sources, work, manifest, env, jobs, test):
    """Build and install the ports into the SDK with its own port driver."""
    command = [sys.executable, staged / "tools/crt-port-build.py", "--sdk-root", staged,
               "--target-os", manifest["target"]["os"], "--target-arch", manifest["target"]["arch"],
               "--source-root", sources, "--work-root", work, "--install-prefix", staged, "--jobs", jobs,
               *[value for name in PORTS for value in ("--port", name)], *(["--test"] if test else [])]
    media.run([str(value) for value in command], env, asset)


def add(asset, staged, work, manifest, env, jobs, test):
    """Add the ports to an already assembled SDK and declare them in its manifest (not yet written)."""
    asset, staged, work = Path(asset), Path(staged), Path(work)
    declared = {entry["name"] for entry in manifest.get("redistributed_dependencies", [])}
    if declared & set(PORTS):
        raise ValueError("the SDK already has a utility port: " + ", ".join(sorted(declared & set(PORTS))))
    work.mkdir(parents=True, exist_ok=True)
    sources = media.fetch_port_sources(asset, staged, work, env, ports=PORTS, download_cache=work / "downloads")
    inherited = set(staged.rglob("*"))
    build(asset, staged, sources, work / "build", manifest, env, jobs, test)
    manifest.setdefault("redistributed_dependencies", []).extend(records(staged, asset, sources))
    # Inherited files (including Web workers) are owned by their stage's relocation policy.
    installed = sorted(set(staged.rglob("*")) - inherited)
    if manifest["target"]["os"] == "linux":
        media.remove_staged_absolute_elf_rpaths(staged, paths=installed)
    elif manifest["target"]["os"] == "macos":
        media.portable_macho_dependency_paths(staged, paths=installed)
    remaining = media.relocate_text_prefixes(staged, [staged], paths=installed)
    if remaining:
        raise ValueError("unrelocated SDK text: " + ", ".join(map(str, remaining)))

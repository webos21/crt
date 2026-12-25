# CRT Full SDK {{TAG}} ({{TARGET}})

The native Full profile ships cumulative stage `06-web` with CRT graphics,
FFmpeg-backed media, application UI and CRT-Web based on WPE WebKit 2.54.6.
The CRTUI API includes extended widgets, GIF, SVG and Lottie playback, CPU
mesh rendering, system input methods and bundled CJK font fallback.

[Producer source](https://github.com/webos21/crt/commit/{{COMMIT}}) ·
[Release page](https://github.com/webos21/crt/releases/tag/{{TAG}}).

## Downloads and trust

- Release manifest SHA-256 `{{MANIFEST_SHA256}}` ({{MANIFEST_BYTES}} bytes)
- Installed SDK content SHA-256 `{{CONTENT_SHA256}}`

{{ASSET_TABLE}}

Verify each required payload's detached signature with the independently
pinned publisher key before installing. The asset list includes the stage
sources and corresponding source bundle.
[Publisher signature procedure](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/security/publisher_signing.md) ·
[Corresponding source guide](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/guides/lgpl_source_offer.md).

## Native qualification

Full SDK CI checks the package and source identities on Linux x64 and arm64,
macOS arm64 and Windows x64 and arm64. Fresh target runners rebuild the CRTUI
pixel and CJK renderer and the CPU browser from the extracted SDK. The browser
checks cover loading, pixel output, script execution and worker cleanup. The
qualification record identifies the exact CI run, attempt, producer commit
and extracted content hashes.
[Qualification record](https://github.com/webos21/crt/blob/main/docs/acceptance/release_qualification.md#full-sdk-github-actions-sdk-023).

Use an external Clang/LLVM toolchain with the target OS dependencies. The
replay uses Ubuntu 26.04 on Linux and macOS 15 for the macOS consumer. The
Windows lanes use LLVM 22.1.8 and native Windows SDK import libraries for
the target architecture.
[SDK build and installation guide](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/guides/distribution.md).

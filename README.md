# CRT

**Build embedded Linux applications on the desktop. Run them natively everywhere.**

CRT is a native cross-platform application runtime for **Linux, Windows, and macOS**.

It provides a common C/C++ runtime and platform layer, then builds upward into
native windows, GPU graphics, media, networking, application UI and an optional
WebKit-based embedding runtime.

**Same source model. Native executables. Native GPUs. No VM, container, or translation layer.**

The primary target is a Linux-kernel embedded product: set-top boxes, Raspberry-Pi-class consoles, industrial HMIs, smart displays, and automotive IVI systems. Windows and macOS are first-class native development and execution hosts, not emulation environments.

> CRT is pre-1.0 developer software under active development.
> The SDK stack includes native application UI and optional `06-web` embedding
> through CRT-owned APIs. See [STATUS](STATUS.md) for accepted host/device scope,
> limitations and the Web runtime's embedding/security boundary.

## Download Development SDK 0.6.0

The signed **Development SDK 0.6.0** is a regular GitHub release for each of
the five native host targets below. It includes the `dev` profile at
`02-cxx` for C and C++ development, not the graphics, media, UI or Web SDK
stages. The SDK does not bundle a compiler or an OS SDK.

| Host | Development SDK release |
| --- | --- |
| Linux/x86_64 | [`v0.6.0+linux.x64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Blinux.x64) |
| Linux/aarch64 | [`v0.6.0+linux.arm64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Blinux.arm64) |
| macOS/arm64 (15.0 or later) | [`v0.6.0+macos.arm64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bmacos.arm64) |
| Windows/x64 | [`v0.6.0+windows.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bwindows.x64.2) |
| Windows/arm64 | [`v0.6.0+windows.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bwindows.arm64.2) |

Use the signed [CRT-CLI 0.6.0](https://github.com/webos21/crt-cli#download-crt-cli-060)
for the C/C++ workflow and zlib 1.4 source builds. The Windows `.2` SDKs
enable console Ctrl-C cancellation of running CLI jobs. The Windows/arm64
zlib rerun after cancellation has an intermittent hang. See the
[tested combinations and limits](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#cli-060-release-artifacts-with-the-public-dev-sdk-060-on-five-hosts-2026-12-13)
and the [installation example](https://github.com/webos21/crt-cli#try-the-local-workflow).
Use the exact host tag and manifest digest for the selected release.
[Initial SDK release records](docs/acceptance/release_qualification.md#dev-sdk-060-public-releases-r06-03-r06-04-2026-12-10) ·
[Windows x64 replacement](docs/acceptance/release_qualification.md#windows-x64-console-ctrl-c-dev-sdk-replacement-2026-12-12) ·
[Windows arm64 replacement](docs/acceptance/release_qualification.md#windows-arm64-console-ctrl-c-dev-sdk-replacement-2026-12-12).
Verify each file you rely on with its detached signature and the independently
trusted [publisher key](docs/security/publisher_signing.md). An archive
signature does not cover the manifest, toolchain policy or source archives.

[Signed Host Tools 0.6.0](docs/acceptance/host_tools_acceptance.md#host-tools-060-publication-2026-12-11)
are separate regular releases for the five hosts. Use the exact Host Tools
tag for port builds. The signed [CRT for VS Code 0.5.0 VSIX](https://github.com/webos21/crt-vscode/releases/tag/v0.5.0)
was verified with the public CLI and Dev SDK 0.6.0 on Linux/x86_64,
macOS/arm64 and Windows/x64. [Editor evidence](https://github.com/webos21/crt-vscode/blob/main/STATUS.md#verified-editor-hosts-dev-sdk).

0.6.0 includes zlib 1.4, curl 8.24.0, the host-aware DNS resolver, and the
Windows process-signal and Toybox `timeout` changes. See [STATUS](STATUS.md)
for the verified scope. [The signed 0.5.0 releases](docs/acceptance/release_qualification.md#dev-sdk-050-public-releases-and-cli-handoff-2026-12-01)
remain available for pinned projects.

## Download Full SDK 0.6.0

The signed **Full SDK 0.6.0** is a separate regular release for each of the
same five host targets. It is the cumulative `06-web` stage: C/C++, native
window and graphics, Skia, FFmpeg-backed media, application UI and CRT-Web on
WPE WebKit 2.54.6. It does not bundle a compiler or an OS SDK.

| Host | Full SDK release |
| --- | --- |
| Linux/x86_64 | [`v0.6.0+full.linux.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.x64.2) |
| Linux/aarch64 | [`v0.6.0+full.linux.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.arm64.2) |
| macOS/arm64 | [`v0.6.0+full.macos.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.macos.arm64.2) |
| Windows/x64 | [`v0.6.0+full.windows.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.x64.2) |
| Windows/arm64 | [`v0.6.0+full.windows.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.arm64.2) |

Verify each file with its detached signature and the
[publisher key](docs/security/publisher_signing.md). Builds need an external
Clang/LLVM toolchain and the target OS dependencies; see the
[distribution guide](docs/guides/distribution.md).
[CRT-CLI 0.7.0](https://github.com/webos21/crt-cli#download-crt-cli-070) installs
and selects these serial-2 releases. The original releases without the serial
remain published but lack the install metadata and toolchain contract the CLI
consumes. The signed VSIX 0.5.0 is verified with CLI 0.7.0 and Full SDK on
Linux/x86_64 (Wayland), macOS/arm64 and Windows/x64. The Windows Web replay
used a short temporary path.
[Editor scope and limits](https://github.com/webos21/crt-vscode/blob/main/STATUS.md#verified-editor-hosts-full-sdk).
[Release identities and verified scope](docs/acceptance/release_qualification.md#full-sdk-060-serial-2-public-releases).

Windows long-temp and WebView text fixes merged after publication; the
serial-2 downloads are unchanged. See [STATUS](STATUS.md#released-full-sdk-060).
[CRT Examples](https://github.com/webos21/crt-examples) provides independent
Dev and Full samples, platform quick starts and the Showcase, verified
against the public SDKs and CLI.

[Documentation](docs/README.md) ·
[Roadmap](docs/design/runtime_roadmap.md) ·
[Current Status](STATUS.md) ·
[Work Queue](TODO.md) ·
[History](HISTORY.md) ·
[Releases](https://github.com/webos21/crt/releases)

---

## What CRT Is Becoming

CRT started as a Bionic-compatible C/C++ portability runtime.

That foundation now supports a broader goal:

> **One native application stack for embedded Linux, Windows, and macOS.**

```text
                         Application
                              |
                            crtui
                              |
              +---------------+---------------+
              |               |               |
           Widgets         MediaView        WebView
              |               |               |
            LVGL           crtmedia         crtweb
                              |               |
                            FFmpeg          WebKit
              |               |               |
              +---------------+---------------+
                              |
                            crtgfx
                              |
                             Skia
                              |
                    +---------+---------+
                    |         |         |
                  Vulkan    D3D12     Metal
                    |         |         |
                    +---------+---------+
                              |
                     CRT C/C++ Runtime
                              |
                  Bionic-compatible PAL
                              |
                    +---------+---------+
                    |         |         |
                  Linux     Windows    macOS
```

The stack provides these layers, within their recorded host/device scope:

- Bionic-shaped libc/libm/libdl and imported libc++ runtime
- native windows and input
- Skia CPU and GPU rendering
- Vulkan, D3D12, and Metal presentation
- software and hardware media decode
- zero-copy or measured GPU-copy decoded-texture interop
- camera capture and hardware/software encode
- HTTP/HTTPS streaming with bounded buffering and reconnect
- `crtui` application widgets with CRT-owned layout, styling, input and focus
- external-surface composition, including GPU video (`MediaView`) composed in the final present

The `crtweb` runtime provides the WebKit `PlatformCRT` port, public API/WebView,
multi-process lifecycle and a predecessor-built `06-web` SDK within the
[accepted host/device scope](docs/acceptance/crtweb_acceptance.md). It is an
embedding runtime for local/trusted content, not a sandboxed general-purpose
browser. Public-release approval is recorded, but the old preview binary
release was withdrawn and no replacement is claimed here; see the
[release guide](docs/guides/release_preview.md).

---

## Why CRT?

Embedded software often begins on Linux, but development, debugging, simulation, and companion applications frequently need to run elsewhere.

Traditionally that means maintaining different platform ports, running a VM or container, or adopting a large application framework that owns the entire stack.

CRT takes a different approach.

### Native everywhere

Applications are rebuilt from the same source as ordinary native executables.

```text
Linux source model
       |
       +----> native Linux executable
       |
       +----> native Windows executable
       |
       +----> native macOS executable
```

There is no Linux VM on Windows, no container requirement, and no binary translation layer.

### The portability work lives below the application

Files, sockets, threads, TLS, memory mapping, process primitives, dynamic loading, startup, C++, graphics, media, and networking differ significantly between operating systems.

CRT absorbs those differences behind a Bionic-shaped runtime and a small host PAL so applications and upstream libraries do not each solve them again.

### Embedded Linux remains the center of gravity

Windows and macOS are not the product definition.

They are first-class native hosts that make it possible to develop, test, debug, demonstrate, and sometimes ship the same application code away from the embedded target.

### Rebuild, do not emulate

CRT is source portability, not binary compatibility.

You compile with Clang/LLVM against a CRT sysroot and produce a native executable for the target host.

CRT is **not**:

- Android APK compatibility
- glibc binary compatibility
- a VM or container
- Wine/WSL-style binary execution
- an Electron clone
- a complete Qt/GTK replacement
- production-ready `1.0`

For comparisons with other approaches, see the [FAQ](docs/guides/faq.md).

---

## What You Can Build Today

The currently accepted runtime is already suitable for native graphics/media/network experiments and embedded-style application development.

Examples include:

- video and streaming clients
- media dashboards
- camera/capture applications
- HMI and control-panel prototypes
- native GPU visualization
- STB/TV-style interfaces
- cross-platform desktop development frontends for embedded products

`crtui` extends that base into a real application-facing widget layer.

The optional `06-web` stage adds an embedded Web runtime without making Web
technology a prerequisite for the native stack.

---

## Current Roadmap

```text
01-c
  C runtime / PAL
      |
02-cxx
  C++ runtime
      |
03-gfx-simple
  window / input / software framebuffer
      |
04-gfx-media
  Skia / GPU / media / networking
      |
05-ui
  crtui / LVGL / widgets
  external-surface composition
  MediaView
      |
06-web
  JavaScriptCore
  WebCore
  WebKit
  PlatformCRT
  crtweb / WebView
```

Major completed upper-runtime milestones:

```text
Hardware Decode
      |
Zero-copy Decoded Textures
      |
Encode & Capture
      |
Networking & Streaming
      |
Application UI
      |
Web Runtime
```

WebRTC, WebGPU, EME/DRM and other large Web capabilities are consumer-driven
follow-ups, not prerequisites of the accepted Web embedding baseline.

CRT can produce the cumulative Full SDK and the smaller Development SDK.
The published Development SDK is the input to the released CLI workflow.
`crt-cli` installs a pinned SDK, records its immutable SDK and toolchain binding
for each project, and uses that binding for native C/C++ builds. Supply the
external LLVM tools and any required vendor OS SDK.
[Try the Dev SDK workflow](https://github.com/webos21/crt-cli#try-the-local-workflow).

[crt-vscode](https://github.com/webos21/crt-vscode) is the first editor
integration. Its published 0.5.0 release uses Editor API 1. CRT owns the SDK
and compiler policy, and `crt-cli` owns the build and editor-facing commands.
The standalone CRT Studio remains a long-term project.
[Verified editor workflow](https://github.com/webos21/crt-vscode/blob/main/STATUS.md) ·
[Verified distribution scope](STATUS.md#distribution-and-host-scope).

See [docs/design/runtime_roadmap.md](docs/design/runtime_roadmap.md) for the dependency order and stage policy.

---

## Where It Stands

### `04-gfx-media`: accepted cross-host foundation

The graphics/media/networking foundation is verified on Linux, Windows, and macOS.

It includes:

- native window/input
- Skia CPU raster and text
- live Skia GPU presentation
- Vulkan / D3D12 / Metal
- FFmpeg software decode
- H.264 hardware decode
- decoded GPU texture interop
- capture and encode
- mux/decode-back validation
- progressive HTTP input
- fragmented-MP4 HTTP output
- bounded back-pressure
- reconnect without unsafe byte-stream splicing
- HTTPS with explicit trust policy

### `05-ui`: accepted cross-host

`crtui` is a CRT-owned application API.

LVGL is an implementation dependency, not part of the public CRT ABI.

Accepted on Linux, Windows, and macOS:

- frozen `crtui` public contract and a headless model
- LVGL 9.6.0 software rendering through a CRT display adapter
- pointer, keyboard, and committed-text input; spatial focus navigation; resize
- CRT-owned layout (free, row, column, stack, scroll), a CRT-neutral style set,
  and the v1 widgets
- private renderer boundary: the shared library exports the declared `crtui_*`
  API, and the SDK includes the renderer notices
- the producer-neutral external-surface scene, composed by `crtgfx` in the final
  present
- `MediaView`: hardware-decoded GPU video composed in that present without an
  LVGL framebuffer copy (zero-copy on Linux/macOS, measured GPU-copy on Windows)
- the isolated `04-gfx-media -> 05-ui` source-stage build and the installed
  `ui-basic` consumer

Interactive real-device input is not automated; the input evidence is scripted.
`tools/prepare_release_assets.py` supports packaging `05-ui`; a supported
export path is not a claim that a binary release is currently offered.

See [docs/acceptance/crtui_acceptance.md](docs/acceptance/crtui_acceptance.md).

### `06-web`: WebKit embedding

The Web stage is built around a **WebKit CRT Port**, not around porting WPE unchanged to every OS.

The architecture is:

```text
JavaScriptCore
WebCore
WebKit
     |
 PlatformCRT
     |
 +---+---------+-------------+
 |             |             |
CRT PAL      crtgfx       crtmedia
 |             |             |
 +--------- CRT Network -----+
```

WPE WebKit serves as the Linux reference port. Applications use the CRT-owned
runtime and `WebView` API rather than choosing a host-specific WebKit port.

Applications use the CRT-owned runtime/view API and `crtui` WebView, with
private WebKit processes behind that boundary. The cumulative SDK can be built
from its installed predecessor. JavaScriptCore, rendering/input, lifecycle,
network/media/capture and GPU-resource acceptance have distinct host/device
records; consult those records rather than inferring every capability from
an architecture name or a successful compile.

See:

- [docs/acceptance/crtweb_acceptance.md](docs/acceptance/crtweb_acceptance.md)
- [docs/porting/crtweb_porting.md](docs/porting/crtweb_porting.md)

---

## Demo

Current recorded demo: Windows 11/x64 `media-player` example.

https://github.com/user-attachments/assets/a60ff1ae-c260-4aaa-a140-8095ac95f7c0

The existing clip demonstrates native process/window creation and FFmpeg playback from an isolated `04-gfx-media` SDK.

It predates `crtui` and therefore is **not** the final application-runtime showcase.

The next representative demo is intended to combine, from the same source:

```text
native window
+ crtui widgets
+ GPU presentation
+ streaming media
+ MediaView
+ input / focus / resize
```

on Linux, Windows, and macOS.

That is the point where CRT's application-runtime direction becomes visible in a single application rather than as separate subsystem tests.

---

## Capability Snapshot

[STATUS.md](STATUS.md) owns the current evidence-based host/architecture
snapshot and known limitations. Native SDK acceptance, cross compile/package
proof, VM/software fallback and real hardware execution are different results;
the five-pair core CI matrix is not an all-devices upper-runtime support claim.
The linked subsystem acceptance documents own original measurements and exact
cases. This introduction does not maintain another completion matrix.

---

## Native Graphics

CRT does not hide every host behind a software renderer.

The advanced graphics stage uses each platform's native GPU API:

```text
Linux       -> Vulkan
Windows     -> D3D12
macOS       -> Metal
                 |
                 v
                Skia
```

The same public CRT graphics layer drives each backend.

Acceptance includes live presentation, pixel comparison, and resize behavior rather than compile-only validation.

---

## Hardware Media

Hardware H.264 decode is accepted on all three host families:

| Host | Decoder |
| --- | --- |
| Linux/x86_64 | VA-API |
| Windows/x64 | D3D11VA |
| macOS/arm64 | VideoToolbox |

The CPU-resident frame path remains available and software decode remains the fallback.

An additive GPU-frame path also exists:

```text
Linux
VA-API -> dma-buf/Vulkan -> Skia
             direct zero-copy

macOS
VideoToolbox -> CVPixelBuffer/Metal -> Skia
             direct zero-copy

Windows
D3D11VA -> GPU-copy interop -> D3D12 -> Skia
             no CPU readback
```

See:

- [Hardware decode acceptance](docs/acceptance/crtmedia_hardware_decode_acceptance.md)
- [Zero-copy decode acceptance](docs/acceptance/crtmedia_zero_copy_decode_acceptance.md)
- [Encode and capture acceptance](docs/acceptance/crtmedia_encode_capture_acceptance.md)
- [Networking acceptance](docs/acceptance/crtmedia_networking_acceptance.md)

---

## Portability Proof

CRT's portability claim is tested by rebuilding real upstream software against the CRT sysroot and then running it.

Recipes are pinned and checksum-verified under [`porting/recipes/`](porting/recipes).

| Upstream | Version | Linux / Windows / macOS | Evidence |
| --- | --- | --- | --- |
| zlib | 1.3.1 | pass | Static/shared compress/decompress round trip. |
| libpng | 1.6.57 | pass | Static/shared image create/write/destroy paths. |
| SQLite | 3.53.4 | pass | Amalgamation build and recipe/link smoke. |
| bzip2 | 1.0.8 | pass | Static/shared round trip. |
| xz / liblzma | 5.8.3 | pass | Maximum-preset round trip with CRC64. |
| PCRE2 | 10.47 | pass | 8-bit regex matching. |
| mbedTLS | 3.6.7 | pass | SHA-256 and AES-128-CBC known-answer/round-trip tests. |
| curl | 8.21.0 | pass | Real HTTP and HTTPS over CRT sockets/DNS. |
| FreeType | 2.14.3 | pass | Glyph rasterization; also used by Skia text. |
| FFmpeg | 8.1.2 | pass | Demux/decode/playback plus platform hardware decode. |
| Skia | m148 | pass | CPU text/raster and native GPU presentation. |

libffi and expat also pass on all three hosts.

The rule is important:

> Do not patch upstream source merely to hide a missing CRT API.

When an upstream library expects Linux/Bionic behavior, CRT implements that behavior at the runtime/PAL boundary whenever practical.

Per-port details are in [docs/porting/porting_status.md](docs/porting/porting_status.md).

To reproduce a recipe:

```sh
cmake --build --preset <preset> --target port-test-<name>
cmake --build --preset <preset> --target port-test-recipes
```

---

## Staged Runtime

CRT is built as cumulative SDK stages.

| Stage | Surface |
| --- | --- |
| `01-c` | libc/libm/libdl, startup, shell, mksh, Toybox, awk, make |
| `02-cxx` | `01-c` + libc++ / libc++abi / libunwind |
| `03-gfx-simple` | `02-cxx` + native window/input/software framebuffer |
| `04-gfx-media` | `03-gfx-simple` + Skia CPU/GPU, Vulkan/D3D12/Metal, FFmpeg, media/networking |
| `05-ui` | `04-gfx-media` + `crtui`, LVGL-backed widgets, application composition |
| `06-web` | `05-ui` + JavaScriptCore/WebCore/WebKit, `PlatformCRT`, `crtweb`/WebView; scope and host limits in [Web acceptance](docs/acceptance/crtweb_acceptance.md) |

A later stage is expected to contain everything from the preceding stage.

The Full SDK follows that cumulative chain. The smaller Development SDK is
`02-cxx` plus zlib, Mbed TLS, curl, JSON/SHA-2 and xz/liblzma for native developer tools;
it excludes graphics, media, UI and Web. Build and validate it with
`cmake --build --preset <preset> --target crt-development-sdk-test`.
Profile contents and external-consumer validation belong to the
[distribution guide](docs/guides/distribution.md#development-sdk-producer-and-external-validation).

The stronger release gate is a predecessor-only source-stage build:

```text
installed previous SDK
        |
        v
fresh next-stage source
        |
        v
build + test + package
```

This prevents a repository build tree from silently satisfying undeclared dependencies.

See [docs/guides/distribution.md](docs/guides/distribution.md).

---

## Build

CRT uses CMake presets. The presets enable the features each stage needs (the
imported libc++, Skia, FFmpeg, curl and LVGL), so a stage target works on a clean
tree: it fetches and builds what it depends on first.

The default workflow builds and tests the C stage:

```sh
cmake --workflow --preset linux-host-ninja-debug
cmake --workflow --preset macos-host-ninja-debug
cmake --workflow --preset windows-host-ninja-debug
```

Stages `01-c` through `05-ui` have `build`, `test` and `dist` targets. They are cumulative: a stage
target builds the stages before it. Public command prefixes are `c`, `cxx`,
`gfx`, `media`, `ui` and `web`; SDK stage IDs retain their names. Existing build
trees need a preset reconfigure after the
[target-name migration](docs/guides/distribution.md#cmake-stage-command-names).

For ordinary `crt-media-dist` and `crt-ui-dist`, see the
[package option matrix](docs/guides/distribution.md#mediaui-package-options)
before mixing Skia, FFmpeg and curl. `crt-ui-dist` requires LVGL.

```sh
cmake --build --preset <preset> --target crt-c-build
cmake --build --preset <preset> --target crt-c-test
cmake --build --preset <preset> --target crt-c-dist

cmake --build --preset <preset> --target crt-cxx-build
cmake --build --preset <preset> --target crt-cxx-test
cmake --build --preset <preset> --target crt-cxx-dist

cmake --build --preset <preset> --target crt-gfx-build
cmake --build --preset <preset> --target crt-gfx-test
cmake --build --preset <preset> --target crt-gfx-dist

cmake --build --preset <preset> --target crt-media-build
cmake --build --preset <preset> --target crt-media-test
cmake --build --preset <preset> --target crt-media-dist

cmake --build --preset <preset> --target crt-ui-build
cmake --build --preset <preset> --target crt-ui-test
cmake --build --preset <preset> --target crt-ui-dist
```

Outputs are cumulative SDK trees and archives under:

```text
out/<preset>/dist/
```

After `cmake --preset <preset>`, an optional `crt-<stage>-config` preflight
checks the complete stage's required options without downloading or building:

```sh
cmake --build --preset <preset> --target crt-c-config
cmake --build --preset <preset> --target crt-cxx-config
cmake --build --preset <preset> --target crt-gfx-config
cmake --build --preset <preset> --target crt-media-config
cmake --build --preset <preset> --target crt-ui-config
cmake --build --preset <preset> --target crt-web-config
```

It writes a local `stage-config/<stage>.json` report; it does not enable options
or certify that dependencies are built. Explicit feature-off diagnostics remain
available through existing build targets. Web uses the existing isolated builder,
including its mandatory candidate checks, rather than an in-tree engine build:

```sh
cmake --build --preset <preset> --target crt-web-build
cmake --build --preset <preset> --target crt-web-test
cmake --build --preset <preset> --target crt-web-dist
```

These targets support native Linux/x86_64, macOS/aarch64 and Windows/x64.
`CRT_WEB_PREDECESSOR` can select an external 05-ui SDK; `CRT_WEB_STAGE_RECIPE`,
`CRT_WEB_STAGE_ASSET` and `CRT_WEB_SOURCE_CACHE` select pinned source inputs.
Windows also needs the established build-host toolchain (Git Bash/POSIX Perl,
native MinGW tools and native WebKit generators); set `CRT_WEB_HOST_PERL_LIB`
to a prepared POSIX Perl module directory when Git's Perl lacks IPC::Cmd or
ExtUtils::MakeMaker. It is a host-only input, fingerprinted but never packaged.
`CRT_WEB_REPLAY_SDK` explicitly selects an existing 06-web SDK for **test/dist
only**, never as evidence of a new build. See the
[Web target record](docs/acceptance/build_system_acceptance.md) and
[isolated cross-build procedure](docs/acceptance/crtweb_acceptance.md#10-distribution-and-security-closure).

All port recipes can be built and tested with
`cmake --build --preset <preset> --target port-test-recipes`; this is a separate,
potentially long-running operation, not part of a configuration preflight.

An independently pinned native host-tools bundle is separate from target SDKs:

```sh
cmake --build --preset <preset> --target crt-host-tools
cmake --build --preset <preset> --target crt-host-tools-test
```

By default it assembles from `crt-c-dist`; `CRT_HOST_TOOLS_PREDECESSOR` can
select an existing public native C SDK. `CRT_HOST_TOOLS_OUTPUT` and
`CRT_HOST_TOOLS_VERSION` select a new immutable local candidate. The test target
verifies inventory, aliases and native images, not shell execution acceptance.
See the [host-tools guide](docs/guides/distribution.md#independent-native-host-tools-candidate)
and [native evidence](docs/acceptance/host_tools_acceptance.md).

Tagged release assembly uses two local-only targets:

```sh
cmake --build --preset <preset> --target crt-dev-release
cmake --build --preset <preset> --target crt-full-release
```

They require a valid release/rehearsal `CRT_RELEASE_TAG`, a clean source tree,
matching producer commits and byte-identical inherited runtimes. The default `development` tag
fails immediately. Development SDK means `02-cxx` plus zlib/Mbed TLS/curl, not
a development-candidate Web build; Full SDK here is cumulative `06-web`.
No target uploads a release or creates a Git tag. The
[assembly rehearsal record](docs/acceptance/release_qualification.md) owns the
identified native collector results and the separate Linux/aarch64 cross path;
the in-tree Web targets accept native pairs only. Artifact promotion and
consumer adoption follow the [SDK contract](docs/design/sdk_development_contract.md).

### Rebuilding only what changed

`test` and `dist` steps (and the libc++ build and the stage source assets) keep an
input hash. A step is skipped when the sources of its stage and of every earlier
stage, the configuration, and its command line are unchanged since its last
success, so editing `libcrtui` reruns only the `ui` steps while editing `libc`
reruns everything after it. Compilation is incremental through Ninja as usual.
The imported C++ runtime smoke (`crt-cxx-test`) is currently uncached.
The cache also checks output inventories, executed drivers, build configuration
and explicit predecessor/tool inputs. A missing or changed nested payload reruns
the owning step. It is a local build optimization, not publisher authentication
or a substitute for release verification; see the
[cache acceptance record](docs/acceptance/build_system_acceptance.md#b3-cache-correctness).

```sh
CRT_STAGE_CACHE=off cmake --build --preset <preset> --target crt-ui-dist   # never skip
cmake --build --preset <preset> --target crt-stage-cache-reset              # forget the recorded state
```

The first build on a clean tree downloads and builds Skia, FFmpeg, curl and the
other ports, which takes a while; later builds only redo what depends on a change.
On Linux the FFmpeg targets need `libva-dev`; configure still succeeds without it
and the targets that need it fail with that message.

The list of targets documented here is owned by
[docs/guides/build_targets.json](docs/guides/build_targets.json); every other
target in the build tree is internal. `python tools/list_cmake_targets.py out/<preset>`
prints both groups for a configured tree.

The release-grade `04-gfx-media` and `05-ui` SDKs come from the isolated stage
builds (`tools/crt-stage-build.py`, see
[docs/guides/release_preview.md](docs/guides/release_preview.md)).

---

## Prerequisites

All development hosts need:

- Git
- CMake 3.25+
- Ninja
- Python 3
- Clang/LLVM
- LLD
- suitable archive tools

These are build-machine prerequisites, not files bundled into a CRT distribution.

### Linux

For Debian/Ubuntu, a representative base setup is:

```sh
sudo apt install git cmake ninja-build python3 clang lld compiler-rt
```

Simple Graphics also needs a running Wayland compositor and the Wayland/xkbcommon runtime.

Advanced graphics typically adds:

```sh
sudo apt install libvulkan-dev libwayland-dev mesa-vulkan-drivers vulkan-tools
```

A vendor Vulkan ICD may replace Mesa.

The Linux FFmpeg/VA-API path also requires the appropriate VA libraries, headers, and vendor driver on the host.

Embedded images should satisfy these capabilities through the board/vendor platform rather than blindly copying desktop package lists.

### Windows 11

Install:

- Git
- CMake
- Ninja
- Python
- LLVM for Windows
- Windows 10/11 SDK

Run CMake from an environment where the SDK import libraries are discoverable.

Windows **Developer Mode must be enabled** for supported CRT development because CRT uses real filesystem symbolic links for the Bionic/POSIX `symlink()` model and for GNU-style source/build/install flows.

### macOS

Install:

- Xcode Command Line Tools
- CMake
- Ninja
- Python 3

Metal and required system frameworks come from the platform SDK.

---

## Using A Distribution

For the public Dev SDK, start with the
[0.6.0 downloads](#download-development-sdk-060) above. To use a stage
built from this checkout directly, provide an external toolchain:

```sh
export CRT_CC=/path/to/clang
export CRT_CXX=/path/to/clang++
export CRT_AR=/path/to/llvm-ar
export CRT_RANLIB=/path/to/llvm-ranlib

. out/<preset>/dist/02-cxx/activate.sh
```

On Windows:

```bat
call out\<preset>\dist\02-cxx\activate.cmd
```

CMake consumers can use the packaged:

```text
crt-toolchain.cmake
```

CRT distributions do **not** bundle a compiler or linker.

An embedded vendor toolchain remains authoritative when required and can consume the packaged CRT sysroot directly.

The packaged wrappers enforce the runtime/sysroot boundary, while porting helpers, recipes, tests, and stage-specific examples are shipped with the relevant SDK.

---

## Toolchain Policy

The primary development toolchain is:

```text
Clang / LLVM
LLD
compiler-rt
```

The C++ runtime is imported and built as part of CRT's staged runtime.

On Windows, CRT uses the Bionic/Itanium ABI lane and project-built libunwind. C++ exceptions use DWARF CFI rather than depending on the native Windows SEH C++ ABI.

See [docs/design/cxx_runtime.md](docs/design/cxx_runtime.md).

---

## Porting Philosophy

CRT aims for **Bionic-compatible source portability**, not generic POSIX completeness.

Why Bionic-shaped?

- it is the libc surface used by Android
- it already models Linux-kernel APIs expected by a large body of native software
- its upstream code base is suitable as a portability reference
- it provides a concrete API/ABI target rather than an undefined "Unix-like" compatibility goal

Host adaptation stays below that public surface.

```text
upstream native source
        |
   Bionic-shaped API
        |
       CRT
        |
 +------+------+------+
 |             |      |
Linux       Windows  macOS
```

A CRT port should prefer implementing the missing runtime behavior over adding source patches to every upstream consumer.

---

## Application UI

`crtui` is deliberately **not the LVGL API**.

Applications target CRT-owned types and behavior:

```text
Application
    |
  crtui
    |
  LVGL
    |
 crtgfx
```

This keeps LVGL private and leaves room for CRT-native media/external-surface widgets.

The v1 widget set is intentionally small and application-oriented:

- window/screen
- container
- row/column
- text
- button
- image
- slider
- progress
- switch
- checkbox
- list/scroll view
- text input

The external surface is the architecture boundary that lets application
widgets, `MediaView` and `WebView` share final composition without exposing
their private implementation types:

```text
                 crtui scene
                     |
        +------------+------------+
        |            |            |
      Widgets     MediaView      WebView
        |            |            |
      LVGL        crtmedia      WebKit
        |            |            |
        +------------+------------+
                     |
                   crtgfx
```

Video can remain GPU-backed rather than passing through an LVGL CPU
framebuffer. The base WebView supplies CPU-painted frames; optional GPU final
composition and the owned GPU worker's upload path do not make WebCore a GPU
renderer or turn the base transport into zero-copy.

See [docs/acceptance/crtui_acceptance.md](docs/acceptance/crtui_acceptance.md).

---

## Web Runtime

The Web layer is a **WebKit CRT Port**.

The goal is not to expose WPE or WebKit types directly to applications.

Applications use CRT-owned surfaces:

```text
crtweb runtime
crtweb view
crtui WebView
```

while WebKit is integrated through `PlatformCRT`.

The acceptance document owns the completed bring-up sequence and exact native,
cross-build and device limits. Application code does not link private WebKit
types or assume that process separation provides a security sandbox. Release
assembly remains separate from implementation acceptance and owner approval.

QuickJS is no longer a runtime stage prerequisite.

WebRTC is also intentionally deferred until an actual Web/application consumer requires it.

See:

- [docs/acceptance/crtweb_acceptance.md](docs/acceptance/crtweb_acceptance.md)
- [docs/porting/crtweb_porting.md](docs/porting/crtweb_porting.md)

---

## Repository Layout

```text
include/          Bionic-compatible public headers
libc/             libc, PAL, startup, OS/architecture backends
libm/             math runtime
libdl/            dynamic-loading API and host backends
libstdc++/        bootstrap ABI shim and imported libc++ integration
shell/            tiny shell, mksh, Toybox, awk
libcrtgfx/        window/input/framebuffer and Skia/GPU integration
libcrtmedia/      media, capture/encode, streaming and FFmpeg integration
libcrtui/         application-facing UI API and LVGL adapter
libcrtweb/        Web Runtime: WebKit pins, PlatformCRT overlay, contracts and tests
porting/recipes/  pinned upstream porting recipes
tools/            wrappers, builders, packaging and porting automation
libc/tests/       libc/PAL/shell/ABI/integration tests
libstdc++/tests/  C++ ABI-boundary tests
libcrtgfx/tests/  window/input/software/GPU/Skia tests
libcrtmedia/tests/ media/codec/audio/capture/network tests
docs/             design, policy, roadmap and acceptance records
```

`libcrtweb/` holds WebKit pins/provenance (sources are fetched, not vendored),
JavaScriptCore/WPE reference tests, the `PlatformCRT` overlay, surface contracts,
public `crtweb` API/WebView and process tests. The isolated `06-web` builder
lives under `tools/`.

---

## Documentation

Start here:

- [Runtime roadmap](docs/design/runtime_roadmap.md)
- [Current status](STATUS.md)
- [Current work queue](TODO.md)
- [Current-month history](HISTORY.md) and [monthly archive](docs/history/README.md)
- [FAQ](docs/guides/faq.md)
- [Project meaning](docs/design/project_meanings.md)

Runtime/application layers:

- [crtui acceptance](docs/acceptance/crtui_acceptance.md)
- [crtweb acceptance](docs/acceptance/crtweb_acceptance.md)
- [crtweb porting plan](docs/porting/crtweb_porting.md)
- [Graphics API policy](docs/design/libcrtgfx_api_policy.md)
- [Media API policy](docs/design/libcrtmedia_api_policy.md)
- [Hardware decode acceptance](docs/acceptance/crtmedia_hardware_decode_acceptance.md)
- [Zero-copy decode acceptance](docs/acceptance/crtmedia_zero_copy_decode_acceptance.md)
- [Encode and capture acceptance](docs/acceptance/crtmedia_encode_capture_acceptance.md)
- [Networking acceptance](docs/acceptance/crtmedia_networking_acceptance.md)

Build/distribution:

- [Distribution stages](docs/guides/distribution.md)
- [Dev SDK 0.6.0 release evidence](docs/acceptance/release_qualification.md#dev-sdk-060-public-releases-r06-03-r06-04-2026-12-10)
- [Full SDK 0.6.0 serial 2 release evidence](docs/acceptance/release_qualification.md#full-sdk-060-serial-2-public-releases)
- [Preview and Full SDK release scope](docs/guides/release_preview.md)
- [Sysroot porting](docs/porting/sysroot_ports.md)
- [C++ runtime](docs/design/cxx_runtime.md)
- [Porting status](docs/porting/porting_status.md)

---

## Project Status

The signed Dev SDK and Full SDK 0.6.0 are released, but CRT remains pre-1.0
and does not claim universal platform or device support. The owning
[acceptance documents](docs/README.md#acceptance-contracts-and-measured-evidence)
record measured scope and limitations. [TODO](TODO.md) tracks active and planned
work. [HISTORY](HISTORY.md) and the [monthly archive](docs/history/README.md)
record completed work. [STATUS](STATUS.md) is a dated
snapshot and is updated separately, not automatically by this README.

---

## License And Provenance

CRT contains project-owned code plus imported and externally built upstream components.

Project-owned code and documentation are licensed under the Apache License,
Version 2.0 (`Apache-2.0`), unless otherwise noted. See [LICENSE.md](LICENSE.md)
for the license text and the boundary between project-owned and imported code.

Each component retains its applicable license and provenance requirements.

Bionic/OpenBSD-derived imports are tracked under `third_party/`. External runtime, graphics, media, UI, shell, and porting dependencies have project-owned recipe/import metadata alongside their integration.

The WebKit stage keeps WebKit/JSC/WebCore provenance and license obligations explicit and separate from CRT-owned platform adapter code.

---

## In One Sentence

> **CRT is a native application runtime for embedded Linux products that lets the same C/C++ application stack run directly on Linux, Windows, and macOS — from the runtime and GPU up through media, networking, UI and optional Web embedding.**

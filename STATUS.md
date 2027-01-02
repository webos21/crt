# Project Status

This file is the current, evidence-based project snapshot. It intentionally
does not repeat the implementation diary in [`HISTORY.md`](HISTORY.md), the
open work queue in [`TODO.md`](TODO.md), or the per-port matrix in
[`docs/porting/porting_status.md`](docs/porting/porting_status.md).

Dev SDK, CLI and editor evidence reviewed on **2026-12-14** at CRT
`638eacb7`, CRT-CLI `addba79` and `crt-vscode` `8ccdf36`. Earlier results retain
their original artifact and host scope. Full SDK 0.6.0 serial 2, its CLI 0.7.0
adoption and the installed editor replays were reviewed on **2026-12-31** at CRT
`526acbf4`, CRT-CLI `9bac4ad` and `crt-vscode` `9620198`. Post-release fixes
and external Examples coverage were reviewed on **2027-01-02** at CRT
`317d49bc`, CRT-CLI `1faadd9` and `crt-examples` `dd0710c`. Other entries
keep their original evidence dates.

## Released: Full SDK 0.6.0

- **Full SDK 0.6.0 serial 2 (2026-12-29).** Five signed, non-latest GitHub
  releases of cumulative stage `06-web` with install metadata and a portable
  toolchain contract, for Linux/x86_64, Linux/aarch64, macOS/arm64, Windows/x64
  and Windows/arm64, all from producer `9259232b`.
  [Downloads](README.md#download-full-sdk-060) ·
  [Release identities](docs/acceptance/release_qualification.md#full-sdk-060-serial-2-public-releases).
  The original serial-less releases (2026-12-26, producer `1bc2a3d3`) remain
  published; the CLI cannot install them.
  [Original identities](docs/acceptance/release_qualification.md#full-sdk-060-public-releases-sdk-023b).
- **Qualification.** Full SDK CI built the five targets natively and replayed
  each extracted archive on a fresh runner: the CRTUI pixel/CJK renderer and the
  CPU browser's loading, pixels, script execution and worker cleanup.
- **Consumer scope.** The public CLI 0.7.0 acquired each serial 2 and ran Dev,
  UI and Web applications on all five hosts. The signed VSIX 0.5.0 passed
  installed UI/Web launch and Run cancellation on Linux/x86_64 (Wayland),
  macOS/arm64 and Windows/x64, without a new VSIX.
  [Handoff record](docs/acceptance/release_qualification.md#full-sdk-060-consumer-handoff-sdk-024d-sdk-024e) ·
  [Native editor evidence](https://github.com/webos21/crt-vscode/blob/main/STATUS.md#verified-editor-hosts-full-sdk).
- **Limits.** External compiler and OS SDK required. The CI replays run without
  a desktop session and do not cover GPU, window or media hardware behaviour.
  Windows/x64's editor Web replay used a short temporary path.
  The installed VSIX is not qualified on Linux/aarch64 or Windows/arm64.
  The Windows FFmpeg relink commands name Windows SDK 10.0.26100.0 import
  libraries by path.

- **Post-release Windows fixes.** The [long-temp fallback and launch diagnostics](docs/history/HISTORY-2026-12.md#windows-long-temporary-paths)
  and the [WebView relative-font fix](HISTORY.md#2027-01-02) passed targeted
  Windows x64 source replays with rebuilt components in an SDK copy. The
  signed Full SDK serial 2 does not contain them. Public replay and font-cache
  work stay in [Planned](TODO.md#planned).
- **Independent samples.** [CRT Examples and Showcase](https://github.com/webos21/crt-examples/blob/main/docs/compatibility.md#verified-coverage)
  passed headless verification on five hosts; package relocation was exercised
  on Linux/x86_64. The desktop evidence, including Windows Web text and GPU
  limits, is separate.

## Released: Development SDK 0.6.0

- **Dev SDK 0.6.0 (2026-12-10).** The five original signed GitHub releases cover
  Linux/x86_64, Linux/aarch64, macOS/arm64, Windows/x64 and Windows/arm64.
  All are from producer `18efe628`; the 30 payloads and their 30 signatures
  were verified after public download. See the [host downloads](README.md#download-development-sdk-060)
  and [release identities](docs/acceptance/release_qualification.md#dev-sdk-060-public-releases-r06-03-r06-04-2026-12-10).
- **Windows replacement SDKs (2026-12-12).** The signed `+windows.x64.2` and
  `+windows.arm64.2` releases from `3d051f66` add console Ctrl-C delivery. Each
  replacement passed public download, signature and installed-content verification.
  [Windows x64](docs/acceptance/release_qualification.md#windows-x64-console-ctrl-c-dev-sdk-replacement-2026-12-12) ·
  [Windows arm64](docs/acceptance/release_qualification.md#windows-arm64-console-ctrl-c-dev-sdk-replacement-2026-12-12).
- **Qualification.** The candidate passed the five-host ABI gate against
  signed 0.5.0, the Linux old-consumer replay and the minimum macOS 15 job.
  The production archives passed native C/C++ project workflows. Packaged
  `curl` DNS and HTTPS were exercised on all five rehearsal drafts and on the
  Linux/x86_64 public archive; the other public archives were not rerun for
  that specific check. [Candidate evidence](docs/acceptance/release_qualification.md#dev-sdk-060-candidate-qualification-r06-02-2026-12-10).
- **Consumer scope.** The signed public CLI 0.6.0 passed C/C++ and zlib 1.4
  replays on all five hosts with the published SDKs and signed Host Tools.
  The installed VSIX 0.5.0 passed with CLI and SDK 0.6.0 on Linux/x86_64,
  macOS/arm64 and Windows/x64, including application Run cancellation.
  [CLI compatibility ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#cli-060-release-artifacts-with-the-public-dev-sdk-060-on-five-hosts-2026-12-13) ·
  [Verified editor hosts](https://github.com/webos21/crt-vscode/blob/main/STATUS.md#verified-editor-hosts-dev-sdk).
- **Release limits.** `dev` at `02-cxx`, not Full; external compiler and OS SDK
  required. macOS requires 15.0 or later. zlib 1.4 and curl 8.24.0 were reviewed
  for advisories, not the rest of the bundled ports. Windows consumers linked
  against the 0.5.0 zlib import library must relink for the renamed DLL.
  Publisher signatures are per-file, not platform code signing or notarization.
  [Release notes](docs/releases/release_notes_v0.6.0_dev_sdk.md) ·
  [Previous 0.5.0 closeout](docs/acceptance/release_qualification.md#dev-sdk-050-production-runtime-and-compatibility-closeout-2026-12-02).

## Current Baseline

### CRT/PAL

- The project provides a Bionic-compatible rebuild-oriented runtime for
  Linux, macOS, and Windows. It is not a glibc binary-compatibility layer, a
  WSL/container replacement, or an Android APK runtime.
- The default workflow builds and tests only the C stage. Explicit cumulative
  distributions then add C++, Simple Graphics, advanced Graphics/Media, and
  `05-ui` (`crtui`, accepted on all three hosts) under `out/<preset>/dist/`.
  `06-web` now has the public `crtweb` API/WebView and predecessor-only SDK
  packaging within the accepted host/device scope described below
  (the superseded `05-js`/`libcrtjs` skeleton was removed on 2026-09-29).
- No distribution bundles LLVM/Clang/LLD. Desktop and embedded consumers
  provide the host or vendor toolchain; CRT supplies the staged sysroot,
  startup/runtime objects, wrappers, configuration, and manifest.
- Public headers and ABI policy follow Bionic/Linux shapes. Host SDK details
  stay behind per-host PAL adapters, including the Windows LLP64 boundary.
- The rootfs contains the project-built mksh and audited toybox applets. The
  same shell/toolchain environment is used by porting tests rather than
  silently falling back to the host libc or shell.
- Dev SDK 0.6.0 includes Windows child exit reporting, cooperative `SIGTERM`
  for owned CRT children and groups, and Toybox `timeout`. With the signed `.2`
  SDKs the published CLI 0.6.0 also cancels running owned jobs on console Ctrl-C
  and reaps their descendants on both Windows architectures.
  [Signal closeout](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L617-L701) ·
  [Public CLI replay scope](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L390-L396).
- The imported LLVM runtime path builds libc++abi and libc++ on all three
  hosts, plus project-owned libunwind on Linux and Windows. macOS deliberately
  uses libSystem's unwinder. Static and shared C++ smoke tests, including RTTI
  and exceptions, have passed on each host. Windows uses the documented
  DWARF-CFI exception policy rather than relying on a separate SEH-only C++
  runtime model.
- The core source-porting queue through curl, plus the upper-runtime FreeType
  and FFmpeg ports, has static and shared coverage on Linux, macOS, and
  Windows. The authoritative package-by-package state is
  [`docs/porting/porting_status.md`](docs/porting/porting_status.md).
- The current project-owned allocator remains the bootstrap/reference
  implementation. Windows/x86_64, macOS/arm64, and Linux/aarch64 have current-
  schema baseline/contention data; Linux also passed focused correctness,
  fragmented-fork, diagnostic-fault, and Host ABI firewall validation. No
  tested host triggered the replacement envelope, so Scudo remains a
  conditional production candidate rather than a selected replacement.

### libcrtgfx

The software/CPU graphics baseline is complete on all three hosts:

- `crtgfx/window.h` exposes a multi-window software-frame, event, damage, and
  presentation boundary. Resize, close, focus, expose, scroll, DPI-scale, and
  asynchronous frame-complete events are part of the common contract.
- Windows uses a Win32 host adapter, macOS uses Cocoa through the Objective-C
  runtime C ABI, and Linux uses a real Wayland client speaking core protocol
  plus stable `xdg-shell`.
- `crtgfx_window_begin_frame()`/`crtgfx_window_end_frame()` present the same
  BGRA8888-premultiplied software buffer shape on every host.
- The frame contract rejects nested `begin_frame()` calls, tracks framebuffer
  generation across resize, accepts damage rectangles, and is exercised across
  repeated submissions. Linux retains each submitted `wl_shm` buffer until its
  real `wl_buffer::release`; macOS copies into host-owned presentation storage;
  Windows uploads damage rectangles into a real D3D11/DXGI flip-model swap
  chain.
- `crtgfx_window_poll_event()` delivers keyboard and pointer input on all
  three hosts. Linux uses `wl_seat`/`wl_keyboard`/`wl_pointer` with the
  project-built xkbcommon port; Windows translates window messages; macOS
  translates `NSEvent` input. The common keycode contract uses evdev-style
  keycodes and emits UTF-8 text events.
- A deterministic synthetic-event test covers ordering, queue overflow,
  per-window isolation, repeated create/destroy, and event/frame independence
  without requiring desktop input automation.
- Skia `m148` builds with the CRT sysroot and imported libc++, and renders
  into the software frame through a real CPU-raster `SkSurface`/`SkCanvas`.
- FreeType-backed text rendering uses Skia's real custom-directory font
  manager and the bundled DejaVu Sans Mono asset. The raster smoke verifies
  that `drawString()` changes pixels, and the interactive keyboard demo draws
  typed text on screen.
- The native window, repeated software presentation, keyboard/mouse input,
  Skia CPU raster, and FreeType text path have been exercised on real macOS,
  Linux, and Windows systems.
- A separate headless Skia CPU suite covers paths, transforms, clipping,
  save/restore/layers, representative shader/blend behavior, raw raster images,
  and invalid numeric/surface inputs.
- The common opaque GPU device/surface/frame/fence contract is implemented.
  Ganesh renders through Vulkan on Linux, D3D12 on Windows, and Metal on
  macOS. The low-level GPU presentation path and resize/swapchain recreation
  have been verified on all three hosts. Packaged Skia/Ganesh live
  presentation now passes on Linux/aarch64 after removing a mixed static/
  shared CRT C++ runtime link from the standalone example; Windows and macOS
  also pass the packaged live path. The earlier CRT-libc/glibc symbol
  collision remains fixed with CRT's private `CRT_1.0` ELF namespace on both
  aarch64 and x86_64. The final fresh Linux/aarch64 run selected lavapipe and
  passed the live Skia presentation three times with Vulkan validation off and
  three times with validation on; the acquired-image semaphore is explicitly
  consumed by Ganesh before rendering. The prebuilt shared-runtime packaged
  binary (`examples/bin/crtgfx_skia_gpu_window_demo`, distinct from the
  standalone example rebuilt from source above) also presents live on
  Linux/aarch64 now, after giving `libdl.so` the same `CRT_1.0` ELF
  symbol-version namespace as `libc.so`; a direct packaged-binary smoke
  covers it in the isolated 04-stage acceptance run. Live Ganesh/Vulkan
  presentation is now also verified on a **physical** Linux GPU (Intel UHD
  630, native x86_64 Ubuntu desktop, 2026-09-22), passing the same
  pixel-exact/mid-stream-resize contract (`resize_frame=2 pixel_check=pass
  post_resize_present=pass`) as the isolated `04-gfx-media` stage's own
  acceptance run; the Linux/aarch64 VM (lavapipe) remains the recorded
  cross-host stage-build baseline.
- The `crtgfx_gpu_device`/`crtgfx_gpu_surface` backend-object boundary is
  hardened and closed (2026-09-17..18, [`archived HISTORY.md`](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md)): both are now a fixed
  common representation (refcount/backend tag/ops table/opaque backend-state
  pointer) with no `CRTGFX_HAVE_*`-conditional layout, dispatched through a
  per-backend operations table; Vulkan/D3D12/Metal concrete device/surface
  state lives only inside its own owner. Skia and every generic test reach
  native state only through narrow borrowed views/transitions or a private,
  backend-neutral test-control surface -- never a native handle or private
  struct layout directly. Verified with a source-boundary regression guard
  plus a bounded `crtgfx-boundary-acceptance` gate (fresh cumulative `02-cxx`
  dist + binary-import/public-ABI/Host-ABI-firewall/backend-boundary/GPU/
  synthetic-event checks in an enabled tree, then static+shared common
  wrappers with no concrete backend object in a clean
  `CRTGFX_ENABLE_GPU_BACKEND=OFF` tree) green on macOS/arm64, Linux/aarch64,
  and Windows/x64.
- Machine-checkable live-presentation pixel evidence is closed on every
  required host against one frozen, backend-neutral acceptance contract
  (`docs/acceptance/libcrtgfx_live_presentation_acceptance.md`, 2026-09-18): a real
  `SkSurface::readPixels()` check against the shared reference scene on the
  live swapchain/layer-backed Ganesh surface, for both a plain 5-frame run
  and a 5-frame run with a scripted mid-stream `900x520` resize (the second
  presented frame is always the first to reflect the new extent). Passing on
  Linux/aarch64 (Vulkan, reference host), macOS/arm64 (Metal, confirming the
  `backing_size`-authoritative rule against real Retina `900x520 ->
  1800x1040` scaling), and Windows/x64 (D3D12, `backing_size` matching
  `requested_size` 1:1 on this session's non-scaled display). macOS/x86_64
  native live execution was retired from the acceptance matrix (Apple
  Silicon/macOS 27+ only) rather than left as an unverified gap.

Full font shaping/fallback/ICU, a full Wayland compositor, and a Chromium
Ozone backend are not completion claims.

### libcrtmedia

The first FFmpeg-backed software-media baseline is complete on all three
hosts:

- `crtmedia_frame` describes packed RGBA/BGRA and planar YUV420P CPU video,
  including plane geometry, stride, color range/space, timestamp, and explicit
  release ownership. Deterministic conversion covers BT.601, BT.709, and
  BT.2020 limited/full-range YUV-to-RGB.
- `crtmedia_audio_buffer` describes owned interleaved S16/float PCM output.
- The synthetic CPU-frame-to-Skia bridge has passed on Linux, macOS, and
  Windows.
- The opt-in FFmpeg 8.1.2 build is LGPL-only and intentionally narrow: local
  file input, MOV/MP4/M4A plus WAV/MP3 demux support, H.264 and MPEG-4 video
  decode, AAC/MP3/PCM audio decode, the built-in MPEG-4 software video encoder,
  and MP4 muxing. FFmpeg types do not appear in public `crtmedia` headers.
- `crtmedia_demux_test` performs a real WAV/PCM demux/decode round trip and has
  passed on all three hosts. FFmpeg was re-verified on macOS after the
  `pthread_create()` fix with pthread support enabled.
- The public format/extractor/codec split is implemented. The extractor owns
  demux-only track/sample access, while asynchronous codec queues own software
  decode/encode and explicit output-buffer release. `crtmedia_muxer` owns the
  independent MP4 track/start/write/finish lifecycle.
- `crtmedia_player` supplies the software playback state machine, clocks,
  seek/reset behavior, bounded render planning, and CPU-frame delivery.
- Host audio sinks are implemented and exercised through WASAPI on Windows,
  raw ALSA or PulseAudio-compatible output on Linux, and CoreAudio on macOS.
- Opt-in hardware H.264 decode (`CRTMEDIA_FORMAT_KEY_PREFER_HARDWARE_DECODE`)
  delivers each decoded frame into the same CPU-resident `crtmedia_frame`
  through FFmpeg hwaccels, with software decode remaining the default and the
  fallback. It now has real-hardware evidence on **all three hosts**:
  **macOS/arm64 (VideoToolbox)**, **Windows/x64 (D3D11VA, Intel UHD 630)**, and
  **Linux/x86_64 (VA-API, physical Intel UHD 630, native Ubuntu desktop,
  2026-09-22)** all report the frozen `crtmedia_hw_decode_test` `RESULT` line
  (`hw_frame_observed=yes cpu_transfer=pass frame_count=25 fallback=no
  eos=pass clean_exit=pass`), decoder flush/reuse, and a 15-cycle
  create/decode/EOS/release lifecycle; full `ctest` was 132/132 on the Linux
  run. `crtmedia_codec_is_hardware_accelerated()` is true only after a real
  hardware frame has been downloaded, never merely because a hardware device
  was created. Closing Linux needed four real, non-VA-API-specific
  build-environment/toolchain fixes (a GNU Binutils `ar`/`ranlib`/`nm`
  IFUNC-relink segfault, a `PKG_CONFIG_PATH` gap hiding the host's own
  `libva.pc`, a new `-fcrt-real-linux-sdk` `crt-cc` sentinel for `<va/va.h>`,
  and linking the real host `libva.so`/`libva-drm.so`); see
  `docs/acceptance/crtmedia_hardware_decode_acceptance.md` and [`archived HISTORY.md`](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md)'s 2026-09-22
  entry. No platform-native decoded surface is part of the public ABI.
- Zero-copy decoded-texture interop is complete on all three hosts. macOS/
  VideoToolbox -> Metal and Linux/VA-API dma-buf -> Vulkan pass direct
  zero-copy. Windows/D3D11VA -> D3D12 passes the documented no-CPU-readback
  GPU-copy fallback. Common lifecycle stress, installed/package acceptance,
  pixel/resize checks, and exact per-host interop reporting are closed; see
  `docs/acceptance/crtmedia_zero_copy_decode_acceptance.md` and [`archived HISTORY.md`](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md) 2026-09-27.
- Encode and capture is complete on Linux/x86_64, macOS/arm64, and
  Windows/x64. The common capture ABI feeds V4L2, AVFoundation, and Media
  Foundation backends; software MPEG-4 plus VA-API, VideoToolbox, and Media
  Foundation H.264 encoders pass mux/decode-back checks with the same
  microsecond timestamp and ownership contract. Deterministic discontinuity
  tests and 15-cycle capture/encode lifecycle gates are closed, including a
  real Linux UVC camera and all three hardware encoders. Each host also passed
  a fresh isolated `04-gfx-media` rebuild with installed consumers,
  dependency/RPATH audit, `verify_dist.py`, and atomic publication; see
  `docs/acceptance/crtmedia_encode_capture_acceptance.md` and [`archived HISTORY.md`](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md) 2026-09-27..28.

- Networking and streaming is complete on Linux/x86_64, macOS/arm64, and
  Windows/x64. `libcrtmedia` owns a bounded, cancellable transport queue with
  no socket/TLS dependency, an HTTP input path (Range-capable and chunked
  non-seekable) under the extractor, and an HTTP upload sink that carries
  fragmented MP4 through a hard-bounded queue (`crtmedia_muxer_create_for_url`).
  Reconnect resumes only with `Range` plus `If-Range` and accepts a response
  only when it is a `206`, the `Content-Range` start matches, and the entity
  validator is unchanged; retries are bounded, a changed resource is a protocol
  error (never spliced), and output never auto-resumes. HTTPS is verify-on by
  default with a caller-supplied CA (`crtmedia/tls.h`) and a loopback
  correct-CA/wrong-CA/wrong-SAN matrix that also gates the upload path.
  Connect/stream/cancel/reconnect/destroy stress audits sockets, threads, and
  native handles, and each host passed a fresh isolated `04-gfx-media` rebuild
  with the curl/mbedTLS/zlib layer, an installed `examples/media-stream`
  consumer, `verify_dist.py`, and atomic publication. FFmpeg's own network
  stack stays disabled; libcurl sits under the CRT-owned contract. Loopback and
  IP-literal fixtures keep the minimal IPv4/UDP resolver out of the streaming
  path. See `docs/acceptance/crtmedia_networking_acceptance.md` and [`archived HISTORY.md`](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md)
  2026-09-28..29.

This evidence does not yet prove production-complete seeking/track selection,
adaptive streaming (HLS/DASH), RTSP, or realtime/WebRTC behavior.

### libcrtui

The application UI layer (`05-ui`) is accepted on Linux/x86_64, macOS/arm64,
and Windows/x64 (Tranches 0-7, `docs/acceptance/crtui_acceptance.md`):

- `libcrtui` is a CRT-owned API: no LVGL type appears in a public header, and the
  shared library exports exactly the declared `CRTUI_API` functions (68 at the
  last Windows count, `lvgl_exports=0`), checked by `crtui_privacy_test`. LVGL
  9.6.0 is fetched at build time (pinned, SHA-256 verified), compiled privately,
  and used only as a software renderer into a caller-owned BGRA8888 buffer.
- The CRT model owns the widget tree, layout, events, focus and hit-testing.
  Layout is free, Row, Column, Stack, and scrolling (ScrollView/List) with
  margin, padding, gap, alignment and grow; styling is a CRT-neutral mask
  (colors, border, radius, opacity, font, text alignment). The v1 widgets are
  Window, Container, Text, Button, Slider, Progress, Switch, Checkbox, Image,
  List/ScrollView and TextInput. Contract, layout, surface, input and render
  tests pass headless and with LVGL on every host.
- Input arrives through the `crtui/crtgfx.h` adapter: keys, committed text
  (UTF-8), pointer, wheel, resize, DPI and focus loss (which cancels an in-flight
  press). Focus navigation is spatial. The evidence is scripted events through
  the same queue real events use; interactive device input is not automated.
- A producer-neutral external-surface scene (stable ids, clip, opacity, z-order,
  damage) is composed by `crtgfx`/Skia in the final present (`crtui_skia`
  companion, kept out of core `libcrtui`). `MediaView` binds a hardware-decoded
  `crtmedia` GPU frame to that scene (`crtui_skia_media`) with balanced frame
  ownership: zero-copy on Linux and macOS, measured GPU-copy on Windows, real
  H.264 clip, real windows.
- `05-ui` is packaged in-tree (`crt-ui-dist`) and built in isolation from the
  isolated `04-gfx-media` SDK (8/8 stage tests, installed `examples/ui-basic`
  rebuilt externally, packaged demo, `verify_dist.py`, atomic publish; Windows
  132 s, macOS 49 s, Linux 24 s, also from paths with spaces). LVGL is declared as
  a private static dependency with its MIT notice. The same work added relocation
  of text files (`.pc`, `.la`, `*-config`) that bake the isolated 04 staging
  path, now rejected by `verify_dist.py` and verified on all three hosts (on
  Windows the path is baked in the `/c/...` spelling).

### libcrtweb

The WebKit CRT Port (`PlatformCRT`) is accepted through Tranches 0-10 within
the recorded scope. The owner approved public releases on 2026-10-22; this is
not evidence that a new release has been published. Original gates, artifact
identities and limitations belong to
[Web acceptance](docs/acceptance/crtweb_acceptance.md#tranche-10-closure-and-owner-release-approval-2026-10-22).

- The product pin is WPE WebKit 2.54.6 with source/patch correspondence,
  notices, SPDX composition and a version-bound advisory snapshot. The original
  native Linux WPE reference remains a separate baseline, not the CRT product.
- JavaScriptCore has interpreter, Baseline/DFG/FTL, WebAssembly, profiler and
  lifecycle/Host ABI evidence. This does not turn every later Web/device gate
  into a four-architecture pass.
- Public `crtweb` runtime/view APIs and the `crtui` WebView provide painting,
  input, navigation, website data/cookies, downloads, dialogs/popups and
  composition/commit/cancel through the CRT-owned boundary. WebKit types stay
  private; multiple runtimes and bounded child recovery/teardown are exercised.
- Network trust, CRT media playback and permission-gated capture, final GPU
  composition and the owned GPU-resource worker are integrated. GPU backends
  use Vulkan, D3D12 or Metal with explicit lifetime/synchronization contracts;
  CPU, synthetic, physical-device and fallback evidence remain distinct.
- Isolated SDK builds use an installed option-ON predecessor, not producer
  runtime objects. Installed/relocated browser and external consumers,
  dependency/runtime audits and `verify_dist.py` are part of acceptance.

### Distribution and Host Scope

This is the packaging/consumer snapshot, not a general support or all-devices
matrix. A completed historical replay does not certify every new build.

Ordinary Media/UI packaging and relocated shared-runtime consumption are
verified for the minimum, full, Skia-only and FFmpeg-only layouts on
macOS/arm64 and both Windows architectures. The Windows/arm64 Skia build uses
the pinned x64 `gn.exe` as a host tool under emulation; the SDK and consumers
are native ARM64. Linux retains the verified minimum/full layouts and the
early refusal of single-closure configurations. These local packages are
not the published Dev or Full releases.
[Packaging policy and evidence](docs/guides/distribution.md#mediaui-package-options).

| Host/architecture | Lower stages and relink | `06-web` evidence and limits |
| --- | --- | --- |
| Linux/x86_64 | Regenerated SDKs; isolated stage/relink evidence | Native isolated SDK, installed/relocated consumers; later `04 -> 05 -> 06` chain and scoped installed-device gates |
| macOS/arm64 | Regenerated SDKs; isolated stage/relink evidence | Native isolated `04 -> 05 -> 06`, relocation, consumer and runtime checks |
| Windows/x64 | Regenerated SDKs; isolated stage/relink evidence | Native isolated SDK, fresh predecessor/space-path replay, external consumers and PE Host ABI checks |
| Linux/aarch64 | Regenerated `01-c..05-ui`, native isolated `03 -> 04 -> 05`, relink evidence | Earlier x86_64-host cross package plus later native Full SDK build and extracted replay; older guest audio/GPU/VA limits remain scoped to those runs |
| Windows/arm64 | Regenerated `01-c..05-ui`, isolated `03 -> 04 -> 05`, relink with packaged FFmpeg | Later native Full SDK build and extracted replay; lower-stage VM skips are not hardware acceptance |

The inherited C/C++/shell notices, generated LGPL source offer, corresponding
source tooling and shared-libcrtmedia relink kits are implemented. SDK
regeneration and owner review are complete for the supported scope; the
[LGPL guide](docs/guides/lgpl_source_offer.md#5-decisions) owns those decisions.
Exact native results remain in the original acceptance records, not copied
as new test results here.

The [Full / Development SDK split](docs/acceptance/sdk_split_acceptance.md) is
complete across the five native pairs at their recorded baselines. Full follows
the cumulative stages; Development is `02-cxx` plus declared CLI dependencies,
including zlib, Mbed TLS, curl, JSON/SHA-2 and now xz/liblzma. It has no
graphics/media/UI/Web content. Its profile, external
source-hidden consumers and S5 handoffs are distinct from release qualification
and later CLI adoption. Windows/arm64 uses Full `05-ui` as its reference.

**SDK -> CLI contract.** Development-SDK releases carry install metadata and a
portable toolchain contract (`@OS_SDK@`, the host OS SDK is recorded as a kind
only). The separate [crt-cli](https://github.com/webos21/crt-cli) installs such
an SDK into an immutable shared store, keeps the contract beside it and lets a
project select the SDK by identity (`crt.lock` format 1). That path was replayed
natively on all five pairs (Linux x86_64/aarch64, macOS/arm64, Windows
x64/arm64) from rehearsal releases of committed CRT trees, with a self-built
SDK-only CLI; every record is in
[SDK split acceptance](docs/acceptance/sdk_split_acceptance.md) and the CLI's
`docs/acceptance/sdk_install_acceptance.md`. Those rehearsals remain separate
from the [public Dev SDK releases](#released-development-sdk-060). SDK updates,
CLI self-upgrade and Full-stage installation are not part of this release.

The CLI supports native `dev` selection, installation-time receipt pins,
explicit repair, first-build binding and caller-pinned HTTPS acquisition. These
have per-host records in [SDK acceptance](docs/acceptance/sdk_split_acceptance.md)
and CLI installation acceptance. Windows/x64's earlier concurrent-install crash
was fixed in the pinned libunwind recipe and replayed with the fixed SDK; its
old failure is retained. General profiles/Full installation and built-in
default publisher trust remain separate; external LLVM/OS SDKs are prerequisites.

Signed Host Tools 0.6.0 are separate public releases for all five host pairs.
CLI Integration pins these bundles and exercises the five source-port suites.
The relocated Windows shells passed cooperative `SIGTERM` tests. The public
Windows bundles use static tools. The earlier private-DLL and Preview D1
replays retain their original baselines.
[Producer publication](docs/acceptance/host_tools_acceptance.md#host-tools-060-publication-2026-12-11) ·
[CLI pin adoption](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#host-tools-060-pin-adoption-2026-12-11).

The [public Dev SDK and CLI 0.6.0](#released-development-sdk-060) are separately
versioned releases. CRT SDK Integration now uses the published CLI 0.6.0 to
smoke new SDK candidates. [SDK Integration](https://github.com/webos21/crt/actions/runs/49115725933).
The Preview results
remain useful as [historical qualification](docs/acceptance/release_qualification.md#sign-before-publishing-qualification-2026-11-25)
and as the signed comparison baselines in the production ABI reviews.

The 0.5.0 Windows SDKs include the corrected C shared-provider and C++ public
compile policies, and the PAL descriptor and path-stream fixes. The
[C++ policy](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L812-L819)
keeps the POSIX/Bionic header persona private to CRT's port shims and
preserves the Windows libc++ filesystem types. Earlier native fixture results
remain tied to their candidate identities. CLI CI pins the public 0.6.0 SDKs,
including both Windows replacements.

**Release state.** The old `v0.4.0-preview.1` GitHub binary release was withdrawn;
its source tag remains. The owner's `web_public_release.approved: true`
record accepts only the recorded native/cross-packaging scope. Failed
advisory checks, a stale micro pin, expired support grace or unrelated blockers
still prevent publication. Existing development SDKs keep their recorded
candidate decisions; new artifacts must embed the approval and pass current
release checks. The [local assembly rehearsal](docs/acceptance/release_qualification.md)
records the clean frozen producer, native Dev/Full collectors and separate ARM
cross scope at WebKit 2.54.2. The later
[Tranche 1.7 selection](docs/acceptance/release_qualification.md#common-source-candidate-selection-2026-11-02)
repairs cache validation and selects new canonical Linux 02/03 source candidates;
older variants remain historical. Neither that selection nor later D2 rehearsal
assets constitute a newly promoted public upload set.
The replacement Full/graphics release is
[Full SDK 0.6.0](#released-full-sdk-060).
[Release scope and prerequisites](docs/guides/release_preview.md#05-ui-and-06-web).

## Verification Model

### Default Workflow

The normal host check is:

```text
cmake --workflow --preset <host-preset>
```

It configures, builds, and runs the C-stage CTest suite. Upper layers use their
explicit `*-build`, `*-test`, and `*-dist` targets. The CI matrix also
covers Linux aarch64/x86_64, Windows aarch64/x86_64, and macOS. Exact test
counts are intentionally not frozen in this document because adding a test
would otherwise make the status text stale; the workflow result is the source
of truth.

### Graphics Checks

| Evidence | Automated | Requires a real desktop/user |
| --- | --- | --- |
| Multi-window creation and software frame lifecycle | `crtgfx_window_smoke` | visible animation via `crtgfx_window_demo` |
| Event ordering, overflow, isolation, and repeated lifecycle | `crtgfx_synthetic_event` | native event translation remains manually inspectable |
| Skia CPU raster and FreeType ink pixels | `crtgfx-skia-smoke` / `crtgfx_skia_raster_smoke` | visual text quality is manually inspectable |
| Broader deterministic Skia CPU drawing | `crtgfx_skia_cpu_coverage` | compare with the per-host GPU smoke |
| Keyboard and pointer event translation | synthetic common-queue coverage plus host adapter tests | `crtgfx_keyboard_interactive` |
| Skia-backed interactive typed text | one-command `crtgfx-keyboard-interactive-skia` build | run the resulting interactive binary |
| Wayland source/toolchain integration | `crtgfx-wayland-smoke` | Linux host adapter needs a reachable compositor for the live path |

### UI Checks

| Evidence | Automated |
| --- | --- |
| Contract: errors, lifetime, threads, events, focus, geometry | `crtui_contract_test` |
| Layout, style and v1 widget behavior (headless) | `crtui_layout_test` |
| External-surface scene: clip, opacity, z-order, damage, hit-test | `crtui_surface_test` |
| Input and focus through the `crtgfx` adapter | `crtui_input_test` |
| LVGL pixels, state changes, resize, lifecycle | `crtui_render_test` |
| LVGL stays private: headers, exports, sample | `crtui_privacy_test` |
| Real GPU final composition and MediaView with a real H.264 clip | `crtui_surface_compositor_test`, `crtui_media_view_test` |
| Isolated stage and installed sample | `crt-stage-build.py` (04 -> 05) with the packaged demo, `verify_dist.py --stage 05-ui` |

`crt-ui-test` runs the `crtui_*` set; the compositor and MediaView tests exist
only in a Skia/FFmpeg-enabled tree.

### Media Checks

| Evidence | Automated | Remaining live evidence |
| --- | --- | --- |
| CPU plane geometry, ownership, and color conversion | `crtmedia_frame_test` | none for the covered formats |
| CPU/GPU frame handoff into Skia | `crtmedia_frame_skia_smoke`, `crtmedia_zero_copy_test`, `crtgfx_skia_media_lifecycle_test` | accepted cross-host; Windows is the documented GPU-copy fallback |
| Extractor/codec separation and software decode queues | `crtmedia_extractor_codec_test` plus `crtmedia_demux_test` | broader fixture/seek/track-selection coverage |
| Player clock/state and CPU-frame planning | `crtmedia_player_test` | longer mixed audio/video sessions and underrun/recovery coverage |
| Host audio output contract | `crtmedia_audio_sink_test` | real-device behavior remains host/environment dependent |
| Encode/mux timing and ownership | `crtmedia_encode_mux_test`, `crtmedia_timing_discontinuity_test`, `crtmedia_capture_encode_lifecycle_test` | accepted with real capture/hardware encode on all three hosts |
| Network streaming | `crtmedia_transport_queue_test`, `crtmedia_http_input_range_test`, `crtmedia_http_input_chunked_test`, `crtmedia_http_output_test`, `crtmedia_http_reconnect_test`, `crtmedia_https_test`, `crtmedia_http_lifecycle_test` | accepted on all three hosts against loopback/IP-literal fixtures; no real-name resolution or public-server evidence |

Headless Linux is allowed to report `CRTGFX_ERROR_UNSUPPORTED` for native
window creation. That verifies graceful fallback, not live presentation; a
real compositor run is required before claiming the visual/input path passed.

### Porting Checks

A port is complete only when its recipe records static and shared attempts on
each host, plus a link/run or round-trip test where meaningful. Recipes,
statuses, and exceptions are maintained in:

- [`porting/recipes/`](porting/recipes)
- [`docs/porting/porting_status.md`](docs/porting/porting_status.md)
- [`docs/porting/sysroot_ports.md`](docs/porting/sysroot_ports.md)

## Known Limitations

### CRT/PAL

- Earlier Windows Previews retain their recorded descriptor-concurrency and
  libc++ path limitations. The 0.5.0 producer includes corrections for
  descriptor ownership, direct `fstream(path)` opens and supplementary-plane
  filesystem names.
  Physical ARM64 and x64 evidence is recorded in the
  [PAL acceptance](docs/acceptance/release_qualification.md#windows-descriptor-ownership-and-stdio-block-transfers-2026-11-23)
  and [x64 replay](docs/acceptance/release_qualification.md#native-windowsx64-pal-replay-2026-11-23).
  Those fixture measurements keep their own candidate and host scope.
- The built-in Linux/Windows DNS resolver queries AAAA and A records in parallel,
  falls back to TCP for truncated answers and uses the servers the host
  configures: every `nameserver` in `/etc/resolv.conf` on Linux (with no public
  fallback, so a system without one cannot resolve names) and the system
  resolver on Windows; macOS uses the system resolver. Search domains,
  `options`, caching and `/etc/hosts` are not implemented
  ([resolver notes](docs/design/dns_resolver.md#not-covered)). The curl port test
  resolved `example.com` and fetched it over HTTP and HTTPS on Windows/x64
  ([evidence](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L520-L539));
  no private-name, failover or IPv6 case ran there, and Windows/arm64 was not run.
- Windows group `SIGTERM` records a request; it does not guarantee termination
  of a non-CRT native program, which has no receiver. For those programs, use
  `timeout -k` for escalation or `timeout -s KILL` for termination at the
  deadline. See the [Windows `timeout` scope](docs/design/windows_process_signals.md#toybox-timeout-sig-05);
  a console-signal path for such programs is queued as
  [JOB-02](TODO.md#interactive-job-control-deferred-until-its-an-actual-priority).
- Interactive POSIX job control remains deferred. The project mksh build does
  not claim full foreground/background stop/resume semantics; see
  [`docs/design/job_control.md`](docs/design/job_control.md).
- Some console environments cannot provide a real screen buffer for
  `TIOCGWINSZ`; tty behavior and remaining applet restrictions are tracked in
  [`docs/porting/toybox_applet_status.md`](docs/porting/toybox_applet_status.md).
- Windows static archives containing constructor sections can still require a
  recipe-specific retention policy because PE/COFF archive extraction does
  not behave like a GNU ELF linker script.
- `getrusage()` coverage is host/selector-specific (`libc/src/resource.c`):
  Windows reports process CPU time, peak working set in KiB and page faults
  for `RUSAGE_SELF`; macOS reports native self/children usage with Bionic-unit
  normalization. Windows children/threads, macOS threads and the current
  Linux implementation still return zero-filled counters. Do not assume
  every selector supplies measured RSS; baseline tooling uses host-side data.
- Linux `libdl` remains a documented boundary rather than a CRT-owned general
  ELF loader: its `dlopen`/`dlsym`/`dlclose` honestly report "not supported"
  rather than delegating to a real loader, since this project links every
  Linux binary against the real system dynamic linker directly and defers a
  CRT-owned ELF loader to a later phase. Those unimplemented exports now
  carry the same `CRT_1.0` ELF symbol-version namespace as `libc.so`'s, so a
  real host consumer's own versioned `dlopen` reference (e.g. the Vulkan
  loader's internal ICD loading) can no longer resolve to this library's
  stub by mistake; the prebuilt shared-runtime `crtgfx_skia_gpu_window_demo`
  now loads a real host Vulkan ICD directly. A full Android-style linker
  remains a separate long-term tranche.

### libcrtgfx

- The Linux adapter uses project-owned wire handling and does not yet recycle
  Wayland object ids. It has been exercised on the available compositor, not
  across every compositor implementation.
- Image codecs, shaping, fallback fonts, ICU, and platform font discovery are
  not yet completion claims.
- GPU decode-texture import is accepted cross-host, including Linux dma-buf
  import and the documented Windows GPU-copy fallback.
  Linux packaged Skia live presentation passes on the Linux/aarch64
  acceptance host, which is a VM whose Vulkan device is virtio-gpu/lavapipe
  (a paravirtualized or software device, not a physical GPU); a physical-GPU
  Linux/Vulkan run is now also recorded separately (Intel UHD 630, native
  x86_64 desktop, 2026-09-22), but has not replaced the VM as the recorded
  cross-host stage-build baseline. The former `mangledName()`/Mesa/LLVM
  attribution was a downstream symptom of mixing static and shared CRT
  allocator instances in the standalone example's link; no Skia or Mesa source
  patch is carried.
- WSLg can negotiate the Wayland protocol while still differing from a normal
  Linux compositor in visible presentation behavior. It is useful evidence,
  but is not a substitute for a real Linux desktop run.

### libcrtmedia

- The software extractor/codec/player and all three host audio sinks exist,
  but seeking/track-selection breadth, long-running queue/backpressure
  behavior, and richer compressed-media fixtures still need expansion.
- Hardware H.264 decode reaches a CPU-resident frame on all three hosts now:
  macOS (VideoToolbox), Windows (D3D11VA), and Linux (VA-API, physical Intel
  GPU, 2026-09-22). Two earlier Linux hosts hit environment limits, not a CRT
  defect, kept here for the record: the Linux/aarch64 acceptance VM's Mesa
  `virtio_gpu` driver advertises no H.264 decode entrypoint, and on WSL2 (Mesa
  D3D12 VA-API on Intel UHD 630, Windows driver 31.0.101.2140) a real decode
  hangs in a self-deadlock inside Intel's WSL video driver, not in CRT, FFmpeg
  or Mesa. Decoder-surface ownership, affinity, synchronization, and Skia
  import are now covered by the cross-host zero-copy acceptance matrix.
- Software video encode, MP4 mux/decode-back, real host capture, and hardware
  H.264 encode are accepted on Linux/x86_64, macOS/arm64, and Windows/x64.
  The HTTP/HTTPS transport, streaming input/output, and reconnect are accepted
  on all three hosts (loopback fixtures). Adaptive streaming (HLS/DASH), RTSP,
  and realtime/WebRTC remain open. FFmpeg is still intentionally file-only
  (`--disable-network`); network I/O goes through the CRT-owned transport.

### libcrtweb

- The embedding runtime is for local/trusted content. Separate processes and
  Host ABI audits are not a sandbox or security certification; general-purpose
  untrusted browsing is not accepted. HTTPS needs the caller's explicit trust
  configuration.
- The base WebView transports CPU-painted frames. Final GPU composition and
  the owned GPU-worker/resource channel do not make WebCore a GPU renderer or
  make CPU-frame transport zero-copy.
- The published [Full SDK](#released-full-sdk-060) includes native Linux/aarch64
  and Windows/arm64 builds with extracted headless replays. These do not clear
  older guest audio failures or unexecuted GPU/VA-driver cases, and are not
  installed editor or desktop device qualification.
- Windows/arm64's lower-stage VM replay skipped the zero-copy smoke and used
  software decode; its relink used the packaged FFmpeg archives, not a different
  FFmpeg build. The installed Linux/x86_64 device replay used a labelled
  synthetic camera and a null audio sink, not physical-camera/listening proof.
  Existing native device evidence belongs to its original host/case records.
- WebView IME composition/commit/cancel contract tests do not prove complete
  native candidate-window geometry or an IDE editor. W^X tightening, broader
  SIMD and Wasm threads retain their recorded non-gating scope. Deferred Web
  extensions remain in the [roadmap](docs/design/runtime_roadmap.md#deferred-scope).

### libcrtui

- Text entry takes committed UTF-8 `TEXT` events only: there is no IME
  composition, text selection, clipboard, or pointer caret placement. Scrolling
  is by wheel and focus; pointer-drag scrolling is not implemented. There is no
  touch input (no `crtgfx` source for it) and no hover state.
- Image and video are drawn with Skia/LVGL scaling that is not exact at source
  edges; the tests use sources whose pixels survive it.
- Input evidence is scripted through the real event queue; interactive keyboard,
  mouse and trackpad behavior on real devices is not automated on any host.
- The release tool supports `05-ui` and `06-web`; that does not imply an uploaded
  binary release. Ordinary `crt-ui-dist` requires LVGL and its packaged sample
  even when Skia and FFmpeg are both disabled. Skia companion payload is
  packaged only with its complete dependency set; see the distribution scope
  above for the verified configurations.

## Next Priorities

The [0.6.0 release queue is closed](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L426-L436).
The [Dev SDK ABI gate](docs/guides/sdk_ci.md#abi-gate-against-the-signed-baseline)
checks candidates against the signed 0.5.0 baseline, and the Linux `libc.so`
[exports an explicit list](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L583-L596).
Windows SDK-04 and Host Tools 0.6.0 are complete for their verified scope.
The CLI fixed signal delivery between child jobs and keeps the intermittent
Windows/arm64 zlib rerun hang as a Planned watch item.
[CLI watch item](https://github.com/webos21/crt-cli/blob/main/TODO.md#windowsarm64-zlib-rerun-hang-watch).
Remaining resolver features wait
for a consumer ([PAL-EXT-02](TODO.md#consumer-driven-crtpal-extensions)).
The
[Full SDK handoff](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L60-L68)
and the installed editor replays are complete at their recorded scope.
Broader ABI and loader/device
coverage, SQLite/libpng and application deployment remain in
[Planned](TODO.md#planned). CRT supplies SDK
policy and fixtures for verified CLI and editor needs; those consumers own
their workflow and host support. Standalone Studio remains a long-term
consumer. New compatibility claims need evidence for the affected inputs.

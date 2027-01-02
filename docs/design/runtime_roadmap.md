# Runtime Roadmap

## Product Direction

CRT is a Bionic-compatible runtime/PAL for Linux-kernel embedded products and
native Linux, Windows, and macOS development. The product is the rebuild-based
portability layer and its staged SDK, not an Electron clone, an Android
framework, or a compiler distribution.

Typical consumers include set-top boxes, industrial HMIs, IVI systems, and
small game consoles. Desktop builds let application developers run and debug
the same source with each host's native executable format and UX.

## Stage Gates

Development and release follow the cumulative stages defined in
[`distribution.md`](../guides/distribution.md):

1. **C Runtime (`01-c`)** — libc/libm/libdl, startup, shell, make/mksh/toybox.
2. **C++ Runtime (`02-cxx`)** — imported libc++/libc++abi/libunwind.
3. **Simple Graphics (`03-gfx-simple`)** — one window, keyboard/mouse, and a
   CPU-writable framebuffer. Skia raster/text is explicitly outside this gate.
4. **Graphics/Media (`04-gfx-media`)** — Skia CPU and GPU, native
   Vulkan/D3D12/Metal presentation, FFmpeg, audio, playback, and opt-in
   hardware H.264 decode plus decoded-texture interop (verified on all three
   hosts; Windows uses the documented GPU-copy fallback).
5. **Application UI (`05-ui`)** — `crtui`, LVGL, application widgets, and
   external-surface composition over the stable lower graphics/media
   contracts. WebView uses that boundary in `06-web`. See
   [`crtui_acceptance.md`](../acceptance/crtui_acceptance.md).
6. **Web Runtime (`06-web`)** — JavaScriptCore, WebCore, the WebKit
   multi-process runtime, a `PlatformCRT` port, and `crtweb`/WebView
   integration, including predecessor-only SDK packaging. Scope, host limits
   and the closure/release decision belong to
   [`crtweb_acceptance.md`](../acceptance/crtweb_acceptance.md)
   and [`crtweb_porting.md`](../porting/crtweb_porting.md).

The earlier plan named a QuickJS stage (`05-js`). It is superseded: WebKit
brings JavaScriptCore in anyway, so a separate QuickJS stage would be
duplicate investment. The `05-js`/`libcrtjs` skeleton and its build targets
were deleted on 2026-09-29; `05-ui` was created fresh by UI Tranche 0 and is
now accepted (see [September history](../history/HISTORY-2026-09.md) and
[UI acceptance](../acceptance/crtui_acceptance.md)).

The installed output of one stage is the input boundary for the next. A stage
is not complete merely because an in-tree target links.

## Evidence And Execution

Detailed completion evidence is owned by the corresponding acceptance document:

| Contract | Evidence owner |
| --- | --- |
| Allocator replacement envelope | [Allocator baseline](../acceptance/allocator_baseline.md) |
| Native GPU pixels, resize, and presentation | [Live presentation](../acceptance/libcrtgfx_live_presentation_acceptance.md) |
| Observed hardware decode and CPU fallback | [Hardware decode](../acceptance/crtmedia_hardware_decode_acceptance.md) |
| GPU-frame ownership, synchronization, and copy classification | [Decoded-texture interop](../acceptance/crtmedia_zero_copy_decode_acceptance.md) |
| Capture, encode, timing, and mux/decode-back | [Encode and capture](../acceptance/crtmedia_encode_capture_acceptance.md) |
| Bounded HTTP/HTTPS, cancellation, reconnect, and lifecycle | [Networking and streaming](../acceptance/crtmedia_networking_acceptance.md) |
| Widgets, input, external surfaces, and isolated `05-ui` | [UI acceptance](../acceptance/crtui_acceptance.md) |
| JavaScriptCore, WPE reference, `PlatformCRT`, and WebView | [Web acceptance](../acceptance/crtweb_acceptance.md) and [upstream mapping](../porting/crtweb_porting.md) |

The accepted graphics/media sequence was live presentation, hardware decode,
decoded-texture interop, capture/encode, and networking, followed by application
UI. Dates, per-host corrections, and measured results stay in the
[monthly history](../history/README.md) and [current-month log](../../HISTORY.md).
Do not copy that completed checklist into the roadmap again.

For extensions beyond the accepted stages, use a separately scoped increment
with evidence in the owning acceptance document. Preserve the
accepted allocator envelope and [Host ABI firewall](host_abi_firewall.md);
replace the allocator only when repeatable workload evidence exceeds the
recorded envelope. Every upper-layer failure feeds a Bionic-compatible CRT/PAL
fix and a replay of the consumer that exposed it. Optional host features retain
a portable fallback where the contract specifies one.

[TODO](../../TODO.md) owns the current and next work item;
[STATUS](../../STATUS.md) owns the point-in-time support matrix. This roadmap
owns dependency order, stage boundaries, and completion rules.

## Completion Rules

- A capability is complete only when its public ownership, lifetime, error,
  and synchronization behavior is defined and exercised on the applicable
  hosts.
- Compile or link success alone is not runtime acceptance. GPU and media paths
  must distinguish real presentation or hardware use from a supported
  software/headless fallback.
- A cumulative in-tree build does not replace predecessor-only stage
  acceptance. Release stages follow [`distribution.md`](../guides/distribution.md).
- Allocator replacement requires a preserved reproducer and cross-host
  measurements; asymptotic concern alone is not an acceptance failure.
- Host-library opaque objects must be created, synchronized, and destroyed by
  their owning host library/allocator domain. CRT adapters may transport
  handles but must not reinterpret private layouts or free host-owned storage.
- Upstream source is not patched merely to hide a CRT/PAL deficiency. Porting
  follows the Bionic-first discipline in [`../AGENTS.md`](../../AGENTS.md).

## Deferred Scope

Not gates for the `05-ui`/`06-web` sequence; each is a later consumer or a
benchmark once the lower contracts have stable evidence:

- **CRT Audio** is a planned optional `04-gfx-media` component, not a new
  stage prerequisite. See [AUD-00 through AUD-07](../../TODO.md#crt-audio-game-and-spatial-audio).
- **WebRTC** — a consumer-driven integration after the browser baseline, wired
  through WebCore's backend only when a real consumer requires it. It is no
  longer a prerequisite of anything.
- **JavaScriptCore reuse outside WebView** — if a real consumer needs standalone
  scripting, reuse the JavaScriptCore engine already brought in by `06-web`
  rather than introducing QuickJS or a second JavaScript engine. A separate
  embedding API, dependency/runtime closure, startup cost and footprint need
  their own scoped validation; the accepted Web runtime does not establish a
  lightweight standalone scripting product. This is not a new required stage.
- **WebGPU, EME/DRM, WebXR, microphone in the web runtime, and JS-native
  application bindings.**
- Video camera capture and application-owned camera permissions are now part of the `06-web`
  target, approved 2026-10-14. They are a separate Tranche 8C gate after playback, not an implicit
  side effect of media support; contract/evidence: [crtweb acceptance](../acceptance/crtweb_acceptance.md#8c-capture-separate-from-playback).
- Graphite, V8, Chromium/Ozone, Gecko, a full compositor/desktop environment,
  Android framework or APK compatibility, and unmodified glibc binary
  compatibility.

## Host Order

| Work | First host | Reason |
| --- | --- | --- |
| `05-ui` (done) | Windows/x64 | fastest loop for interactive input, focus, and resize checks |
| `05-ui` replay (done) | macOS/arm64, then Linux | event semantics first, embedded/product closure last |
| `06-web` JavaScriptCore | Linux, replayed on all three hosts early | exposes threads/TLS/executable-memory/signal gaps in the lower runtime |
| `06-web` WPE reference and `PlatformCRT` | Linux | WPE is the known-good reference to compare against |
| `06-web` replay | Windows/x64, then macOS/arm64 | proves `PlatformCRT` is OS-neutral rather than a Linux port |

**Linux/aarch64 is replayed only for assembly differences.** Linux/aarch64 builds the same C and C++ sources with the
same toolchain as Linux/x86_64, so a tranche's C/C++ results there are assumed to carry over and its acceptance
replays do not include Linux/aarch64 by default. Replay it when a change has code that Linux/x86_64 cannot exercise:
assembly (`.S`, inline assembly, JIT and offlineasm backends) and what is keyed on the CPU architecture with it, such
as the TLS variant, signal and `ucontext_t` layouts, syscall numbers, atomics and calling-convention-sensitive code.
A replay that includes it says which of these made it necessary. Past findings agree: of the Linux/aarch64 replays so
far (JavaScriptCore 1A-1C, 1D-A, 1D-B/C/D and Web Tranche 3 B1-B3) only the first exposed an architecture-specific
defect (native thread TLS, 2026-10-05); the others needed no CRT, patch or harness change, and the one defect the
B1-B3 replay did find (a missing patch-manifest entry) was not host-specific.
Linux/aarch64's baseline verification is the GitHub CI matrix (the `linux-arm64` leg of
`.github/workflows/ci.yml`); this policy is about the manual acceptance replays on top of it. The x86_64-host to
Linux/aarch64-target proof required by `06-web` Tranche 10 stays, because it tests the build-host/target split and not
C/C++ behavior.

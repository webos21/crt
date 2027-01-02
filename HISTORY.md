# HISTORY: CRT Resolved Work Log

Reverse-chronological record of completed work on the CRT shell/rootfs/porting
loop and PAL, one dated entry per resolved item (grouped by the commit(s) that
landed it). Current/open work lives in `TODO.md`. This file contains the
current month's detailed entries. [November](docs/history/HISTORY-2026-11.md)
and earlier months are in the
[monthly archive](docs/history/README.md), with pinned Git sources and recovery
instructions. Dates are the git author date of the commit that introduced or last
substantively updated each entry, so an entry whose investigation spanned
multiple days is dated by its span (`start..resolved`) or by its last
substantive update.

## 2027-01-02

### Keep `/`-rooted paths `/`-rooted in Windows `realpath()` so WebView draws text

The released Windows x64 Full SDK 0.6.0 serial 2 WebView painted pages without
any text. `share/crt/web-fonts.conf` names its fonts relative to itself, and
fontconfig resolves that through `realpath()`, which returned `C:\...` for a
`/c/...` input. Fontconfig takes only `/`-rooted paths as absolute, so it looked
under the current directory and registered no fonts. `realpath()` now answers a
`/`-rooted input with a `/c/...` result; drive-spelled and relative inputs are
unchanged. `opendir()` resolves the host path itself, because it passes that
path to Win32.

The gates had not caught this: the browser observer rewrote the relative
`<dir>` to an absolute path, and the sample checked only a background pixel. The
observer now runs the shipped configuration with `HOME` in its run directory,
and the sample requires dark heading pixels (`text=pass`).

Verified on Windows x64 (LLVM 22.1.8): the extended `file_path_test` failed
before each of the two libc changes and passes with them, and 198 core tests
passed. One earlier full run hung in `syscall_futex_test`; it passed five runs
alone and in the repeated full run. With a copy of the released Full SDK and the
rebuilt sample, the observer reported `text=FAIL` with the released `libc.dll`
and passed with a Release `libc.dll` from this change. Linux, macOS, Windows
ARM64 and a new SDK were not run or produced.

## 2026-12-31

### Keep Windows AF_UNIX sockets working under a long temporary directory (TMP-01, TMP-02)

An AF_UNIX path holds 108 bytes. With a temporary directory too long for it,
`socketpair()` failed with `ENAMETOOLONG`, which broke WebKit's process
channel: the Full SDK Web application reported only `load=FAIL`. On Windows,
`socketpair()` now places its short-lived listener in `%SystemRoot%\Temp` in
that case and accepts only a connection from its own process there.
`crtweb/webview.h` passes over a directory too long for its socket, falls back
to the system temporary directory, and reports why a launch failed.

Verified on Windows x64: `socketpair_long_temp_test_runs` fails without the fix
and passes with it, and the other four socket tests run pass. With a
106-character `USERPROFILE` and no `TEMP`, the Full SDK 0.6.0 Web test failed
with its released `libc.dll` and passed with the rebuilt one swapped into a
copy of the SDK, using the new header; it also passed with long
`TMPDIR`/`TEMP`/`TMP`. The full CTest suite, other hosts and a new SDK were not
run or produced.

### Close the Full SDK 0.6.0 consumer handoff (SDK-02.4d, SDK-02.4e)

The five signed Full SDK serial-2 releases, published on 2026-12-29, are
consumed by the public CLI 0.7.0 on all five hosts. VSIX 0.5.0 passed the
installed Full workflow on Linux x64, macOS arm64 and Windows x64 (VF06).
The Windows Web replay's short temporary path bounds that result. This
completes SDK-02 at the recorded release scope; no VSIX was repackaged.
[Evidence and scope](docs/acceptance/release_qualification.md#full-sdk-060-consumer-handoff-sdk-024d-sdk-024e).

## 2026-12-27

### Bind Full SDK install metadata to the archive and toolchain (SDK-02.4c)

New Full SDK CI candidates export their portable toolchain from the final
archive and pin it with the Full profile and extracted content identity.
The fresh-runner verifier rejects incomplete or mismatched inputs before
native UI/Web tests, and protected staging checks the binding in the CI
receipt. The Dev metadata and original Full archives are unchanged.
[Local macOS evidence and release boundary](docs/acceptance/release_qualification.md#full-release-install-binding-sdk-024c).

## 2026-12-26

### Export the portable Full SDK toolchain contract (SDK-02.4b)

Added Full-only component link policy to the native exporter. It exposes
the shared-only Web C API, static UI vector closure, system dependencies,
and Web worker, font and notice layout. Windows direct Web linkage declares
the private DLL lookup required before the application starts. Verified
package references on all five qualified SDKs and replayed the exported
commands natively on macOS arm64. The Dev 0.6.0 export is unchanged apart
from the exporter provenance hash.
[Evidence and limits](docs/acceptance/release_qualification.md#full-portable-toolchain-contract-sdk-024b).

### Qualify the Full SDK profile and utility ports on five hosts (SDK-02.4a)

The first Full CI assembly built the macOS and Windows archives but stopped
on Linux after the utility port tests: the port installer tried to clean
`WebProcess`'s ELF runtime path before the Web stage made it relocatable.
Commit `cfd645e0` scopes binary and text relocation to newly installed utility
files and retains the check against removing the only usable loader path.
Both Linux architectures passed the new build and fresh native verification;
the three unchanged macOS and Windows archives passed a separate fresh native
replay. All five downloaded archives matched their receipts and contained
the Full profile, cJSON, header-only nlohmann/json and liblzma.
[Exact candidate identities and evidence](docs/acceptance/release_qualification.md#full-profile-and-utility-port-qualification-sdk-024a).
The CLI toolchain and install metadata are separate gates; nothing was published.

### Publish the Full SDK 0.6.0 releases (SDK-02.3)

Published `v0.6.0+full.<host>` for Linux x64 and arm64, macOS arm64 and Windows
x64 and arm64 from CRT `1bc2a3d3`. The owner signed the 45 payload assets
offline; the five finalizer runs verified the signatures and the public
downloads. `tools/sign_release.py` was added to do the signing of one version in
one command: it checks each draft against its staging receipt before signing,
verifies the signatures with the pinned public key, attaches them and prints the
finalizer commands without publishing.
[Release identities and scope](docs/acceptance/release_qualification.md#full-sdk-060-public-releases-sdk-023b).
CLI and editor adoption remain under
[SDK-02.4](TODO.md#sdk-02--full-sdk-060).

## 2026-12-25

### Pin WebKit 2.54.6 before the next Full SDK candidate

WPE WebKit 2.54.6 (2026-12-23, a bug fix release with no advisory) made the
release gate refuse 2.54.5. The archive matches the published SHA-256
(49,602,648 bytes); its detached signature and the annotated tag verify under
the same key as before; the tarball and the tagged commit differ in no shared
file. The `Source/` header scan has one more BSD-2-Clause and one more
unheadered file, with no change to the flagged classes.

Upstream `RedBlackTree::remove()` now resets the removed node, which was the
removal condition of patch `0018`, so it is dropped (23 patches). Two files of
`0010` changed upstream and got new hashes. All patches apply for the Linux,
macOS and Windows selections and `check_webkit_patch_manifest.py` passes against
the new tree. Native build and replay are left to CI and the Full SDK run.

## 2026-12-24

### Replay the Web network gate on Windows arm64 before and after the fix

On a physical Windows 11 arm64 machine the packaged network gate
(`tools/test_crtweb_network.py`, ten cases, probe rebuilt against each extracted
SDK as ARM64 PE) was repeated against the `06-web` archives of two Full SDK CI
runs; the archives matched their `SHA256SUMS`.

| SDK | Cases | Failed |
| --- | ---: | ---: |
| [run 50997844094](https://github.com/webos21/crt/actions/runs/50997844094), `777d7e53` (fixed) | 6,020 | 0 |
| [run 50780157897](https://github.com/webos21/crt/actions/runs/50780157897), `cf599ce4` (before) | 3,010 (stopped at 301 of 600 iterations) | 24 |

The 24 failures were spread over all ten cases (`https_expired` once): 11 loads
reported no event within 20 s, the CI symptom, and 13 runs ended without output
with exit code `0x4B110006`, the CRT's SIGABRT status. All 11 snapshots of a
stalled case showed the probe and `NetworkProcess` alive and no `WebProcess`.

So the failure reproduces on arm64 before the fix and did not occur with it.
This does not tell the partial `munmap()` fix from the `MAP_NORESERVE` change,
and does not record which defect stopped CI run 50930382202 (`ad0a2171`, no
SDK archive). No call stacks: the machine has no arm64 `cdb.exe`. The loop
wrapper and logs are local, not committed.

## 2026-12-22

### Fix the package defects found in the Full SDK pre-publication review

Reading the five archives of
[Full SDK CI run 50780157897](https://github.com/webos21/crt/actions/runs/50780157897)
found defects that the build and replay gates had passed:

- The Linux FFmpeg relink kit recorded `-lcurl`, `-lc++`, `-lc++abi` and
  `-lunwind` with `-L` directories of the CI runner. Relinking the x64 kit in
  WSL Ubuntu 26.04 failed with `cannot find -lcurl`; another host could have
  linked its own curl or libc++ instead. `crt_relink_kit.py` now names SDK
  libraries by their SDK path, drops build-machine search directories and
  rejects a kit that keeps one. The same kit with the new rule relinked there
  with the shipped library's NEEDED list, RUNPATH and 2,013 exports.
- The Windows archives carried a fontconfig test cache under `tmp/`. The Web
  stage now empties `tmp/` and `data/local/tmp/` after its smoke runs, and the
  release check rejects files left there.
- The prebuilt `crtmedia_player_demo` looked for its clip in the CI checkout.
  It now finds `examples/media-player/test_video.mp4` beside itself first.
- `test_license_choices.py` still passed an empty dependency list after the
  license choices became per dependency, so its negative case tested nothing.

The candidate has to be rebuilt before publication. Not fixed: the Windows
relink commands name the Windows SDK 10.0.26100.0 import libraries by path.

The first CI runs on the fix found two more things. The new relink rule also
searched system `-L` directories, so on Linux it compared the runner's
`libc++.so` with the SDK's and stopped; it now leaves them alone.
[Windows arm64 Full SDK run 50930382202](https://github.com/webos21/crt/actions/runs/50930382202)
failed one of ten packaged network cases: `https_expired` reported no load
event, not even the start, within 20 s. The gate now prints the process tree,
thread states, stacks and the fixture server's view while a case is still
running after 15 s on Windows; the verdict is unchanged.

The x64 SDK of the candidate (`cf599ce4`) reproduced it, 2 of 1,000 cases: the
host and `NetworkProcess` were alive and `WebProcess` had ended with the CRT's
SIGABRT status. Under a debugger one failure was a defect of 2026-12-18's
partial `munmap()`: the Windows PAL rounded the length with `~0xFFFUL`, a 32-bit
mask there, so a 4 GiB trim became nothing and failed with
`STATUS_FREE_VM_NOT_AT_BASE`, and `WTF::OSAllocator` crashed. JavaScriptCore
trims exactly 4 GiB when its 8 GiB structure heap reservation starts 4 GiB
aligned. `mmap_partial_test` now trims 4 GiB and more; it failed with the old
library and passes with the fix. No published release has the partial unmap.
Which defect stopped the CI run itself was not recorded.

### Commit large `MAP_NORESERVE` mappings on first access on Windows

The Windows `mmap()` committed `MAP_NORESERVE` memory. Each WebKit process held
5.3 GiB of commit charge after start (structure heap 4 GiB, JIT pool 1 GiB),
and a 128 GiB reservation failed with `STATUS_COMMITMENT_LIMIT` in every
process. With eight browsers running under a debugger, the structure heap
reservation failed too and processes stopped on JavaScriptCore's assertion.

A readable or writable `MAP_NORESERVE` mapping of 64 MiB or more is now only
reserved. A vectored exception handler commits it in 64 KiB steps as it is
touched; `mprotect`, `munmap`, `madvise(MADV_DONTNEED/WILLNEED)` follow, and the
PAL's I/O calls commit their buffers first, because the kernel does not raise
that exception. Smaller mappings are committed as before. The ranges live in a
section named after the process, since a process holds a handler per image
(`libc/include/private/crt_windows_demand.h`). A debugger sees a first-chance
access violation on each first touch, and a program that hands an untouched page
of such a mapping to a Win32 API directly gets an error from that API.

The fault path never waits for a writer, because a thread can be suspended while
it changes the table. The table has two copies; a reader counts itself on the
current one while it commits, and a writer publishes the other and waits for the
old one's readers before `munmap`/`mprotect` act. A first version without that
wait committed a just guarded or unmapped page again, about 7000 times in 20000
rounds of the test.

`mmap_noreserve_test` covers it. With the new `libc.dll` in the candidate's x64
SDK each process held 0.07-0.11 GiB after start, and the 128 GiB reservation
succeeds, as on Linux. Three parallel loops of the browser network gate with that
`libc.dll` passed 6000 of 6000 cases; the candidate's libc had failed about 1 in
1000.

## 2026-12-21

### Build the Linux arm64 Full SDK natively

Linux arm64 was the one Full SDK target not built like the others: a native job
built `05-ui` and an x64 job cross-built `06-web`. `build_stage_06_web.py`, the
CMake web stage and `verify_dist.py` each assumed that arrangement. Fixing them
also exposed a defect in the in-tree build: `libcrtmedia.so` was linked without
the compiler-rt builtins and kept the aarch64 `long double` helpers
(`__addtf3`, `__multf3`) undefined. It now links them on Linux. arm64 SDKs
built before this change very likely carry the defect; no shipped archive was
inspected. [Evidence](docs/acceptance/release_qualification.md#native-linux-arm64-full-sdk-ci-build).

### Implement `SYS_futex` in the Windows and macOS `syscall()`

A dialog case of the Windows x64 Full SDK gate failed now and then with an IPC
error. The CRT targets define `__linux__`, so WebKit's libpas calls
`syscall(SYS_futex)` there, and the call returned `ENOSYS`. `syscall()` now
serves `FUTEX_WAIT` and `FUTEX_WAKE` (private and shared);
`syscall_futex_test` covers it. A local loop of 164 dialog runs had no failure,
against 12 of 324 before. [Full SDK CI run 50697554175](https://github.com/webos21/crt/actions/runs/50697554175)
then passed all five targets on `a514b715`.

## 2026-12-18

### Keep a partially unmapped reservation in the Windows `munmap()`

The Full SDK network gate failed now and then on Windows x64 and arm64: a
process ended silently with SIGABRT (`0x4B110006`), or a page load produced no
event for 20 s because a WebKit child had done so. `munmap()` of the head or
tail of a reservation released the whole `VirtualAlloc` allocation and reserved
the kept parts again; another thread could take the range in between, and
`WTF::OSAllocator::tryReserveUncommittedAligned` aborted on the `ENOMEM`. The
24 kept debugger records of diagnostic
[run 50240496000](https://github.com/webos21/crt/actions/runs/50240496000) all
end in that `abort()`.

A partial `munmap()` now decommits, records the range, and releases the
reservation when its last part is unmapped. Until then an unmapped range cannot
be mapped again. `mmap_partial_test` now trims 20,000 reservations while four
threads map memory (854 failures before the change) and checks that a range
unmapped in pieces can be mapped again. The Full SDK 0.6.0 candidates built
before this change carry the defect and have to be rebuilt.

## 2026-12-17

### Qualify Windows arm64 for Full SDK CI (SDK-02.3d)

Added `windows-11-arm` to the Full SDK producer and extracted consumer
matrix. Native LLVM builds the target, while the pinned x64 GN runs under
host emulation. Fixed the Skia launcher substitution on a repeated build and
adapted PlatformCRT's ARM64 COFF assembly, reserved register and page-size
alignment. The native producer passed the Web API and browser HTTP/TLS
suite. The fresh runner passed the package architecture check, CRTUI
rendering and browser process replay. [Windows arm64 evidence](docs/acceptance/release_qualification.md#windows-arm64-full-sdk-ci-qualification-sdk-023d).

## 2026-12-16

### Qualify Linux arm64 for Full SDK CI (SDK-02.3c)

The Full SDK workflow builds Dev and `05-ui` inputs on Linux arm64, cross-builds
`06-web` on Linux x64, and installs the resulting archive on a fresh arm64
runner. The cross-build passed the target architecture audit. The extracted
SDK passed source correspondence, CRTUI rendering and Web browser replay.
[Linux arm64 evidence](docs/acceptance/release_qualification.md#linux-arm64-full-sdk-ci-qualification-sdk-023c).

### Qualify 06-web and Full SDK CI on three native hosts (SDK-02.2 and SDK-02.3a)

Linux x64, macOS arm64 and Windows x64 completed package production and
extracted SDK consumer replay in the same Full SDK CI attempt. The fixes
covered WebKit link compatibility, native build helpers, SDK loader and
process checks, and the Windows consumer toolchain activation. The
[qualification evidence](docs/acceptance/release_qualification.md#three-host-full-sdk-ci-qualification-sdk-022-and-sdk-023a)
records the producer commit, observed runtime closure, timings, disk use
and verified content hashes.

## 2026-12-15

### Complete the 05-ui native replay (SDK-02.1)

Linux x64, macOS arm64 and Windows x64 completed the extracted `05-ui`
replay and Korean desktop IME checks. The CRT-owned widget, GIF, SVG, Lottie,
software mesh and CJK fallback evidence is recorded in the
[CRTUI acceptance](docs/acceptance/crtui_acceptance.md#advanced-assets-ime-and-mesh-rendering-sdk-021).

### Refresh the WebKit source pin to 2.54.5 (SDK-02.2)

Verified the signed archive and annotated tag, full source tree, advisory
snapshot, license inventories and before/after hashes for the carried patches.
The [pin evidence](docs/acceptance/release_qualification.md#full-sdk-webkit-2545-source-preflight-2026-12-14)
records the source baseline for the native `06-web` builds.

## 2026-12-14

### Replay CRTUI on Windows x64 and add the IMM32 input adapter (SDK-02.1b, 02.1d)

The expanded `05-ui` surface passed in-tree, from the extracted SDK and from
isolated source archives. Added the IMM32 adapter and its message-level test.
The window now uses the wide Windows APIs: typed non-ASCII text had arrived in
the system code page. The installed SDK then passed a replay with the Microsoft
Korean input method.
[Windows evidence](docs/acceptance/crtui_acceptance.md#windows-x64-replay-and-imm32-input-method-adapter-2026-12-14).

### Replay CRTUI on macOS and add the system IME adapter (SDK-02.1b, 02.1d)

The expanded `05-ui` surface did not build on stock Xcode, and two other
packaging checks failed. Fixed those, added the `NSTextInputClient` adapter
and replayed it with the Apple Korean input method, which composes by
rewriting inserted text. The isolated macOS `03-gfx-simple` RPATH failure,
present before these changes, is fixed too.
[macOS evidence](docs/acceptance/crtui_acceptance.md#macos-arm64-replay-and-system-ime-2026-12-14).

### Verify desktop Hangul input and embed CJK fallback (SDK-02.1b)

Verified IBus Hangul composition and commit in a visible CRTUI window
on the Linux x64 GNOME Wayland desktop. CRTUI embeds the pinned Noto
Sans CJK KR face behind its existing three font sizes, with the SDK
carrying license and source provenance. Linux pixel replay checks
distinct Korean, Japanese and Chinese glyphs.
[Desktop IME and CJK evidence](docs/acceptance/crtui_acceptance.md#desktop-ime-and-cjk-fallback-linux-x64).

### Build advanced CRTUI features for Full SDK 0.6.0 (SDK-02.1)

Added direct GIF playback, an in-memory SVG/Lottie companion and software
mesh compositing through CRT-owned APIs. The CRT input model now separates
preedit from committed text. Linux native Wayland supplies input-method
batches through version 3 of the text input protocol.

Linux x64 passed the in-tree and isolated UI suites and exercised preedit,
commit and cancellation over the Wayland wire. The producer, CLI and editor
queues now track their Full SDK 0.6.0 handoffs.
[Advanced CRTUI evidence](docs/acceptance/crtui_acceptance.md#advanced-assets-ime-and-mesh-rendering-sdk-021).

### Extend CRTUI through its private renderer (SDK-02.1)

Extended the CRT UI model with charts and codes, grids and page
navigation, tables and trees, pickers, matrices and calendars, meters
and steppers, image buttons, a software keyboard, a clipped retained
canvas, wrapped rich text and timed motion. The image model now handles
fit modes, frame sequences and in-memory BMP, PNG and baseline JPEG.
Fixed descriptor lifetime across multiple images and scaling when a
source axis spans a single pixel.

The SDK carries the CRT API, private renderer namespace and configured
upstream notices. Linux x64 passed headless, in-tree, source-stage and
extracted binary SDK replay. [CRTUI contract and evidence](docs/acceptance/crtui_acceptance.md#extended-crt-owned-widget-api).
Native replay and [WebKit source qualification](docs/acceptance/release_qualification.md#full-sdk-webkit-2545-source-preflight-2026-12-14)
remain on the Full SDK track.

## 2026-12-13

### Replay the published CLI 0.6.0 and smoke new SDKs with it (SDK-04, HT06-03)

`crt-cli` published signed 0.6.0 archives for five hosts; their public replays build zlib 1.4 with the pinned SDKs and
Host Tools, and both Windows packages cancel running jobs on console Ctrl-C. Windows arm64 once hung for 900 s on the
zlib rebuild after cancellation and passed a second run; the cause is open. SDK CI's CLI smoke pins move to these
archives. [Publication and replay record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#cli-060-signed-publication-and-public-replay-cli06-05-2026-12-13).

## 2026-12-12

### Publish the corrected Windows x64 Dev SDK

Publish `v0.6.0+windows.x64.2` from CRT `3d051f66`. Verify all 12 unauthenticated public downloads, six publisher
signatures and the installed SDK content. This completes the two producer replacements for the Windows console fix.
[Release and verification record](docs/acceptance/release_qualification.md#windows-x64-console-ctrl-c-dev-sdk-replacement-2026-12-12).

### Publish the corrected Windows ARM64 Dev SDK

Publish `v0.6.0+windows.arm64.2` from CRT `3d051f66` with the console Ctrl-C fix. After the owner signed all six payloads
and approved finalization, independently download the 12 public files and verify their bytes, six publisher signatures
and installed content identity. [Release and verification record](docs/acceptance/release_qualification.md#windows-arm64-console-ctrl-c-dev-sdk-replacement-2026-12-12).

## 2026-12-11

### Bridge Windows console Ctrl-C to CRT signal delivery (SDK-04)

Producer `1382161d` registers a Windows console callback that queues `SIGINT` on a CRT thread. The signal pump
delivers caught signals and the console keeps its OS default action for the default disposition. The CLI uses
its existing owned Windows group channel to relay `SIGTERM`, then reaps the processes before reporting exit 130.
Local native x64 signal and owned-spawn regression tests pass 4/4. Clean [SDK Integration 48768403460](https://github.com/webos21/crt/actions/runs/48768403460)
builds and verifies the candidate SDKs on both Windows hosts. The CLI's native console gate fails on the public
0.6.0 inputs and passes 4/4 for both candidates. It observes children and grandchildren before the event, records
zero owned survivors and verifies rerun. [Consumer results and identities](https://github.com/webos21/crt-cli/blob/e2e382005b3e1ff36236f8dd0732205d04360b72/docs/acceptance/ci_acceptance.md#windows-console-ctrl-c-candidate-cli06-01-2026-12-11).
Public SDK promotion and CLI release-package verification are follow-up gates.

## 2026-12-10

### Release Dev SDK 0.6.0 (R06-02 to R06-04)

Candidate `18efe628` was qualified on all five hosts (hosted CI and SDK integration, five rehearsal drafts, the packaged
`curl` on each), staged, signed offline by the owner and published as `v0.6.0+<host>`. The 60 public assets were then
downloaded without authentication and verified. Saving the signed drafts in the web editor had turned the notes' line
endings into CRLF, which the finalizer refused; the LF bodies were restored.
[Pins, runs and limits](docs/acceptance/release_qualification.md#dev-sdk-060-public-releases-r06-03-r06-04-2026-12-10).
At publication, CLI adoption and Windows cancellation were still open. See the later
[CLI adoption record](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#dev-sdk-060-adoption-exercised-combinations-d7-02-2026-12-10)
and [SDK-04](TODO.md#windows-cli-cancellation). The advisory review covered zlib and curl only.

## 2026-12-09

### Prepare Dev SDK 0.6.0: zlib 1.4, curl 8.24.0 and the release driver (R06-01)

The bundled zlib moves from 1.3.1 to 1.4 (it carries security fixes that 0.5.0 lacks) and curl from 8.21.0 to 8.24.0
(CVEs published 2026-12-09 affect 8.21.0). The archives' SHA-256 matched between the GitHub release and the upstream
mirror. `SDK_VERSION`, the release tests, the workflow text, the guides and the trust policy now say `v0.6.0`, and
[the reviewed notes](docs/releases/release_notes_v0.6.0_dev_sdk.md) are new. A local Linux/x86_64 `crt-dev-release`
build passed; its `bin/curl --version` reports curl 8.24.0, mbedTLS 3.6.7 and zlib 1.4.

The [first SDK integration run](https://github.com/webos21/crt/actions/runs/48264633937) built and verified the Development SDK
on all five hosts, and its ABI gate failed on each against the signed 0.5.0 SDK: the static `libcurl.a` (and
`curl.lib` on Windows) lost 102-103 libcurl-internal names (`Curl_*`, `curlx_*`, `cf_*`; no public `curl_*`), and the
zlib file `libz.so.1.3.1` (`libz.1.3.1.dylib`) became `libz.so.1.4` (`libz.1.4.dylib`) with the same SONAME and install name.
These are listed under `accepted`. On Windows the DLL is named after its version, so a program linked against the 0.5.0
zlib import library must be relinked; the Windows entries say so. The PR CI on Windows/x64 failed once in
`fork_group_kill_test_runs` ("the group is gone", 20 s), which passed on `main` before; it is rerun, not yet explained.

After the accepted entries, [CI](https://github.com/webos21/crt/actions/runs/48274477322) passed on all five hosts (the Windows test did not
recur) and the [SDK integration rerun](https://github.com/webos21/crt/actions/runs/48274464800) passed on all five hosts and the
macOS minimum job (its macOS jobs needed a rerun: no runner was available for 15 minutes). PR #67 merged as `18efe628`, the 0.6.0
candidate commit. Dependency review covered zlib and curl only; the other ports were not reviewed for advisories, and
`curl-openssl` (not in the Dev SDK) stays at 8.21.0.

## 2026-12-08

### Keep one CRT in the SDK's executables (LINK-01)

Two SDK executables carried a static libc and also loaded the shared one through
SDK libraries: `bin/curl` (via `libcurl`) and, in the isolated `04-gfx-media`
stage, `crtgfx_skia_gpu_window_demo` (via `libcrtgfx_skia`; only macOS had named
the shared libc there). The [curl recipe](porting/recipes/curl.json) now links
the tool and its shared round-trip test with the shared runtime, in the build and
install steps only. The demo links the static bridge on Linux and Windows.
`verify_dist.py` rejects a Linux or Windows executable that reaches the shared
libc only through a packaged library
([boundary rules](docs/design/host_abi_firewall.md)); the macOS audit no longer
allows `bin/curl`.

Linux/x86_64: the new check reported both executables in SDKs built before the
change. A rebuilt Development SDK passes it, its `bin/curl` has no `malloc` of
its own and fetched `http://example.com/`, and both curl round-trip tests passed.
The stage CMake project, built against a copied in-tree `04-gfx-media` SDK, now
passes it too, and the demo presented 5 Vulkan frames. macOS and Windows are not
yet built, and no isolated stage was rebuilt through its driver. The published
0.5.0 SDKs keep the old `bin/curl`. The uninstalled
`crtgfx_skia_raster_smoke` stage test still mixes both on Linux and Windows.

The [first SDK integration run](https://github.com/webos21/crt/actions/runs/48187656526) on this change built and
verified the Development SDK on all five hosts. Its ABI gate then failed on each against the signed 0.5.0 SDK, on
`bin/curl` only. The Linux and macOS differences, the shared CRT libraries `curl` now needs, are listed under
`accepted` in [`sdk-abi-baselines.json`](.github/ci/sdk-abi-baselines.json), and the
[next run](https://github.com/webos21/crt/actions/runs/48194702332) passed.

The pipeline built curl but never started the packaged program, so it now also runs the extracted `bin/curl --version`
([`test_dev_sdk_programs.py`](tools/test_dev_sdk_programs.py)). Locally, on the 0.5.0 Linux/x86_64 SDK, it passed and
failed once `libc.so` or `libcurl.so.4` was removed; the loader replaces a missing libcurl with the host's, so the
check also compares the reported libcurl.

Its [first run](https://github.com/webos21/crt/actions/runs/48199831678) passed on Linux and macOS and failed on both
Windows hosts: `bin/curl.exe` was GNU Libtool's launcher (`lt-curl.c`), not curl. Libtool recognizes the launcher by a
magic string that nothing references; `crt-cc` compiled one section per variable and linked with `/OPT:REF`, which
drops it, so `make install` installed the launcher. The earlier Windows results (the one-CRT check, the ABI
differences and their acceptance, now removed) therefore described the launcher, not curl. The 0.5.0 Windows
`curl.exe` has the imports of such a launcher.

`crt-cc` now compiles the launcher without per-variable sections and links it with the static libc. A mock launcher
linked for PE on Linux loses the string with the earlier wrapper and keeps it with this one; Windows has not built it.

Windows/x64 then built the Development SDK from `2b1c882a` with the CI settings. `make install` installed curl, and
`verify_dist.py` and the SDK consumer test passed, but `bin/curl.exe --version` stopped with `0xC0000135` as in the
[SDK integration run](https://github.com/webos21/crt/actions/runs/48208670169): `bin/libcurl-4.dll` imports the three
Mbed TLS DLLs, which were only in `lib/`. `build_curl_ports()` now copies them to `bin/` too. With that,
`curl.exe --version` passed and, given a CA bundle (`--cacert`; the SDK carries none), fetched
`https://example.com/`. The ABI gate against the signed 0.5.0 SDK reported three differences, all in `bin/curl.exe`
(`libc.dll` and `libcurl-4.dll` added, the launcher's API set removed); they are listed under `accepted` for both
Windows hosts, and the gate then passed on Windows/x64. The signed 0.5.0 Windows/x64 `curl.exe` was run too: it is
the launcher and exits with `FATAL: couldn't find ...curl.exe`. Windows ARM64 was not run locally, and the release
archive step was not repeated with the uncommitted change (the checks ran on a copy of the built SDK).

[SDK integration on `main`](https://github.com/webos21/crt/actions/runs/48232404459) after the merge (PR #66) passed on all
five hosts and the macOS minimum job, so the Windows `curl.exe` start check and ABI gate pass too. LINK-01 is closed.

### curl port test resolves `example.com` on Windows (PAL-EXT-02)

The last open DNS check: CI runs neither `port-rebuild-curl` nor `port-test-curl`, and no Windows run had resolved
a name through libcurl since the resolver moved to `libc/src/dns.c` and Windows began asking its own resolver.
On Windows 11/x64 (`windows-host-ninja-debug`, `main` at `451047af`), `port-rebuild-curl` succeeded and
`port-test-curl` passed both tests, each fetching `http://example.com/` and `https://example.com/` by name:

```
curl_http_roundtrip_test: ok http=200 https=200    (http-roundtrip-static, 0.5 s)
curl_http_roundtrip_test: ok http=200 https=200    (http-roundtrip-shared, 0.4 s)
```

`port-rebuild-curl` alone was not enough. The shared install prefix had no `libz.a` and no static mbedTLS
libraries (only `libz.so` and the DLL import libraries), the zlib and mbedTLS install stamps made the build skip
them, and `http-roundtrip-static` failed to link. `port-rebuild-zlib`, `port-rebuild-mbedtls` and
`port-rebuild-curl` together produced them and the test then passed; the cause of the earlier gap was not traced.

One run on one machine with a working network and DNS: no private-name, failover or IPv6 case was exercised, and
Windows ARM64 was not run. Logs are in `out/curl-windows-20261208/` (not committed).

### Take DNS servers from the host (PAL-EXT-02)

The built-in resolver used one IPv4 `nameserver` and otherwise `8.8.8.8`, so on
Windows, which has no `/etc/resolv.conf`, every name including private ones went
to a public server. Windows now asks its own resolver, as macOS does. Linux
tries every `nameserver` (IPv4 and IPv6) in order and has no public fallback: a
system without a configured server can no longer resolve names.
[Resolver notes](docs/design/dns_resolver.md).

Linux/x86_64: `dns_client_test` passed 20 repeated runs with the failover and
IPv6-server cases, the 169 core C-stage tests passed, and the libcurl program
from the entry below failed over from a dead server and fetched
`http://example.com/` through the host's DNS.

Hosted CI on [PR #65](https://github.com/webos21/crt/pull/65) passed on all five
hosts. `dns_system_test` passed on Windows x64 and ARM64; it resolves the local
computer's name and checks error codes, so no external name has been resolved on
Windows through this path.

### Resolve AAAA records and truncated answers (PAL-EXT-02)

The built-in resolver asked for one A record over an unconnected UDP socket,
failed on a truncated reply and reported every failure as `EAI_NONAME`, so an
IPv6-only name could not be resolved on Linux or Windows. It moved to
`libc/src/dns.c`: parallel AAAA and A queries returning all addresses, TCP
fallback, replies matched against the server, ID and question, and Android's
error codes. `localhost` is now answered locally on Linux too. Behavior, limits
and the open server-selection problem are in the
[resolver notes](docs/design/dns_resolver.md).

Linux/x86_64: `dns_client_test` (fake server) passed 30 repeated runs and the
169 core C-stage tests passed. A program using the unchanged libcurl 8.21.0
port, linked with the new `libc.a`, resolved dual-stack, AAAA-only and
truncated names against a fake server in an isolated network namespace, and
fetched `http://example.com/` through the host's DNS. This host has no IPv6
route, so no live IPv6 connection was made. The curl port was not rebuilt.

Hosted CI ([PR #64](https://github.com/webos21/crt/pull/64),
[run](https://github.com/webos21/crt/actions/runs/47977401292)) passed on all
five hosts, with `dns_client_test` running on Windows x64/arm64 and Linux
amd64/arm64. No Windows run resolved a name through libcurl; that check is in
[the later Windows run](#curl-port-test-resolves-examplecom-on-windows-pal-ext-02).

### Export an explicit symbol list from the Linux libc.so (P1-01)

`CRT_1.0 { global: *; }` made every external name of `libc.so` public, including
whatever internal helper the last change added. `libc/libc.map.txt` now lists
the public names and is the version script itself (no generation step: the list
and the map would be identical). `tools/check_libc_exports.py` fails CTest when
a public header declares something `libc.a` defines that `libc.so` does not
export; on macOS and Windows the same test checks that part for `libc.dylib` and
`libc.dll`. The 198 removed names are listed in the ABI gate's `accepted` entries.
`sdk-integration` now also runs programs built with the baseline SDK against the
new `libc.so` on both Linux architectures, which rebuilt consumers cannot cover.
Open follow-ups: ABI-01 ([LINK-01 is done](#keep-one-crt-in-the-sdks-executables-link-01)).
[Evidence and limits](docs/acceptance/release_qualification.md#libcso-export-manifest-p1-01-2026-12-08).

## 2026-12-07

### Add the Dev SDK ABI gate (P1-02)

`tools/dev_sdk_abi_gate.py` turns the per-format comparison tools, which only
wrote their differences, into a pass/fail check against the signed 0.5.0 Dev
SDKs, and `sdk-integration` runs it on all five hosts. The public export policy
is unchanged. The Web export audit is not reused: the Dev SDK has no Web
library and that audit drops symbol versions and types.

The first five-host run failed on two things. On macOS the 93 entries were all
exports of executables, whose provider libraries still define the names;
program exports are now reported for review instead. On Windows the private
helper `__crt_windows_check_sigchld_pending` had been renamed in `d1c9da3d`;
its seven entries per architecture are accepted with that reason. The next run
passes on all five hosts. For P1-01: six `__crt_*` helpers added since 0.5.0
are public exports of the Linux `libc.so`.
[Rules](docs/guides/sdk_ci.md#abi-gate-against-the-signed-baseline),
[runs and limits](docs/acceptance/release_qualification.md#dev-sdk-abi-gate-first-run-p1-02-2026-12-07).

### Closed queue: Windows process signals and Toybox `timeout` (SIG-03 to SIG-05)

The ordered outline that `TODO.md` carried while this work was In Progress,
moved here when the CRT/PAL scope closed (2026-12-07). The actual Windows
`crt-cli.exe` replay was deferred, not passed, and remains open as
[SDK-04](TODO.md#windows-cli-cancellation). Group `SIGTERM` for
non-CRT native programs remains open as [JOB-02](TODO.md#interactive-job-control-deferred-until-its-an-actual-priority).

#### Atomic signal waits on Linux and macOS

Close the [lost-wakeup window](docs/design/signal_delivery.md#pselect-atomicity)
before SIG-03. Leave the Windows delivery backend unchanged in this step.

- [x] macOS/arm64: native `pselect()` with private ABI translation; audit and
  document the `ppoll()` limitation ([evidence](#make-macosarm64-pselect-atomic)).
- [x] Linux/x86_64 and aarch64: native `pselect6`/`ppoll`, deterministic `SIGCHLD`
  regression coverage and repeated signal/process tests
  ([evidence](#make-linux-pselect-and-ppoll-atomic); repetitions on x86_64 only).

#### Windows process signals and Toybox `timeout`

Build cooperative delivery on the [SIG-01/02 rules](docs/design/signal_delivery.md#kill-and-the-pid-domain-2026-12-02).
Coordinate with
[crt-cli D6-01](https://github.com/webos21/crt-cli/blob/main/TODO.md#d6---packaging-and-automation)
only where owned-child cancellation needs a new PAL capability. This is
separate from [interactive job control](docs/design/job_control.md) and
from [general applet enablement](docs/porting/toybox_applet_status.md).

- [x] **SIG-03** `kill(child, SIGTERM)` from a parent to its own unreaped CRT child, applying the target's mask
  and disposition ([design](docs/design/windows_process_signals.md): scope, channel, waits). Never an unconditional
  TerminateProcess; unsupported targets fail with an error. Steps land in order, each tested on Windows x64 and arm64:
  - [x] Prerequisites: exit code 259 is not "alive"; the `execve()` waiter keeps the successor's signal status
    ([evidence](#windows-exit-code-259-and-the-execve-waiters-signal-status-sig-03-prerequisites)).
  - [x] Prerequisites: `SIGKILL` of a fork-capable program's PID ends the program with its relaunch waiter;
    spawned and exec'd children keep ignored dispositions
    ([evidence](#windows-relaunch-pairs-end-together-and-children-keep-ignored-signals-sig-03-prerequisites)).
  - [x] The `crt-cli` cancellation driver replay on an SDK package built from `main` and used unmodified
    ([evidence](#unofficial-crt-cli-cancellation-replay-on-a-packaged-sdk-windows-11x64)); the earlier
    [overlay replays](#unofficial-crt-cli-cancellation-replay-windows-11x64) are superseded.
  - [x] How accepted requests cross `execve()`: the successor takes over the same channel
    ([design](docs/design/windows_process_signals.md#execve-forwarding)).
  - [x] Parent-created channel, claim, default and ignored dispositions
    ([evidence](#windows-sigterm-to-an-own-child-the-channel-default-and-ignored-sig-03)).
  - [x] Cost on shell and configure-like workloads is below 1%
    ([measurement](docs/design/windows_process_signals.md#measured-cost-of-the-channel)).
  - [x] Measure the channel on an upstream `configure` run with a compiler: zlib no difference, FreeType 0.5%
    ([evidence](#signal-channel-cost-on-upstream-configure-runs-with-a-compiler-windows)).
  - [x] Delivery to caught handlers
    ([evidence](#windows-sigterm-to-an-own-child-caught-handlers-sig-03)).
  - [x] `EINTR`/resume behavior of each wait per the design table
    ([evidence](#windows-waits-interrupted-by-a-handler-sig-03)).
  - [x] `nanosleep()` fills `rem` after `EINTR` on Windows
    ([evidence](#nanosleep-reports-the-time-left-windows)).
  - [x] macOS `nanosleep()` fills `rem` after `EINTR`
    ([evidence](#macos-nanosleep-reports-the-remaining-time)).
  - [x] `execve()` forwarding
    ([evidence](#windows-signal-requests-across-execve-sig-03)).
  - [x] A killed `posix_spawn()` or `execve()` caller leaves no never-run process
    ([evidence](#a-killed-spawner-could-leave-a-process-that-never-ran-windows)).
  - [x] A killed `fork()` caller leaves no never-run child
    ([evidence](#a-killed-fork-caller-left-its-child-never-run-windows)); CI passed on all five hosts.
  - [x] `execvp()` and `posix_spawnp()` search a Windows `PATH`
    ([evidence](#path-searches-with-a-windows-path-list-windows); CI passed on all five hosts.
- [x] **SIG-04** Groups of `fork()` children
  ([design](docs/design/windows_process_signals.md#process-groups-sig-04),
  [evidence](#process-groups-of-fork-children-on-windows-sig-04)); Windows/x64 and arm64 pass in CI.
  - [x] Group `SIGTERM` reaches orphaned members and children started before an `execve()`
    ([evidence](#group-sigterm-reaches-every-crt-member-windows)); PR #61 CI passed on all five hosts.
- [x] `kill_child_sigterm_test` `catch-thread` got no handler on Windows/x64 CI: new threads registered a second,
  stale signal state ([evidence](#a-second-signal-state-per-thread-on-windows)); PR #55 CI passed.
- [x] Windows receiver races behind the `catch-blocked` and `exec-pending` failures
  ([evidence](#two-races-between-the-windows-receiver-and-an-unblocking-thread)); PR #56 CI passed.
- [x] Windows last-thread/new-thread race and `exit()` during delivery
  ([evidence](#exit-while-a-thread-was-being-interrupted-could-leave-the-process-for-ever)); PR #56 CI passed.
- [x] Windows `kill_child_sigterm_test` never-run `sleep` process: none in 960 two-CPU and 1440 loaded runs after the
  killed-spawner fixes (3-4 per 480 before); the cause was not traced, only matched
  ([evidence](#a-never-run-sleep-process-after-the-spawner-fixes-windows)); PR #59 CI passed on all five hosts.
- [x] `setjmp()`/`longjmp()` save the signal mask as Bionic's do; CI passed on all five hosts, macOS/x86_64 was only
  assembled ([design](docs/design/setjmp_signal_mask.md)).
- [x] On Windows, `raise()` of a `signal()` handler runs it with the signal blocked
  ([evidence](#raise-runs-a-handler-with-its-signal-mask-windows)); PR #59 CI passed on all five hosts.
- [x] **SIG-05** Toybox `timeout` enabled
  ([limits](docs/design/windows_process_signals.md#toybox-timeout-sig-05),
  [evidence](#enable-toybox-timeout-sig-05)); Windows (x64, arm64), Linux and macOS in CI.

### Unofficial `crt-cli` cancellation replay on a packaged SDK (Windows 11/x64)

The [earlier replays](#unofficial-crt-cli-replay-on-merged-main-windows-11x64) ran on a copy of the old development
SDK with this branch's libc and shell tools laid over it. This one runs on an SDK package built from `main`
`764834bf` (after PR #61) the way the release workflow builds it: `crt-dev-release` with `Release`, Skia, FFmpeg,
curl and LVGL off, version `v0.5.1-local.20261207`; its `verify_dist.py` passed and the archive
(`crt-v0.5.1-local.20261207-windows-x86_64-dev.zip`, SHA-256 `7d5a38ba305424dc894dac8841dd856bb16870d7fbb288aa2dadacaefa88ba7e`)
was extracted and used as it is, with no file replaced. Nothing was uploaded, and the version is a local label, not a
release. The last step of `crt-dev-release` stopped for lack of `CRT_WINDOWS_SDK_LIBPATH` (the release workflow sets it
through its host-tools action); `crt_sdk_release.py` was run again by hand with it set, on the same inputs.

The driver is `crt-cli` `1c6b90b`'s `execute()` built with the package's own wrappers, and the 8 cases are those of the
earlier replay, with the old development SDK's shell tools in the control copy ("before"). All 16 rows (8 cases, both
shell sets) equal the recorded 2026-12-03 rows (times ignored) in three runs, one confined to two CPUs (affinity 0x3):
a cancelled command with the default action and nested shells end in about 2 seconds with exit 143, a shell that traps
`SIGTERM` ran its handler, a tree ignoring it was killed after the grace period, and the timeout and completion cases
left nothing behind. The control copy again takes the grace period for every cancellation. This is not an acceptance
of any CLI or SDK: the real `crt-cli` executable did not run (it refuses a SDK that is not pinned and signed), and
`crt-cli` has no Windows cancellation replay tool yet (only `replay_cancellation_linux.py`).
Receipts: `out/crt-cli-cancel-replay-20261203/` (`results-package-*.json`, `run_pkg.py`, `build_pkg.py`) and
`out/crt-cli-cancel-pkg-20261207/`.

## 2026-12-06

### macOS `nanosleep()` reports the remaining time

The Darwin PAL's `poll()`-based wait returned `EINTR` without writing `rem`.
It now subtracts elapsed monotonic time from the original request and writes
a normalized remainder, clamped to zero. A retry can reuse the same timespec
for both arguments. The existing millisecond wait and its timeout limit are
unchanged, and the Linux and Windows paths are untouched.

`macos_nanosleep_rem_test` failed on the previous implementation and passed
20 repetitions on macOS/arm64. It interrupts the sleep with `SIGUSR1`,
retries the reported remainder, and checks that `EINVAL` leaves it unchanged.
It also passed against the shared CRT libc, with `_nanosleep` bound to that
library. A fresh core CTest run had 161 passes and 3 skips, with no failures.
The changed sources were syntax-checked for macOS/x86_64, not run.

### Signal channel cost on upstream `configure` runs with a compiler (Windows)

zlib 1.3.1 and FreeType 2.14.3 `configure` scripts ran unchanged under the CRT `mksh` with `crt-cc` compiling the
probes, on a rootfs built with and without channel creation (the only edit was a temporary early return in
`__crt_windows_channel_create()`, reverted; five alternating rounds, `main` at `716bfc57`). zlib took 5.20 s in
every run of both builds; FreeType 60.30 s with the channel (60.20-60.40) against 60.00 s without (60.00-60.20), 0.5%.
The `checking` output was identical. Details and limits are in the
[design table](docs/design/windows_process_signals.md#measured-cost-of-the-channel). expat and PCRE2 were not
measured because their sources are not in the local tree and fetching them was not requested. The scripts and logs
are in `out/configure-cost-20261207/` (not committed).

### CI result of PR #61

[CI run 47718991116](https://github.com/webos21/crt/actions/runs/47718991116) on `0f30acc9` passed on Windows
x64/arm64, Linux amd64/arm64 and macOS/arm64. The first run (47716618501) had failed only
`crt_mksh_rootfs_timeout_runs` on Windows/x64 ([cause](#a-parent-ran-on-before-a-group-sigterm-reached-it-windows)).
### Group `SIGTERM` reaches every CRT member (Windows)

Group `SIGTERM` went from parent to child, so it missed a member whose parent had exited, children started
before an `execve()`, and a child being created while a parent passed it on. A group now has a section with a
counter; `kill(-pid, SIGTERM)` adds one and each member's receiver takes it by itself, by its own mask and
disposition ([design](docs/design/windows_process_signals.md#process-groups-sig-04)). The section reaches
every process a member starts through the channel records (spawn, `fork()`, relaunch waiter, `execve()`
successor), which now carry five values. Native programs still have no receiver; success means the request
was counted. Group members look at the counter every 100 ms.

`fork_group_kill_test` now expects an orphan to end by the signal (it expected `ENOSYS`) and gained a child
started between `setpgid()` and `execv()`; `windows_owned_spawn_group_test` expects 0 for orphaned and native
groups. The three group/signal tests passed 6 repetitions and core CTest 192 tests with 0 failures (6 skipped
on this host), on Windows 11/x64. Not yet run on arm64, Linux or macOS; the 100 ms look has no cost
measurement.

### A parent ran on before a group `SIGTERM` reached it (Windows)

PR #61's CI failed `crt_mksh_rootfs_timeout_runs` on Windows/x64 (`timeout 1 sh -c 'sleep 8; echo late'` printed
`late`). Each member counts a group request on its own schedule, so `sleep` could end by it, and `sh` return from
`waitpid()` and print, before `sh` had taken the signal; on Linux the signal is pending on every member from the
moment `kill()` returns. `waitpid()` now takes a pending group request before it returns a reaped child.
With two CPUs and three runs in parallel the test failed 23 of 45 runs without the change and 0 of 90 with it
(0 of 30 sequential); core CTest 192 tests, 0 failures, on Windows 11/x64. The local runs before the push had
not shown it.

### `raise()` runs a handler with its signal mask (Windows)

On Windows an unblocked `raise()` called the handler directly, so the signal itself and `sa_mask` were not blocked
inside it, unlike Linux (`tgkill()` on the calling thread). `raise()` now makes the signal pending on the thread and
delivers it through the path every other delivery uses, which applies the mask and restores it. The stop signals
with their default action still return `ENOTSUP` from the software path. `raise_handler_mask_test` (new) failed on
Windows before the change; with it core CTest passed on Windows/x64 (190), the test also on Linux/x86_64 (WSL), and
`signal_default_action_test` caught the first form, which lost the `ENOTSUP`.

### CI result of PR #59

[CI run 47634668147](https://github.com/webos21/crt/actions/runs/47634668147) passed on Windows x64/arm64, Linux
amd64/arm64 and macOS/arm64. `raise_handler_mask_test` and `kill_child_sigterm_test` ran on all five hosts.

### A never-run `sleep` process after the spawner fixes (Windows)

`kill_child_sigterm_test` had left a suspended `sleep` (one stopped thread, no modules, parent gone) in 3-4 of 480
runs pinned to two CPUs. Every `CREATE_SUSPENDED` site now runs inside a kill-on-close job (`posix_spawn()`,
`execve()`, `fork()`), which is the window that produced such a process; the leftover was not traced to one site.
Since then 960 two-CPU runs and 1440 runs with 24 in parallel left nothing behind.

## 2026-12-05

### A killed `fork()` caller left its child never run (Windows)

`fork()` creates its child suspended and copies memory into it; killing the parent before the resume left it.
The child is now created in the same kill-on-close job as a spawned one, on both architectures, and released once
it runs ([rules](docs/design/windows_process_signals.md#execve-forwarding)). `kill_child_sigterm_test` kills a
parent held before the resume: the child stayed without the change and was gone with it; a finished `fork()` child
outlives its parent. 500 `fork()`+wait rounds took about 15.4 ms each with and without the job, with the same
handle count. The arm64 file was compiled, not run.
After the change `kill_child_sigterm_test` passed 480 runs on two CPUs and 1440 runs 24 at a time with no process
left.

### `PATH` searches with a Windows path list (Windows)

A Windows parent such as Git Bash hands over `PATH` as `C:;C:`. `execvp()` split it at `:` only, and so found a
program only by accident. `posix_spawnp()` split it but did not try `name.exe` in each entry, so it found programs
through `SearchPathA()`, which reads the Win32 environment and ignores `setenv("PATH")`. Both now use one rule
([header](libc/include/private/crt_windows_path_list.h)): `;` and `:` end an entry except a drive letter's colon.
`windows_path_list_test` failed for both calls before. A file that does not exist is also no longer retried five
times with a warning, which `execvp()` did for every `PATH` entry without the program.
With these and the `fork()` change core CTest passed on Windows/x64 (189); `kill_child_sigterm_test` and
`setjmp_test` passed once on Linux/x86_64 (WSL).

### `setjmp()` saves the signal mask ([design](docs/design/setjmp_signal_mask.md))

`setjmp()` is now a macro that records the mask after `_setjmp()`, and `longjmp()`/`_longjmp()` restore it when the
buffer holds one, as Bionic's do; `_setjmp()` and `sigsetjmp(env, 0)` save none. The assembly keeps the exported
`setjmp`/`_setjmp` (which now clear the flag word) so earlier objects behave as before, and its `longjmp` became
`__crt_longjmp_regs`. `sigsetjmp_mask_test` gained `setjmp()`/`_setjmp()` cases and a handler that leaves with
`longjmp()`; it and `setjmp_test`, `sigchld_siginfo_test` and `ucontext_test` passed on Windows/x64 (core CTest 189)
and Linux/x86_64 (WSL). The other four assembly files were assembled locally and run in CI ([result](#ci-result-of-pr-58)). The cost of the extra `sigprocmask()`
was not measured.

### CI result of PR #58

[CI run 47611133489](https://github.com/webos21/crt/actions/runs/47611133489) on `312c798c` passed on Windows x64/arm64, Linux amd64/arm64 and macOS/arm64.
`sigsetjmp_mask_test` and `setjmp_test` ran on all five hosts, so the setjmp assembly was run on Windows/arm64,
Linux/arm64 and macOS/arm64 as well; `kill_child_sigterm_test` (with the new `fork()` cases) ran on all five and
`windows_path_list_test` on both Windows hosts. macOS/x86_64 is not in CI and its assembly was only assembled.

### Signal channel cost on shell workloads (Windows)

mksh and Toybox built with and without channel creation showed less than 1% difference per external command,
subshell, pipeline and configure-like step ([table](docs/design/windows_process_signals.md#measured-cost-of-the-channel)).
An upstream `configure` with a compiler was run on 2026-12-07
([below](#signal-channel-cost-on-upstream-configure-runs-with-a-compiler-windows)).

### A killed spawner could leave a process that never ran (Windows)

`posix_spawn()` and `execve()` create their process suspended. Killing the caller before the resume left it that
way: the `execve()` successor was put in its kill-on-close job only after creation, and a spawned child had none.
Both are now created inside a job; a spawn lifts the limit once the child runs
([rules](docs/design/windows_process_signals.md#execve-forwarding)). A test hook stops the caller right after
creation and `kill_child_sigterm_test` kills it there: `execve()`, `posix_spawn()` and a group spawn each left the
process before the change and not after; a finished spawn's child still outlives its spawner. In a loop of 100
spawn-and-wait rounds the time (about 34 ms each) and handle count showed no difference. Whether the never-run
`sleep` processes seen earlier came from this window was not traced.

### `nanosleep()` reports the time left (Windows)

An interrupted `nanosleep()` returned `EINTR` without writing `rem`, so `sleep()` returned an uninitialized value
and a caller's retry loop started over. `signal_wait_eintr_test` now sleeps the reported remainder; it failed
before the change. macOS has the same omission and the test does not run there.

With both changes core CTest passed on Windows/x64 (188), `kill_child_sigterm_test` passed 480 runs on two CPUs
(affinity `0x3`, three at a time) and 1440 runs 24 at a time with no process left, and it and
`signal_wait_eintr_test` passed three times on Linux/x86_64 (WSL).
[CI run 47510097871](https://github.com/webos21/crt/actions/runs/47510097871) on `1f1bbb8a` then passed:
`kill_child_sigterm_test` on Windows x64/arm64, Linux amd64/arm64 and macOS/arm64 (the killed-spawner cases are
Windows only), and `signal_wait_eintr_test` on the Windows and Linux hosts.

## 2026-12-03

### Two races between the Windows receiver and an unblocking thread

Under load on two CPUs `kill_child_sigterm_test` still failed now and then (`catch-blocked`, `exec-pending`).
Both come from the channel's receiver looking while another thread unblocks:

- The receiver took a request off the channel and had not yet made it pending on a thread. `sigprocmask()`
  found it in neither place and returned before the handler ran. It now looks at the channel, waits for the
  handover to finish, then runs what is pending.
- The receiver read the disposition before the mask. An `execve()` successor that installed a handler and then
  unblocked, between the two reads, was ended with the old default action.

Test hooks in `signal_channel.c` hold each window open. Before the fix the new cases failed every time:
`catch-handover` returned with no handler run, `exec-install` died by `SIGTERM`. Whether the one earlier
`exec-pending` failure took the first or the second path was not recorded. With 480 runs of the test on two
CPUs (affinity `0x3`, three at a time), before: five `catch-blocked` and one `exec-pending` failure; after: none.
Core CTest passed on Windows/x64 (188), and the test passed five times on Linux/x86_64 (WSL).

Both builds also left a few never-resumed `sleep` processes (3 before, 4 after, in 480 runs each) while the test
passed; that is a separate, open item.

### A thread leaving last and one starting left a Windows process unsignallable

When the last other thread ended while a new one was registering, the new one found the receiver and the pump
still running and left them, and they were then stopped: `SIGTERM` was accepted and never delivered (seen once as
a `detached-worker` failure). The leaving thread now looks at the registry again after stopping them and brings
them back. The `detached-late` case holds both sides of the window open and failed before the fix.

### `exit()` while a thread was being interrupted could leave the process for ever

Delivery to another thread stops it with `SuspendThread()`, which only asks. A thread already in `ExitProcess()`
ended the sender first and then stopped: one thread left, suspended once, in the process-exit path, with its parent
waiting. Seen once in 720 loaded runs as an `exec-install` hang, and read from the stopped thread's stack.
Stopping a thread now takes a process-wide gate, and `exit()` closes it and waits for the stop under way. The closing
flag is separate from the gate so that back-to-back senders cannot keep `exit()` from it (a design precaution, not an
observed failure).

The `exit-under-signals` case (200 children that `_exit()` while being signalled) hung within the first rounds without
the fix (rounds 4, 6 and 15 in three runs) and passes with it. Its first form was itself wrong: the child slept while
signalled, the restarted sleep never ended, and every loaded run failed with or without a fix; the child now spins
until a signal has arrived.

Checked on Windows 11/x64: 1440 loaded runs (24 in parallel) and 480 runs confined to two CPUs (3 in parallel) had no
failure and left no process; core CTest 188/188. The test also passed 5 of 5 runs on Linux/x86_64 (WSL). All PR #56 CI
jobs passed at `a0098bd7` (Linux amd64 and arm64, macOS arm64, Windows x64 and arm64); merged as `979fbf13`.

The two-CPU condition had left a never-run `sleep` process (one suspended thread, no modules, no CPU time, parent
gone) about 3 to 4 times in 480 runs. It did not appear in the last 480, but its cause was not traced and no change
here is known to address it.

### Unofficial `crt-cli` replay on merged `main` (Windows 11/x64)

After PR #55 (`513d00ae`) the [replay with signal delivery](#replay-crt-cli-cancellation-with-signal-delivery-unofficial)
was run again: libc, startup objects, headers, `mksh` and `toybox` rebuilt from `main`, overlaid on the same older
dev SDK, and the driver rebuilt from `crt-cli` `1c6b90b`. Three runs, and one with `run.py` and its children confined
to two CPUs (affinity `0x3`), matched the earlier results in all 16 rows (times ignored): timeouts, completion and
the `SIGTERM` cancellations left no processes; the positive-PID `SIGKILL` control left the `sleep` pair, as designed.

This checks that cancellation still behaves, not the thread-start fix itself (`windows_thread_start_state_test` and
CI cover that). It is not an acceptance of a CLI or SDK: neither the `crt-cli` executable nor a packaged SDK was
used. Inputs and result files are kept locally in `out/crt-cli-cancel-replay-20261203/` (untracked).

### A second signal state per thread on Windows

`kill_child_sigterm_test` `catch-thread` failed twice on Windows/x64 CI (`734a4bbf`, `15057a3a`). 192 loaded runs on
all CPUs did not reproduce it; confined to two CPUs (affinity `0x3`) 5 of 20 runs failed. A new thread waited for
`pthread_create()` to publish it before it had set its own context. If it got there first, the wait made a temporary
context with an empty mask and registered it as a signal state that nothing removed: two states for one thread, and
two kernel handles leaked per thread. A process signal could then be aimed at the stale state, which is never in a
CRT wait, and retried injection while the thread slept on the other state's event. `pthread_windows_start()` now
sets the context first. `windows_thread_start_state_test` failed before the change (handles 101 to 901 over 400
threads) and passes with it; with the change 40 of 40 two-CPU runs passed. All PR #55 CI jobs passed at `da19bf09`,
including Windows x64 and arm64.

Native threads that were not made by `pthread_create()` still get a context on first use and never detach it.

### `siglongjmp()` restores the signal mask

`sigsetjmp(env, 1)` recorded the request and `siglongjmp()` ignored it, so a handler left that way kept its signal
blocked on Linux and macOS (found by `sigchld_siginfo_test` on CI). The mask is now saved and restored, as in
Bionic. Objects built against the old macro keep the old behavior. New `sigsetjmp_mask_test` fails without the
change. The same CI run showed that macOS may end a blocking `waitpid()` with `EINTR` for that child's
`SIGCHLD`; the test retries.

### Replay `crt-cli` cancellation with signal delivery (unofficial)

The [earlier replay](#unofficial-crt-cli-cancellation-replay-windows-11x64) was repeated after SIG-03 to SIG-05,
with `crt-cli` `1c6b90b` and the same overlaid, unverified SDK, on Windows 11/x64. The timeout and completion
cases again left nothing behind. New cases send `SIGTERM` to a driver inside `execute()`: a command with the
default action and nested shells ended in about 2 seconds, a shell that traps `SIGTERM` ran its handler, and a
tree ignoring it was killed after the grace period; the driver exited 143 and no process remained in any.
With the old SDK's shells every cancellation took the grace period. `SIGINT` cannot be sent to another process
on Windows and was not exercised. This is not an acceptance of any CLI or SDK.

### Enable Toybox `timeout` (SIG-05)

Registering the applet and running it against Linux behavior found three defects, fixed before enabling:

- `--preserve-status` gave 0: a `waitpid()` that reaped the child first never ran the `SIGCHLD` handler where
  `timeout` takes the status. A blocking `waitpid()` now runs it.
- `timeout 1 sh -c "sleep 6"` took 6 seconds: group `SIGTERM` reached only the leader. A receiver now passes a
  group request on to its children ([how and what it misses](docs/design/windows_process_signals.md#process-groups-sig-04)).
- `timeout 0.2` took 1.1 seconds, a defect of the `execve()` forwarding above: the waiter kept waiting on the
  channel event after the successor claimed it and took its wake-ups, so a request waited for the one-second
  recheck. The waiter now stops listening. The new latency check fails without the fix.

240 runs with deadlines of 0.2, 0.05 and 0.01 seconds ended in time with status 124. Signal, process, fd
snapshot and `timeout` tests passed 6 repetitions, and the core CTest set 186 tests with 0 failures, on Windows
11/x64. A first measurement through Git Bash had run MSYS's own `timeout` and was discarded.

The same work explains the unexplained `crt_mksh_rootfs_toybox_applet_sweep` timeouts: the sweep ran
`toybox cat` on CTest's stdin and blocked when that never reached end-of-file (reproduced with an open pipe).
Its applets now read `/dev/null`.

### Process groups of `fork()` children on Windows (SIG-04)

A probe of Toybox `timeout`'s sequence (`fork()`, `setpgid(0, 0)`, `execv()`) first showed `kill(-pid)`
answering `ESRCH` for signal 0, `SIGTERM` and `SIGKILL`. `fork()` now makes an empty job per child, which the
child enters in `setpgid(0, 0)`, and group `SIGTERM` goes to the leader over its signal channel
([design](docs/design/windows_process_signals.md#process-groups-sig-04), including where this differs from
Linux). Spawned-group slots are now reclaimed only once the leader ended and the job is empty.

New `fork_group_kill_test` covers before/after joining, `execv()`, descendants, a reaped leader and 200 further
forks. With the other signal and process tests it passed 6 repetitions, and the core CTest set 185 tests with
0 failures, on Windows 11/x64. The extra job's cost per `fork()` was not measured. Not yet run on arm64.

### Windows signal requests across `execve()` (SIG-03)

The `execve()` caller now hands its own channel to the successor and, until the successor claims it, receives
for it with what an `execve()` leaves: blocked stays pending, ignored is dropped, anything else ends successor
and waiter ([design](docs/design/windows_process_signals.md#execve-forwarding)). The successor is in a
kill-on-close job, so `SIGKILL` of the old PID ends it.

A first version left orphans: a default `SIGTERM` applied while `execve()` was creating the successor ended the
caller before the successor was tied to it. Nothing is delivered during that interval now.
`kill_child_sigterm_test` signals spawned and `fork()`ed processes before and after `execve()` (one and two
steps), with the signal ignored, blocked and pending, with a failing `execve()` and with a native successor,
and checks that no successor survives. With the other signal and process tests it passed 6 repetitions, and
the core CTest set 184 tests with 0 failures, on Windows 11/x64. Not yet run on arm64.

### Windows waits interrupted by a handler (SIG-03)

On Windows `poll()` ended only for a caught `SIGCHLD`, blocking `waitpid()` never ended for a signal, and an
ignored thread-directed signal could end `nanosleep()` and `sigsuspend()`. The waits now follow the
[design table](docs/design/windows_process_signals.md#waits): only caught handlers count; `poll`, `select`,
`ppoll` and `pselect` end with `EINTR`; `waitpid()` ends or goes on by `SA_RESTART`; the count taken before
`ppoll`/`pselect` install their mask covers a handler that runs before the wait starts.

`signal_wait_eintr_test` signals a child inside each wait; on Windows it also runs a handler between mask
installation and wait and interrupts `waitpid(-1)` with all 64 child slots in use. It is built on Linux too,
as the reference, and not on macOS.

### Windows `SIGTERM` to an own child: caught handlers (SIG-03)

An accepted request for a caught signal is now taken off the channel for a CRT thread that does not block it
(the initial one first) and delivered through the thread-directed pump, with `si_code = SI_USER` and the
parent as `si_pid`. `sigprocmask()` and `sigsuspend()` that unblock it run the handler before returning; a
thread that blocks it or ends before running it returns it to the channel. The pump, like the receiver, now
ends with the last CRT thread. `<signal.h>` gained `SI_USER` and `SI_TKILL`.

`kill_child_sigterm_test` adds a handler in a compute loop, a sleeping thread, `sigsuspend()`, delivery to the
only unblocked thread, 200 sends from four threads while blocked (one delivery) and a `fork()` child. It and
`fork_thread_test` passed 20 repetitions on Windows 11/x64. Not yet run on arm64.

### Windows `SIGTERM` to an own child: the channel, default and ignored (SIG-03)

`kill(child, SIGTERM)` returned `ENOSYS`. A parent now creates a section and event per `posix_spawn()` or
`fork()` child; the process running user code claims it and a receiver thread applies the child's mask and
disposition ([design](docs/design/windows_process_signals.md#channel)). The handles travel after the fd
snapshot in the bootstrap pipe, through the relaunch waiter, and into a `fork()` child by a write before it is
resumed. A request for a caught signal is accepted and stays pending: handler delivery is the next step, as is
`execve()` forwarding (until then a request to a child that has `execve()`d reaches only the waiter).

`kill_child_sigterm_test` covers a running child, 20 requests made during startup, ignored, blocked then
unblocked (delivered before `sigprocmask()` returns), one unblocked thread, a `fork()` child with its
`SIGCHLD` record, a suppressed notification, `TERM` followed by `KILL`, an exited child and native children.
`kill_pid_domain_test` now uses `SIGHUP` for the unsupported-signal case.
A first version hung `fork_thread_test`: the receiver thread kept a process alive after its last CRT thread
ended. The receiver now stops then, and returns if a thread that was still starting arrives. That also needed
`pthread_exit()` to detach the thread's signal state, which it had never done (two handles and a registry
entry leaked per such thread). On Windows 11/x64 the core CTest set ran 183 tests with 0 failures (6 skipped
by design). In one earlier run `crt_mksh_rootfs_toybox_applet_sweep` timed out; it did not recur in the later
runs or 15 repetitions, and its cause is not known. Not yet run on arm64.
[Cost](docs/design/windows_process_signals.md#measured-cost-of-the-channel).

### Windows relaunch pairs end together and children keep ignored signals (SIG-03 prerequisites)

A fork-capable program is a waiter plus the process that runs `main()`. `SIGKILL` of the PID the parent held
ended only the waiter. The program is now created inside a kill-on-close job that only the waiter holds, with
silent breakaway so the processes it starts are not ended with it
([design](docs/design/windows_fork_emulation.md#the-waiter-and-the-program-end-together-2026-12-03)).
Separately, `posix_spawn()` and `execve()` passed the signal mask and the default-reset set but not ignored
dispositions; they now do.

`windows_relaunch_lifetime_test` and `spawn_sigign_test` failed before the change. On Windows 11/x64 they and
`windows_owned_spawn_group_test`, `kill_pid_domain_test` and `windows_spawn_environment_test` then passed 30
repetitions, and the core CTest set ran 182 tests with 0 failures, `mksh` and `toybox` rebuilt.
[CI run 47033193687](https://github.com/webos21/crt/actions/runs/47033193687) then ran both new tests natively:
`windows_relaunch_lifetime_test` and `windows_owned_spawn_group_test` on Windows x64 and arm64, and
`spawn_sigign_test` there and on Linux x86_64 and aarch64 and macOS/arm64.

#### Unofficial `crt-cli` cancellation replay (Windows 11/x64)

`crt-cli` `1c6b90b`'s `process.cpp`, `environment.cpp` and `core.cpp`, unmodified, were built with a small driver
that calls `execute()`, against a copy of an older dev SDK (`b99ac746`) overlaid with this change's libc, startup
objects, headers, `mksh` and `toybox`. "Before" used the same driver with that SDK's original shell tools, an
older build than the commit before this change. Three runs gave the same result:

| Case | Processes left, before | Processes left, after |
| --- | --- | --- |
| timeout, shell running a command | none | none |
| timeout, nested shells | none | none |
| normal exit with a background child | none | none |
| control: `SIGKILL` of the positive PID only | `sh` and the `sleep` pair | the `sleep` pair |

The CLI's own paths kill its owned group and showed no regression. The control shows the change itself: the
shell's `main()` now ends with its waiter, while the program the shell started stays, as designed.

This is not an acceptance of a CLI or SDK: the `crt-cli` executable and its `build`, `test` and `port build`
commands were not run (they verify the SDK's hashes and contract, which an overlaid copy does not satisfy), and
Windows delivers no cancellation signal to the CLI, so only the timeout and completion paths exist to replay.

### Windows exit code 259 and the execve() waiter's signal status (SIG-03 prerequisites)

`kill()` judged a process "exited" by `GetExitCodeProcess() != 259`, so a child that exited with 259 still
answered the probe and got `ENOSYS` for `SIGTERM`. It now asks the handle's signaled state. Separately, the
process that waits for an `execve()` successor turned a successor's signal death into `_exit(127)`; it now ends
with the same signal tag. `kill_pid_domain_test` failed on both before the change, then passed 30 repetitions
on Windows 11/x64. [CI run 47029997353](https://github.com/webos21/crt/actions/runs/47029997353) then passed it
on Windows x64 and arm64, Linux x86_64 and aarch64 and macOS/arm64.

The [design](docs/design/windows_process_signals.md) now fixes the acceptance point of a signal request: no
sender retracts an accepted bit. How requests cross `execve()` stays open. Reading the code for it turned up two
gaps, recorded there and in `TODO.md` and not
fixed: `SIGKILL` of a fork-capable program's PID ends only its relaunch waiter (the program, seen under another
PID, kept running), and spawned children do not keep ignored dispositions (from reading, not reproduced).

### Count ready bits in select()

The `poll()`-based `select()` counted each ready descriptor once, cleared the caller's sets even when the wait
failed and ignored closed descriptors. Linux now calls `pselect6` as Bionic does, including the write-back of the
remaining time; the emulation used elsewhere counts bits, returns `EBADF` and keeps the sets on error.
`select_ready_bits_test` failed on the previous code. On Linux/x86_64 the Release core passes 185/185 (one existing
architecture skip), and 17 select, socket, resolver and shell tests pass 20 repetitions. The emulation also passes
the host-independent assertions when temporarily built on Linux. [CI run 47008940383](https://github.com/webos21/crt/actions/runs/47008940383) then passes it natively on Windows
x64 and arm64 (182/182 CTest each), macOS/arm64 (158/158) and Linux x86_64 and aarch64 (160/160 each)
([design](docs/design/signal_delivery.md#native-linux-pselect-and-ppoll)).

### Make Linux pselect and ppoll atomic

`pselect()` and `ppoll()` on Linux now issue Bionic's single `pselect6`/`ppoll` system call instead of unblocking
and then waiting. The new `linux_atomic_wait_test` traces the system calls and queues `SIGCHLD` at the wait's
entry; with the previous implementation it fails deterministically (two `rt_sigprocmask` calls and a `ppoll`
without a mask). Writing it also showed the emulated `pselect()` counting descriptors rather than ready bits;
the native call has the kernel's count. `select()` is corrected separately (above).
The first build added the new file to `libc.a` only, which would have dropped both symbols from `libc.so` while
every static test passed; a shared-linked run of the test now covers that.

On Ubuntu 26.04/x86_64 (kernel 7.0.0-44, Clang/LLD 21.1.8) the Release core passes 184/184 (one existing
architecture skip). 39 signal, process and descriptor tests pass 30 repetitions (run before the shared-library
source list was fixed; `libc.a` is unchanged by that fix), and the four atomic-wait and `SIGCHLD` tests pass 30
repetitions after it. [CI run 47008940383](https://github.com/webos21/crt/actions/runs/47008940383) then runs both atomic-wait tests natively on Linux/aarch64 and x86_64 (160/160
CTest each, one run, no repetitions).

The GNU make jobserver path was then repeated on Linux/x86_64 with the `make` port rebuilt against this libc:
20 one-second targets under `make -j10` completed 200 of 200 times, and `port-rebuild-zlib` with `MAKE` set to that
binary succeeded in its `make -j 12` step; a trace shows the top-level CRT `make` waiting in `pselect6` with a mask.
Without `MAKE` the Linux port build runs the host's `/usr/bin/make`, so that target alone does not exercise the CRT
jobserver ([design](docs/design/signal_delivery.md#native-linux-pselect-and-ppoll)).

### Make macOS/arm64 pselect atomic

`sigchld_siginfo_test` had timed out on repetition 12: a child could exit after
the generation check but before the polling syscall. A scratch A/B probe
sent `SIGCHLD` at that boundary: the old path ran the handler and returned 0
at timeout; the new path kept the signal masked until the native wait and
returned `-1/EINTR`. The production path has no probe hook. The
[Darwin ABI and `ppoll()` limits](docs/design/signal_delivery.md#native-macosarm64-pselect)
are documented separately.

On macOS 27.2.1/arm64, `macos_pselect_test`, `pselect_sigchld_test`,
`sigchld_siginfo_test`, and `kill_pid_domain_test` each passed 30 repetitions.
The new test covers pending `SIGCHLD`, mask restoration, the original timeout,
a descriptor above 64 in multiple sets, and `EBADF`/`EINVAL`. It also passed
linked against `libc.dylib`; `dyld_info -imports` confirmed `_pselect` bound to
CRT libc, and neither new private helper was exported. A fresh
`cmake --build out/macos-atomic-signal-wait-20261203 --target crt-c-test c_shared`
run had 154 passes and 3 skips, with no failures. The sandboxed run had
localhost/socket permission failures; they cleared in the normal host run.

Linux's atomic waits remain open. Windows was not changed or replayed. Intel
macOS retains its existing fallback; this host has no x86_64 runtime and the
full x86_64 cross-build stopped at an existing `mman.c` unused-parameter error.

### Windows SIGCHLD reports the child, and kill() errors follow the target (SIG-01, SIG-02, SIG-04)

On Windows an `SA_SIGINFO` handler for `SIGCHLD` got a synthesized record (`si_code` 0, `si_status` 0, the
caller's own `si_pid`), so it could not learn which child ended or how. toybox `timeout` computes its exit
status from `si_status` and `si_code != CLD_EXITED`, and would always have reported 128. Separately, `kill()` of
a pid that does not exist returned `ENOSYS` for every catchable signal, and a `SIGCHLD` with the default action
(ignore) still made `poll()` fail with `EINTR`, which a kernel does not do.

The rules are written in
[kill() and the pid domain](docs/design/signal_delivery.md#kill-and-the-pid-domain-2026-12-02) and
[what a SIGCHLD handler receives](docs/design/signal_delivery.md#what-a-sigchld-handler-receives-2026-12-02),
with Linux and macOS as the reference:

- The child registry now describes each exit: `si_pid`, `si_code` (`CLD_EXITED` or `CLD_KILLED`) and `si_status`
  (exit status or signal), through one decoding helper that `waitpid()` uses too, so the handler and the later
  `waitpid()` cannot disagree. The public `siginfo_t` layout is unchanged. Each exit is reported once, stays
  pending while `SIGCHLD` is blocked and is delivered at the same checkpoints as before, now also in
  `sigsuspend()`.
- Only a caught signal ends `poll()`, `pselect()` or `sigsuspend()`. The default action and `SIG_IGN` no longer do.
- `kill()` looks at the target first: a pid or group that does not exist is `ESRCH` for every signal, `ENOSYS`
  is left for a live target and a signal Windows cannot deliver, and a signal number outside `0..NSIG-1` is
  `EINVAL`, as for `raise()`. The existence probe, `SIGKILL`, the owned spawn groups and `kill(0/-1)` behave as before.

Two new ctests pin this on every host. `sigchld_siginfo_test` has three exit scenarios (exit 7, `SIGTERM`,
`SIGKILL`) through `pselect()`, through unblocking and through `sigsuspend()`; two children; a copy of `timeout`'s
handler left with `siglongjmp()`; the default action not interrupting `poll()`; and `raise(SIGCHLD)`.
`kill_pid_domain_test` covers invalid signals, live, reaped and exited-but-unreaped children, a missing pid, and a
process group with a descendant, with each Windows difference behind `#if`.

Evidence, Windows 11 x64 (`windows-host-ninja-debug`):

| | Before | After |
| --- | --- | --- |
| `kill_pid_domain_test` | failed: a catchable signal for a missing pid was `ENOSYS` | 30 of 30 runs passed |
| `sigchld_siginfo_test` | failed: `si_pid` was not the child | 30 of 30 runs passed |
| core CTest | | 179 tests, none failed, 6 skipped (the Linux and macOS fixtures and `fork_heap_snapshot`) |

`pselect_sigchld_test` passed 20 of 20 and `windows_owned_spawn_group_test` passed in the core run. Removing the
"a handler ran" condition from the `poll()` loop made `sigchld_siginfo_test` fail at the default-action case, so
that case does check it. A fresh configure in a scratch directory registers both tests and downloads nothing.
On Linux x86_64 (Ubuntu 26.04 in WSL2, clang 21.1.8) both tests passed 30 of 30 runs, and 10 of 10 pinned to one
CPU; the same files, with no change to Linux code, are what the Windows expectations were taken from.

`timeout` was not re-run: it is still disabled. Its deadline failure was rechecked by repeating its calls: with a
live owned group `kill(-pid, SIGTERM)` is still `ENOSYS`, so the deadline is not enforced with the default signal,
while `SIGKILL` and the `-k` escalation end the group ([status](docs/porting/toybox_applet_status.md)).

The [PR 50 CI run](https://github.com/webos21/crt/actions/runs/46996871677) at `d1c9da3d` then passed on all five hosts, one run each.
Both new tests and `pselect_sigchld_test` ran and passed on native Windows/x64, Windows/arm64, Linux/x86_64,
Linux/aarch64 and macOS/arm64; core CTest had no failure (181 tests on each Windows host, 157 on each Linux
host, 156 on macOS). Before that run Windows/arm64 had only compiled the five changed files with the project's
flags retargeted at `aarch64-w64-windows-gnu`.

SIG-04's replay is the same run's
[Windows/arm64 owned-spawn result](docs/acceptance/sdk_split_acceptance.md#windowsarm64-owned-spawn-cancellation-replay-2026-12-03).

Limits. The tests do not check what macOS answers to the probe of an exited, unreaped child, and that cell of the
rules stays "not checked". Differences that remain are listed in the design document: a child reaped before its notification is delivered leaves no
pending signal, the handler runs with `SIGCHLD` unblocked, and `waitpid()` does not take group ids.

## 2026-12-02

### Close the Dev SDK 0.5.0 release queue

Closed the remaining D6-01 and D7-02 gates by reviewing the
[five-host production evidence](docs/acceptance/release_qualification.md#dev-sdk-050-production-runtime-and-compatibility-closeout-2026-12-02).
The production package jobs passed the static/shared runtime resource smoke;
independent jobs exercised the exact archives with C and C++ projects.
The existing notice, clean source and signed Host Tools/zlib records, the
five-host CLI handoff and the three-host installed VSIX record complete the
supported release scope. The broader RC test records remain identified as RC
evidence. No product code, pins or published artifacts changed.

## 2026-12-01

### Complete the five Dev SDK 0.5.0 public releases (D6-03)

The [public release set and CLI handoff](docs/acceptance/release_qualification.md#dev-sdk-050-public-releases-and-cli-handoff-2026-12-01)
records the five host tags, 30 verified public payloads, 30 publisher
signatures and the exact identities for CLI adoption. The approved Windows
ARM64 finalization completed the set.

### Publish Dev SDK 0.5.0 for Windows/x64

The [public qualification](docs/acceptance/release_qualification.md#windowsx64-dev-sdk-050-production-qualification-2026-12-01)
records the approved finalization and independent verification of six
public payloads and six detached signatures for `v0.5.0+windows.x64`.

### Publish Dev SDK 0.5.0 for Linux/aarch64

The [public qualification](docs/acceptance/release_qualification.md#linuxaarch64-dev-sdk-050-production-qualification-2026-12-01)
records the approved finalization and independent verification of six
public payloads and six detached signatures for `v0.5.0+linux.arm64`.

### Publish Dev SDK 0.5.0 for macOS/arm64

The [public qualification](docs/acceptance/release_qualification.md#macosarm64-dev-sdk-050-production-qualification-2026-12-01)
records the approved finalization and independent verification of six
public payloads and six detached signatures for `v0.5.0+macos.arm64`.

### Publish Dev SDK 0.5.0 for Linux/x86_64

The [public qualification](docs/acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01)
records the approved finalization and independent verification of six
public payloads and six detached signatures for `v0.5.0+linux.x64`.

### Qualify the ARM64 Dev SDK port inputs on Linux and macOS

The [native replays](https://github.com/webos21/crt/actions/runs/46553132932)
paired both exact production archives with the selected signed Host Tools,
built and ran the CLI, and verified zlib port builds and warm store reuse.

### Qualify the Windows Dev SDK 0.5.0 production drafts

The [x64](docs/acceptance/release_qualification.md#windowsx64-dev-sdk-050-production-qualification-2026-12-01)
and [ARM64](docs/acceptance/release_qualification.md#windowsarm64-dev-sdk-050-production-qualification-2026-12-01)
records cover the exact staged bytes, shared source archives, PE surfaces
and native Host Tools and zlib checks.

### Verify the selected signed Host Tools with Dev SDK 0.5.0 (D6-02)

The production port replays in the
[release qualification records](docs/acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01)
cover Linux x64 and ARM64, macOS ARM64, and Windows x64 and ARM64.
Each used the exact production SDK, the host's retained signed Host Tools,
CLI source `94681da`, and pinned zlib 1.3.1. Native builds, CLI warm
build reuse and the real zlib port command passed on all five hosts.

### Review ABI changes in the five Dev SDK 0.5.0 production candidates (P1-02)

The [production ABI comparisons](docs/acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01)
compare each exact candidate to its signed Preview baseline. No image
or archive was added or removed. Each recorded link and load delta
matched the corresponding rehearsal, including the macOS 15.0 minimum
and the internal Linux and Windows runtime changes.

### Qualify the Linux/x86_64 Dev SDK 0.5.0 production draft

The [production qualification record](docs/acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01)
covers the exact assets, local consumer replays and all six detached
signatures for the `v0.5.0+linux.x64` draft. The finalizer now includes
the verified tag and producer commit in the GitHub publication request.

### Complete the five Dev SDK 0.5.0 release rehearsals

The [rehearsal closure](docs/acceptance/release_qualification.md#five-host-dev-sdk-050-rehearsal-closure-2026-12-01)
records the five verified draft payloads and shared Linux and Windows
source archives.

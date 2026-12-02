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

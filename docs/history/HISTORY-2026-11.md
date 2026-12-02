# CRT history: November 2026

This retrospective summarizes the [complete November work log](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L90-L1846).
It describes the recorded candidates and replays, not a current support matrix.
See the [archive index](README.md#exact-source-and-recovery) for recovery.

## Common sources, native Dev SDK and Host Tools (November 1-6)

- Closed the SDK/CLI technical bootstrap gates on the five recorded native
  pairs without promoting their binaries. Kept one source archive per
  version/OS/stage, with architecture-specific binary SDKs. Archive comparison
  separated compressed bytes, tar metadata and actual member changes; pinned
  pristine/single-patch libc++ cache validation eliminated stale-input and
  repeated-guard ambiguity. Clean `49879bf` selected the local source-fix
  candidate after 77 focused checks, 147 core tests and real 01-to-03 builds.
  Its ARM64 cross-build was not native execution.
- Independent Host Tools moved shell/applets and make outside the target SDK.
  Native handoffs qualified locked tools, environment and process ownership;
  Windows fixes kept explicit child environments, shell wait/directory-search
  state, and pinned input bytes under Git newline policies. The macOS
  private-dylib replay kept actual loader resolution separate from package
  structure. Dev added xz/liblzma and an adjacent portable compiler contract
  and install metadata; CLI receipts bind these inputs without changing
  existing project locks.
- A Windows/x64 concurrent-install crash did not come from the store lock
  itself: libunwind lost callee-saved XMM6-XMM15 across catch in the polling
  loop. The pinned runtime patch and `imported_libcxx_eh_registers_test.cc`
  passed the static/shared libc++ smoke; a rebuilt candidate passed the
  101-check Windows receipt driver three times. Those runs did not qualify
  other targets for this defect.

Evidence: [source selection](../acceptance/release_qualification.md#common-source-candidate-selection-2026-11-02),
[SDK split and consumer acceptance](../acceptance/sdk_split_acceptance.md),
[Host Tools](../acceptance/host_tools_acceptance.md) and
[Windows unwind reproduction](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#windowsx64-concurrent-install-sigsegv-fix-2026-11-06).

## Source ports, Preview publication and signing (November 7-20, 24-25)

- Closed the bounded D3 zlib source-port contract for the recorded Linux,
  macOS and Windows/x64 combinations. It uses upstream zlib 1.3.1, the CRT
  sysroot and declared Host Tools, with static/shared artifacts, a digest-keyed
  store and explicit SDK/port providers. Later hosted replays included
  Windows/arm64; neither general dependency resolution nor arbitrary upstream
  builds were accepted.
- Published native Dev SDK Previews and repaired Linux loader compatibility
  before the automated SDK Integration and approval-gated release workflows.
  macOS stopped overriding Apple libc++ in hosted tools; Windows preserved
  the ACL boundary used by producer-hidden tests. The first Windows/arm64
  release used the documented no-CLI bootstrap exception; once the signed
  CLI was pinned it took the normal package consumer gate. The required
  `CI gate` remains observable for documentation-only changes.
- The signed Host Tools Previews closed the five-host publication handoff.
  The Windows/x64 private-DLL test used real shared AWK, adjacent CRT DLLs,
  cwd/PATH collision controls and same-pin recovery (27 cases); the public
  Windows bundles still used static tools. The two-step stage/finalize flow
  refused an unsigned approved draft. November 25 published and verified
  all six SDK payload signatures and both CLI payload signatures for
  Linux/x86_64. Those Preview artifacts were checked with their individual
  qualified counterpart inputs, not qualified as a new pair.

Evidence: [D3 contract](../acceptance/sdk_split_acceptance.md#d3-adapter-contract-approval-2026-11-09),
[SDK CI procedure](../guides/sdk_ci.md), [Host Tools closure](../acceptance/host_tools_acceptance.md#host-qualification-closure-2026-11-20)
and [sign-before-publishing qualification](../acceptance/release_qualification.md#sign-before-publishing-qualification-2026-11-25).

## PAL, SDK modes and 0.5.0 candidates (November 20-26)

- Fixed the Linux and Windows C executable wrappers so the requested runtime
  linkage is honored. Native provider checks distinguish a real SDK shared
  runtime, explicit zlib-provider precedence, wrong-provider negatives and
  refusal of incompatible mixed linkage. macOS replay covered the existing
  behavior. Windows C++ compile policy moved the POSIX persona out of consumer
  flags and into CRT port shims, preserving native filesystem types.
- Windows descriptor synchronization and chunked stdio, direct
  `fstream(path)` constructors and supplementary-plane names got focused
  native replays. Linux stdio work retained differential/throughput evidence
  and the wall-clock-based fix for a flaky CPU-time fixture. Media/UI closure
  packages on macOS and Windows kept complete Skia-only and FFmpeg-only
  dependency sets; Linux retained a deliberate early refusal of its
  unsupported split options. Upper-runtime packages were not published.
- Qualified five Dev SDK RC host pairs with separately scoped ABI, notices,
  hidden-producer C/C++ and Host Tools evidence. The editor compile-policy
  check matched native C/C++ commands to the SDK contract. macOS RC2 set
  15.0 as the supported minimum and ran on hosted macOS 15. A native
  Raspberry Pi ARM64 Preview check supplied device evidence, not a general
  Linux/aarch64 release baseline.

Evidence: [SDK split and provider replays](../acceptance/sdk_split_acceptance.md),
[UI packaging](../acceptance/crtui_acceptance.md),
[RC matrix](../acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-rc1-2026-11-26),
[macOS minimum](../acceptance/release_qualification.md#macos-150-deployment-target-2026-11-26)
and [Raspberry Pi](../acceptance/release_qualification.md#raspberry-pi-arm64-native-compatibility-2026-11-25).

## Process, signals, TLS and thread lifetime (November 27-30)

- Linux/macOS `raise()` delivers a real signal to the calling thread;
  blocked signals remain pending. `abort()` follows the Bionic sequence and
  Darwin signal numbers are translated at the PAL boundary. Windows records
  supported fatal signals as tagged process exits, not general POSIX signal
  delivery. macOS `fork()` runs libSystem's atfork handlers before a child
  calls native pthreads; raw `_Fork()` does not allow this. Windows recreated
  a created thread's stack/guard at the copied address and serialized the
  heap snapshot. The clean five-host CI ran the new fork/signal tests.
- A Linux detached child could free its control block before the creator
  stored the thread ID. A startup handshake and single CAS join-state owner
  eliminate that write-after-free and later detach/reaper races. Linux
  `fork()` resets the child TLS lock and an interrupted module discovery.
  AArch64 TLS now preserves the loader's address remainder instead of
  requiring an unnecessarily aligned initial thread pointer. The focused
  lifetime, fork-lock and TLS alignment fixtures force these interleavings;
  the portable stress test extends coverage without claiming exact race
  reproduction on Windows.
- A writer that failed its rwlock CAS could re-read zero after the last
  unlock and wait forever. Waiting on the failed exchange value closes the
  lost wakeup; ownership, overflow and invalid-attribute handling follow
  the Bionic outcomes. The forced `pthread_rwlock_wakeup_test` and repeated
  contention checks passed on Linux/arm64 and macOS/arm64. The deterministic
  wakeup fixture skips on Windows; syntax and CI evidence are distinct from
  local stress runs.
- Retired the stale Windows mbedTLS symbol-exclusion response file after
  proving CRT import libraries, unlike static CRT archives, do not re-export
  libc. Native Windows/x64 curl and mbedTLS static/shared recipes passed;
  the deliberate static-link negative was caught by the DLL export test.

Evidence: [signal policy](../design/signal_delivery.md#sending-a-signal-and-default-actions-2026-11-27),
[Windows fork policy](../design/windows_fork_emulation.md#fork-from-a-created-thread-2026-11-27),
and the [original thread and runtime entries](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L110-L454).

## 0.5.0 release rehearsal (November 30)

Host-qualified 0.5.0 GitHub tags are separate from the SDK version stored in
the archive. The initial Linux/x64 rehearsal passed the SDK build and
consumers but the collector confused those identities; the fix binds each
recipe URL to the correct tag, filename and verified asset bytes. A subsequent
change kept Linux and Windows stage-source archives common across each OS's
architectures: the archive embeds the successor filename rather than the
host-specific URL, which the stage launcher resolves against the pinned release
directory. The rehearsal and clean integration replays
were not production publication, which occurred in December.
[Release evidence](../acceptance/release_qualification.md#common-source-archives-with-per-host-dev-sdk-release-tags-2026-11-30).

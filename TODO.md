# TODO: CRT Runtime Work Queue

This file tracks the active CRT runtime work queue and its ordered follow-up.
Completed work moves to `HISTORY.md` in reverse chronological order, then to the
[monthly archive](docs/history/README.md). Detailed
policy, acceptance evidence and provenance stay in `docs/` and import manifests.

## Notice

- When the same task ID appears in In Progress and Planned, record the
  verification in HISTORY and link it from both entries in the same update.
  Check both entries together once the evidence satisfies both scopes. If only
  the release scope passes, check the In Progress entry and keep the follow-up
  open with a link to the release evidence.
- Keep recipe statuses current in
  [`porting/recipes/*.json`](porting/recipes) and
  [`docs/porting/porting_status.md`](docs/porting/porting_status.md) whenever a host is
  rerun. Porting policy and the normal configure/make loop live in
  [`docs/porting/sysroot_ports.md`](docs/porting/sysroot_ports.md); completed porting
  investigations belong in [`HISTORY.md`](HISTORY.md).
- A port is not done until both static and shared builds are attempted
  in the same pass on each host, with any host-specific deferral recorded
  in the recipe notes and status matrix. See
  [`docs/porting/porting_status.md`](docs/porting/porting_status.md) for status meanings.
- For CMake wiring changes, do not trust a long-lived local `out/`
  directory. Verify with a fresh clone or at least
  `cmake --fresh --preset <preset>` before calling the change done; stale
  `CMakeCache.txt`/rootfs artifacts have hidden real CI-only ordering
  bugs before. The resolved cases are recorded in [`HISTORY.md`](HISTORY.md).
- Keep toybox applet enablement tied to audited CRT/PAL support, especially
  LLP64 assumptions on Windows. The live applet list and deferrals are in
  [`docs/porting/toybox_applet_status.md`](docs/porting/toybox_applet_status.md).
- Keep terminal/tty behavior coherent for shell and configure use. Current
  syscall/ioctl coverage is tracked in
  [`docs/porting/sysroot_ports.md`](docs/porting/sysroot_ports.md), with interactive job
  control policy deferred in [`docs/design/job_control.md`](docs/design/job_control.md).
- Treat `CRT_SPAWN_NATIVE_WINDOWS=1` as a narrow launcher hint for native
  host tools only. The wrapper details live in [`tools/crt-cc`](tools/crt-cc),
  [`tools/crt-c++`](tools/crt-c++), [`tools/crt-native-tool`](tools/crt-native-tool),
  and [`docs/porting/sysroot_ports.md`](docs/porting/sysroot_ports.md).
- Keep work status in exactly one place per purpose, not restated across all
  three: [`HISTORY.md`](HISTORY.md) holds the detailed, dated record of what
  was actually done and why; `TODO.md` keeps only the terse ordered checkbox
  outline needed to see the current tranche and its prerequisites. A checked
  sub-gate may remain in that outline for sequence visibility, but commands,
  dates, measurements and findings move to `HISTORY.md` or the owning
  acceptance document rather than being repeated here. [`STATUS.md`](STATUS.md)
  is updated only when explicitly asked for, not as part of routine
  documentation passes -- do not touch it on a normal work/doc-cleanup turn.

## Done

See [`HISTORY.md`](HISTORY.md) for the full, dated, reverse-chronological
record of completed work. This section stays empty in `TODO.md` itself. Finished
top-level work moves to `HISTORY.md`; terse checked prerequisite gates may remain
under an active tranche only to make its execution order legible.

[Completed Dev SDK 0.5.0 release](HISTORY.md#close-the-dev-sdk-050-release-queue).

[Completed the Dev SDK ABI gate (P1-02)](HISTORY.md#add-the-dev-sdk-abi-gate-p1-02) and the [Linux libc.so export list (P1-01)](HISTORY.md#export-an-explicit-symbol-list-from-the-linux-libcso-p1-01).

[Completed the Windows process signals and Toybox `timeout` queue (SIG-03 to SIG-05) and the atomic signal waits](HISTORY.md#closed-queue-windows-process-signals-and-toybox-timeout-sig-03-to-sig-05).

[Completed Dev SDK 0.6.0 release (R06-01 to R06-04)](HISTORY.md#release-dev-sdk-060-r06-02-to-r06-04).

[Completed one CRT in the SDK's executables (LINK-01)](HISTORY.md#keep-one-crt-in-the-sdks-executables-link-01).

[Completed Windows child signal reporting (SIG-01, SIG-02) and the SIG-04 Windows/arm64 replay](HISTORY.md#windows-sigchld-reports-the-child-and-kill-errors-follow-the-target-sig-01-sig-02-sig-04).

Task IDs are scoped to their topic heading. Refer to the repository and topic
when a prefix such as `P1` or `V1` appears under multiple headings.

## In Progress

### Host Tools 0.6.0 release

- [x] **HT06-01** Qualify the bundles from the signed public Dev SDK 0.6.0.
  [All five hosts passed](docs/acceptance/host_tools_acceptance.md#host-tools-060-candidates-2026-12-11),
  including cooperative `SIGTERM` in the relocated shell on Windows x64 and arm64.
- [x] **HT06-02** Sign, publish and verify all five regular Host Tools releases
  while retaining the Dev SDK as `Latest`.
  [Public-byte verification](docs/acceptance/host_tools_acceptance.md#host-tools-060-publication-2026-12-11).
- [x] **HT06-03** Promote the verified public pins in `crt-cli` and replay
  native ports and Windows CLI cancellation with the published bundles.
  Console Ctrl-C remains separate under SDK-04.
  [Published CLI 0.6.0 replay](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#cli-060-signed-publication-and-public-replay-cli06-05-2026-12-13).

### Windows CLI cancellation

- [x] **SDK-04** Prepare the Windows replay tool in `crt-cli` in parallel.
  After R06-04, use the signed, pinned 0.6.0 Dev SDK to build the real
  `crt-cli.exe` and verify running-job cancellation and no surviving child
  processes on Windows x64 and arm64. The published 0.5.0 SDK predates the
  signal changes, and the [unofficial driver replay](HISTORY.md#unofficial-crt-cli-cancellation-replay-on-a-packaged-sdk-windows-11x64)
  is not a substitute. Record exact inputs and results in the
  [CLI compatibility ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#adoption-and-exercised-combinations).
  This gates the Windows CLI cancellation claim, not Dev SDK publication.
  Replayed with the signed, pinned `v0.6.0` SDK on both hosts: `SIGTERM` from a CRT parent passes 36/36 with no
  surviving job processes on [Windows x64](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#windowsx64-dev-sdk-060-replay-2026-12-10) and
  [Windows arm64](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#windowsarm64-dev-sdk-060-replay-2026-12-11)
  ([ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#dev-sdk-060-adoption-exercised-combinations-d7-02-2026-12-10)). Console Ctrl-C leaves the job running on both,
  with the public SDK 0.6.0. The corrected CRT/CLI candidates pass the
  [console Ctrl-C test on x64 and arm64](https://github.com/webos21/crt-cli/blob/e2e382005b3e1ff36236f8dd0732205d04360b72/docs/acceptance/ci_acceptance.md#windows-console-ctrl-c-candidate-cli06-01-2026-12-11).
  Publish and adopt corrected signed SDK pins and verify the CLI release package before advertising support.
  Done with CLI 0.6.0 and the `.2` SDKs: both public Windows packages pass the
  [public replay including console Ctrl-C](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#cli-060-signed-publication-and-public-replay-cli06-05-2026-12-13). Windows arm64 first failed on an unexplained
  zlib rebuild hang and passed a second run; `crt-cli` TODO tracks it.

## Planned

These are follow-ups, not prerequisites for the accepted SDK stages. Keep the
original work IDs and capability prerequisites. The
[0.5.0 closeout](HISTORY.md#close-the-dev-sdk-050-release-queue) records the
completed release scope.

### CRT/PAL and Public ABI

#### Interactive job control (deferred until it's an actual priority)

Replay basis:
[interactive job-control policy](docs/design/job_control.md#interactive-job-control-decided-policy-not-yet-implemented)
. A future interactive consumer supplies the terminal acceptance cases.

- [ ] **JOB-01** Activate only for a real interactive-shell requirement: console-signal
  delivery, foreground process-group arbitration and an explicit stopped-child
  policy (Windows [`raise()` of a stop signal](docs/design/signal_delivery.md#sending-a-signal-and-default-actions-2026-11-27)
  fails with `ENOTSUP` today) before revisiting mksh's current job-control disablement. This is
  separate from non-interactive timeout/cancellation; do not enable it by merely
  defining `MKSH_UNEMPLOYED`, which disables job control. Follow the
  [owning design](docs/design/job_control.md#interactive-job-control-decided-policy-not-yet-implemented).
- [ ] **JOB-02** Activate with JOB-01, or when a non-CRT (native) program must end with its group on Windows: a
  group `kill(-pgid, SIGTERM)` is only counted for native programs, which have no receiver and keep running
  (by design, `kill()` returns 0 meaning "counted"; see
  [SIG-04](docs/design/windows_process_signals.md#process-groups-sig-04)). Decide a console-signal
  path for them (console control events reach the process, but not a per-process mask or handler) and the
  `-k`/`SIGKILL` fallback in `timeout` before changing it.

#### Shared libc exports on macOS and Windows

- [ ] **ABI-01** Export only a public list from `libc.dylib` and `libc.dll`,
  as [P1-01](HISTORY.md#export-an-explicit-symbol-list-from-the-linux-libcso-p1-01)
  did for ELF. The signed 0.5.0 libraries export 190 and 197 `__crt_*` names.
  Not urgent: Mach-O two-level namespace and PE per-DLL imports keep these names
  from capturing a host library's references. Survey first which internal names
  porting shims, upper runtimes and SDK programs link on each host, then build
  the list from [libc.map.txt](libc/libc.map.txt) plus those, and review the
  [ABI gate](docs/guides/sdk_ci.md#abi-gate-against-the-signed-baseline) report.

#### Consumer-driven CRT/PAL extensions

These are not automatic CLI prerequisites. Require a real consumer and
targeted regression evidence.

- [ ] **PAL-EXT-02** Extend the built-in DNS resolver only for a concrete consumer: Linux
  [search domains, `options`, caching and `/etc/hosts`](docs/design/dns_resolver.md#not-covered).
  AAAA lookups, TCP fallback and host server selection are done, and the curl port test passes on Windows
  ([evidence](HISTORY.md#curl-port-test-resolves-examplecom-on-windows-pal-ext-02)). A host with a local caching
  resolver already gets these from it.
- [ ] **PAL-EXT-03** Extend Windows AF_UNIX only for a concrete consumer: datagrams/abstract
  names, seqpacket MSG_PEEK, framed-stream ancillary messages, additional fd
  kinds, socket dup and CRT-path address reporting. Preserve accepted stream/
  seqpacket and existing file/pipe/memfd/socket-passing subsets
  ([Web acceptance](docs/acceptance/crtweb_acceptance.md),
  [PAL porting guide](docs/porting/sysroot_ports.md)).
- [ ] **PAL-EXT-04** Revisit a CRT-owned ELF loader only when a real consumer needs semantics
  the host adapter cannot provide
  ([loader milestones](docs/design/dynamic_loading.md#project-elf-loader-decision-and-milestones)).

#### Conditional Scudo production allocator

Keep the [baseline decision](docs/acceptance/allocator_baseline.md#final-decision).
The current allocator has indexed free bins, local coalescing and a heap tail,
not the former full-heap scans; it still has a global lock
([indexed-allocator evidence](docs/acceptance/allocator_baseline.md#web-camera-follow-up-2026-10-15)).
The resolved allocator-domain linkage incident does not justify replacement.

Regression basis: [fork test policy](docs/design/process_fork.md#test-policy-current),
the [Windows heap snapshot](docs/design/windows_fork_emulation.md#heap-snapshot-2026-11-27)
and the allocator baseline above. Adoption remains conditional on the workload and fork
evidence.

- [ ] **ALLOC-01** Evaluate Scudo only after a repeatable current-allocator limitation is
  measured in a real workload; retain the current implementation as reference.
- [ ] **ALLOC-02** Before any swap, decouple both Windows fork implementations from
  `__crt_malloc_os_region_count()`/`_base()`/`_size()` through an allocator-neutral
  heap-region snapshot contract; prove many-region child preservation first.
  The contract includes the [lock boundary](docs/design/windows_fork_emulation.md#heap-snapshot-2026-11-27):
  quiesce across the heap and image copy and release in parent and child, `_Fork()`
  included. Keep `fork_thread_test`'s allocator churn passing.
- [ ] **ALLOC-03** If justified, add an explicit allocator selection with pinned provenance
  and unchanged Bionic public behavior. Compare correctness, fork, performance,
  RSS, distribution and upper-runtime workloads on supported hosts before
  adoption; no mandatory Scudo conversion is scheduled.

### SDK and Developer Workflow

D4 is P2 expansion. The tranches below extend the bounded public 0.5.0
workflow without reopening its acceptance.

#### Tranche 5. Dependencies, variants, locks and cache (D4)

Baselines:
[CRT D3 producer review](docs/acceptance/sdk_split_acceptance.md#d3-closure-review-and-affected-host-plan-2026-11-09)
, [SQLite recipe status](docs/porting/porting_status.md#sqlite-amalgamation) and
[libpng recipe status](docs/porting/porting_status.md#libpng) . Qualify CLI dependency
resolution and store behavior with
[crt-cli D4-01 through D4-03](https://github.com/webos21/crt-cli/blob/main/TODO.md#d4---dependencies-variants-locks-and-local-cache)
.

- [ ] **D4-01** **5.1** Review SQLite `amalgamation` execution and libpng -> zlib
  dependency/provider/variant contracts. Revisit Windows `z.lib` layout before
  dependent ports; distinguish host tools from target ports and SDK providers.
- [ ] **D4-02** **5.2** Support CLI build-key/project-view/cache validation with three-host
  static/shared, ABI-mismatch, collision and rerun/recovery evidence.
  Bind native ports to exact SDK/target/tool identities regardless of storage backend.

#### Tranche 6. SDK-only application workflow (D5)

Acceptance basis:
[installed portable provider](docs/design/sdk_development_contract.md#portable-toolchain-contract-crt-31-stage-2)
,
[SDK source-hidden replay](docs/acceptance/sdk_split_acceptance.md#linux-source-hidden-replay-2026-10-27)
, [Web acceptance](docs/acceptance/crtweb_acceptance.md) for the Web worker boundary and
[project lifecycle PR-01 through PR-07](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#d2d5---project-sdk-and-creation)
. Pair with
[crt-cli D5-01 through D5-03](https://github.com/webos21/crt-cli/blob/main/TODO.md#d5---application-workflow)
and
[crt-cli D2-01](https://github.com/webos21/crt-cli/blob/main/TODO.md#d2---management-beyond-the-first-workflow)
for broader SDK selection.

- [ ] **D5-01** **6.1** Extend public imports and startup/link/runtime-query rules
  to supported Full stages. The [completed Dev SDK RC consumer replay](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L474-L492)
  does not qualify Full stages.
- [ ] **D5-02** **6.2** Validate CLI-owned templates and external C/C++/GFX/Media/UI/Web
  consumers, including runtime/worker resources and CLI self-build/run.
- [ ] **D5-03** **6.3** Support broader profile/capability metadata for project-specific SDK
  pins. Native-dev installed selection and explicit pinned first-build acquisition
  have [Linux evidence](docs/acceptance/sdk_split_acceptance.md#linux-pinned-https-sdk-handoff-2026-11-06)
  and [macOS replay](docs/acceptance/sdk_split_acceptance.md#macosarm64-selection-first-build-and-https-handoff-replay-2026-11-06);
  general profile/offline behavior stays here.

#### Tranche 7. Deployment and automation contracts (D6)

Acceptance basis:
[release assembly review](docs/acceptance/release_qualification.md#final-combined-assembly-review-2026-10-28)
,
[distribution gates PK-01 through PK-04](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#d6---distribution-and-diagnostics)
and
[public Preview replay](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/preview_acceptance.md)
as the bounded baseline. Pair with
[crt-cli D6-01 through D6-03](https://github.com/webos21/crt-cli/blob/main/TODO.md#d6---packaging-and-automation)
and the [0.5.0 CLI publication record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#publication-2026-12-02).
The complete package and lifecycle gates remain open.

- [ ] **D6-01** **7.1** Extend the SDK-owned runtime/resource/source-notice
  contract to general application packages that run without SDK/build/store roots.
  The [Dev SDK RC evidence](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L474-L492)
  does not cover general application packages.
- [ ] **D6-02** **7.2** Review general CLI application packaging, versioned JSON
  job events, and broader cancellation, locked/offline and recovery behavior
  through consumer evidence. The [Dev SDK RC Host Tools replays](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L474-L492)
  cover the bounded zlib workflow. The standalone CLI, scoped Doctor and initial
  recovery checks are in the [CLI release closeout](https://github.com/webos21/crt-cli/blob/main/HISTORY.md#close-the-standalone-cli-050-release-queue).
- [ ] **D6-03** **7.3** Review general default/project pin adoption and additional
  qualified host or SDK combinations beyond the [0.5.0 handoff](docs/acceptance/release_qualification.md#dev-sdk-050-public-releases-and-cli-handoff-2026-12-01).
  Keep project locks, release versions and CI bootstrap pins distinct.
  [Prior Windows handoff](docs/acceptance/sdk_split_acceptance.md#windows-cli-preview-publication-handoff-2026-11-10).

#### Tranche 8. Developer-tool integration and exercised combinations (D7)

Adoption evidence goes in the
[CLI compatibility ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#adoption-and-exercised-combinations)
. Pair with
[crt-cli D7-01 and D7-02](https://github.com/webos21/crt-cli/blob/main/TODO.md#d7---developer-tool-integration)
,
[crt-vscode installed VSIX replay](https://github.com/webos21/crt-vscode/blob/main/HISTORY.md#close-v4-02)
and
[crt-vscode V3-01 through V3-03](https://github.com/webos21/crt-vscode/blob/main/TODO.md#v3---debugging)
for the corresponding editor and debugger runs.

- [ ] **D7-01** **8.1** Support consumer-proven generic SDK/PAL/debugger gaps. `crt-vscode`
  owns extension/clangd/debug UX, CLI owns workflow and public command/JSON APIs;
  standalone Studio retains its later S0-S5 UI/input/IME/editor acceptance.
- [ ] **D7-02** **8.2** Review SDK/CLI/editor combinations beyond the
  [0.5.0 compatibility closeout](docs/acceptance/release_qualification.md#dev-sdk-050-production-runtime-and-compatibility-closeout-2026-12-02),
  including future debugger or editor capabilities.
  Record exact identities and native evidence in the CLI compatibility ledger.
  Windows debug acceptance requires its own ABI and debugger evidence.

Studio SDK-only S0/UI PoCs may proceed earlier. Live build/run requires the
applicable D5/D6 capabilities, not completion of every tranche or D7 approval
([feature prerequisites](docs/design/crt_studio.md#5-staged-goals)).

#### SDK workflow beyond the first preview

SDK-01 uses the
[CLI upgrade gates UP-01 through UP-07](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#d2---cli-self-upgrade)
with
[crt-cli D2-03](https://github.com/webos21/crt-cli/blob/main/TODO.md#d2---management-beyond-the-first-workflow)
. SDK-02 uses
[Full assembly evidence](docs/acceptance/release_qualification.md#final-combined-assembly-review-2026-10-28)
with
[crt-cli Full SDK P2-01](https://github.com/webos21/crt-cli/blob/main/TODO.md#full-sdk-support-p2-producer-gated)
. SDK-03 uses the
[SDK change and release gates](docs/design/sdk_development_contract.md#7-change-validation-and-release-principles)
and requires a native replay for each added pair.

- [ ] **SDK-01** **3.3** Support CLI self-upgrade staging, diagnosis, native activation and
  rollback without changing project SDK/port pins; it does not block D3.
- [ ] **SDK-02** **Full SDK delivery** (formerly S6): a Full SDK release workflow reusing the Dev SDK flow (S1-S5), once that flow is stable. Not scheduled; prerequisites:
  the Full-stage (`06-web`) install metadata/size limits and general stage/profile/version/update selection contracts when their consumer increment starts;
  the Full source/license/security/assembly review (Tranche 7.3 keeps it separate); the hosted runners' time/disk limits for Skia/FFmpeg/WebKit; and per-host scope
  (Windows/arm64 has no `06-web` collector scope, Linux/aarch64 `06-web` is an x86_64 cross target). Policy:
  [Full SDK and Development SDK](docs/design/sdk_development_contract.md#full-sdk-and-development-sdk-adopted-direction-2026-10-22); evidence: Full collection in
  [release qualification](docs/acceptance/release_qualification.md); procedure: [distribution](docs/guides/distribution.md#stage-production).
- [ ] **SDK-03** Expand the new workflow to additional native pairs before advertising it;
  retain existing five-pair results at their original artifact/source identities.

### Porting, Packaging and Host Tools

- [ ] **PAL-EXT-01** Re-measure CRT mksh/Make FFmpeg-configure scaling only if it is still a
  current bottleneck, including an optimized build and the indexed allocator;
  do not apply the old allocator diagnosis without new evidence
  ([Windows investigation](docs/bringup/crtweb_windows_tranche8.md)).
- [ ] **PAL-EXT-05** Consider a documented FreeType fallback mirror if source availability
  warrants it. Reuse existing shared-fetch retries and cached-archive SHA-256
  validation; these are not missing work
  ([fetch implementation](tools/fetch_ports.py),
  [FreeType recipe](porting/recipes/freetype.json)).
- [ ] **PAL-EXT-06** Package the Skia-less and FFmpeg-less closures on Linux as well: Linux still refuses both single-closure shapes, which Windows/x64, Windows/arm64 and macOS/arm64 package
  ([Windows/x64](docs/acceptance/crtui_acceptance.md#windowsx64-shared-runtime-closure-replay-2026-11-24),
  [Windows/arm64](docs/acceptance/crtui_acceptance.md#windowsarm64-packaging-and-closure-replay-2026-11-24),
  [macOS](docs/acceptance/crtui_acceptance.md#macosarm64-skia-less-and-ffmpeg-less-closure-packages-2026-11-24)). Do it only for a consumer that wants such a package; it needs its own native Linux replay.

#### Toybox applet expansion (deferred until it's an actual priority)

Acceptance basis:
[deferred applet status](docs/porting/toybox_applet_status.md#deferred-applets-and-why)
and, for the separate `timeout` case, [Windows process signals](docs/design/windows_process_signals.md#toybox-timeout-sig-05).

- [ ] **TOYBOX-01** Select additional applets only when an actual consumer needs them and the
  audited Bionic-compatible CRT/PAL surface and per-applet regressions exist.
  Keep the applet list, registration details and reasons in
  [Toybox applet status](docs/porting/toybox_applet_status.md); timeout follows the
  bounded process-signal gate, not a blanket applet-enablement pass.

### Upper Runtime Extensions

Keep these deferred; none is a prerequisite for the accepted SDK stages.
Scope and dependency policy belong to
[Runtime Roadmap: Deferred Scope](docs/design/runtime_roadmap.md#deferred-scope);
original acceptance evidence stays with each stage.

The [runtime stage gates](docs/design/runtime_roadmap.md#stage-gates) describe the
existing scope. Define feature-specific acceptance after a deferred feature is scoped.

- [ ] **WEB-01** WebRTC: activate only for a concrete real-time communication consumer
  ([roadmap](docs/design/runtime_roadmap.md#deferred-scope)).
- [ ] **WEB-02** JavaScriptCore reuse for non-WebView scripting: scope a separate embedding
  API only for a real consumer, reusing the existing engine rather than adding
  QuickJS or another required SDK stage; validate footprint and runtime closure
  ([roadmap](docs/design/runtime_roadmap.md#deferred-scope)).
- [ ] **WEB-03** WebGPU: define consumer scope and backend/dependency policy before scheduling
  ([roadmap](docs/design/runtime_roadmap.md#deferred-scope)).
- [ ] **WEB-04** EME/DRM: require a product and licensing/platform policy before implementation
  ([roadmap](docs/design/runtime_roadmap.md#deferred-scope)).
- [ ] **WEB-05** JS-native application bindings: define the required application/ABI contract
  before scheduling
  ([roadmap](docs/design/runtime_roadmap.md#deferred-scope)).

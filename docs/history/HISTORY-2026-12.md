# CRT History: December 2026

[Monthly archive](README.md) · [Original December log, lines 40-1318](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L40-L1318).
This is the month-end record; current support and follow-ups belong to
[STATUS](../../STATUS.md) and [TODO](../../TODO.md).

## Dev SDK releases and ABI policy

- The signed Dev SDK 0.5.0 shipped for five native hosts after rehearsal,
  comparison with the Preview ABI, and actual SDK/Host Tools/CLI zlib 1.3.1
  replays. Exact artifact and signature checks are in the
  [0.5.0 acceptance record](../acceptance/release_qualification.md#dev-sdk-050-public-releases-and-cli-handoff-2026-12-01).
- Dev SDK 0.6.0 from `18efe628` shipped for five hosts with zlib 1.4 and
  curl 8.24.0. Native integration and packaged curl passed; dependency advisory
  review was scoped to zlib and curl. Offline finalization rejected CRLF
  draft notes until the original LF form was restored.
  [0.6.0 release record](../acceptance/release_qualification.md#dev-sdk-060-public-releases-r06-03-r06-04-2026-12-10).
- P1-02 added a five-host ABI gate against signed 0.5.0, with deliberate
  export changes reviewed explicitly. P1-01 replaced Linux libc's wildcard
  map with an explicit public list. LINK-01 removed mixed static/shared CRT
  from SDK executables, with a distribution audit.
  [ABI gate](../guides/sdk_ci.md#abi-gate-against-the-signed-baseline) ·
  [ELF export evidence](../acceptance/release_qualification.md#libcso-export-manifest-p1-01-2026-12-08) ·
  [Original LINK-01 tests](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L463-L519).

## Signals, process groups and DNS

- SIG-01 through SIG-05 aligned child status, owned-child cooperative signal
  delivery, `execve()` forwarding, fork/relaunch teardown and Toybox
  `timeout`. Linux/macOS signal-aware waits and interrupted sleep were
  verified separately. Windows x64/arm64 exercised CRT groups, deadlines and
  cancellation; native non-CRT group delivery and interactive job control
  remain distinct. The original log preserves race reproductions, false leads
  and timing results. [Signal design](../design/windows_process_signals.md) ·
  [Original closeout](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L617-L701).
- Windows console Ctrl-C required signed replacement Dev SDKs
  `+windows.x64.2` and `+windows.arm64.2`. Native CLI cancellation, child
  cleanup and reuse were replayed with the replacements. Host Tools 0.6.0
  shipped on five hosts and was exercised with pinned public consumers.
  [Host Tools publication](../acceptance/host_tools_acceptance.md#host-tools-060-publication-2026-12-11) ·
  [Original CLI handoff](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L390-L422).
- PAL-EXT-02 added AAAA and TCP fallback for truncated DNS messages and host
  resolver-server selection. Windows curl resolved the public fixture;
  search domains, resolver options and caching were not thereby qualified.
  [Resolver contract and limits](../design/dns_resolver.md).

## UI and Full SDK qualification

- SDK-02.1 expanded the private CRTUI renderer, assets and input model.
  Extracted `05-ui` passed Linux x64, macOS arm64 and Windows x64 replays.
  Desktop Korean input used IBus, Apple's system IME and IMM32 respectively;
  CJK fallback pixels and the packaged notices were verified.
  [UI acceptance](../acceptance/crtui_acceptance.md#advanced-assets-ime-and-mesh-rendering-sdk-021).
- The WPE WebKit reference moved through 2.54.5 to 2.54.6 with source
  correspondence, advisory, license and carried-patch checks. Full SDK CI
  first qualified three native hosts, then Windows arm64 and Linux aarch64.
  The Linux/aarch64 cross-build was a separate check; the final package was
  built natively and replayed on a fresh runner.
  [Full SDK qualification](../acceptance/release_qualification.md#three-host-full-sdk-ci-qualification-sdk-022-and-sdk-023a).
- Package review found build-machine library paths in Linux FFmpeg relink
  metadata, transient Windows font caches and a clip path tied to the producer
  checkout. Relink rules, package cleanup and the demo lookup were corrected;
  the Windows relink command still names Windows SDK import libraries by path.
  [Original package review](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L164-L207).
- A Windows WebKit abort exposed a 32-bit mask in large partial `munmap()`;
  demand commitment for large `MAP_NORESERVE` mappings also reduced commitment
  pressure. The fixed ARM64 package passed 6,020 network cases versus 24
  failures in 3,010 with the prior package. That comparison does not isolate
  which change stopped the earlier hosted failure.
  [Original memory and Web network evidence](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L139-L260).

## Full SDK 0.6.0 publication and handoff

The original serial-less Full SDK was signed and published on five hosts;
it was not CLI-installable. SDK-02.4a-c verified utility ports on all five
hosts and bound the Full profile, portable link policy, workers/resources and
installed content to the final archive and receipt. SDK-02.4d-e published
five signed serial-2 releases from `9259232b`; CLI 0.7.0 replayed each one.
VSIX 0.5.0 passed the installed Full workflow on Linux x64, macOS arm64 and
Windows x64, with a short temp path for Windows Web.
[Original releases](../acceptance/release_qualification.md#full-sdk-060-public-releases-sdk-023b) ·
[Serial-2 receipts](../acceptance/release_qualification.md#full-sdk-060-serial-2-public-releases) ·
[Consumer handoff](../acceptance/release_qualification.md#full-sdk-060-consumer-handoff-sdk-024d-sdk-024e).

## Windows long temporary paths

The 108-byte AF_UNIX path bound caused Windows `socketpair()` to fail when
the temporary prefix was too long. TMP-01 added a system-temp fallback and
a same-process peer check; TMP-02 added a fitting path and startup
diagnostics to WebView. `socketpair_long_temp_test_runs` reproduced and then
passed on Windows x64. A copy of the Full SDK with the rebuilt DLL and header
passed Web with a 106-character profile, and with long temp variables. Other
hosts and a replacement signed SDK were not tested in that replay.
[PR #108](https://github.com/webos21/crt/pull/108) ·
[Exact test and conditions](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L42-L59).

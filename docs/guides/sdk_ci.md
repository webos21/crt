# SDK CI and Release Workflows

GitHub Actions qualifies the Development and Full SDKs through separate producer
workflows. Both use the protected draft and offline signature procedure. See the
[SDK development contract](../design/sdk_development_contract.md) and the
recorded [release qualification](../acceptance/release_qualification.md).

## Roles and who builds what

| Repository | Final artifact | CI builds | CI consumes |
| --- | --- | --- | --- |
| `crt` (this one) | the Dev SDK asset set (archive, portable toolchain contract, source assets, release manifest, sums) | the SDK, once per host | published CLI Preview (consumer smoke, S2; pinned in `.github/ci/sdk-pins.json`) |
| `crt-cli` | the `crt-cli` executable | the CLI | the *published* Dev SDK, pinned by digest and publisher signature |

Neither repository rebuilds the other's source. The producer publishes and signs; the consumer adopts through its own pin promotion
([policy](https://github.com/webos21/crt-cli/blob/main/docs/guides/development.md#ci-pin-promotion)). Sign the verified draft, publish it,
and verify the public bytes before updating the consumer lock.

## Workflows

| Workflow | Trigger | Does | Publishes |
| --- | --- | --- | --- |
| `ci.yml` | push to `main`, pull request, manual | the 5-host build and test matrix behind the single required check `CI gate`; a documentation-only change (Markdown, `docs/`, `porting/`) skips the matrix inside the workflow and the gate passes | nothing |
| `host-tools.yml` | manual | assembles and replays the independent host-tools bundle | nothing (artifacts only) |
| `sdk-integration.yml` | SDK-relevant push to `main`, weekly, manual | builds `crt-dev-release` on Linux x86_64/aarch64, macOS/arm64 and Windows/x64 and arm64, verifies the asset set from its bytes, runs the extracted archive as an external consumer with the producer checkout hidden | nothing (14-day artifacts) |
| `sdk-release.yml` | manual, `dry_run` default true | plan -> package -> verify -> approval-gated draft | no public release; non-rehearsals issue a stage receipt |
| `sdk-full-ci.yml` | manual on `main` and single-target ARM64 qualification branches | builds the Full SDK and replays the extracted `06-web` archive on each target | 14-day payload and verification artifacts |
| `sdk-full-release.yml` | manual on `main`, `dry_run` default true | selects a qualified Full SDK CI attempt and stages its exact bytes under approval | a draft and, for a non-rehearsal run, a stage receipt |
| `finalize-release.yml` | manual, eligible stage run ID | load the stage receipt, approve, verify all detached signatures and exact assets | the verified release with the draft's prerelease setting, without making it latest |

`main` is protected by the repository ruleset `main requires CI gate` (the same shape as crt-cli's): the branch cannot be deleted or force-pushed and the
`CI gate` status must pass; the repository admin role bypasses it. A required check cannot sit behind `paths-ignore` (a workflow that never starts
leaves it pending forever), so the classification is a `changes` job and `CI gate` always runs and fails when a code change's matrix failed, was
cancelled or never ran.

`sdk-integration` is deliberately **not** a required check: it is long (a full SDK build per host) and ci.yml already gates every
change. A red scheduled or path-triggered run is a regression or a changed external input, not noise.

## What `sdk-integration` proves

1. **Verifier tests** (`tools/test_ci_sdk_release.py`, `tools/test_sdk_workflows.py`): the verifier accepts a faithful set and rejects each
   tampering; workflow pin rules hold (below).
2. **Build** with the CI-only tag `v0.0.1-ci.<run id>`, which is a valid release tag but never a Preview name and is never published.
   Same configuration as the Previews: Release, imported libc++, Skia/FFmpeg/curl/LVGL off.
3. **`tools/ci_sdk_release.py verify`** re-derives from the bytes, importing none of the producer's code: the directory holds exactly the
   manifest's assets plus manifest and sums; sizes and SHA-256 agree between files, manifest and sums; the manifest names the expected
   profile, version, target and producer commit (`$GITHUB_SHA`); the archive extracts safely and boundedly to one `dev/` root; the install
   metadata (counts, sizes and the content identity) is true of the extracted tree; `VERSION`/`manifest.json` agree; the portable toolchain
   contract is bound to that content identity and commit and contains neither `external_os_sdk` nor the runner's workspace/temp paths.
   It prints the **manifest pin** (SHA-256 and size of the release manifest) that notes and consumer pins quote. Checked against the
   published Linux Preview `v0.0.1-preview.20261110.4`, it reproduces the documented pin `983dbcf1...b2c3` and content identity.
4. **External consumer** (`tools/test_dev_sdk_external.py`) on the *extracted* archive, the shipped bytes, not the build tree: static and
   shared C++ consumers build and run with the producer checkout and original SDK inaccessible (bubblewrap, Seatbelt, restricted token).
5. **Packaged program** (`tools/test_dev_sdk_programs.py`): the extracted `bin/curl --version` starts without library search variables
   and reports the SDK's own libcurl and mbedTLS. It shows that the program loads, not that a transfer works.
6. **Consumer smoke** (`tools/ci_sdk_cli_smoke.py`, S2): the published CLI Preview pinned in `.github/ci/sdk-pins.json` is downloaded; its size,
   SHA-256 and the detached publisher signature (RSA-PSS, checked with `openssl`, key fingerprint pinned) must match before it runs. It then
   `sdk install`s the archive just built using the manifest SHA-256 computed from those assets, the installed content identity must equal
   the manifest's, and a C and a C++ project run `new`, `build`, `test`, `run` and a warm rebuild that must reuse the whole cache. The only
   external inputs are the compiler/linker tools (LLVM 21 on Linux, Xcode tools on macOS, LLVM 22.1.8 plus the Windows import libraries).

Not proven here: Full SDK content, GPU/window/media behaviour, or publisher
authenticity of the just-built SDK. Publisher authentication is a separate
[offline signing and finalization gate](../security/publisher_signing.md#signing-procedure-owner).

For a source-hidden macOS CLI self-build replay, `tools/replay_cli_contract_macos.py`
defaults to clean SDK selection and records `allow_dirty_sdk: false`. Supply
`--allow-dirty-sdk` only for an explicitly identified local dirty experiment;
do not use it for CI/release qualification. The distinct pure C static/shared
provider matrix and exact consumer inputs are in the
[macOS Tranche 6.4 record](../acceptance/sdk_split_acceptance.md#macosarm64-pure-c-shared-provider-replay-2026-11-23).

## Pin rules (enforced by `tools/test_sdk_workflows.py`)

- Every `uses:` is a full 40-hex commit with its version in a trailing `# vX.Y.Z` comment; never a moving tag.
- `sdk-integration.yml` has `permissions: contents: read` only, no secrets, no `gh release`.
- LLVM is pinned in the workflow: **21** from the Ubuntu 26.04 archive on Linux (TLS descriptor code generation needs it), **22.1.8**
  (`llvmorg-22.1.8`) on Windows, Apple clang on macOS. Changing one is a reviewed change with its own evidence.
- Every script a workflow names and every push trigger path must exist.
- Unsupported OS/architecture pairs (macOS/x86_64, Linux/riscv) are **unverified**, not silently skipped: they have no matrix row and the
  guide above says so.
- Windows/arm64 (`windows-aarch64`, `windows-11-arm`) has a matrix row and, since the first crt-cli Preview for it
  (`v0.1.0-preview.20261118.windows-arm64.1`) was pinned in `.github/ci/sdk-pins.json`, the same consumer smoke (S2) as every other host. The
  `cli_preview: none` field is the mechanism for a host that has no pin yet: the run logs a notice and a "NOT RUN" summary line instead of
  silently passing, and `tools/test_sdk_workflows.py` fails if a host has neither a pin nor that field, or both. No row uses it now.
- The Windows isolation proof (the extracted archive consumed under a restricted token with the producer hidden) needs the producer checkout
  and the extracted SDK to be private to the runner user. On `windows-11-arm` the workspace is under `C:` and keeps `Users` and
  `Authenticated Users` entries after `icacls /inheritance:r` (which copies inherited entries) and `/grant:r` (which replaces only the accounts it
  names), so the first hosted run reported the checkout visible; the workflow now also removes those groups with `/remove:g` and prints the
  resulting ACL. The windows-latest workspace on `D:` was already private. The proof's denial check was not changed.

## Running the pieces locally

```bash
python3 tools/ci_sdk_release.py verify --assets <release/dev dir> --os linux --arch x86_64 \
    --version <tag> --commit <full sha> --forbid "$PWD" --json verification.json
CRT_SDK_VERIFY_REAL_ASSETS=<dir with a published Preview's assets> python3 -m unittest tools.test_ci_sdk_release
```

The build directory must be `<checkout>/out/<name>` (the workflow uses `out/sdk-ci`): `tools/crt-port-build.py` derives its port source
root from that shape, and an external `-B` fails with "source not found". The release collector requires a clean tree and a checkout equal to the SDK's producer commit, so a local build for `crt-dev-release`
uses a clean `git worktree` of the commit under test.

### Replaying a macOS port-test failure

After the build reaches a port test, reuse the retained `dev-*` directory under
`out/sdk-ci/development-sdk-work/` instead of rebuilding libc++ and the network ports.
On the retained staging SDK (not a previously published archive):

```bash
python3 tools/crt-port-build.py --sdk-root "$work/dev" --target-os macos --target-arch aarch64 \
    --source-root "$work/port-sources" --work-root "$work/port-build-utilities" \
    --install-prefix "$work/dev" --port nlohmann-json --test
otool -L "$work/port-build-utilities/tests/nlohmann-json/roundtrip-static"
otool -L "$work/port-build-utilities/tests/nlohmann-json/roundtrip-shared"
```

Use the actual retained directory for `work`. `otool -L` reports declared imports;
`DYLD_PRINT_LIBRARIES=1` on direct execution shows the mapped images. Do not set
`DYLD_LIBRARY_PATH` to the SDK globally: even a static CRT consumer can load Apple
libc++ through libSystem. Check curl's `port-build-curl/work/curl/config.log` for
the actual mbedTLS `conftest` link and execution. See the
[macOS replay](../acceptance/release_qualification.md#macos-dyld-investigation-and-local-replay-2026-11-17)
for the native versus hosted scope.

## ABI gate against the signed baseline

[`tools/dev_sdk_abi_gate.py`](../../tools/dev_sdk_abi_gate.py) compares every
ELF, Mach-O or PE image, object and archive of an extracted Dev SDK with the
signed release [pinned for its host](../../.github/ci/sdk-abi-baselines.json).
It checks the pin's size and digest and the publisher signature before
extracting the baseline, and verifies the candidate with `verify_dist.py`.

```bash
python3 tools/dev_sdk_abi_gate.py --candidate out/<build>/dist/dev --output <new directory>
```

`--baseline-from <directory>` takes an already downloaded archive and `.sig`.
Linux needs `readelf` and `llvm-nm`, macOS `nm`, `otool` and `lipo`, Windows
`llvm-readobj` and `llvm-nm`; `openssl` is needed everywhere. Exit status is 0
for a pass, 1 for incompatible differences and 2 when no comparison was made.
`report.md` and `report.json` list the differences:

- **Fail:** a removed image or alias, a removed or changed library export or
  static definition, an added or removed native library dependency, changed load
  metadata (SONAME, install name, loader, search paths, deployment target).
- **Review only:** additions, symbol-level import changes, exports an
  executable loses or changes (nothing links against the SDK's programs, and
  their export tables follow the libc code they pulled in), dependency order,
  and the Mach-O build SDK and current versions.

The gate does not define the public ABI: any externally visible library name
counts, including internal `__crt_*` helpers and archive members. To accept a reviewed
difference, add `{"host", "path", "kind", "item", "reason"}` to the pin file's
`accepted` array, copying the first four from `report.json`. When one reason
covers several findings of one path and kind, use `"items"` with the list of
them. Move a baseline
only in a reviewed commit that cites the release record.

`sdk-integration` runs the gate on all five hosts and keeps the report as an
artifact. That workflow is not a required check.

On Linux it then runs
[`tools/test_dev_sdk_old_consumers.py`](../../tools/test_dev_sdk_old_consumers.py):
shared C and C++ programs built with the baseline SDK, run with only `libc.so`
replaced by the candidate's. Rebuilt consumers cannot show that a dropped export
breaks already built ones.

```bash
python3 tools/test_dev_sdk_old_consumers.py --baseline <gate output>/baseline/dev --candidate <candidate SDK> --output <new directory>
```

## Releasing a Dev SDK (`sdk-release.yml`)

CI success is necessary, never publication authority. The workflow is manual (`workflow_dispatch`) and `dry_run` defaults to **true**.

| Job | Runner | Permission | Does |
| --- | --- | --- | --- |
| `plan` | ubuntu-24.04 | read (+ `actions: read`) | refuses the request unless: host/serial are valid, the commit is a full SHA that is an ancestor of `origin/main` and has a successful `CI` run (a docs-only commit, which `ci.yml` does not run for, is covered by its nearest ancestor with a run, provided every commit passed over changed only `*.md` or `docs/**`; `porting/**` counts as code here), no release of that tag exists, the notes are a `docs/releases/*.md` file at that commit that renders, and the `release` environment **has required reviewers** (GitHub auto-creates a missing environment with no approval, so its absence must fail, not pass) |
| `package` | the host's runner | read | builds exactly that commit with `crt-dev-release` as version `v0.6.0` (`CRT_RELEASE_TAG`), downloaded from the real tag (`CRT_RELEASE_DOWNLOAD_TAG`); `ci_sdk_release.py verify` on the result; uploads the six assets |
| `verify` | a fresh runner of the same host | read | downloads the artifact, re-verifies it, and runs the S2 consumer smoke (pinned CLI Preview installs the packaged archive; C and C++ build/test/run, cold and warm); a first host without a published CLI records S2 as `NOT RUN` and runs the source-hidden native consumer of the extracted archive instead |
| `stage` | ubuntu-24.04 | **write**, behind environment `release` | waits for a reviewer, re-verifies the bytes, creates a draft and verifies the download. Never publishes or overwrites |

A dry run goes through the same approval and creates a verified draft without
a finalization receipt; delete that draft by hand. Dispatch from `main`
and choose a tested commit containing the staging driver.

**Version and tag.** From 0.5.0 the owner publishes per-host releases that are
not prereleases (decided 2026-11-26). Every host builds the same SDK version,
`v0.6.0` (`SDK_VERSION` in `tools/ci_sdk_publish.py`); it is in the SDK
`VERSION`, manifest and asset names, which already carry OS and architecture.
Each host has its own git tag and GitHub release, the version plus the host
label: `v0.6.0+linux.x64`, `v0.6.0+macos.arm64`. Serial 1 has no suffix; a
replacement build of the same version and host takes `.2` and up, because a
published release is never overwritten. `+` appears only in the tag and in the
stage-source download URL, never in an asset name. Releases are created with
`--latest=false`; consumers pin a tag. The earlier
`v0.0.1-preview.<date>.<os>.<arch>.<serial>` Previews stay as published.

The first `dry_run` checks draft creation and authenticated download by the
`+` tag. The first publication checks the public download URL and the CLI's
redirect policy. Follow the [rehearsal record](../acceptance/release_qualification.md#linuxx86_64-dev-sdk-050-release-rehearsal-2026-11-30)
for the steps already exercised. The [Preview trust policy](../design/dev_preview_trust.md)
has a [0.5.0 and 0.6.0 section](../design/dev_preview_trust.md#development-sdk-050-and-060-trust-policy)
for these releases. Reserve serial 1 for the first publication, and use a
separate unused serial for each rehearsal. Approve and finish one draft
job before starting the next host's rehearsal: the draft jobs share the
`release-publication` concurrency group, and a newly pending job can
replace a pending job in that group.

Host keys: `linux-x64`, `linux-arm64`, `macos-arm64`, `windows-x64` and
`windows-arm64`. All five have pins and run the normal consumer smoke.

**Notes** are a reviewed file: copy `docs/releases/sdk_release_notes_template.md` to `docs/releases/release_notes_<tag>.md` in a commit that precedes the release
commit. The workflow fills `{{TAG}} {{COMMIT}} {{TARGET}} {{MANIFEST_SHA256}} {{MANIFEST_BYTES}} {{CONTENT_SHA256}} {{ASSET_TABLE}}` from the verified bytes; any other token,
or a template without the pins, stops it.
Use the reviewed [0.6.0 Dev SDK notes](../releases/release_notes_v0.6.0_dev_sdk.md)
for the common claims (the [0.5.0 notes](../releases/release_notes_v0.5.0_dev_sdk.md) are the previous release's). Review the exact candidate for ABI, source and notice
correspondence, and affected native consumer and Host Tools combinations
before authorizing publication. A rehearsal or an earlier CI SDK does not
authorize publication of a separately built package.

**Finalization.** With `dry_run: false` the stage job retains the draft receipt
for 14 days. Follow the [offline signing procedure](../security/publisher_signing.md#signing-procedure-owner)
for all six assets, then dispatch `finalize-release.yml` with the stage run ID.
Staging and finalization each require approval in the main-only `release`
environment. Consumer pin promotion follows independent public-byte verification.


## Qualifying and releasing a Full SDK

1. On `main`, run **Full SDK CI**. The default version is
   `v0.6.0-full.ci.<run_id>.<run_attempt>`. Check build time and recorded
   disk use on each target before scheduling regular runs. The Linux
   producers use a virtual Wayland output for their graphical checks.
   Every host builds natively with `CRT_FULL_SDK_CLI_INSTALLABLE=ON`, and a
   fresh runner of the same architecture verifies the extracted Full SDK.
   A previous macOS/Windows CI archive without install metadata requires
   explicit `legacy_replay=true` with `replay_run`; that replay cannot qualify
   an archive for protected publication. Select `linux-arm64` or `windows-arm64` to qualify
   one ARM64 lane with a CI version. Windows arm64 builds and verifies on
   `windows-11-arm` with ARM64 LLVM, and checks the machine type of packaged
   PE images and rebuilt consumers. Skia m148 uses a pinned Windows x64 GN
   generator under host emulation. The ARM64 target is passed to the CRT compiler.
2. Commit reviewed Full release notes using the
   [Full SDK template](../releases/full_sdk_release_notes_template.md).
   Dispatch **Full SDK CI** with `release_candidate=true` and an unused
   serial (`2` or higher for `v0.6.0`). Every host embeds `v0.6.0`. The original GitHub tags were
   `v0.6.0+full.linux.x64`, `v0.6.0+full.linux.arm64`,
   `v0.6.0+full.macos.arm64`, `v0.6.0+full.windows.x64` and
   `v0.6.0+full.windows.arm64`,
   followed by `.2` or higher for a CLI-installable candidate. The verifier
   binds the archive, `full.json` and the portable toolchain asset in its receipt.
   The source recipes and source offer use the same tag. The committed WebKit
   pin must pass the live advisory check and the existing Web release policy.
   If a verification runner is not assigned, rerun just that job. At the start
   of each Verify job, CI selects that host's newest retained payload by
   artifact ID and checks its successful build and upload at the producer
   commit. The verification receipt records the selected build attempt.
   A successful qualification attempt may use payloads and receipts from
   different attempts of the **same Full SDK CI run**. Each host's receipt
   must identify its actual producer attempt at the same commit, release
   version and serial. Check that the original payloads and receipts are
   still available before relying on a partial retry; a full rerun can remove
   earlier artifacts. A missing or expired artifact cannot be substituted
   with bytes from another run.
   For a run whose workflow predates this selection, dispatch a macOS-only
   diagnostic with `target=macos-arm64` and `replay_run` set to the completed
   source run. Set `release_candidate` and `serial` to the source candidate's
   values. The replay builds no SDKs and its receipt records the original
   producer. Protected staging requires qualification within the source CI run.
3. Run **Full SDK release** with the successful CI run ID, one native host,
   the matching serial and the notes path at the producer SHA. Use
   `ci_attempt` to pin an earlier successful qualification attempt if a newer
   retry has started; leave it empty to require the latest attempt to pass.
   Review the run, commit, tag, native evidence and the selected producer and
   verifier attempt and artifact IDs before approving the `release` job.
   Staging downloads by ID and rechecks the verification receipt digest,
   every payload file's size and SHA-256, and the Full install binding.
   The default `dry_run=true`
   creates a rehearsal draft without a finalization receipt. Clear an
   abandoned rehearsal draft before staging that tag again.
4. For an approved publication use `dry_run=false`. Attach one offline
   `<asset>.sig` for every staged asset, including the portable toolchain,
   manifest and checksums. Run **Finalize signed release** with the Full staging run ID.
   Approve the protected finalization job. It checks the signatures and
   draft identity, publishes as a non-latest release and re-verifies the
   downloads without credentials.

To do the signing for all five hosts at once, run
`python3 tools/sign_release.py --version 0.6.0 --key <private key> --upload` on
the machine that holds the key. It checks each draft against its staging
receipt, downloads the payload (about 1.5 GB for 0.6.0) to
`out/release-signing/`, signs and verifies every asset, attaches the signatures
and prints the five finalizer commands. It does not publish. `--plan` lists the
drafts without a key or payload download.

Record the retained CI and staging receipts in
[release qualification](../acceptance/release_qualification.md#full-sdk-github-actions-sdk-023).
CLI and VS Code adoption use their own reviewed producer identities.

## Releasing Host Tools 0.6.0

Run `host-tools.yml` on the reviewed producer commit for all five native hosts.
It uses the signed public Dev SDK 0.6.0 pins in
[`host-tools-sdk-pins.json`](../../.github/ci/host-tools-sdk-pins.json). The
Windows replay also requires the packaged `timeout` to deliver `SIGTERM` to a
relocated `mksh`: the trap must run and exit 7 rather than rely on `SIGKILL`.
This does not qualify console Ctrl-C or a new CLI artifact.

After the matrix passes, verify the archive, checksums, release record and
native replay against the run. Stage the archive, checksum file and release
record as a draft for each host using the bundle's
`v0.6.0-hosttools.<yyyymmdd>.<os>-<arch>.<n>` tag and the exact assembler
commit. Sign all three payload files offline and verify their detached
signatures with the [publisher key](../security/publisher_signing.md) before
publishing each bundle as a regular release (`prerelease=false`). Do not set a
Host Tools release as the repository's `Latest`; check that the Dev SDK remains
selected afterward, even when the update uses `make_latest=false`. The Host
Tools workflow does not upload to GitHub Releases or issue a
`finalize-release.yml` receipt. Re-download and verify each public payload
before changing any CLI pin; retain the old bundles.

## First-host bootstrap (a host without a published CLI)

The normal gate has a circle on a host's very first Preview: the CRT release check needs a published, signed crt-cli for that host to install the
archive (S2), and the crt-cli release build needs the published, signed Dev SDK
of that host. The exception is **narrow, visible and self-ending**.
Windows/arm64 formerly used it and now has a pin; the sequence below is its
historical first-host record.

**What replaces S2, and what is never claimed.** The packaged bytes are still re-verified from scratch on a second runner (`ci_sdk_release.py verify`:
asset set, digests, install metadata, portable contract, no runner paths), and the *extracted archive* is consumed by the source-hidden native C/C++
consumer (`tools/test_dev_sdk_external.py`, restricted token with the producer checkout inaccessible). That proves the SDK is complete and usable
without CRT's sources. It does **not** prove that crt-cli installs it: the job summary says `NOT RUN (first-host bootstrap)`, the reviewed notes must say
so, and no receipt of the missing smoke exists. A pass of this path is never described as an S2 pass.

**Rules enforced in code** (`smoke_policy` in `tools/ci_sdk_publish.py`, run by `plan` and again by `stage`; tested in `tools/test_ci_sdk_publish.py`
and `tools/test_sdk_workflows.py`):

1. Only a host marked `bootstrap` in `HOSTS` may run without a pinned CLI; any other host without a pin is refused (a deleted pin cannot silently
   turn the smoke off).
2. The reviewed notes must contain the exact sentence `Consumer smoke by the published CLI: NOT RUN (first-host bootstrap)`; without it the release
   is refused before anything is built.
3. A `bootstrap` host that has gained a pin is refused until the mark is removed: the exception ends the moment the first CLI is pinned, and the next
   Preview of that host runs the normal smoke.
4. The marked host and the `cli_preview: none` row of `sdk-integration.yml` must be the same host.

**Order for the first Windows/arm64 Preview and its CLI.** Each step needs the previous step's published, signed bytes; none of them is performed
by a workflow without a human, and a failed step is retained, not retried until green.

| Step | Who | Gate / evidence |
| --- | --- | --- |
| 1. Policy | reviewed commit | this section and the tests above; owner approval of the exception |
| 2. Workflow wiring | reviewed commit, hosted CI on a PR | `windows-arm64` is offered by `sdk-release.yml`; a dry run of `plan`/`package`/`verify` on that host with the NOT RUN record |
| 3. First SDK Preview | owner starts `sdk-release.yml` (`dry_run` first), a `release` reviewer approves, owner signs offline | a clean commit built by the workflow, never an earlier local candidate; the run IDs, approval and signature are recorded in [release qualification](../acceptance/release_qualification.md) |
| 4. First CLI | crt-cli bootstrap procedure, from the *published, signed* SDK only | seed -> self-build, native tests, package, isolated run, public SDK acquisition; the CLI's own bootstrap publication and signature |
| 5. Pins | crt-cli, then crt | exact SDK + CLI pair in `docs/compatibility.md`; crt-cli pins and enables its ARM64 CI row; crt adds `windows-aarch64` to `sdk-pins.json` and drops `cli_preview: none` and `bootstrap` in the same reviewed commit |
| 6. Normal path | both | SDK and CLI release dry runs pass on the normal gate, including S2 with the published ARM64 CLI; the exception is closed |

Local candidates (an earlier rehearsal SDK or a locally built CLI) remain path-validation evidence only and are never promoted.

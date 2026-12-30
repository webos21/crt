# Release qualification and assembly rehearsal

This record owns the identified artifacts and positive local collection evidence
for the release qualification and assembly rehearsal, completed **2026-10-28**
within the per-host local scope below; see the [October completion record](../history/HISTORY-2026-10.md#web-distribution-and-release-qualification-october-1828).
The [build-system scope](build_system_acceptance.md#release-qualification-scope-split-2026-10-23)
defines the gate; the completed [SDK split](sdk_split_acceptance.md) does not
qualify old candidates for release. CLI adoption remains consumer-owned.

Linux/x86_64, macOS/arm64 and Windows/x64 native local assembly pass below.
Linux/aarch64 passes native Development assembly and separate Full `06-web`
cross compile/package from x86_64. The [combined review](#final-combined-assembly-review-2026-10-28)
accepts the local rehearsal and retains the promotion boundary and source-asset
variants. Existing SDK split evidence stays accepted at its original pins.

## Execution scope

Start with native Linux/x86_64. Use `v0.4.0-rehearsal.20261027` as the local
rehearsal version parameter; no Git tag or release URL is created by selecting
that string. Freeze one clean CRT commit after the pin/tooling changes pass,
then generate the plain predecessor, Development SDK, cumulative Full `06-web`
SDK and corresponding stage-source assets from that identity. Existing
`development` SDKs remain evidence of their original builds and are not inputs
to positive release collection.

Run the actual `crt-dev-release` and `crt-full-release` targets with fresh
output directories. Require ordinary/profile verification, extracted archive
checks, manifests/checksums, known clean source assets, matching
producer/base/compile/collector identities and inherited runtime bytes.
Retain the Web advisory/support-window and source-offer checks. Review the
resulting artifacts before closing the tranche. Other-host native acceptance
of a new pin is recorded separately; patch application on Linux cannot grant it.

The existing owner Web approval is unchanged. Local assembly does not create a
tag, upload assets, publish a release, promote a CLI lock or claim SDK/CLI/Studio
compatibility. Those actions remain separate from this rehearsal.

## Full SDK WebKit 2.54.5 source preflight (2026-12-14)

The `SDK-02` Linux x64 review ran the live advisory and release index
check against the current `2.54.2` product pin. It failed the advisory
check for the affected version and identified `2.54.5` as the newest
micro release. The same check passed against `2.54.5`.
[Official advisory](https://wpewebkit.org/security/WSA-2026-0007.html) ·
[2.54.5 release](https://wpewebkit.org/release/wpewebkit-2.54.5.html).

The candidate archive is 49,598,020 bytes with SHA-256
`f9b8bad19d2873a5a433b2d69877319ad1d910cb10fce7d35e2ae8ac42f6f77c`,
matching the upstream release page. The detached archive signature and
annotated tag signature verify under the previously pinned fingerprint
`5AA3BC334FD7E3369E7C77B291C559DBE4C9123B`. Tag object
`e2174b47af58a91eb3136bc16b9348bc714f8b49` peels to commit
`9210bc95b3f361491b2e5db814b4a6882807c7e0` and tree
`e4ce64151cb457aa72ff9b1b6cf527a4810cc72c`. The 462,421-entry
recursive listing has SHA-256
`2d4681979681e32636bf521dea8143060ab1a7e990e59ab8827d28d4d5850796`.
Tarball correspondence found 34,456 byte-identical files and 130 more
matching after CRLF normalization, with zero content differences.

Seven upstream files touched by CRT patches changed from `2.54.2`.
Patch application on the authenticated candidate inputs passed with
fuzz zero for Linux (17), macOS (22) and Windows (18).

On 2026-12-15 the tracked pin was updated to this source. A clean sparse
checkout reproduced the pinned commit, tree and listing digest. The archive
inventory retains all 64 exact license and notice files. The Source header
scanner classified 69,603 files, adding three BSD-2-Clause files. The 23
carried patches kept their existing hunks. Regeneration changed 16 before/after
digests, and strict replay verified the Linux, macOS and Windows selections
including the stacked WebPage patch. The live advisory preflight passed and the
release policy accepted the pin under the recorded owner's decision.

Original evidence is under `out/full-sdk-lvgl-package-linux/webkit-2.54.5-source/`.
The renewed checkout and advisory report are under `out/sdk-full-2545-qualification/`.
The source checks are independent of native `06-web` compilation and packaging.

## Full SDK GitHub Actions (SDK-02.3)

[Full SDK CI](../../.github/workflows/sdk-full-ci.yml) checks the WebKit pin
before building Linux x64, Linux arm64, macOS arm64, Windows x64 and Windows
arm64 from the same clean dispatch commit. It runs manually with read-only
repository permissions. The Linux arm64 path builds the Dev SDK and `05-ui`
on an ARM64 runner, then cross-builds `06-web` on an x64 runner. The cross-build
uses the predecessor SDK and explicit target OS graphics link inputs, and audits
the architecture of the packaged ELF binaries and static archives. On Windows
arm64, the verifier checks that the packaged PE images and rebuilt consumers
are ARM64.

Fresh target runners verify the exact asset set, the stage recipe chain, the
CRT producer and WebKit identities, the LGPL source offer and the extracted
content hash. The consumer smoke rebuilds the CRTUI pixel/CJK fixture and
CRT-Web browser against the extracted SDK. The browser replay checks loading,
script execution, pixels and worker process ownership.

[Full SDK release](../../.github/workflows/sdk-full-release.yml) requires a
successful qualification attempt of a final-candidate run on `main`. A
verification-only rerun may qualify an older payload from the same run.
The gate resolves each host's receipt to the producer attempt it names and
requires both jobs to have succeeded. The protected job downloads the
approved files and receipt by artifact ID, rechecks the receipt SHA-256 and
payload sizes and hashes, and stages a draft under the existing `release`
approval. The [shared finalizer](../../.github/workflows/finalize-release.yml)
requires offline signatures and verifies each public Full SDK URL anonymously.
See the [operator procedure](../guides/sdk_ci.md#qualifying-and-releasing-a-full-sdk).

Local Linux replay rebuilt and ran `crtui_render_test` with a previously
extracted `05-ui` SDK. Pixel, CJK and lifecycle checks passed. Workflow
linting and offline regressions exercise identity mismatch, tampering,
incomplete CI attempts and the protected draft selection.

### Three-host Full SDK CI qualification (SDK-02.2 and SDK-02.3a)

[Full SDK CI run 49569567688](https://github.com/webos21/crt/actions/runs/49569567688)
completed on 2026-12-16 KST. Attempt 1 used clean CRT commit
`0bcffb8c45a346e829412b6867d29250cf16ae95`, WPE WebKit 2.54.5 and SDK version
`v0.6.0-full.ci.49569567688.1`. All three producers passed the Web API,
packaged browser and HTTP/TLS tests. Release assembly verified that the
inherited runtime bytes match the Dev SDK from the same commit.

| Target | Producer job elapsed | Isolated Web build tree | Distribution tree | Extracted verification |
| --- | ---: | ---: | ---: | --- |
| Linux x64 | 1 h 42 min | 8.1 GiB | 1.5 GiB | [Passed](https://github.com/webos21/crt/actions/runs/49569567688/job/152740608579) |
| macOS arm64 | 2 h 7 min | 8.0 GiB | 1.3 GiB | [Passed on macOS 15](https://github.com/webos21/crt/actions/runs/49569567688/job/152740608033) |
| Windows x64 | 2 h 11 min | 9.7 GiB | 3.1 GiB | [Passed](https://github.com/webos21/crt/actions/runs/49569567688/job/152740608047) |

The elapsed times cover the producer jobs through artifact upload. The disk
figures come from the `du -sh` reports at the end of each producer job.
All three fresh runners matched the SDK to the source archives, producer
commit and corresponding source offer. The rebuilt CRTUI renderer and Web
browser passed on each target. The browser observers verified Host, Web and
Network process mappings and found no remaining owned processes after exit.

| Target | Verified extracted content SHA-256 |
| --- | --- |
| Linux x64 | `78c1486effe8d1219060dd5096f4d16daec34d577df57623d954d96f913e6262` |
| macOS arm64 | `a920d485ef02fe9e7a84fdedfa0fce512c256e2049c33648f99e4af733ba9efe` |
| Windows x64 | `05c4ff239c2ed4abca669bb19b04e6b0c4b1093bb4e7548afe29879a3dda530d` |

The protected final-candidate draft, offline signing and public download
verification remain under SDK-02.3b.

### Linux arm64 Full SDK CI qualification (SDK-02.3c)

[Full SDK CI run 49676058257](https://github.com/webos21/crt/actions/runs/49676058257)
used CRT commit `1a163bdbedea608d22f2a0e38de47a544e34295a`, WPE WebKit 2.54.5 and
SDK version `v0.6.0-full.ci.49676058257.1`. The
[Ubuntu 26.04 arm64 input job](https://github.com/webos21/crt/actions/runs/49676058257/job/153012815324)
built the Dev SDK and `05-ui`, passed the Dev SDK test and transferred four
AArch64 graphics libraries as target link inputs outside the SDK.

The [Linux x64 cross-build job](https://github.com/webos21/crt/actions/runs/49676058257/job/153022092797)
completed `06-web` and release assembly in 1 h 32 min. The isolated build
used 7.2 GiB. All 174 ELF files and the objects in all 29 static archives
were AArch64. `gperf`, ICU generators, Perl, Python and Ruby were x86-64.
Fontconfig regenerated a matching header with the build-host tool.

The [fresh Linux arm64 replay](https://github.com/webos21/crt/actions/runs/49676058257/job/153071575494)
verified the nine release assets, source correspondence and 4,127 extracted
entries. It rebuilt and ran the CRTUI renderer with pixel, CJK fallback and
lifecycle checks. The rebuilt browser passed load, pixel and script checks.
The observer verified the Host, Network and Web process mappings, with one
CRT C++ runtime set per role and no processes left after exit.

| CI asset or receipt | SHA-256 |
| --- | --- |
| `06-web` archive (121,205,368 bytes) | `d430ca2819f9cfda19901e57041294dac8798e151251bcd5513785eb283c57b2` |
| Extracted SDK content | `6ce7723c691edc1e29402d38a6acbc040bd2b9448e8cf4d6f7722f4b324f1f46` |

An independent Linux x64 build with the same ARM64 inputs also passed the
architecture audit, release assembly and extracted source correspondence
checks. Its extracted content SHA-256 was
`a6c6c714fd7afd03fd6a9a044f369eca0afba74b4c84c9916854c486e4e570d3`.
This ARM64 replay covers the packaged CRTUI and CPU browser. The standalone
producer-side Web API and HTTP/TLS suite and GPU or peripheral replay were
outside this run.

### Native Linux arm64 Full SDK CI build

[Full SDK CI run 50756128450](https://github.com/webos21/crt/actions/runs/50756128450)
used CRT commit `5b49d4369a4ea3c2a0d6fcba056152a8dffe3706` on 2026-12-21
(`target=linux-arm64`, `release_candidate=false`). It replaces the x64 cross
build above: one `ubuntu-26.04-arm` job built the cumulative SDK through
`06-web`, and a fresh runner of the same architecture verified the extracted
archive. The build job took 1 h 3 min.

Unlike the cross build, the native producer ran the Web API test, the browser
smoke, the packaged process observation, the ten HTTP/TLS cases and the Host
ABI audit. The fresh runner verified the `06-web` archive, the source assets
and the native UI and Web consumers. GPU and peripheral replay were outside
this run, as were the other four targets.

The manifest records `web_runtime.build_host`. `verify_dist.py` requires the
host/target split evidence for a Linux/aarch64 SDK unless that host is native.
The x86_64-host cross procedure remains in the tools.

### Windows arm64 build-tool preflight (SDK-02.3d)

[Runner probe 49678961507](https://github.com/webos21/crt/actions/runs/49678961507/job/153022815372)
ran natively on `windows-11-arm`. The pinned ARM64 LLVM 22.1.8 reported the
`aarch64-pc-windows-msvc` host toolchain triple. The x64 MinGW build tools
produced and ran an x64 test executable under host emulation. Git's POSIX Perl
needed additional pure Perl modules for OpenSSL configuration.

The [first Full SDK run](https://github.com/webos21/crt/actions/runs/49723708730)
exposed an obsolete CMake architecture check that dropped `05-ui` from the
Windows ARM64 Web build dependencies. Restoring that dependency allowed the
producer to build its own matching predecessor.

[Full SDK CI run 49728184667](https://github.com/webos21/crt/actions/runs/49728184667)
passed the ARM64 `05-ui` distribution check and the `06-web` port tests,
including ICU's generated data and OpenSSL's static TLS probe. The workflow
used the Windows x64 build of Skia m148's pinned GN revision under host
emulation after the corresponding ARM64 package returned HTTP 404. Target
Skia and Web dependencies continued to use ARM64 LLVM. WebKit configured and
started Ninja, which returned exit 1 without printing its compiler diagnostic.
The workflow now streams WebKit configure and Ninja output and retains the
logs on failure. [Run 49738881939](https://github.com/webos21/crt/actions/runs/49738881939)
reached the job timeout in the `curl-openssl` configure step before WebKit
compilation. The same configure step had passed in the earlier run.

[Run 49781655073](https://github.com/webos21/crt/actions/runs/49781655073)
passed the separate Dev SDK and `05-ui` build. Its second build invocation
exposed a repeated substitution of the already pinned `python3.exe` path
in Skia's GN rules. Pinning the complete launcher token fixes the repeated
build and repairs the written path when it has already been duplicated.
[Run 49789269150](https://github.com/webos21/crt/actions/runs/49789269150)
passed the predecessor step and reused the Skia outputs on its second build
invocation. WebKit's CRT COFF build then failed on the Linux ARM64 page-size
alignment in `WTFConfig`. The native runner reported a 4 KiB page size and
64 KiB allocation granularity. A local LLVM cross compile reproduced the
alignment error and produced ARM64 COFF objects for `WTFConfig` and
`LLIntData` after the patch selected the 4 KiB page bound. The patch retains
the runtime page-size check.

### Windows arm64 Full SDK CI qualification (SDK-02.3d)

[Full SDK CI run 49809301751](https://github.com/webos21/crt/actions/runs/49809301751)
used CRT commit `9d705498b2829b41b07644a0b0dd1ee234a87da3`, WPE WebKit 2.54.5,
native LLVM 22.1.8 and SDK version `v0.6.0-full.ci.49809301751.1`.
The [`windows-11-arm` producer](https://github.com/webos21/crt/actions/runs/49809301751/job/153461948297)
completed Dev, `05-ui`, `06-web` and release assembly in 1 h 47 min. Its
isolated Web build directory used 9.7 GiB. The `crtweb_api_test` and the
installed browser passed, including the loopback HTTP and TLS trust checks.
The producer repeated the browser tests after extracting the SDK archive.
The completed log recorded `curl-openssl` and `libpsl` configure times of
155.6 s and 39.8 s. The CI replay started while the live log was delayed
was canceled after this run passed.

The [fresh Windows arm64 replay](https://github.com/webos21/crt/actions/runs/49809301751/job/153541688779)
verified the nine release assets, their source correspondence and 6,068
extracted entries. All 251 packaged PE images and both rebuilt consumers
were ARM64. The CRTUI renderer passed the pixel, CJK fallback and 40-cycle
lifecycle checks. The browser passed load, pixel and script checks. The
observer verified the Host, Network and Web processes with one CRT C++
runtime set per role, no disallowed mappings and no processes left after exit.

| CI asset or receipt | SHA-256 |
| --- | --- |
| `06-web` archive (359,310,349 bytes) | `b08c75c4b0cfb5bd5daa8904a37dd52d9ebf365bd17b355db8fbdb26f7f4c4a5` |
| Extracted SDK content | `ac0bc1ee2a9cb51277eeaf7bc81b94b0e71f06cdb3235b74f7be1f9def7ab29a` |

This replay covers the packaged CRTUI and CPU browser. The protected
five-target candidate, offline signing and public download checks remain
under SDK-02.3b.

### Five-target candidate and release rehearsal (SDK-02.3b)

[Full SDK CI run 50780157897](https://github.com/webos21/crt/actions/runs/50780157897),
attempt 1, built CRT commit `cf599ce42598ff0bce6ebc958de086d1dcb9f633` on
2026-12-21 (`target=all`, `release_candidate=true`, `serial=1`). All five
targets built natively, including the Windows `munmap()` fix, and each passed
the fresh-runner replay of its extracted `06-web` archive.

| Target | Build job |
| --- | --- |
| Linux x64 | 2 h 1 min |
| Linux arm64 | 1 h 34 min |
| macOS arm64 | 2 h 6 min |
| Windows x64 | 2 h 19 min |
| Windows arm64 | 2 h 45 min |

[Full SDK release run 50811075841](https://github.com/webos21/crt/actions/runs/50811075841)
rehearsed Linux x64 with `dry_run=true` and the
[Full SDK 0.6.0 notes](../releases/release_notes_v0.6.0_full_sdk.md). After
`release` environment approval it created a draft for
`v0.6.0+full.linux.x64` at the producer commit with nine uploaded assets. The
notes had no unfilled placeholder, and the SHA-256 values in their asset table
matched the digests GitHub reported. No tag was created and no finalization
receipt was issued. The draft was then deleted.

| Rehearsed asset or content | SHA-256 |
| --- | --- |
| `06-web` archive (126,449,984 bytes) | `814240b9a7da7ee3b0c37dbba67ae76c0d687e2739da8cac048021f743320532` |
| Release manifest (2,093 bytes) | `1222184c77a88cc4096aadc30ecfc413b3ab0c9089ef6b9e69349bbc8c815c64` |
| Extracted SDK content | `d5cd897e1c6bf11e8538b1aa183137214aa439c5806477d7ac1f4c75fc72ae53` |

The rehearsal did not download the draft assets, and the other four targets
were not rehearsed. The candidate review, offline signatures, approved
publication and public download checks remain. The CI release assets and
verification receipts are retained for 14 days, through 2027-01-04. The later
[public releases](#full-sdk-060-public-releases-sdk-023b) completed those gates.

### Full SDK 0.6.0 public releases (SDK-02.3b)

The five releases were published on 2026-12-26 as regular, non-latest releases
of cumulative stage `06-web` with WPE WebKit 2.54.6.
[Full SDK CI run 51715047761](https://github.com/webos21/crt/actions/runs/51715047761), attempt 1, built CRT commit
`1bc2a3d301a85fcffd7afe46c4fac275a66a2968` for all five targets with serial 1.
Each host has nine payload assets and their nine detached signatures. The owner
signed offline, and each finalizer run checked the signatures against the pinned
publisher key, published the draft and verified every asset through its public
URL without credentials.

| Release tag | Staging run | Finalizer run | Release manifest SHA-256 | Installed SDK content SHA-256 |
| --- | --- | --- | --- | --- |
| [`v0.6.0+full.linux.x64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.x64) | [51772363175](https://github.com/webos21/crt/actions/runs/51772363175) | [51891856536](https://github.com/webos21/crt/actions/runs/51891856536) | `c00be5176a4aab667dcab1c1fd596583aa29becb5fa58cce3a1800f5570bd3df` | `673842630d9d08d6e895c54e8ae291973541b2444791d9fb66ab4c6a5fbac7b7` |
| [`v0.6.0+full.linux.arm64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.arm64) | [51775384474](https://github.com/webos21/crt/actions/runs/51775384474) | [51891859146](https://github.com/webos21/crt/actions/runs/51891859146) | `41d404c5103172e948de4aec102499400c5c908a0306332e90ffa54901011f78` | `02238c6efc76813bc5bdce5777403d54354340cadeffb97530228a390d6aee75` |
| [`v0.6.0+full.macos.arm64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.macos.arm64) | [51775664061](https://github.com/webos21/crt/actions/runs/51775664061) | [51891861808](https://github.com/webos21/crt/actions/runs/51891861808) | `93d810cf2eac5f4851b3a4f240f3a4bc4373f8e11bb5ea6c648c97e209c0aea3` | `58a00ba0567676ebf189b99434cc113b32db63484eb132500f9a78f7bdd97e84` |
| [`v0.6.0+full.windows.x64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.x64) | [51775824214](https://github.com/webos21/crt/actions/runs/51775824214) | [51891864652](https://github.com/webos21/crt/actions/runs/51891864652) | `005c99733e842bb7583f411ef848c0165e0565335f5869ca212d03161773b30e` | `186f3a4e9ac8919c815c773a8d817f0d621097b22de144c53303751e534c3291` |
| [`v0.6.0+full.windows.arm64`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.arm64) | [51775997495](https://github.com/webos21/crt/actions/runs/51775997495) | [51891867523](https://github.com/webos21/crt/actions/runs/51891867523) | `a87b9e055987bb706a75a76649e3c0ed92eab8e7f09fbb46e5d0f1e165b10bbe` | `5426669d3a647963523e8a8b516ebb219e53c829510348ff484bc3e35ba50053` |

The Full SDK CI replay scope above is the qualification scope. It does not
cover GPU, window or media hardware behaviour, and public CLI or editor
adoption is not part of this record. The Windows FFmpeg relink commands name
Windows SDK 10.0.26100.0 import libraries by path.

### Full profile and utility port qualification (SDK-02.4a)

[Full SDK CI run 51898035498](https://github.com/webos21/crt/actions/runs/51898035498),
attempt 1, was dispatched from `main` at
`109c8249bd35346367ae73ed312a73be98c64145` with `target=all` and
`release_candidate=false`. This produces unpublished
`v0.6.0-full.ci.51898035498.1` candidates; it does not change the public 0.6.0
releases above. macOS arm64 and Windows x64/arm64 built and uploaded their
archives. [Linux x64](https://github.com/webos21/crt/actions/runs/51898035498/job/160454804245)
and [Linux arm64](https://github.com/webos21/crt/actions/runs/51898035498/job/160454804227)
passed the utility port round trips during assembly, then failed before
archiving. The utility installer ran a whole-tree ELF runtime-path cleanup
before the Web stage set the package-local paths for `WebProcess`. The
cleanup correctly refused to remove the worker's only usable path. Because two
builds failed, the original run did not start any extracted-archive jobs.

The fix limits binary and text relocation to files added by the utility port
install, leaves inherited files to the owning stage, and retains the
only-usable-path check. Off-host fixtures cover both the untouched Web worker
and refusal of an unsafe utility library. Two unpublished follow-ups exercise
the affected artifacts separately:

| Run | Scope |
| --- | --- |
| [51918060321](https://github.com/webos21/crt/actions/runs/51918060321) | Linux x64/arm64 rebuilt from `cfd645e0453cf95543c1e8d336a45979cb0d32de`; both builds and fresh native archive replays passed. |
| [51918062841](https://github.com/webos21/crt/actions/runs/51918062841) | All three fresh native replays passed for the unchanged macOS/Windows archives from run 51898035498, using their producer commit. |

For each host, match `full-sdk-assets-<host>-1` to its
`full-sdk-verified-<host>-1` native receipt. Check the archive and extracted
content digests, then verify that:

- `share/crt/contracts/full.json` is format 1, identifies the clean cumulative
  `06-web` producer and native target, and has the expected capabilities and
  runtime digests.
- cJSON 1.7.19 ships its public header, static archive and native shared
  library; nlohmann/json 3.12.0 ships its public headers as a header-only port.
- xz 5.8.3 ships the liblzma headers, static archive and native shared library;
  the recipe does not build the xz command-line utilities.
- The SDK manifest declares the installed artifacts, recipe provenance and
  license notices for the three ports.

All five artifacts passed fresh native CRTUI render and CRTWeb browser
checks. An independent extraction matched each archive and extracted
content digest against its native receipt and verified the Full sidecar
and all nine capabilities, runtime digests, utility headers and static/shared
library shapes, recipes and notices. On both Linux hosts, cJSON shipped
`libcjson.a` and `libcjson.so.1.7.19`, and liblzma shipped `liblzma.a` and
`liblzma.so.5.8.3`, with their declared shared-library aliases.

| Host | Build run | Archive SHA-256 | Extracted content SHA-256 | `full.json` SHA-256 |
| --- | --- | --- | --- | --- |
| Linux x64 | 51918060321 | `bd4b8e878797acac6238fbe65ac2b2c612b1da136fe57e49c5ff9b600ac8d950` | `274d84da3511aba4c6190209a316d552ae2618fe2e4c4f660d8f21b0a722734f` | `c4d2691cfee2b310be5d6363370c8043b922064b0d8402ef70b32f607e6e608e` |
| Linux arm64 | 51918060321 | `09f1edf2611b27551bf15e383d98c8d77dd2ebba2fc34208d8b0f95840ab4bae` | `2eff3b03450a7c44c7ac0ebd88ab313ae6e0eedb85050e235244d86f491ac769` | `0c0364d69d67ee302158050cd1c66f963ff3547f5dcd84f1608c016310a0efb8` |
| macOS arm64 | 51898035498 | `8610678ca08c08d73013bdeee7ed5d3b116d1e6b7d0688dc15320b4a23d5fa7f` | `04cb5e68488aaa6919a53621eab990731a7efc095c877c194a94f2fc53aad06e` | `5e384e432e8f231d70997fd8b98974ab3fec07dd28357358bebb30cb5f9e8960` |
| Windows x64 | 51898035498 | `0c8a5c6f7aafc3798e1c7e14b1f1dcca22cba67b154ce9a5c6169041e653d460` | `853e827609dcf6b6018a2361e27bb5487ba60675b32c7a866e4728499292f280` | `180bb53f2b23e74797f81139dfa74605e7900701c00f529304c8e0ff61a183d4` |
| Windows arm64 | 51898035498 | `dab0d24894edca182eeed88013562633e1b45cfb9233b40c3e7da923bca883fa` | `83fd83baa74db408c34faf977b49741b04d66fa7d4b33e1f2840dbce23002314` | `5b62fdc4971923b642955ada8af34230f3e21d32a22bbe908634ea99da430b5d` |

Local audit records are under `out/sdk-02-4a-51918060321/` and
`out/sdk-02-4a-51898035498/`. This closes SDK-02.4a on two exact unpublished
candidate sets. It is not a single five-host release candidate; the portable
CLI toolchain, release install metadata and public consumer acceptance
remain under SDK-02.4b onward.

### Full portable toolchain contract (SDK-02.4b)

Reused the exact five SDK-02.4a archives above. The Full profile and all
exported component artifact paths, OS prerequisite lists, four Web process
paths, private runtime directory, font resources, source records and notices
were checked against each extracted tree. This was a package check for
Linux x64/arm64 and Windows x64/arm64, not native command replay on those
hosts. PE import tables on both Windows targets confirmed that the public
`libcrtweb.dll` needs the private Web DLL directory at initial load; the
header-only WebView leaves that search confined to its child processes.

On macOS arm64 the native portable contract for content
`04cb5e68488aaa6919a53621eab990731a7efc095c877c194a94f2fc53aad06e`
had SHA-256
`39d94fd2e9b6c61f81b2c6d414c0b2c84f283cb71570a7adcb49ca610a2292fb`.
It rebuilt and ran 19 consumer cases by expanding the exported argv directly
with Clang. C, C++, GFX, GPU, Skia, Media, UI and the UI MediaView companion
passed with static and shared CRT linkage. The UI vector probe passed only
with the supported static closure; the shared UI hides its LVGL allocator
symbols. The shared Web C API probe passed, and the rebuilt C++ WebView
passed HTML load, JavaScript title and pixel checks with the packaged Web
workers and font configuration. This replay did not use the installed
compiler wrappers at consumer build time or override system library search.

The macOS arm64 Dev 0.6.0 SDK (content
`0a60afc9e65b0ab7e1d953ebfb247b7e4eccf435ea23b6f1b5eeaea89dd7ff32`)
was exported with the prior and updated exporter. Every JSON field except
the exporter file's provenance hash compared equal. For a producer replay,
run `tools/export_cli_toolchain.py --portable --sdk-root <extracted-sdk> --output <new-json>`
on the SDK's native host. The local JSONs and replay are under
`out/sdk-02-4b/`; the
[contract definition](../design/sdk_development_contract.md#portable-full-toolchain-contract-sdk-024b)
defines the consumer inputs.

This closes the producer contract export. Archived release metadata,
installed CLI replay, fresh native qualification and publication still belong
to SDK-02.4c/4d and CLI P2.

### Full release install binding (SDK-02.4c)

Replayed the collector and fresh-extraction verifier on macOS arm64 with a
local copy of the SDK-02.4a archive and source assets from run `51898035498`
(`109c8249bd35346367ae73ed312a73be98c64145`). The archive SHA-256 stayed
`8610678ca08c08d73013bdeee7ed5d3b116d1e6b7d0688dc15320b4a23d5fa7f`.
The manifest and SHA256SUMS now identify the toolchain asset in the local
copy. Re-extraction matched 4,127 entries and all three receipt identities:

| Binding | SHA-256 |
| --- | --- |
| Extracted content | `04cb5e68488aaa6919a53621eab990731a7efc095c877c194a94f2fc53aad06e` |
| `share/crt/contracts/full.json` | `5e384e432e8f231d70997fd8b98974ab3fec07dd28357358bebb30cb5f9e8960` |
| Portable toolchain asset | `39d94fd2e9b6c61f81b2c6d414c0b2c84f283cb71570a7adcb49ca610a2292fb` |

The verifier passed the rebuilt CRTUI render and Web browser/worker audit
with no owned Web processes left running. The local manifest, contract and
verification receipt are under `out/sdk-02-4c/`. Offline tests reject
missing assets, legacy/Dev identities, wrong extraction metadata, changed
profile bytes, changed or mismatched toolchain contents and receipts without
the install binding. The originally published Full and Dev assets were
not changed. This is verification of the binding and gates, not a new
hosted run, public acceptance, or an installed CLI replay; those remain in
SDK-02.4d and CLI P2.

### macOS Full SDK CLI handoff preflight (SDK-02.4d)

After [PR #103](https://github.com/webos21/crt/pull/103) merged at
`4a35e1de`, tested the local SDK-02.4c macOS arm64 candidate above with
the public CLI 0.6.0 executable (SHA-256
`1ab879a5a180bf82be3e3128d6f5d46a0a2dd56b62934cafd7d92ce36fdc4f33`).
The unpublished Full release manifest SHA-256 was
`cdcc0302fa76a555c595dd7d3530759462770c3c299a1f37e6e500ac58b19927`.
The archive and toolchain matched their manifest digests. Seatbelt denied
network and access to both checkouts (including their build trees); the CLI,
release assets, HOME and project lived in a scratch directory outside them.
PATH was empty of tools; Xcode tool paths were supplied explicitly for builds.

The pinned `sdk install` rejected Full both in an empty store and after
Dev was installed: exit 1, missing `share/crt/contracts/development.json`
and unsupported SDK stage (expected `02-cxx`). The public Dev SDK 0.6.0
control installed, created a C++ project, built, tested and ran it. The
failed Full attempt did not change the installed SDK list or the Dev
project lock, and a subsequent build using that lock passed. Local evidence:
`out/sdk-02-4d-macos/handoff-preflight.json` and per-command JSON logs.

The installation and toolchain selection paths on `crt-cli` main
(`77fa13bc4e411a4fc76a5eab326ca29b41544e2c`) still require the Dev
profile. This is a CLI adoption blocker, not a reason to change the Full
package to look like Dev. Complete
[CLI P2-01/02](https://github.com/webos21/crt-cli/blob/77fa13bc4e411a4fc76a5eab326ca29b41544e2c/TODO.md)
and replay a Full-capable CLI before closing the macOS handoff. Full install,
selection, upper-runtime build/run and the later five-host release gate
are not qualified by this preflight.

On the same unpublished bytes, the source-built macOS CLI with P2-01
changes (executable SHA-256
`8bfc50d056c1ac60d2dc777f3b6d7187b8075692b269951d7944288ebec7b47c`)
passed 23 local install/selection checks and 11 pinned HTTPS/reuse checks.
It retained the public Dev lock and default, and ran a basic C++ application
against the installed Full SDK. The CLI owns the candidate acceptance
record; the local replay logs are under
`out/sdk-02-4d-macos/p2-01-native-final/` and `p2-01-https-final/`.
P2-02 upper-runtime applications, the five-host candidate and publication
are still open.

On the merged P2-01 CLI, the first macOS P2-02 replay used the same pinned
candidate and both source trees were hidden. The shared GFX software-frame
and Media decode apps, static/shared core UI, and shared Web C API version
probe passed. The CLI still needs the Full component link policies: static
GFX/Media, both Skia linkage cases, and the packaged WebView did not build.
The Web C API probe did not start workers. See the
[CLI acceptance record](https://github.com/webos21/crt-cli/blob/22e55407575a57b6d63422a2d037e559e84316da/docs/acceptance/sdk_install_acceptance.md#full-sdk-application-preflight-macosarm64-p2-02)
for the native command results and required follow-up. This is a consumer
gap, not a change to the SDK-02.4b producer contract; SDK-02.4d stays open.

The CLI component/Web runtime implementation was then replayed against the
same macOS archive and contract, without repacking. Static and shared GFX,
Media, Skia and core UI passed. The installed-CLI WebView app used the
packaged host, worker layout and font configuration and passed HTML,
JavaScript and pixel checks. The public Dev 0.6.0 control also retained its
default selection and lock. See
[CLI replay evidence](https://github.com/webos21/crt-cli/blob/22e55407575a57b6d63422a2d037e559e84316da/docs/acceptance/sdk_install_acceptance.md#component-and-web-runtime-replay).
This closes the macOS upper-runtime app gap above.

The [CLI P2-02 candidate closeout](https://github.com/webos21/crt-cli/blob/057ca3cce04e46dd4656750da17b6df558a67a6d/docs/acceptance/sdk_install_acceptance.md#full-sdk-native-application-and-recovery-replay-p2-02-closeout)
reused the Linux and Windows archives from SDK-02.4a. The hosted
[initial run](https://github.com/webos21/crt-cli/actions/runs/52197406339)
and [Windows Web follow-up](https://github.com/webos21/crt-cli/actions/runs/52208199850)
together passed ten app/linkage cases and two forced install/build
recovery cases per Linux x64/arm64 and Windows x64/arm64 host. Windows Web
C API and WebView passed after correcting the test's path comparison; the
CLI, SDK archive, extracted content and toolchain bytes did not change.
This completes the CLI's candidate handoff, not native qualification of
one final five-host release or its signing and publication.

### Full SDK qualification across retry attempts

[Full SDK CI #36, attempt 6](https://github.com/webos21/crt/actions/runs/52210271418/attempts/6)
passed the macOS 15 arm64 verification after hosted runner allocation
failures. Its receipt (artifact ID `18029072506`) names the original
producer attempt 1, commit `9259232b` and tag `v0.6.0+full.macos.arm64.2`;
the corresponding macOS payload artifact ID was `18022064672`. The
retained receipt passed the host, commit, run, producer-attempt and Full
install-binding checks. Offline tests cover this selection pattern, while
the live read-only staging preflight rejected attempt 6 because GitHub no
longer listed the attempt-1 payloads or the earlier verification receipts
after the full attempt-7 rerun started. No draft was created and the
attempt-7 execution was not changed by the staging check.

### Full SDK 0.6.0 serial 2 public releases

On 2026-12-29 the protected finalizer published all five Full SDK serial-2
drafts as regular, non-latest releases. The tags point directly to
`9259232b0783b936bc982ab31d8fc36ec3a1a00f`.
[Full SDK CI #36, qualification attempt 8](https://github.com/webos21/crt/actions/runs/52210271418/attempts/8)
used build attempt 7 for all five payloads. Native verification used attempt 7
for Linux and Windows and attempt 8 for macOS ARM64.

Each finalizer used the receipt from its successful protected staging run,
verified the ten offline signatures, and rechecked every public asset after
publication. An independent download over unauthenticated HTTPS matched all
100 asset sizes and SHA-256 values to the release inventory, matched the
50 payloads to their staging receipts, and verified all 50 signatures. The
publisher SPKI SHA-256 fingerprint is `59218576956e493476bc36f7385d8e01a03ff9b92946a531b013ad3937d43fa2`.

| Release tag | Staging run | Finalizer run | Release manifest SHA-256 | Installed SDK content SHA-256 |
| --- | --- | --- | --- | --- |
| [`v0.6.0+full.linux.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.x64.2) | [52446411761](https://github.com/webos21/crt/actions/runs/52446411761) | [52452917750](https://github.com/webos21/crt/actions/runs/52452917750) | `985f85cc7d5cfb4e383661dd644a15f33176c2dbf9cb597d4d0cfd829dca3b63` | `5e6b230d7347e1dfe8a8bf82cc085338baa1ac4e13be67fa4acf929cfcb4a304` |
| [`v0.6.0+full.linux.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.linux.arm64.2) | [52447676628](https://github.com/webos21/crt/actions/runs/52447676628) | [52452920518 (attempt 2)](https://github.com/webos21/crt/actions/runs/52452920518/attempts/2) | `70bfd2ebc21c122106bde1b6a2caf374b380d39a2205d54e37c83335309b1df9` | `374aa498f52d29cc30f0fae70a34a88e36cfec08e38f976ab1bb00f530b0e525` |
| [`v0.6.0+full.macos.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.macos.arm64.2) | [52447846005](https://github.com/webos21/crt/actions/runs/52447846005) | [52453974361](https://github.com/webos21/crt/actions/runs/52453974361) | `dc3369b8ae966898a3c24274ff0f334821f2afc1bbba4232f79125f4a9334b79` | `11157cc67de510f7e353d196d9cd6ca0a77938f60819ef5ce74c37f0d411f12b` |
| [`v0.6.0+full.windows.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.x64.2) | [52448026957](https://github.com/webos21/crt/actions/runs/52448026957) | [52452927301](https://github.com/webos21/crt/actions/runs/52452927301) | `de3d473a89b68836ce03807286976cb98cbbdff3b50ca91594265fab9abf9df3` | `fac090110384b405c493f84b53d68e55220eaa5565c9c862df6d9c6444f052eb` |
| [`v0.6.0+full.windows.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bfull.windows.arm64.2) | [52448242641](https://github.com/webos21/crt/actions/runs/52448242641) | [52454101777](https://github.com/webos21/crt/actions/runs/52454101777) | `13d1facae1fb03e557a0a0687aed9dee22b367ed5c7eade85aa22a3cb46b759b` | `c24a61d0069c213bab5bd5f45baf9e7991fa8f645267b1009325554e0e53933a` |

### Full SDK 0.6.0 consumer handoff (SDK-02.4d, SDK-02.4e)

SDK-02.4d: the macOS candidate passed the CLI handoff (CLI P2-01/02), the exact
serial-2 payloads passed native qualification and were signed, published and
re-verified as recorded above. The installed CLI then acquired each serial 2
from an empty store and ran Dev, UI and Web applications on all five hosts,
first with a candidate
([P2-03](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#public-full-sdk-060-serial-2-on-five-native-hosts-p2-03))
and then with the public CLI 0.7.0
([P2-04](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#cli-070-public-release-with-dev-and-full-sdk-060-p2-04-2026-12-30)).

SDK-02.4e, only the combinations that passed (2026-12-31):

- **D6-03.** Dev remains the default and Full is opt-in; installing Full does not
  migrate a project lock. Release versions (SDK 0.6.0, CLI 0.7.0) and the CLI's
  CI bootstrap pins (still 0.6.0) stay distinct.
- **D7-02.** CLI 0.7.0 with Full SDK 0.6.0 serial 2 on five hosts. The installed
  [VSIX 0.5.0 workflow](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#installed-vsix-050-with-cli-070-and-full-sdk-060-linux-x64-2026-12-31)
  is recorded for Linux x64 only. The other editor hosts remain
  [VF06-03](https://github.com/webos21/crt-vscode/blob/main/TODO.md#vf06--full-sdk-060-editor-replay).
- **SDK-03.** No host pair was added beyond the five.

## WebKit 2.54.2 source gate (2026-10-27)

Starting CRT baseline: `2dfd37c`. The previous Windows/x64 candidate correctly
reported a stale `2.54.1` micro pin. The official
[2.54.2 release](https://wpewebkit.org/release/wpewebkit-2.54.2.html), dated
2026-10-23, and the [release index](https://wpewebkit.org/releases/) confirm the
replacement. Local evidence root: `out/release-qualification-linux-20261027/pin/`.

- Archive: `wpewebkit-2.54.2.tar.xz`, **49,565,492 bytes**, SHA-256
  `f3284e19e47fcb5ac8c63c2e1c113dbd65b2423eb8a545f5b345707829004f56`,
  matching the published checksum.
- Both the detached archive signature and annotated tag signature verify with
  fingerprint `5AA3BC334FD7E3369E7C77B291C559DBE4C9123B` in a private GnuPG home.
  This verifies signatures under that key, not independent signer identity.
- Tag object `6c294e37d744618c3f9983b44c7759b8265ecf63` peels to commit
  `32717fabcb9dcad9aa00a54ef1f23e41ee64e849`; tree
  `952d1a2ab51b8c902861f5f3da1a3726b6b106b8`, **462,138** entries, recursive
  listing SHA-256 `67328e85b8da67d9355498a5aa4301bf9630b0c5ae9f301b0d66b5d40d9ba7c5`.
- Complete tarball/commit correspondence: **34,445** identical regular files,
  **130** ANGLE files matching after CRLF-to-LF normalization, **zero** content
  differences. Only the archive has **4,525** generated Documentation files and
  `NEWS`; only the commit has **35,810** additional `Source/` files.
- Regenerated license inventories: **64** unchanged license/notice files;
  **69,600** product-tree files classified. GPL/MPL/unknown classes remain
  explicit; their counts do not increase. This scan describes source files,
  not the binary's compiled-object license composition.
- Reviewed all seven changed upstream files touched by carried patches. The
  **23 patch files are unchanged**; **16** before/after hashes were refreshed
  for those files, including the stacked WebPage patch. Linux/macOS/Windows
  selections apply with **zero fuzz** (17/22/18 patches). Patch-manifest license
  and pristine-byte checks pass against the new product tree.
- Fresh official advisory snapshot: `passed`, `pin_is_latest_micro` and
  `series_within_grace` are true; latest listed advisory `WSA-2026-0006`.
  The snapshot alone keeps `public_release_allowed: false`; the existing owner
  decision and native packaging evidence are separate inputs.

Receipts: `identity.json`, `archive-signature.log`, `tag-signature.log`,
`correspondence.json`, `license-inventory.json`, `license-scan.json`,
`patch-replay.json`, `patch-{linux,macos,windows}.log` and `security.json`.
The pristine source checkout and original archive/signature remain retained.
Native compile/run of the new pin and real release collection are not yet
accepted by this source gate.

The normal patch harness also verifies all selected before/after hashes on
fresh disposable trees (`hash-verified-{linux,macos,windows}.log`); the pristine
product checkout remains clean. Focused unit suites: fetch **6/6**, licensing
**15/15**, JSC build helpers **13/13**, Web stage **47/49** with two
host-conditional skips. This does not claim native other-host execution.

## Linux/x86_64 positive assembly (2026-10-27)

**Accepted locally:** real Development and Full `06-web` collection, from clean
CRT `3741ea515f129483efa631c6d2663d27de9ebc62`, version parameter
`v0.4.0-rehearsal.20261027`, native Linux/x86_64, Clang 21.1.8, Debug. The local
baseline commit freezes the source; selecting the version creates no Git tag.
No dirty allowance, metadata-only repair, predecessor relabeling or old CRT
binary reuse was used. Source-only/download caches were copied to a fresh
build root; `source-caches.json` identifies them. The verified WebKit source
cache contains the new commit and pristine checkout, not a previous Web build.

From that exact clean commit, with a fresh output root and the verified source
cache prepared there, the native entry points are:

```sh
rehearsal_root="$PWD/out/release-qualification-linux-20261027"
cmake --fresh --preset linux-host-ninja-debug -B "$rehearsal_root/build" \
  -DCRT_RELEASE_TAG=v0.4.0-rehearsal.20261027 \
  -DCRT_WEB_SOURCE_CACHE="$rehearsal_root/source-cache" -DCRT_WEB_JOBS=6
cmake --build "$rehearsal_root/build" --target crt-development-sdk-test -j 6
cmake --build "$rehearsal_root/build" \
  --target crt-c-test crt-dev-release crt-full-release -j 6
cmake --build "$rehearsal_root/build" --target crt-cxx-test -j 6
python3 tools/test_sdk_split_s5.py \
  --sdk-root "$rehearsal_root/build/dist/dev" \
  --full-sdk "$rehearsal_root/build/dist/06-web" \
  --output "$rehearsal_root/s5-replay"
```

Choose a different fresh evidence root when repeating; the strict collectors
and S5 driver refuse existing output identities. Documentation added after this
run does not change the producer commit: collect from `3741ea5`, not a newer
documentation commit. The direct external Dev consumer was also run before
Full production (`dev-external/`); S5 repeats it on its extracted package.

The Dev producer/base/compile and Full/collector source identities all match the
fixed clean commit. All five stage-source assets (`02` through `06`) retain
that commit and `working_tree_dirty: false`. Both SDK `VERSION` files, recipe
download URLs and release manifests use the selected rehearsal version.
All **23** inherited runtime digests match across the plain predecessor, Dev
and Full inputs. Original Dev/Full payloads remain unchanged by S5.

| Collected artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.4.0-rehearsal.20261027-linux-x86_64-dev.tar.xz` | 8,939,540 | `beb0783073547cca309b8880542e2332ac46e43a5afa08c95b3dbe3cbf891b24` |
| `crt-v0.4.0-rehearsal.20261027-linux-x86_64-06-web.tar.xz` | 96,953,696 | `0c27d9f89bc78f04baa38000fc09eda00b44157e3092074205f031a8791b99c3` |
| `crt-v0.4.0-rehearsal.20261027-corresponding-source.tar.xz` | 25,235,504 | `b04a5d60a854152381619339fc68350a9ecd4f4e945908546d7ba89bc36710a7` |

The Dev release manifest lists its SDK plus two stage-source assets; Full lists
its SDK, all five stage-source assets and the corresponding-source bundle.
Every listed size/SHA-256 matches both the actual file and the respective
`SHA256SUMS` entry. Release-manifest SHA-256 values:

- Dev: `9cdc805dfc0990c6c4e4d8a7ab07f3e74062aa3e82d711ca0b72425a86298e8c`.
- Full: `e233c834d056a687805c9b46b39e02e86bdd8739288743e0858d66c7222c7165`.

Independent extraction compares **2,579** Dev and **3,641** Full file/symlink
paths exactly to their original SDK inventories. The extracted Full lives in
`Full release rechecked/06-web` (spaces in the path), passes `verify_dist.py`,
the real collector `check_pair` and its pinned clean Web source-asset check.
The Dev manifest SHA-256 is
`f03e27d8c647be57eceeebc008ffef74e07fc83bb9400f22e70d591bc5b001b9`;
Full is `82da1d02090da04ecfa231d96bde8b2abb4a3283acfabf377bca2a41951136fc`.

The corresponding-source bundle has **1,942** tracked source paths, preserving
file/link types and executable modes, plus `CORRESPONDING-SOURCE.json` identifying
the same CRT commit/version and WebKit 2.54.2 archive hash. **1,937** paths match
Git blobs directly. The remaining five are exactly the baseline
`.gitattributes` CRLF conversion: `tools/crt-ar.cmd`, `crt-c++.cmd`, `crt-cc.cmd`,
`crt-env.cmd` and `crt-env.ps1`. Each is checked against the declared text/eol
attributes and exact LF-to-CRLF transformation; no other mismatch is accepted.
The initial raw-blob-only audit stopped at `crt-ar.cmd`; its script/log and
first extraction remain intact. The corrected audit changes no artifact bytes.

Native validation:

- Core CTest **144/144**, zero skips/failures; imported libc++ runtime,
  string-ABI and iostream smokes pass in static and shared linkage (**6**).
- Focused source/release unit suites: **164/168**, four host-conditional skips.
- Source-hidden relocated Dev consumer: static/shared HTTPS+inflate, wrong CA,
  missing explicit CA despite valid ambient trust and malformed CA (**8**).
- S5 packages the new Dev, repeats that consumer and accepts all **8** required
  negatives including stale Full pairing; its receipt keeps the original SDK
  inventories unchanged. It remains a local S5 receipt, not a release promotion.
- New-pin isolated Web build, API/network/trust checks, SDK verification and
  relocated packaged browser pass. The observation sees HostProcess,
  NetworkProcess and WebProcess, **113** mapped files, one C++ runtime per role,
  zero violations and zero remaining owned processes. `test-result.json`
  records the successful `crt-web-test` replay.
- Fresh packaged security report: 2.54.2, newest micro, advisory pass, support
  window pass. The existing owner record yields `public_release_allowed: true`
  with no open blockers. No approval record was changed; this local collector
  result is not authorization to create a tag or publish these assets.

Evidence stays under `out/release-qualification-linux-20261027/`:
`baseline.json`, `source-caches.json`, `configure.log`, `dev-build.log`,
`release-build.log`, `cxx-test.log`, `dev-external/`, `s5-replay/`,
`dev-assembly-result.json`, `full-assembly-result.json` and `final-result.json`.
The final receipt hashes the validation scripts, release manifests and original
receipts. Audit commands are retained as `check_dev_assembly.py` and
`check_full_assembly.py`; the initial diagnostic is in
`check_full_assembly-raw-blob.py` / `full-assembly-check-raw-blob.log`.
Packaged Web evidence is under
`build/isolated-web/test-ik01zxff/packaged-browser-observation/result.json`;
collected artifacts/manifests/checksums are in `build/release/{dev,full}/`.

**Not run on Linux:** new-pin native macOS/arm64 and Windows/x64, new-pin Linux/aarch64
cross-target packaging and the combined release review. Windows/arm64's
accepted S5 Full reference is `05-ui`; it is not a `06-web` collector proof.
Producer promotion, consumer locks/adoption, CRT Git tag creation, upload and
public release are not performed by this rehearsal.

## macOS/arm64 positive assembly (2026-10-28)

**Accepted locally:** real Development and Full `06-web` collection, native
macOS/arm64 (preset `macos-host-ninja-debug`, Debug), from the **same** clean CRT
commit `3741ea515f129483efa631c6d2663d27de9ebc62` and version parameter
`v0.4.0-rehearsal.20261027` as the Linux run. The commit was checked out as a
detached worktree (`git worktree add --detach ../crt-rq-3741ea5 3741ea5`) so the
later documentation commits do not change the producer identity; no Git tag was
created. No source cache was supplied: Skia, ports, LVGL, libc++ and the WebKit
2.54.2 product were fetched and built fresh.

```sh
cd ../crt-rq-3741ea5
rehearsal_root="$PWD/out/release-qualification-macos-20261028"
cmake --fresh --preset macos-host-ninja-debug -B "$rehearsal_root/build" \
  -DCRT_RELEASE_TAG=v0.4.0-rehearsal.20261027 -DCRT_WEB_JOBS=8
cmake --build "$rehearsal_root/build" --target crt-development-sdk-test -j 8
cmake --build "$rehearsal_root/build" --target crt-c-test crt-dev-release crt-full-release -j 8
cmake --build "$rehearsal_root/build" --target crt-cxx-test -j 8
python3 tools/test_sdk_split_s5.py --sdk-root "$rehearsal_root/build/dist/dev" \
  --full-sdk "$rehearsal_root/build/dist/06-web" --output "$rehearsal_root/s5-replay"
```

The build directory must live under the checkout's own `out/`:
`crt-port-build.py --preset` reconstructs `root/out/<name>` from the directory
name, so a `-B` outside it fails at the `make` port with `source not found`
(first attempt, retained as `out/rq-macos-failed-wrongroot/` in the main
checkout). This is the documented `CRT_BUILD_PRESET_NAME` limitation, not a new
defect.

Results (all exit codes 0): Development SDK build and external consumer
(static/shared HTTPS+inflate, trust negatives), `crt-c-test` **143/143**,
imported libc++ string-ABI/iostream smokes, `crt-dev-release`,
`crt-full-release` (including the isolated `crt-web-build`, `crt-web-test` and the
relocated packaged browser: HostProcess/NetworkProcess/WebProcess, one C++
runtime per role, zero violations, zero remaining owned processes).

| Collected artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.4.0-rehearsal.20261027-macos-aarch64-dev.tar.xz` | 6,359,584 | `fa7cd04c6d20a3d6ec8c88c496e3276c823a50df9474b7e787401c59ecacb835` |
| `crt-v0.4.0-rehearsal.20261027-macos-aarch64-06-web.tar.xz` | 83,885,684 | `c718051f330cd55f973dbf82a12db96d45d58750db9035b543a7b00d9d4acb35` |
| `crt-v0.4.0-rehearsal.20261027-corresponding-source.tar.xz` | 25,235,504 | `b04a5d60a854152381619339fc68350a9ecd4f4e945908546d7ba89bc36710a7` |

The corresponding-source bundle is byte-identical to the Linux/x86_64 one, as
expected for the same commit. Release-manifest SHA-256: Dev
`a41b25d095ac6b3ec3c15559d8479f96eb20f4e4eb4e26c0ec475010c8329051`, Full
`6d99761710df41db284d1f9ad6c1713f728232c5ccb4309be217f555a3d037e6`. Both
`SHA256SUMS-*` files verify every listed asset (Dev: SDK + 02/03 source assets;
Full: SDK + 02-06 source assets + corresponding source).

Independent checks: extracted archive inventories equal the original SDK
directories exactly (Dev **2,570**, Full **3,603** files/symlinks, content
hashes included); the **18** `runtime_sha256` files of the Development contract
match in both Dev and Full; the Development contract records the fixed commit
with `producer_working_tree_dirty: false` and base commit equal to it; all five
stage-source assets carry that commit with `working_tree_dirty: false`; the
corresponding-source bundle names the same commit/version. S5 passes natively
(external relocated consumer plus **8** negatives, original payloads
unchanged, no promotion/adoption). The packaged `web-security.json` reports
2.54.2 as the newest micro, advisory `passed`, within the support window; the
raw snapshot keeps `public_release_allowed: false` by design, and
`crt_web_release.decide()` with the existing owner record yields `true` with no
open blockers. No approval record was changed.

Observation: 10 port-library files outside the runtime contract
(`libz`, `libmbedtls/crypto/x509` and `libcurl` archives/dylibs) differ in bytes
between the Dev and Full SDKs on macOS because the Full stage rebuilds them. The
contract compares only the 18 runtime files, so this is not a gate failure, but
it was not examined further here.

Evidence: `<worktree>/out/release-qualification-macos-20261028/`
(`configure.log`, `dev-build.log`, `release-build.log`, `cxx-test.log`,
`s5.log`, `s5-replay/`, `build/release/{dev,full}/`,
`build/isolated-web/test-gxbeqdsh/`); the worktree is a sibling of the main
checkout and is not committed.

**Not run on macOS:** Windows/x64 native, Linux/aarch64 cross-target packaging
and the combined release review. Producer promotion, consumer locks, tag
creation, upload and public release remain out of scope.

## Windows/x64 positive assembly (2026-10-28)

**Accepted locally:** real Development and Full `06-web` collection, native
Windows/x64 (preset `windows-host-ninja-debug`, Debug, Clang 22.1.8, Windows SDK
10.0.28000.0), from the **same** clean CRT commit
`3741ea515f129483efa631c6d2663d27de9ebc62` and version parameter
`v0.4.0-rehearsal.20261027` as the Linux and macOS runs. The commit was a detached
worktree (`git worktree add --detach C:/crtw/rqw 3741ea5`), so later documentation
commits do not change the producer identity; no Git tag was created. The Windows
S5 and release evidence for the previous pin (`2.54.1`) is not reused.

The WebKit 2.54.2 source cache was prepared on this host as in the Linux run:
`tools/fetch_webkit.py` (archive 49,565,492 bytes, SHA-256 `f3284e19…4f56`, matching
the recipe) and `tools/fetch_webkit_commit.py --checkout --correspondence`
(commit `32717fab…`, tree and 462,138-entry listing match the pin; **34,445**
identical files, **130** equal after CRLF-to-LF, **zero** content differences, as
on Linux), validated by the builder's own `validate_source_cache`. The archive
signature file was downloaded but not re-verified here (no public key was fetched);
the signature evidence for this pin is the Linux record. Of the other sources only
the earlier Windows run's `curl`, `ffmpeg`, `freetype`, `mbedtls`, `zlib` and `make`
archives were copied in (re-verified by size and SHA-256 when used); Skia, libc++,
LVGL, mingw-w64 headers and the Web ports were fetched fresh.

```sh
# C:/crtw/rqw, build tree and evidence under out/rq (driver: out/rq/run_rq.py)
cmake --fresh --preset windows-host-ninja-debug -B out/rq/build \
  -DCRT_RELEASE_TAG=v0.4.0-rehearsal.20261027 \
  -DCRT_WEB_SOURCE_CACHE=out/rq/pin/source-cache -DCRT_WEB_JOBS=8
cmake --build out/rq/build --target crt-development-sdk-test --parallel 8
cmake --build out/rq/build --target crt-c-test crt-dev-release crt-full-release --parallel 8
cmake --build out/rq/build --target crt-cxx-test --parallel 8
python tools/test_sdk_split_s5.py --sdk-root out/rq/build/dist/dev \
  --full-sdk out/rq/build/dist/06-web --output out/rq/s5-replay
```

Host environment, as in the earlier Windows run: external Clang/AR/RANLIB, the
Windows SDK `um/x64` import libraries (`CRT_WINDOWS_SDK_LIBPATH`), the `TEMP` of
the producer under the evidence root, and the pure Perl modules Git's POSIX Perl
lacks copied from Strawberry Perl to `host-perl-modules/` (`host-perl-inputs.json`)
for `CRT_WEB_HOST_PERL_LIB`. Two host preconditions mattered:

- **Path length.** The first attempt under `out/release-qualification-windows-20261028`
  failed in the Web stage: unpacking EGL-Registry needs a directory whose path was
  one character beyond the 247-character Win32 directory limit
  (`.../docbook4`). The root was shortened (`out/rq`) and the run restarted from
  `configure`; the failure is retained as `out/attempt1-path-too-long/`.
- **Producer visibility.** The S5 source-hidden consumer uses a restricted token and
  relies on the producer tree not being readable through the public Users/Everyone
  grants (as under the user profile). `C:/crtw` grants `BUILTIN\Users` read, so the
  first S5 attempt correctly failed with "producer/SDK root remains visible"
  (`out/rq/s5-replay-attempt1-visible-root/`). With the owner's approval the ACL of
  that one scratch directory, `C:/crtw/rqw`, was made private (inheritance removed;
  Lee, SYSTEM and Administrators only; the previous ACL is saved in
  `out/rq/acl-before-rqw.txt`). No other path, account or machine policy changed,
  and the S5 test itself is unchanged.

Results (all exit codes 0): Development SDK build and external consumer (static and
shared HTTPS+inflate, trust negatives; `development-consumer/result.json` passed,
two link modes), `crt-c-test` **164/164**, imported libc++ smokes (`crt-cxx-test`),
`crt-dev-release` and `crt-full-release` including the isolated `crt-web-build` and
`crt-web-test`. Durations: development SDK test 836 s, release build 5,149 s,
C++ test 25 s, S5 replay 137 s. The relocated packaged browser sees HostProcess,
NetworkProcess and WebProcess with **141** mapped files, one C++ runtime per role,
zero violations and zero remaining owned processes; the packaged network probe passes
**10** cases and the Host ABI audit reports no violation (28 libraries, 4 known host
libraries).

| Collected artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.4.0-rehearsal.20261027-windows-x86_64-dev.zip` | 144,697,997 | `9bf56d46deaa4c5905b50ae4faacfd0f97f315ad723e6f773f667815a8970fff` |
| `crt-v0.4.0-rehearsal.20261027-windows-x86_64-06-web.zip` | 380,081,238 | `cd9c8ec4e602a1ca25514efb18b6ae57a0084eb17ff6e958d6ec6235fd6dafca` |
| `crt-v0.4.0-rehearsal.20261027-corresponding-source.tar.xz` | 25,235,504 | `b04a5d60a854152381619339fc68350a9ecd4f4e945908546d7ba89bc36710a7` |

The corresponding-source bundle is again byte-identical to the Linux and macOS
bundle (1,942 tracked paths, same commit and version). Release-manifest SHA-256: Dev
`26a9f6ce71962369fe4d5a133436315ac31bd965526b5204afc51a8ac0ffa00a`, Full
`2bd189d84645182075fb4abeb71506916323cfea31ca8ec8b0d3827182edffbb`; SDK manifests:
Dev `f502ebcbe35e356e2480739ffb22ccd1741be779c532bde07c8072453edb4923`, Full
`505504d7bc17e5e7c06f40393bda23b2f8200fdf613832dccc8c12330ebcb590`.

Independent checks (`out/rq/check_assembly.py`, **37** checks, `assembly-result.json`
`passed: true`): every listed size and SHA-256 matches the file and its
`SHA256SUMS-*` entry and no unlisted file exists; ZIP CRCs are good; the extracted
archives equal the original SDK directories exactly (Dev **2,695**, Full **3,673**
paths, bytes included; the two declared zlib aliases `lib/libz.so` and
`lib/libz.so.1` are ZIP-materialized files); the **27** inherited runtime digests
match across plain `02-cxx`, Dev, `05-ui` and `06-web`; all five stage-source
assets and every SDK manifest name the fixed commit, the sources report
`working_tree_dirty: false` and every `VERSION` is the rehearsal version; the
packaged `web-security.json` reports 2.54.2, newest micro, advisory `passed` and
`series_within_grace: true`. The raw snapshot keeps `public_release_allowed: false`
by design; the SDK's recorded release decision from the existing owner approval is
`true` with no open blockers. No approval record was changed.

S5 passes natively on the second attempt (`s5-replay/handoff.json`): relocated
Development SDK with **2,695** payload paths, restricted-token isolation with the
producer source/build and the original SDK hidden, static and shared linkage each with
verified, wrong-CA, missing-CA and malformed-CA cases (**8**), shared closure from the
package only, **8** negative cases, `original_payloads_unchanged: true`,
`promotion: not-promoted`, `release_qualified: false`, `cli_adoption: not-run`.

Focused unit suites on the pinned checkout (fetch, licensing, Web release, source
offer, relink kit, license choices, release assets, verify_dist, create_dist, Web
stage): **173** tests, OK, **8** host-conditional skips. A run with `TEMP` inside the
checkout fails `test_commit_lookup_tolerates_a_source_asset_without_git` because
that fixture's "no Git" directory is then inside the repository; with the ordinary
temporary directory it passes. This is the same fixture/`TEMP` interaction recorded
for the earlier Windows run, not a product failure.

Evidence: `C:/crtw/rqw/out/rq/` (`status.json`, `logs/`, `source-caches.json`,
`pin/{correspondence.json,archive/,source-cache/}`, `assembly-result.json`,
`check_assembly.py`, `s5-replay/`, `build/release/{dev,full}/`,
`build/isolated-web/test-2xjaj4vo/`); the worktree is outside the main checkout and
is not committed.

**Not run on Windows:** Linux/aarch64 cross-target packaging and the combined release
review. Windows/arm64 has no `06-web` collector scope (its Full reference is
`05-ui`). Producer promotion, consumer locks, tag creation, upload and public release
remain out of scope.

## Linux/aarch64 native Development assembly (2026-10-28)

**Accepted locally, Development profile only.** Native Linux/aarch64 (Ubuntu 26.04 QEMU guest, 4 CPU, Clang 21.1.8,
preset `linux-host-ninja-debug`, Debug), from the **same** clean CRT commit
`3741ea515f129483efa631c6d2663d27de9ebc62` and version parameter `v0.4.0-rehearsal.20261027` as the other hosts, in a
detached worktree (`../crt-rq-3741ea5`) so later documentation commits cannot change the producer identity. No Git tag was
created, nothing was uploaded, no source cache or earlier build was reused.

**Scope kept explicit:** the TODO's "Linux/aarch64 cross-target packaging" is the Full `06-web` SDK built on an x86_64
host; `build_stage_06_web.py` accepts Linux/aarch64 only as that cross target and rejects a native aarch64 build by design.
This device is native aarch64, so `crt-full-release`, the Full `06-web` collection and S5 (which needs a Full SDK) were
**not run here**. They remain with an x86_64 Linux host.

```sh
git worktree add --detach ../crt-rq-3741ea5 3741ea5 && cd ../crt-rq-3741ea5
rehearsal_root="$PWD/out/release-qualification-linux-aarch64-20261028"
cmake --fresh --preset linux-host-ninja-debug -B "$rehearsal_root/build" \
  -DCRT_RELEASE_TAG=v0.4.0-rehearsal.20261027
cmake --build "$rehearsal_root/build" --target crt-development-sdk-test -j 3
cmake --build "$rehearsal_root/build" --target crt-c-test crt-dev-release -j 3
cmake --build "$rehearsal_root/build" --target crt-cxx-test -j 3
python3 tools/test_dev_sdk_external.py --sdk-root "<extracted path with spaces>/dev" --output "$rehearsal_root/external"
```

Results (all exit codes 0): Development SDK build and consumer (static/shared HTTPS+inflate, trust negatives), `crt-c-test`
**144/144**, imported libc++ runtime/string-ABI/iostream smokes (static and shared), `crt-dev-release`.

| Collected artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.4.0-rehearsal.20261027-linux-aarch64-dev.tar.xz` | 8,787,100 | `1ae946c26d4d83236b024d5c3793294b6f1b4233407c1e0171666105bb56a925` |
| `crt-v0.4.0-rehearsal.20261027-linux-02-cxx-source.tar.xz` | 8,557,328 | `8fdd7229e65c8e005e15ba66c43aa4f688546b3f30bbf52b42906c69a160aefd` |
| `crt-v0.4.0-rehearsal.20261027-linux-03-gfx-simple-source.tar.xz` | 834,220 | `8d74625ebf9db236960b5b5fb355f1d2714393710f89d3625af0656ca0705adf` |

The Dev release manifest (SHA-256 `b23e2f17d6752bd9fdf97f2f119a63b97c679d33ca99371939ea53325e399495`) lists exactly these three
assets; `SHA256SUMS-dev-linux-aarch64` verifies each. The SDK `manifest.json` SHA-256 is
`8b70ae99417c0154df71a1537e20b606fb2c44b5947cdfd4be722553745f1359`.

Independent checks: the extracted archive's **2,579** paths equal the original SDK directory with identical content hashes
(the same count as the Linux/x86_64 Development SDK); the extracted package, in a path with spaces, passes `verify_dist.py
--stage 02-cxx`; all **23** `runtime_sha256` entries of the Development contract match in both the Dev SDK and the plain
`02-cxx`; the contract records `producer_source_commit` = `base_source_commit` = the fixed commit with
`producer_working_tree_dirty: false`, and both stage-source assets carry that commit with `working_tree_dirty: false`.
The extracted package then passes `tools/test_dev_sdk_external.py` with the producer checkout hidden: relocated static and
shared HTTPS+inflate and the trust negatives.

Not covered: a `06-web` collector/S5 proof for Linux/aarch64, Windows/arm64's `06-web` (it has no collector scope), producer
promotion, consumer locks, tag creation, upload and public release. Evidence:
`../crt-rq-3741ea5/out/release-qualification-linux-aarch64-20261028/` (`configure.log`, `dev-build.log`, `release-build.log`,
`cxx-test.log`, `external.log`, `build/release/dev/`); the worktree is outside the main checkout and is not committed.

## Linux/aarch64 Full cross assembly (2026-10-28)

Build host: Linux/x86_64, Clang 21.1.8. Target: Linux/aarch64. Producer source:
clean detached `3741ea515f129483efa631c6d2663d27de9ebc62`; version parameter:
`v0.4.0-rehearsal.20261027`. This is a separate cross compile/package record,
not execution of the native-only in-tree Web targets or a native ARM browser
replay. Evidence root: `out/release-qualification-cross-20261028/`.

The bootstrap used `cmake/toolchains/linux-aarch64.cmake`, fresh C/C++ runtime
objects and source-only/download caches identified in `source-caches.json`.
The host compiler installation has no AArch64 compiler-rt archive, so the
target builtins were compiled from the owned AOSP LLVM pin
`37f38d1f3276b62fba09462ab4807dce846c732d`, using CRT headers and compiler
intrinsic headers. Initial CMake option discovery and corrected configure
logs are retained. Imported libc++ source headers supply only the bootstrap
discovery path; the installed runtime uses its own target-generated headers.
`crt-cxx-dist` builds fresh target libc/libm/libdl, shell and imported C++
runtime; no target test executable is run on the build host.

The explicit cross predecessor procedure compiles/installs the existing
standalone `03`, `04` and `05` projects, using the shared packaging helpers,
target Skia/ports and explicit OS library bindings. It does not invoke stage
drivers that require native execution. Retained procedural entry points are
`prepare_predecessor.py`, `assemble_predecessor.py`, `run_web.py`, their command
JSON files and per-stage configure/build/verification logs. All **23** inherited
runtime digests of `sdk05` equal the fresh plain `02-cxx`; the predecessor
inventory contains **136** AArch64 ELF images and **29** AArch64-only archives.

Target Vulkan/Wayland/VA-API libraries and narrow VA/V4L2 header inputs came
from official Ubuntu ports packages extracted under `target-system/root`,
never installed over the host. The signed InRelease, index size/hash and each
package size/hash are verified; `target-system/imports.json` and
`signature.log` retain provenance. This uses the existing PAL boundary and
`CRT_LINUX_SDK_ROOT` sentinel, not a foreign libc sysroot or public-header
replacement. The host Wayland scanner is separately identified as x86_64,
version 1.26.0, in `host-scanner.json`; only its generated target protocol
objects enter the SDK.

Preparation failures remain visible with their recoveries:

- Relocated target VA pkg-config flags initially exposed the global OS include
  root to every FFmpeg translation unit. The generated cross recipe removes
  that exact global flag after configure; existing per-object adapter flags
  retain the necessary VA/V4L2 inputs. CRT's Bionic-compatible public headers
  remain authoritative. No upstream source is patched.
- Absolute install RPATHs and two temporary VA library-search paths in installed
  `.pc` files failed ordinary verification. The procedure uses the existing
  ELF relocation helper to generate layout-relative `$ORIGIN` paths and removes
  only those exact scratch search paths, retaining the OS library names.
- An omitted architecture argument caused an incorrect external-loader
  declaration, caught by verification and regenerated with explicit aarch64.
  A first UI link also rejected a host x86_64 Wayland library; rerunning with
  the four explicit target OS library bindings resolved the search ambiguity.

Initial failure logs/configuration and final passing `verify03.log`,
`verify04.log`, `verify05.log`, `predecessor-inventory.json` are retained. The
strict verifier and architecture checks are unchanged. These procedural
recoveries change no committed CRT/runtime/upstream source.

The Full build uses the official explicit isolated entry point:

```sh
python3 tools/crt-stage-build.py \
  --sdk-root "$evidence/sdk05" \
  --recipe "$bootstrap/stage-sources/06-web.json" \
  --asset "$bootstrap/stage-sources/crt-v0.4.0-rehearsal.20261027-linux-06-web-source.tar.xz" \
  --work-root "$evidence/web-build" --output "$evidence/sdk06" \
  --dependency-jobs 6 --source-cache "$verified_webkit_source_cache" \
  --linux-system-lib-dir "$evidence/target-system/root/usr/lib/aarch64-linux-gnu"
```

Here `$bootstrap` is the fresh cross build root and `$evidence` is the evidence
root above. `web-command.json` records the exact absolute invocation at the
frozen checkout. Build-host gperf/Perl/Python/Ruby/ICU generators are separate
from target ICU/libc++/JSC/WebCore/WebKit; fontconfig's generated header is
reproduced in the host-only proof directory and compared with its target input.

The build and ordinary `06-web` verifier pass. `cross-build-evidence.json`
identifies all seven host executables as x86_64 and all five target artifact
families as AArch64. Fontconfig's reproduced header SHA-256 is
`299726ec60bc7a06ce3e523c75aef6745cb94cec4450e8ad53817427a3f7c84b`.
The final SDK contains **176** AArch64 ELF images and **29** archives whose
members are all AArch64. All **23** inherited runtime digests still equal
`sdk05` and the fresh plain `02-cxx`. All five source assets are clean at the
frozen commit and byte-identical to the Linux/x86_64 rehearsal's source assets.
Target discovery, source correspondence/patches,
licenses/source offer, advisory/support-window and the unchanged owner decision
pass the ordinary package gate. Target execution is **not attempted**.

Receipts under `web-build/build/06-web/`: `host-tools.json`,
`target-discovery.json`, `cross-build-evidence.json`,
`target-elf-inventory.json`, `target-archive-inventory.json`, and
`host/fontconfig-proof/fccase.h`. The SDK embeds the host-tool and cross-build
proof in `share/crt/`; host generator binaries are not shipped.

Actual Full collection uses the unchanged strict ordinary collector, after
`crt_sdk_release.check_full_source` independently verifies the clean `06-web`
source asset. `collect_cross.py` copies the SDK byte-for-byte to the canonical
`full input/06-web` directory, then runs at the frozen clean checkout:

```sh
python3 tools/prepare_release_assets.py \
  --dist-root "$bootstrap/dist" --version v0.4.0-rehearsal.20261027 \
  --output-dir "$evidence/full-release" \
  --stage-source-dir "$bootstrap/stage-sources" --stages 06-web \
  --sdk "06-web=$evidence/full input/06-web"
```

No dirty allowance, dry run or native-only wrapper bypass is used. This is the
explicit cross collector path, not a claim that `crt-full-release` or paired
native S5 ran for this target. The release manifest's legacy `host` field names
the SDK target; the cross proof separately identifies the x86_64 build host.

| Collected artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.4.0-rehearsal.20261027-linux-aarch64-06-web.tar.xz` | 92,628,300 | `7d7a0c5a8688ac42062e1f70fec32bf4a2b3c70f217bf68c9d24890a1d05eb2d` |
| `crt-v0.4.0-rehearsal.20261027-corresponding-source.tar.xz` | 25,235,504 | `b04a5d60a854152381619339fc68350a9ecd4f4e945908546d7ba89bc36710a7` |

All seven collected asset sizes/hashes and `SHA256SUMS-linux-aarch64` verify.
Extraction into a path containing spaces passes the ordinary `06-web` verifier
and preserves all **3,697** file/symlink entries exactly. Original SDK inventory
is unchanged after collection. The corresponding-source bundle is byte-identical
to the three native Full collections above. Receipts: `collection-command.json`,
`collection.log`, `full-release/release-manifest-linux-aarch64.json`,
`extracted-verifier.log`, `cross-assembly-result.json`; the complete procedural
audit is `collect_cross.py`. The result receipt SHA-256 is
`a860ed41852a7419fb4a59e4e256c236ca0a1ffdd9c7172df25b3078f239428e`.
The clean producer checkout and ignored outputs remain at their recorded paths;
`retention.json` records their location. **Accepted for cross compile/package only**: no
target execution, native ARM browser/device claim or Dev/Full native S5 pairing
is inferred from this collection.

## Final combined assembly review (2026-10-28)

**Local rehearsal accepted and closed.** The required native new-pin replays,
actual native collectors, separate ARM cross packaging and final evidence review
are complete at the frozen producer/version. This accepts identified per-host
local assemblies, not a globally promoted publication set.

| Build/target scope | Accepted collection | Execution boundary |
| --- | --- | --- |
| Native Linux/x86_64 | Actual `crt-dev-release` and `crt-full-release` | Core/C++ and native packaged Web/consumer/S5 replay |
| Native macOS/arm64 | Actual `crt-dev-release` and `crt-full-release` | Core/C++ and native packaged Web/consumer/S5 replay |
| Native Windows/x64 | Actual `crt-dev-release` and `crt-full-release` | Core/C++ and native packaged Web/consumer/S5 replay |
| Native Linux/aarch64 | Actual `crt-dev-release` | Core/C++, extracted Dev and source-hidden consumer; no Full Web replay |
| Linux/x86_64 -> Linux/aarch64 | Explicit Full `06-web` cross collector above | Compile/package, architecture/host-tool separation and extracted inventory; no target execution |

The original host records above retain their exact commands, hashes, failures
and execution scope. macOS/Windows/native ARM results are reviewed from those
committed records, not described as new executions on this x86_64 machine.
The original Linux receipt and its ten referenced evidence hashes were also
rechecked unchanged (`native-linux-receipt-review.json` under the cross evidence
root). Current focused source/licensing/Web stage/release/profile/source-offer
suites select **168** tests: **164 pass**, **four host-conditional skips**, no
failures/errors (`final-tooling-tests.{log,json}`). No runtime code changed in
this final review. `final-review.json` retains the combined review and the
documentation path/anchor check (257 local links, no unresolved references).

All new rehearsal artifacts use clean CRT `3741ea5` and the same local version
parameter. That is an identity check, not a claim of equal runtime bytes across
architectures or independent builds. Each native paired replay compares its own
plain predecessor/Dev/Full runtime: **23** Linux/x86_64, **18** macOS/arm64 and
**27** Windows/x64 entries. The native Linux/aarch64 Dev run independently
compares **23** entries to its own plain predecessor. Its bytes are not silently
paired with the separately cross-built Full SDK, and no native S5 result is
claimed for that new cross artifact. Windows/arm64 Full `06-web` remains outside
support; the earlier SDK split uses `05-ui` there.

### Promotion boundary and source-asset variants

The per-host local candidates are not one flattened public upload directory.
Final review found two different clean Linux `02-cxx` source assets with the
same filename, `crt-v0.4.0-rehearsal.20261027-linux-02-cxx-source.tar.xz`:

| Candidate scope | Bytes | SHA-256 |
| --- | ---: | --- |
| Native Linux/x86_64; also reproduced by the ARM cross producer | 8,561,756 | `c80622128c957c20479213ff455c410a8bf0f4a14d2a17ec0453d5a9a5b9b373` |
| Native Linux/aarch64 Dev | 8,557,328 | `8fdd7229e65c8e005e15ba66c43aa4f688546b3f30bbf52b42906c69a160aefd` |

Each local collector checks its own recipe's exact size/hash; the two files
cannot substitute for one another. This review does not claim a member-by-member
comparison of the native ARM archive on this host, or change an existing recipe
to hide the difference. Before public assembly/promotion, select a coherent
exact asset set and rebuild/recollect affected candidates where required.
The owner subsequently retained common version/OS/stage naming; see the
[adopted contract](../design/sdk_development_contract.md#common-source-stage-assets-adopted-2026-11-02).
The gate that retained this (SDK Producer Contract Gate P0) was later completed and removed from the active queue; see
[the 2026-11-12 queue cleanup](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L1089-L1095).
It does not reopen the completed source-hidden SDK split or invalidate an
individually identified local collection.

Selecting the rehearsal version creates no Git tag. No assets were uploaded or
promoted, no consumer lock changed and no CLI/Studio compatibility was accepted.
The existing Web owner record is unchanged; current advisory/support-window,
source-offer and exact artifact checks remain required for future publication.

## Source-asset comparison checkpoint (2026-11-02)

**Investigation, not closure of Tranche 1.7.** Four user-supplied Linux source
archives were inspected read-only on macOS. The user identifies the rehearsal
pair as x86_64 and the CLI pair as aarch64; archive metadata declares only the
Linux OS, not the producing CPU. They are **different source baselines**, not
the original same-version collision pair.

| Supplied scope / stage | Source commit | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| x64 rehearsal / `02-cxx` | `3741ea5` | 8,561,756 | `c80622128c957c20479213ff455c410a8bf0f4a14d2a17ec0453d5a9a5b9b373` |
| x64 rehearsal / `03-gfx-simple` | `3741ea5` | 834,220 | `8d74625ebf9db236960b5b5fb355f1d2714393710f89d3625af0656ca0705adf` |
| arm64 CLI 20261102 / `02-cxx` | `c4e19f3` | 8,568,776 | `beb67b0d08613fd360e23f4f6f9d1aa3cef23f2f222f78fec2cb1bdfa5b08d67` |
| arm64 CLI 20261102 / `03-gfx-simple` | `c4e19f3` | 838,616 | `b73501c9eb102439b3ca5954a5ec3276d2b6749cff85863e7dce59f0d6752411` |

Names are respectively `crt-v0.4.0-rehearsal.20261027-linux-<stage>-source.tar.xz`
and `crt-v0.4.0-cli.20261102-linux-<stage>-source.tar.xz`. All four declare clean
project provenance. Each `02` archive's embedded `03` recipe matches its
supplied `03` archive's size and hash. The `02` pair has nine modified members
and one added member; `03` has seven modified and one added. Permissions and
per-member tar metadata have no changes. The supplied `03` upstream subtree is
identical across the two revisions. These are real payload differences, not
just XZ encoding differences.

Project-owned files match their recorded Git revisions, except for the two
`.cmd` wrappers whose CRLF checkout encoding is explicitly required by
`.gitattributes` at both commits. Revision changes explain the license,
wrapper/profile/verifier and added UTF-8 manifest changes; no architecture-
specific source requirement is inferred from those changes.

### Confirmed stale patched-source state

The only changed upstream member of the `02` pair is
`sources/libcxxabi/src/cxa_exception_storage.cpp`. Its thread-local selector
contains `&& !defined(_WIN32)` **once** in x64 and **24 times** in the supplied
arm64 archive. Both recipes pin AOSP LLVM
`37f38d1f3276b62fba09462ab4807dce846c732d` and declare the same single-selector
replacement. Reading that upstream Git object locally and applying the recipe
once reproduces the x64 member exactly (SHA-256
`fcb5d0b4d32e27a8b9677f2731ee9c44cc9c3bd582f573203cf85dcc056b6223`).
Collapsing only the repeated guard in memory makes the arm64 member identical.
Original archives and source caches were not repaired or overwritten.

The idempotence fix in `bd53cd5` prevents new repetitions, but its substring
"replacement already present" check still accepts an already polluted cache;
a scratch fixture using the real current driver preserves the supplied
24-guard bytes. Thus clean project Git provenance alone does not prove canonical
external source-cache contents. The repeated Boolean terms are logically
equivalent, not a required aarch64 ABI difference; this finding does not
invalidate the separately recorded native runtime passes.

An **unadopted repair proposal** was tested only in scratch: include the newline
in this recipe's find/replace strings so the whole selector line must match.
That accepts the canonical member, rejects the 24-guard member, and remains
stable across three applications from pristine upstream. The production
recipe, build driver, SDK identities and release naming have not been changed
by this investigation.

### Adopted naming decision, remaining work and reproduction

The supplied x64 `02` matches the original collision record. The historical
arm64 rehearsal `02` (`8fdd7229...`, 8,557,328 bytes) was **not supplied**;
the newer `beb67b0d...` archive cannot substitute for it. Historical records
already give the same `8d74625e...` hash for both rehearsal `03` archives.
Do not attribute the original `02` collision to compression, CPU or the new
stale-cache observation without that missing original.

The owner adopted common version/OS/stage source assets without an architecture
suffix on 2026-11-02; the [SDK contract](../design/sdk_development_contract.md#common-source-stage-assets-adopted-2026-11-02)
owns that decision. Canonical external-source/cache validation, production
patch repair, fresh asset/recipe generation and affected replay remain open.
Adding a CPU suffix is not the selected remedy for the cache defect. A final
selected asset set and any affected recollection remain open; old evidence
stays at its original hashes. Tranche 1.7 is not closed by the naming decision.

The new diagnostic does not extract or execute archive content, distinguishes
payload/permissions/container/compression changes, records source-baseline and
embedded recipe differences, bounds archive reads and refuses to overwrite
evidence:

```sh
python3 tools/compare_stage_sources.py /path/x64/02-source.tar.xz \
  /path/arm64/02-source.tar.xz --output out/source-comparison.json
```

Default exit 0 means the comparison completed, not that archives match or are
approved. `--require-identical` additionally fails on different archive hashes.
Run it on the retained `03` pair too when investigating nested recipe pins.
Focused comparison/source-closure/release/profile/libc++-fetch tests select
**95**: **93 pass**, two Windows-only skips. A real retained macOS rehearsal
archive and its release copy also compare identical (15,147 members).
Evidence: `out/source-asset-audit-20261102/`, especially
`linux-provided-{02,03}-baseline.json`, `provided-source-review-v3.json`,
`check_provided_sources.py` and `provided-focused-tests.log`. No runtime rebuild,
artifact promotion, consumer lock change, commit/push or STATUS update is
claimed.

## Common-source candidate selection (2026-11-02)

This record supersedes the unresolved source-asset selection above for the
bounded Linux `02-cxx` / `03-gfx-simple` technical candidate. It does not
replace historical archives, promote a production SDK, or publish a release.
The consumer-owned combination and CLI measurements are linked from
[CLI compatibility](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#common-source-candidate-selection-2026-11-02).

### Frozen inputs and cache repair

Producer: clean CRT `49879bf82e2742baeb1878e492d42c7d561b6f7a`;
local version **`v0.4.0-sourcefix.20261102.5`**. The LLVM recipes retain AOSP
`37f38d1f3276b62fba09462ab4807dce846c732d`; xkbcommon retains
`dd642359f8d43c09968e34ca7f1eb1121b2dfd70`. `frozen-inputs.json` under
`out/tranche17-20261102/` records producer/consumer commits, recipe/driver/input
hashes, Python, XZ/liblzma and external toolchain identities. The Clang/LLD/LLVM
ar version is 21.1.8. No Git tag or remote upload is implied by the version.

The TLS-selector recipe now matches the whole line. `source_checks` accepts
only the pristine file SHA-256 `7de17cefbedbf94d7282fe3cde0e23e592b90c1d5e50db5d63009d7cfc877721`
or the canonical single-guard result
`fcb5d0b4d32e27a8b9677f2731ee9c44cc9c3bd582f573203cf85dcc056b6223`.
Fetch reuse, configure and build reject other bytes before writing extras or
patches; the 24-guard case is rejected, never silently blessed or collapsed.
Sources for this run were fetched into a new root. The retained upstream test
fixture has its license header and pin/hash provenance.

The packager compares every bundled runtime source against the pinned Git
objects or the complete approved recipe result, rejects unknown/missing/drifted
files, and emits canonical patched bytes and Git file modes. It does not rewrite
the cache. The embedded `source-inputs.json` records **12,855** canonical Linux
files, their modes/sizes/hashes and recipe identities. A second generation from
the now-patched cache is byte-identical to the generation from pristine inputs.
`pristine5-audit.json` also compares the selected asset with a newly reconstructed
pristine cache under a clean clone of the frozen producer revision. The 03 audit
independently compares all **400** xkbcommon upstream files with
the pinned Git blobs. Its fetch metadata is a separately generated input.

**77 focused tests pass**: actual pinned-file pristine/patched/polluted/repeated
application, fetch rejection, full-cache and sibling drift, extra files,
immutable candidate outputs, successor/archive binding, all-OS packaging
fixtures, per-architecture loader declarations/notices, include/import closure,
ELF handling, exporter and Wayland graph regressions. Reproduction:

```sh
python3 -m unittest tools/test_libcxx_fetch.py tools/test_stage_source_candidates.py \
  tools/test_stage_source_closure.py tools/test_export_cli_toolchain.py \
  tools/test_binary_dependencies.py tools/test_crt_runtime_notices.py \
  tools/test_crt_elf.py tools/test_wayland_build_graph.py
```

### Selected common Linux assets

Both recipes declare only `target.os = linux`, format 2. For the selected
version/OS/stage, x86_64 and aarch64 use the same file, size and digest:

| Stage | Archive (prefix `crt-v0.4.0-sourcefix.20261102.5-linux-`) | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| 02 | `02-cxx-source.tar.xz` | 9,113,052 | `d6182de7557ad646105d431592aaca32e630c66fba61e0100a357f2e91359478` |
| 03 | `03-gfx-simple-source.tar.xz` | 838,656 | `f6c688e248ad3a83aaa8614e40de523cd046b26e4b2e317306584afaeae834d0` |

Selected files/recipes are in `build5/stage-sources/` under the evidence root.
The 02 archive's embedded 03 recipe equals the generated recipe and the actual
03 archive's size/hash; the installed successor recipes retain that binding.
`candidate-audit5.json` and `check_candidates5.py` record full archive inventory
and nested-recipe comparisons, independent Linux regeneration, and bounded
macOS/Windows source-asset generation/checking on this Linux host. These latter
checks are not native macOS/Windows SDK builds or execution acceptance.

CPU-specific compilation and loader data are selected **inside the common
entry point**, from the predecessor SDK's target identity. Sharing source bytes
does not imply sharing startup objects or binary runtimes. The loader is
`ld-linux-x86-64.so.2` for x86_64 and `ld-linux-aarch64.so.1` for aarch64.
Different Boolean guard counts were never an architecture requirement.

### Actual builds and retained failures

A fresh native C build passes **147/147** core tests (`core5.log`). The official
`crt-stage-build.py` path consumes the selected source assets for both
`01-c -> 02-cxx` and `02-cxx -> 03-gfx-simple`:

- 02 compiles the imported runtimes and passes static/shared exception/container,
  string-ABI and iostream execution plus the strict distribution verifier.
- 03 passes both window/synthetic tests, rebuilds the packaged example,
  presents one frame, and passes the strict distribution verifier.
- The Development SDK is built from that isolated 02 output, not an unrelated
  in-tree C++ installation. Its ordinary static/shared HTTPS+inflate and trust
  negatives pass (`dev5.log`, `dev-consumer5/result.json`). Producer, base and
  compile provenance all identify clean `49879bf`; this is a local candidate.

The real isolated path exposed older publication omissions. The 02 entry point
now advances external prerequisites, installs the LLVM runtime notices and
provenance, and reuses `create_dist.copy_libcxx` for symlinks and portable loader
paths. The 03 entry point supplies its target architecture and rewrites only its
new ELF images' runtime paths; its example requires the protocol archive only
when the selected SDK includes native-Wayland glue. Verifiers were not relaxed.

Earlier `sourcefix` candidates and logs remain separate: r1 missed the loader
prerequisite, r2 the LLVM notice/dependency record, r3 retained an absolute C++
runtime path, and r4's 02 passed but its 03 example required an absent optional
protocol archive. Separate diagnostic copies were used; failed assets and SDKs
were not patched or relabeled as passing candidates.

The x86_64-host/aarch64-target procedure verifies and extracts the **same** 02
archive, builds its runtimes against a fresh target 01 SDK, verifies the output,
and links static/shared consumers; ELF inspection confirms AArch64. Its SDK
also carries the exact selected 03 recipe. `cross/r5/result.json`,
`cross/consume02-r5.py`, command receipts and ELF reports retain this scope.
Target compiler-rt builtins were built from the same owned LLVM pin; native
headers were used only for initial compiler discovery, not as the target C/C++
runtime. **No aarch64 executable was run on this x86_64 host.** Previous native
ARM results keep their original SDK identities and do not become execution
proof for this new candidate. There was no full Web/Media/GPU rebuild.

Reproduce the native stages from the selected 01 SDK and local assets:

```sh
python3 tools/crt-stage-build.py --sdk-root <sdk01> --recipe <sources>/02-cxx.json \
  --asset <sources>/crt-v0.4.0-sourcefix.20261102.5-linux-02-cxx-source.tar.xz \
  --work-root <new-work02> --output <new-sdk02>
python3 tools/crt-stage-build.py --sdk-root <new-sdk02> --recipe <sources>/03-gfx-simple.json \
  --asset <sources>/crt-v0.4.0-sourcefix.20261102.5-linux-03-gfx-simple-source.tar.xz \
  --work-root <new-work03> --output <new-sdk03>
```

Technical selection is distinct from production adoption. Old same-name rehearsal
variants are superseded for new candidate selection, not overwritten or assigned
new hashes. Public URLs in generated recipes are future locators; no asset was
uploaded. The CLI root lock stays unresolved. Producer promotion must precede
any future production consumer pin. Official release trust, remaining D1 work
and new native-host qualification retain their own gates. STATUS is unchanged.

`final-review.json` rechecks the selected source inventories, pristine-cache
comparison, cross-build receipt and consumer identities after documentation.
The consumer owns the product-input/binary reconciliation and original CLI
execution receipts; no compiled artifact is relabeled by these later documents.

## Dev SDK integration workflow (2026-11-17)

`sdk-integration.yml` ([guide](../guides/sdk_ci.md)) builds `crt-dev-release` per host and verifies the asset set with `tools/ci_sdk_release.py` (a verifier that shares no code
with the producer). The initial Linux/x86_64 rehearsal below preceded hosted runs.

Local evidence (Linux/x86_64, LLVM 21.1.8, clean `git worktree` of `ded8e99`, `out/sdk-ci`, Release, tag `v0.0.1-ci.local1`):

- The workflow's own commands (`cmake --preset linux-host-ninja-debug -B out/sdk-ci ... -DCRT_RELEASE_TAG=...`, `--target crt-dev-release`) produced the four assets, the sums file and the manifest
  (1620 bytes). A first attempt with a build directory outside the checkout failed in `crt-port-build.py` ("source not found"): the tool derives its port root from `<checkout>/out/<name>`; the guide records the rule.
- `ci_sdk_release.py verify` accepts the set (4 assets, content identity re-derived from the extracted tree) and `test_dev_sdk_external.py` on the *extracted* archive passes under bubblewrap with the checkout hidden.
- Against the real published Preview `v0.0.1-preview.20261110.4` the verifier reproduces the documented manifest pin `983dbcf1...b2c3` and content identity `22107183...ca81`; 15 verifier tests (11 tamper cases: changed archive byte, missing/extra file, wrong commit/version/target,
  false install metadata, non-portable or unbound contract, path escape, hard link, outside-root member, VERSION mismatch) and 7 workflow rule tests pass.

That initial rehearsal did not cover hosted execution, the CLI install smoke (S2), or the release workflow (S3).

### macOS dyld investigation and local replay (2026-11-17)

[Hosted run 44024081269](https://github.com/webos21/crt/actions/runs/44024081269) used a build-wide
`DYLD_LIBRARY_PATH`, which could replace the Apple Clang process's system libc++ with the staged
SDK copy. `73c5449` switched configure/build to `DYLD_FALLBACK_LIBRARY_PATH`, but
[44025840329](https://github.com/webos21/crt/actions/runs/44025840329) still failed starting
`nlohmann-json/roundtrip-static`: dyld could not resolve `__ZnamSt19__type_descriptor_t`.
[44027742693](https://github.com/webos21/crt/actions/runs/44027742693) at `1c441e9` retained that
failure despite the compiler flag fix. Its verifier and both Linux legs passed; Windows/x64
failed separately in the external consumer. On that hosted macOS/Xcode 26.6 run curl already
reported `mbedtls_ssl_init ... yes` and `checking runtime libs availability... fine`.

Replayed clean `1c441e9d31e0ac035e8c1f38c9c12435f48e7c45` on macOS 27.2.1/arm64,
Xcode 27.2 (Apple clang `2100.4.1.1`), with the workflow's Release configuration and local
version `v0.0.1-ci.local20261117`. The source inputs came from the pinned caches and the
checked xz archive; the compiled outputs were fresh. The hosted JSON program's failure did
not reproduce on this compiler: both JSON variants ran and neither imported a typed allocation
symbol. A native Apple-Clang array-allocation control compiled with typed allocation explicitly
enabled did reproduce the **same missing symbol and SIGABRT** under the old `port_test_env()`.
It passed with neither path variable, with the configure fallback, and with the corrected
port-test environment. `DYLD_PRINT_LIBRARIES` showed that the old port-test environment still
forced CRT libc++/libc++abi over the Apple images even for static JSON. A shared JSON consumer
instead imports CRT's explicit `@rpath/libc++.1.dylib` and `@rpath/libc++abi.1.dylib`; both
the CRT dependencies and Apple's own system images can coexist with fallback-only lookup.

The fix uses fallback-only search in macOS port tests while preserving additional port directories
ahead of the generic prefix. The packaged Dev consumer no longer uses either dyld search override;
it must resolve its declared dependencies through its own load commands. No SDK code, recipe,
or ABI change is required. Local curl's real mbedTLS configure probe compiled and ran (both
exit 0 in `config.log`); the three mbedTLS dylibs have `@rpath` install IDs.

- **Clean baseline producer:** `crt-dev-release` and independent byte verification pass,
  including archive extraction and all four declared assets. Manifest SHA-256
  `6767baba696635b61acae7f9bf4ca06ef1c499ff762534e83634e198319ca047`;
  installed content `51e426abb48dfd626d2b1b7faddfc09c6d733873be883a6dfc7cd526528c9650`.
  The first local fetch lacked network access; the first loopback test was denied by
  the development sandbox. A cache-backed build and a loopback-enabled retry succeeded.
- **Patched test harness, same SDK bytes:** cJSON, nlohmann-json, xz and mbedTLS static/shared
  port tests pass (8/8). Existing curl/OpenSSL shared IPv4 and IPv6 tests also pass and map
  their dedicated curl dylib. From the independently extracted SDK, the Seatbelt external
  consumer passes with original SDK and producer hidden, unchanged payload, and static/shared
  HTTPS/inflate plus trust negatives without dyld overrides.

Local evidence: `out/sdk-ci-macos-local-20261117/` (producer logs, `sdk-verification.json`,
`patched-port-replay/`, `external-patched/result.json`). The local clean archive predates
the test-environment changes; the hosted replay below exercises them together.

### Hosted macOS confirmation and core CI fixture follow-up (2026-11-17)

[SDK integration run 44033122248, macOS job 133869589017](https://github.com/webos21/crt/actions/runs/44033122248/job/133869589017)
passes on `eb6acb1dcc84ba796531f0c43297874fd2a66841` with Xcode 26.6
(Apple clang `2100.1.1.101`). The curl mbedTLS runtime probe reports `fine`;
both nlohmann-json variants print `json_roundtrip: ok`. Build, independent
asset verification, and external Seatbelt consumption of the extracted Dev SDK
all pass, including static/shared HTTPS and trust negatives. The CI-only build
`v0.0.1-ci.44033122248` has manifest SHA-256
`aef5854bcafbe2153893159ece4ba0935d8dd0b59bf029ff50ab155424a12e3a` and
content identity `3f612ad1ea025961ecf71ebcac0efa01cbfb064bde45ebd049cb7180ad72bc12`.
The two Linux SDK jobs also pass. This closes the hosted macOS regression only;
no release publication or CLI pin change is implied.
The same run's [Windows/x64 job](https://github.com/webos21/crt/actions/runs/44033122248/job/133869589154)
passes asset build and byte verification but fails the external fixture with
`PermissionError` writing `pki-*/openssl.cnf` under the restricted token.
The full S1 matrix remains open.

[Core CI #513](https://github.com/webos21/crt/actions/runs/44033122204) passes
both Linux legs and macOS. Both Windows legs fail the new macOS port-environment
unit test: the fixture mixes literal POSIX paths with native `pathlib.Path`
strings, so Windows produces backslashes and retains a duplicate prefix.
Normalize the fixture inputs and expected values through the same native path
representation. The test still checks override removal, exact fallback order,
prefix deduplication and that the caller's environment is unchanged. The local
suite and an explicit `PureWindowsPath`/semicolon replay pass. The production
loader policy is unchanged by this test fix.

### Windows SDK Integration #8 local replay (2026-11-17)

[SDK Integration #8, Windows/x64](https://github.com/webos21/crt/actions/runs/44035134694/job/133876148863)
built and verified the Dev SDK from `1295d5d7304f5377e77ed365b7badd25ffa7fa95`.
The verifier and Linux/macOS jobs passed. The Windows external consumer passed
the visibility probe, then raised `PermissionError` writing `openssl.cnf` in its
PKI directory.

On Windows/x64 with Python 3.12.10, LLVM 22.1.8 and Windows SDK
`10.0.26100.0/um/x64`, `ci_sdk_release.py verify` independently verified and
extracted the same four CI assets. The manifest pin is
`30be2982253e698acdd236a9b10b9339c46a0d5649337b6564d9d1176999d470` and the
installed content identity is
`a4136eb4c202f3d9915f59b71c33245172311764e214bd8ea7fff03c11717756`.
The original consumer reproduced the same error. Python 3.12.4 and later apply
a protected Windows ACL to `mkdtemp`'s `0700` directory. The failed directory's
ACL listed Owner Rights, SYSTEM and Administrators. Its parent also granted
access to the run SID required by the restricted token.

The Windows restricted consumer now creates a fresh `pki` directory that inherits
the private workspace ACL. With the same extracted SDK, both C++ variants pass
HTTPS and inflate with the valid CA and reject the wrong, missing and malformed
CA cases (8/8). The visibility probe confirms that the producer and original SDK
are unreadable, including the protected file checks in descendant processes. The
original and relocated SDK inventories compare equal before and after the replay.
The Windows ZIP verifier fixture and 55 related unit tests also pass locally.
The verifier suite's synthetic Linux tar fixtures run on Ubuntu in CI. Four of
those cases fail on this Windows host at the tar symlink check.

Local receipts are in `out/sdk-integration-8/`, including `verification-local.json`,
`baseline/consumer.log`, and `fixed/result.json`.

### Hosted SDK Integration #9 confirmation (2026-11-17)

[SDK Integration #9](https://github.com/webos21/crt/actions/runs/44038886641)
passes at `f7d3c1d28f3ee9a033ef2124c74acf4cd105c7df`. The verifier tests and SDK
jobs for Linux/x86_64, Linux/aarch64, macOS/arm64 and Windows/x64 all pass.
The [Windows job](https://github.com/webos21/crt/actions/runs/44038886641/job/133888411695)
builds and verifies `v0.0.1-ci.44038886641`, passes the restricted-token external
consumer stage that failed in #8, and uploads the assets and verification receipt.
[Core CI #515](https://github.com/webos21/crt/actions/runs/44038886604) also passes
all five native jobs at that commit.


### Hosted CLI consumer smoke (S2, 2026-11-17)

[SDK integration run 44047616943](https://github.com/webos21/crt/actions/runs/44047616943) at
`1554ebeded2db1151c4ada3507326efd8d925c78` passes on all four hosts. In each, the CLI Preview pinned in
`.github/ci/sdk-pins.json` matched its size, SHA-256 and publisher signature (`openssl`, pinned key fingerprint),
installed the Dev SDK just built (`v0.0.1-ci.44047616943`) from its manifest SHA-256, and built, tested and ran a
C and a C++ project. Each project's cold build executed 3 steps and its warm rebuild reused 3 and executed none.

| Host | CLI Preview | Installed content (first 12) |
| --- | --- | --- |
| Linux/x86_64 | `v0.1.0-preview.20261116.linux-x86_64.1` | `b95cc599008c` |
| Linux/aarch64 | `v0.1.0-preview.20261116.linux-arm64.1` | `8fd801fbb348` |
| macOS/arm64 | `v0.1.0-preview.20261117.macos-arm64.1` | `5191e76c82c8` |
| Windows/x64 | `v0.1.0-preview.20261117.windows-x86_64.1` | `1e18830b05b0` |

Not covered: the CLI's own pins (`crt.lock`) are not exercised, only a first build that selects the one installed SDK;
Windows/arm64, macOS/x86_64 and Linux/riscv remain unverified; nothing was published.

## Hosted Windows/arm64 SDK integration (2026-11-17)

`sdk-integration.yml` gained a `windows-aarch64` row on `windows-11-arm` (image `windows-11-vs2026-arm64` 20261112.217.1, MSVC arm64 developer environment, native
LLVM 22.1.8 `woa64`, Windows SDK `um/arm64`). Its consumer smoke (S2) is explicitly **not run** (`cli_preview: none`) because no `win-arm64` crt-cli Preview exists.

**First run, failure.** [Run 44048663686](https://github.com/webos21/crt/actions/runs/44048663686) at `48573c7`: the other four hosts passed; `windows-aarch64` built the SDK and
`crt-dev-release`, passed `ci_sdk_release.py verify` and failed only in the external-consumer proof (`producer/SDK root remains visible: C:\crt\crt`). The proof was not changed.

**Cause.** A diagnostic on both Windows runners (temporary branch, deleted; run [44053695065](https://github.com/webos21/crt/actions/runs/44053695065)) probed the proof's restricted token after the
workflow's private-root step. On `windows-latest` (workspace on `D:`) the checkout and the extracted SDK were denied. On `windows-11-arm` (workspace on `C:`) both were listable, and
`icacls` showed `Authenticated Users` and `Users:(RX)` still on the checkout after `/inheritance:r /grant:r`, which copies inherited entries and replaces only the accounts it names. After
`icacls /remove:g *S-1-5-32-545 *S-1-5-11 *S-1-1-0` both were denied on `windows-11-arm`; the other runner was unchanged. The parents `C:\crt`, `C:` and `_temp` stay listable by design: the proof hides only the checkout and the extracted SDK.

**Fix and result.** The step now removes those groups and prints the resulting ACL (`aafae3d`). [Run 44053999117](https://github.com/webos21/crt/actions/runs/44053999117) at `aafae3d`
(`workflow_dispatch`): the verifier tests and all five `sdk` jobs succeed, including `windows-aarch64` (asset set `OK`, manifest `9ea4b49b...f825`, content `79bd424e...8a8b` for
`v0.0.1-ci.44053999117`, never a published name) and its external-consumer proof; the consumer smoke step is skipped and a notice plus a `NOT RUN` summary are written. The required `CI`
runs at that commit pass ([#523](https://github.com/webos21/crt/actions/runs/44053976318), push; #524, pull request).

Not covered: the consumer smoke for Windows/arm64 (S2) and `sdk-release.yml` (S3). The CI tag build is not a Preview and no asset was published.

### Hosted SDK release dry run (S3, 2026-11-17)

[SDK release run 44084361895](https://github.com/webos21/crt/actions/runs/44084361895) at `74ae0f2f28938f256ea520b0c722b2e0c627c7e7` (`host=linux-x64`,
`date=20261117`, `serial=1`, `dry_run=true`, notes `docs/releases/sdk_release_notes_template.md`) passes `plan`, `package`, `verify` and `publish`.

- `plan` accepted the commit (on `main`, successful CI) only after the `release` environment existed with a required reviewer.
- `package` built `v0.0.1-preview.20261117.linux.x64.1` with `crt-dev-release` and verified it from its bytes (about 7 minutes).
- `verify` on a separate runner re-verified the downloaded files and ran the S2 smoke: the pinned CLI `v0.1.0-preview.20261116.linux-x86_64.1` installed the packaged
  archive and built, tested and ran C and C++. Manifest SHA-256 `ced522fbc37da1869cc63171283d7c19ace8019a1d018beb1291bb8713acd40b` (1753 bytes), content
  `1f9d8abecdf4f1489e68229f9c47031005fd057f390299c998f1b3b0c4b33d7c`.
- `publish` waited for the `release` environment: reviewer `webos21` approved it (comment `OK`). It staged a **draft** prerelease targeting `74ae0f2` with the six
  assets, downloaded it back and compared every byte, then stopped (dry run). The rendered notes carry the manifest pin, content identity and asset table.

Not covered: no non-draft publication, no other host's dry run, no publisher signature, no consumer pin change. The dry-run draft must be deleted by hand; it is not a Preview.

### First automated Dev SDK Preview (S4, 2026-11-18)

[SDK release run 44088028759](https://github.com/webos21/crt/actions/runs/44088028759) at `21ef266080760216f525c3725a652b5f1af4741c` (`host=linux-x64`,
`date=20261118`, `serial=1`, `dry_run=false`, reviewed notes `docs/releases/release_notes_v0.0.1-preview.20261118.linux.x64.1.md`) passes `plan`, `package`,
`verify` and `publish` and publishes the non-latest prerelease
[`v0.0.1-preview.20261118.linux.x64.1`](https://github.com/webos21/crt/releases/tag/v0.0.1-preview.20261118.linux.x64.1) targeting that commit.

- `publish` waited for the `release` environment: reviewer `webos21` approved it (comment `Good to go`).
- Public bytes were downloaded again and `tools/ci_sdk_release.py verify --os linux --arch x86_64 --version v0.0.1-preview.20261118.linux.x64.1 --commit 21ef266...`
  passes: manifest `release-manifest-dev-linux-x86_64.json` 1753 bytes, SHA-256 `b76aea28cd516628b83f75f2f513cc1d5d1bcddfad380eb485efaeb95a45a641`, content
  `3008315d40f5785226ecb26aee9a746ddc7fe8513d1ac895e7f4ce77eb057a79`; the archive SHA-256 equals the manifest's
  (`6681afce6acd3efac4892f0505b059c7d55504bc25b280eff718cd23df49f710`).
- Publisher signature: the owner signed the archive offline; the 256-byte `.sig` (SHA-256 `a15eb9457ca9ff626169eba1f93cb03fdd69564a0836f417e6eaab35b578e50b`)
  verifies against the public archive with the pinned key (SPKI `59218576...3d43fa2`, RSA-PSS SHA-256, salt 32) and was attached as the seventh asset, then
  downloaded back and compared. The verifier does not list the `.sig`, so it is checked on the six release assets only.

Not covered: Ubuntu 24.04/glibc 2.39, Linux/aarch64, macOS, Windows, Full/GFX/Web SDKs, consumer pin promotion (S5).

### First Windows/arm64 Dev SDK Preview (S7 steps 2-3, 2026-11-18)

First-host bootstrap: no published crt-cli Preview exists for Windows/arm64, so the S2 consumer smoke cannot run
([policy](../guides/sdk_ci.md#first-host-bootstrap-a-host-without-a-published-cli)). The workflow was wired by [PR 4](https://github.com/webos21/crt/pull/4)
(`c59c0d9`; ten hosted checks passed) and the reviewed notes `docs/releases/release_notes_v0.0.1-preview.20261118.windows.arm64.1.md` landed in `e7c7630`.

- **Dry run** [44220444318](https://github.com/webos21/crt/actions/runs/44220444318) at `e7c763094d96ccba1b524077b24b04b876a91d5b` (`host=windows-arm64`,
  `date=20261118`, `serial=1`, `dry_run=true`) passed `plan`, `package`, `verify`, `publish` (reviewer `webos21` approved, comment `OK`) and stopped at a verified
  draft, which was deleted by hand. Its zip was 69,783,428 bytes: archives are not reproducible between runs, so a signature never carries over to another run's bytes.
- **Publication** [44224690103](https://github.com/webos21/crt/actions/runs/44224690103) (same commit and inputs, `dry_run=false`; `webos21` approved, `OK`) passed all four jobs
  and published the non-latest prerelease
  [`v0.0.1-preview.20261118.windows.arm64.1`](https://github.com/webos21/crt/releases/tag/v0.0.1-preview.20261118.windows.arm64.1) targeting that commit.
- In `verify` the published-CLI smoke was **skipped** and `NOT RUN (first-host bootstrap)` was recorded; the ACL preparation and the source-hidden external
  consumer of the extracted archive (`tools/test_dev_sdk_external.py`) passed. Installation by crt-cli is **not** exercised.
- Public replay from a fresh directory: `tools/ci_sdk_release.py verify --os windows --arch aarch64 --version v0.0.1-preview.20261118.windows.arm64.1 --commit e7c7630...`
  passes on the six downloaded assets: manifest `release-manifest-dev-windows-aarch64.json` 1847 bytes, SHA-256
  `354ab45f94540877dda619d7613937a8caff413ad64fc4aa3f1b88c0a3fceecc`, installed content `3b251637845621ba28d6ba1d9c2f6a5e097f6b328f57054f7e7cb5c5eb52621f`;
  the archive (69,783,420 bytes) SHA-256 equals the manifest's `d3cd0a6491ffc1ef1c540092c41fcc06f2178de985f73889177ccbc8f7a070b6`.
- Publisher signature: the owner signed the published zip offline; the 256-byte `.sig` (SHA-256
  `50ec4f51089a37dc760bdef6e9e58af72a5acb73a90a41f3790cbf5d9cf1c308`) verifies against the public archive with the pinned key (SPKI
  `59218576...3d43fa2`, RSA-PSS SHA-256, salt 32; `openssl` reports `Verified OK`) and was attached as the seventh asset.

Not covered: installation by crt-cli (S2 stays pending for this host until a CLI is pinned), the Ubuntu/macOS/other-host archives, Full/GFX/Web SDKs
(Windows/arm64 has no `06-web` collector scope), consumer pin promotion (S7 steps 4-6).

## Windows/arm64 consumer-smoke pin (S7 steps 4-5, 2026-11-18)

crt-cli built its first ARM64 CLI from the published, signed Dev SDK `v0.0.1-preview.20261118.windows.arm64.1` (built by hand: a host's first CLI
Preview cannot come from its release workflow, which needs a bootstrap pin) and published it as `v0.1.0-preview.20261118.windows-arm64.1` at crt-cli
`2a02585`, with the owner's detached signature attached. Its record is in the CLI repository's `docs/acceptance/ci_acceptance.md`; crt-cli PR 19 pinned
the SDK and this Preview and added its `windows-11-arm` row, and its hosted `native (win-arm64)` leg passed (`CI PASS (win-arm64)`).

This change, in one reviewed commit: `windows-aarch64` is added to `.github/ci/sdk-pins.json` (archive 5,234,024 bytes, SHA-256
`c5ff710532c0ff9191ae373b48a8f8fe5ceb04bea70647989f9146e255e46e11`, signature SHA-256
`b72eb649d476673d784a6f4f84c090f73da9df505372cfc9005d19fa2a2da5e6`, re-derived from the downloaded release bytes); `cli_preview: none` is removed from its
row in `sdk-integration.yml`; the `bootstrap` mark is removed from its `HOSTS` entry in `tools/ci_sdk_publish.py`. The tests that exercised the exception
on that host now exercise it on a copy of the host entry, and a new check requires that no host is marked and every host has a pin.

Local evidence on native Windows/arm64: `tools/test_ci_sdk_publish.py`, `tools/test_sdk_workflows.py` and `tools/test_ci_sdk_cli_smoke.py` pass;
`tools/ci_sdk_cli_smoke.py --host windows-aarch64` downloaded the pinned CLI from the public release, verified its signature with the pinned key, installed
the published SDK from the six downloaded assets and built, tested, ran and warm-rebuilt a C and a C++ project: `OK windows-aarch64`. Four
`test_ci_sdk_release.VerifyTest` cases fail in this local checkout both before and after this change (not investigated here).

Not covered: the hosted `sdk-integration.yml` run with the smoke on `windows-11-arm` and the `sdk-release.yml` dry run on the normal gate (S7 step 6)
are recorded after this change merges.

## zlib.net answered the windows-latest runners with an HTML page (2026-11-18)

[SDK integration run 44250317970](https://github.com/webos21/crt/actions/runs/44250317970) (push to `main` at `722720e`, the merge of pull request 5) failed only in
`sdk (windows-x86_64)`, in "Build the Development SDK release assets", twice (attempt 1 and the re-run, 06:23 and 06:50 UTC), with `zlib-1.3.1.tar.gz: sha256 mismatch` and a
different "actual" digest each time (`6e8d8003...`, `58a2e313...`). The other four hosts, including `windows-aarch64`, passed.

A temporary diagnostic workflow on a throwaway branch (deleted; run 44256040729) fetched `https://zlib.net/fossils/zlib-1.3.1.tar.gz` five times on each of three runners with the
same urllib call as `tools/fetch_ports.py`. `windows-latest` got `HTTP 200`, `Content-Type: text/html`, `Server: openresty`, 12,070 or 12,179 bytes beginning `<!DOCTYPE html>`
(a different page each time, so a different digest each time) on all five tries; `windows-11-arm` and `ubuntu-latest` got `Server: Apache` and the 1,512,791-byte archive with the
pinned SHA-256 on all five. A `HEAD` from the maintainer's machine returned the same archive metadata (`Content-Length: 1512791`, `Last-Modified: 2024-01-22`). The page was not
opened, so a block or challenge page is an inference from the server and type, not an observation of its text.

Cause in the code: `download()` retried only HTTP 429/5xx and connection errors, so an HTTP 200 HTML page was accepted and the digest check, outside the retry loop, failed once.
`sdk-integration.yml` has no port-download cache (the Core `ci.yml` has one, which is why that job was not affected). The fix (`tools/fetch_ports.py`): a `text/html`
answer for a non-HTML archive, or bytes that differ from the pin, is rejected and retried up to three times with short backoff and then the next source is tried; a recipe may list
`source.mirrors`, accepted only with a pinned `sha256`; `porting/recipes/zlib.json` lists the GitHub `madler/zlib` release asset, whose bytes were compared and are identical to the
pinned archive (same size and SHA-256). Because the SDK ships `tools/fetch_ports.py` and `porting/recipes`, the next SDK's content identity changes with this fix.

Evidence of the fix: unit tests for rejection, retry, mirror fallback and the mirror rules (`tools/test_fetch_ports.py`), and a real run with the primary URL pointed at a 404 that fell
back to the GitHub mirror and extracted `zlib 1.3.1`.

Hosted result on the fix branch: [SDK integration run 44257152261](https://github.com/webos21/crt/actions/runs/44257152261) (`workflow_dispatch`, 07:20 UTC) succeeded on all five hosts. **It does not
exercise the fix on `windows-latest`:** in that run `zlib.net` delivered the real archive on the first try (the log shows one `fetch` line and then `zlib 1.3.1:`, no rejection and no
mirror), so the block of the earlier runs was not present at that time. The hosted evidence is therefore "no regression", not "the fallback worked on the blocked runner"; the fallback
itself is covered by the unit tests and the local run above.

## Hosted Windows/arm64 consumer smoke by the pinned CLI (S7 steps 4-5, 2026-11-18)

This is the hosted result that the [consumer-smoke pin record](#windowsarm64-consumer-smoke-pin-s7-steps-4-5-2026-11-18) left open. Pull request 5 (merge
`722720e`) pinned crt-cli `v0.1.0-preview.20261118.windows-arm64.1` for `windows-aarch64` and removed the first-host exception. `sdk-integration.yml` does not run
on pull-request events, so it was dispatched by hand on the pull-request branch before the merge:
[run 44247639474](https://github.com/webos21/crt/actions/runs/44247639474) at `359f7f8` (`workflow_dispatch`), all six jobs succeeded (the verifier tests and the five hosts).

In `sdk (windows-aarch64)` (`windows-11-arm`, 05:56:06-06:17:09 UTC): the assets were re-verified from their bytes (`OK windows-aarch64 v0.0.1-ci.44247639474`, a CI label
that is never a Preview name); the external consumer of the extracted archive with the producer checkout hidden passed; the "not run" record step was **skipped** and
"Consumer smoke by the pinned, signature-checked published CLI Preview" **ran and passed**: `OK windows-aarch64: pinned CLI v0.1.0-preview.20261118.windows-arm64.1 installed the
produced SDK v0.0.1-ci.44247639474 and built/tested/ran C and C++ (cold and warm)`. The other four hosts passed unchanged.
The `CI` checks on the pull-request head (the five-host build matrix) were green as well.

Not covered: a `sdk-release.yml` dry run of `windows-arm64` through the normal gate (the smoke is no longer excused for it), which is S7 step 6 and builds a new SDK; the
hosted smoke exercises a CI-built SDK, not the published `20261118` one (that pairing was exercised locally and recorded in the pin record).

### Windows C++ persona correction consumed on Windows/arm64 (P1-01, 2026-11-23)

The corrected producer (CRT `3c8c712`; hosted [`sdk-integration` run 45099082349](https://github.com/webos21/crt/actions/runs/45099082349) at `770ed07b` passes all six jobs) was consumed by the CLI on a physical Windows/arm64 machine from the
`sdk (windows-aarch64)` artifact: manifest `84c90909b5341e7a9eaf150e30a2a745ee4ff15642b9c28822f8de606310675a`, content `b592e3cc13545c0bb3a86f4c5f7222d62b551a5e2a4c634f61a87caa70b4d617`, empty `consumer_compile_options` and the two CRT-owned shims.
The external C++17 replay passes 22/22 and the published `v0.0.1-preview.20261118.windows.arm64.1` fails it (5/16) with the same CLI. Measurements, identities and limits are owned by the CLI's
[acceptance record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#windowsarm64-external-c17-persona-consumer-replay-2026-11-23) and
[compatibility entry](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#windowsarm64-c17-persona-consumer-combination-2026-11-23). Not covered: a release, signature or pin adoption of an SDK carrying the correction.

### `std::fstream` path open on Windows (PAL-05, 2026-11-23)

The fix (recipe patch on libc++'s `include/fstream`, PR 20) is exercised by the shared Dev SDK consumer, which now includes `fstream_path_checks`: read, write and append through the path constructors and `open()` for `ofstream`, `ifstream`,
`fstream` and `filebuf`; space, Hangul and supplementary-plane (U+1F600) names; failure states (missing file or directory, a directory, an invalid mode, a second `open()`); preservation of an existing file; a lone surrogate refused on a wide-`path` target.
Hosted [`sdk-integration` run 45115496512](https://github.com/webos21/crt/actions/runs/45115496512) at `421aed6` passes all six jobs; on each of the five hosts (Linux x86_64 and aarch64, macOS arm64, Windows x64 and arm64)
the in-build consumer (static and shared runtime, real HTTPS server) and the external consumer of the extracted archive with the producer checkout hidden both pass, so the same test source runs on Linux/macOS, where `path::value_type` is `char`, and on Windows.
Locally on Windows/arm64 (physical), the same code applied to the headers of the public SDK `v0.0.1-ci.45099082349` passes the repository's `test_dev_sdk_consumer.py` (static and shared), the unpatched SDK fails to compile it (the control), and the
on-disk name of a file opened through `ofstream(u8path("disk-😀.txt"))` is the correct UTF-16 pair D83D DE00.

The fix on `main` (`111c351`) is consumed by the CLI on Windows/arm64: the `sdk-integration` run [45131205714](https://github.com/webos21/crt/actions/runs/45131205714) passes all six jobs, and the CLI's C++17 replay, now opening its file with the path itself, passes 22/22 on that run's
`windows-aarch64` artifact (content `4a22ccd56e04bb3fccc3860636926468b7cdb5bb55381ef05216f7ef17104b43`) while the SDK before the fix fails it at the `ofstream` constructor
([CLI record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#windowsarm64-direct-path-stream-open-replay-of-the-pal-05-fix-2026-11-23)).

Not covered: a published SDK carrying the fix (the CI artifacts are unsigned and unpromoted); the CLI replay on a physical Windows/x64 machine (the hosted `windows-x86_64` job passes the shared consumer test); directory and filesystem
operations on names above U+FFFF, which are a separate defect (TODO PAL-06) and are deliberately not used by the test (those names are created and removed through stdio). The `windows-x64` leg of the pull request's `CI` once failed one in-tree libc
timing check (`bionic_surface_test_runs`: user CPU time advanced), a test this change does not touch; rerunning only that job passed, so it is recorded as a pre-existing timing flake, not a result of this change.

### libc++ Windows filesystem names above U+FFFF (PAL-06, 2026-11-23)

The fix (PR 21, merged as `a149bfe`; recipe patches for `crt_win32_wide.h`, `path.cpp`, `posix_compat.h`, `directory_iterator.cpp` and `operations.cpp`) is exercised by the shared Dev SDK consumer's new `filesystem_unicode_checks`. Hosted
[`sdk-integration` run 45138735507](https://github.com/webos21/crt/actions/runs/45138735507) at the pull request head `121f095` passes all six jobs; on each of the five hosts (Linux x86_64 and aarch64, macOS arm64, Windows x64 and arm64) the in-build consumer (static and shared runtime,
real HTTPS server) and the external consumer of the extracted archive with the producer checkout hidden pass, so the same source runs on Linux/macOS, where `path::value_type` is `char`, and on Windows. The pull request's `CI` passes on all five legs after the `windows-x64` leg was rerun
for the unrelated timing flake described below.

Locally on Windows/arm64 (physical), libc++ was built from the committed recipe (8 min 45 s). The new test passes and the same test fails on the pre-fix libc++ at its first representation check; `path(const char*)` with U+1F600 no longer throws and gives the single element `1F600`
with the UTF-8 bytes `F09F9880`; the on-disk name of a directory made by `create_directory(u8path(U+1F600))` is the UTF-16 pair `D83D DE00` (it ended in `F600` before); the PAL-05 `fstream_path_checks` and the libc++ smoke tests (static and shared) still pass; the host unit test of
`narrow`/`widen` passes 11 cases (boundaries, round trip over sampled scalar values, values above U+10FFFF, unpaired surrogates). One later change to that recipe text, assigning the final `widen()` result to `count` in `__char_to_wide`, has the same meaning and was not rebuilt locally; the hosted run
builds the committed text. The merge commit's own `sdk-integration` run on `main` is `45142915867`.

By design and documented in `cxx_runtime.md`: a `std::wstring` that stores a UTF-16 pair as two elements is not a valid UTF-32 path (`string()`/`u8string()` throw, as before the fix); unpaired surrogate elements are passed to the OS unchanged; a value above U+10FFFF becomes U+FFFD.
Not covered: a published SDK carrying the fix (the CI artifacts are unsigned and unpromoted), a physical Windows/x64 machine (the hosted `windows-x86_64` job covers x64), and symlink creation, which needs a privilege the runners may not grant (`create_symlink` is not in the consumer test).

The `windows-x64` leg of the pull request's `CI` failed once on `bionic_surface_test_runs` (`user CPU time advanced`), a test this change does not touch. Its root cause is the 15.6 ms Windows CPU-time tick and a fixed amount of spinning; it is fixed separately (PR 22, `0871ca6`) and recorded in HISTORY.

### Windows descriptor ownership and stdio block transfers (2026-11-23)

Physical Windows ARM64, OS build 26300, LLVM 22.1.8, Release. Producer base
`0686ca5`, with the local PAL and stdio changes. The original
[CLI I/O reproducer](https://github.com/webos21/crt-cli/blob/ec498ce842d109b4e55edb54c60b05a045afdbc8/docs/acceptance/ci_acceptance.md#windowsarm64-hosted-integration-expansion-2026-11-20)
fails on three consecutive invocations against the PAL-06 ARM64 SDK from run
`45142915867` (content
`6fc5c4bc20a57edb6f8e345a24e509361c9c5983eb27c7fb1259e10516a5478c`).
The first invocation reports three failed reads, one wrong byte and three
failed closes across two threads. It uses `open`, `read` and `close` directly.
Android Bionic delegates descriptor allocation and release to Linux. The
Windows PAL owns that bookkeeping and previously scanned and claimed free
entries without synchronization.

The PAL serializes initialization, slot claim and release, fixed-slot
replacement, and descriptor snapshot collection. Fork holds the slot lock
across handle inheritance and the table copy. Each process releases its own
copy before returning. Concurrent readers on independently owned descriptors
hold no slot lock while reading. The original two-thread reproducer passes
five consecutive runs with the replacement PAL object, with zero failures in
200,000 open/read/close cycles. The new four-thread test exercises 80,000
cycles per invocation and checks each reader's expected byte. It reports 93
failures against the CI SDK and passes three consecutive reruns with the fix.
This coverage
is for independent descriptor lifetimes. Concurrent use of a descriptor that
another thread closes or replaces is outside this test.

PAL-01 copies buffered reads and writes in chunks. Pushback, refill and line
flush boundaries still use the existing stream helpers. Unbuffered
descriptor-backed writes call the descriptor callback with bounded blocks and
count the bytes reported before an error. Memory streams and unbuffered custom
cookies keep their previous callback behavior. The edge suite checks newline
visibility, multiple pushbacks, refill and the final incomplete element.
The five stdio suites and the Windows descriptor, socket, eventfd, fork,
spawn and UTF-8 checks report 19 passes and one existing fork-heap skip in
the focused 20-test run. A fresh Release build targeting x64 passes 11/11
focused tests under Windows x64 emulation. It covers the four-thread test,
descriptor snapshots, fork, spawn, Unicode and the five stdio suites.

`benchmark/stdio_throughput.c` uses `crt-cc -O3`, a 64 KiB buffer and a
temporary file. The baseline links the existing local PAL-06 SDK, libc.a
SHA-256 `6785e25e50ae34490e299e98754ca77f1541a20f6683e8af5e77d86ff7e4337c`.
The candidate adds the Release `stdio.c.obj` as a link input, so only stdio
changes in this comparison. Three interleaved runs yield these medians:

| Transfer | Baseline MiB/s | Candidate MiB/s |
| --- | ---: | ---: |
| Buffered write, including flush | 76.8 | 126.8 |
| Buffered read | 97.9 | 272.8 |
| Unbuffered write | 0.1 | 1829.7 |

The buffered write samples vary with file-cache and host load. These results
measure the stated temporary-file workload. Linux/x86_64 and macOS/arm64
freestanding compile checks pass. Native execution on those hosts remains open.

The CLI [already switched its public Windows ARM64 relay to descriptor writes](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/host_environment_acceptance.md#windowsarm64-d1-public-preview-replay-2026-11-20).
To exercise libc itself, a local CLI seed from `ae53896` used the previous
`fwrite(..., stderr)` relay at the original call site. It linked the PAL-06 CI
SDK and the single Release stdio object. Under the restricted token, the signed
public ARM64 host tools ran `dd if=/dev/zero bs=65536 count=160` with the original
60-second inner and 90-second outer deadlines. It exited 0 in **8.625 seconds**,
captured exactly **8,388,608** zero bytes, reported truncation without a timeout,
and started only declared images. The first link attempt was denied access to
the original object by the input visibility boundary. Relocating the same
object into the private workspace preserved the boundary.

Evidence is retained in `out/pal-followup/`, including
`fd-hosted-baseline.log`, `fd-fixed.log`, `stdio-release.log`,
`d1-stdio/` and `d1-legacy-relay/result.json`. The focused relay run does not
replace the CLI's full public D1 replay.

### Windows Unicode and native child selection (PAL-02 and PAL-03, 2026-11-23)

The PAL-06 CI SDK from run `45142915867` passes the CLI's external C++17
consumer in two Unicode work roots on physical Windows ARM64 (22/22 each).
The x64 SDK and public x64 CLI also pass 22/22 under x64 emulation with x64
LLVM. The [CLI record](https://github.com/webos21/crt-cli/blob/a9cfa41001d3edd7ce3a2ee084567a53c4a9bc45/docs/acceptance/sdk_install_acceptance.md#windows-unicode-sdk-installation-and-external-c-consumers-pal-02-2026-11-23)
owns the exact identities, failed tool-architecture attempt and host-tools
consumer case. The signed ARM64 host-tools bundle passes 18/18 from a path
containing Hangul, spaces and U+1F600. The native narrow-string test verifies
the exact UTF-8 argument and environment value in a CRT child. Physical
Windows/x64 end-to-end replay remains open.

The [Windows spawn policy](../design/windows_fork_emulation.md#native-child-selection-pal-03)
retains the explicit foreign-child hint. The ARM64 owned-group test exercises
both launcher modes, the spawn environment test verifies bootstrap transport
cleanup for a CRT child, and the long-argv test exercises CRT argument
transport. The wrappers continue to use the hint for their declared external
LLVM tool boundary.

### macOS/arm64 PAL follow-up replay (2026-11-23)

Replay the Windows/arm64 work after synchronizing CRT `52881f0`, CLI `6704aa8`
and crt-vscode `119e894`. Host: physical arm64, macOS 27.2.1 (`26B131`),
Xcode 27.2 (`27B52`), Apple Clang 21. No runtime, upstream, SDK payload,
consumer option or pin is patched in this replay. The Windows descriptor-table
lock is not executed on macOS; its native x64 gate stays open.

#### Fresh common-runtime execution

A new `out/pal-replay-macos-20261123/build` uses Ninja/Release, explicit Clang,
`CRT_TARGET_OS=macos`, `CRT_TARGET_ARCH=host`, imported libc++ off and
Skia/FFmpeg/curl/LVGL off. `crt-c-build` completes from the fresh tree.
The normal core CTest filter passes **146/146**. The first sandboxed attempt
passes 144 and fails the IPv6 and Unix socket tests with `EPERM`; rerunning
with native socket/resolver access passes all 146. Both logs are retained;
the permission-denied attempt is not silently counted as a product pass.

Five stdio suites, printf, scanf and its edge matrix are also independently
compiled against the newly built C runtime in **both static and shared** modes.
The portable four-thread `windows_fd_concurrency_test.c` is compiled manually
on macOS and run three times per linkage (80,000 independent open/read/close
cycles per invocation). All **18 builds / 22 executions** pass. This verifies
Darwin descriptor behavior, not the Windows table implementation. Nine shared
executables pass the Mach-O CRT binding/mixed-allocator audit. The nine stdio,
formatter and CPU-time CTest cases also pass 20 repetitions each.

For a controlled throughput comparison, both executables use the same prior
macOS SDK (CRT `5325cea`, libc.a SHA-256
`b74dd81a175e2704dd72e8d3af28e35a21a002d534704796649bdb5155ba3e66`).
Only the candidate additionally links the fresh Release `stdio.c.o`.
`benchmark/stdio_throughput.c` is compiled with `-O3`; three interleaved
temporary-file samples give these medians:

| Transfer | Baseline MiB/s | Stdio-only candidate MiB/s |
| --- | ---: | ---: |
| Buffered write, including flush | 201.6 | 302.7 |
| Buffered read | 342.5 | 1783.0 |
| Unbuffered write | 0.4 | 3875.3 |

The separately linked all-current core binary also passes all samples. These
are local cached temporary-file measurements, not storage-device throughput or
a portable performance threshold. The Windows conversion helper is compiled
as a pure UTF-32/UTF-16 algorithm on this Mac: 15 boundary values and 9,860
sampled values pass. That does not execute Win32 APIs. The patch-shape guard
passes 5/5; Dev SDK unit discovery passes 35 with two skips, and release unit
tests pass 16 with one skip. Skips are not native acceptance passes.

#### Clean SDK consumer inputs

Use the unmodified `sdk-macos-aarch64-52881f086c44ae22ea257e3d22839ff3b71e1ce7`
artifact of [integration run 45159161995](https://github.com/webos21/crt/actions/runs/45159161995)
(all six jobs succeed). Independently verify its archive, install inventory,
portable contract and source assets before extracting:

- SDK label: `v0.0.1-ci.45159161995`; producer and compile provenance are clean
  CRT `52881f086c44ae22ea257e3d22839ff3b71e1ce7`.
- Release-manifest SHA-256:
  `827aec91e4dea6ad357d0c5e6b573b800d10d45c8a2f548e180c59c8c02bb31d`.
- Archive SHA-256 (6,137,372 bytes):
  `7cdd78cb1a422d5296d8c86d1de92897ea3c63d861e7c2d71c3f5de9b92e7090`.
- Installed content:
  `2ff2debd24be8a08fe6695af3b401e9e3afbd77abd4b2468f660462a4556534a`.
- Portable contract:
  `5f99c145e15c3805df4310178ed80baa74289e42dbd43af72d6714f257675ed1`.

`tools/test_dev_sdk_external.py` passes on this device: the original producer,
build tree and SDK are unreadable to the relocated consumers under Seatbelt;
the SDK inventory is unchanged. Static and shared consumers each run the valid
loopback HTTPS/inflate case and wrong/missing/malformed-CA refusals. Each run
also executes the shared `development_sdk_consumer.cc` stream and filesystem
checks, including U+1F600/U+20000 create/list/rename/copy/canonical/current-path/
permissions/remove operations and direct path-taking stream opens. The same
test source passes against the older Mac SDK as a control: the original
Windows-only failure is not relabeled as a macOS defect. Both consumers pass
CRT binding/import auditing. Imported libc++ smoke, string ABI, iostream and
exception-register checks pass in static and shared modes (eight executions).

#### CLI contract and Unicode projects

`tools/replay_cli_contract_macos.py` completes against this exact SDK and CLI
`6704aa8`: cold self-build 21 executed / 0 reused, warm 0 / 21, the native,
archive, SDK-store, recipe and store-lock suites, SDK/source-hidden bare
help/version/doctor, a single-executable binding audit and unchanged original
and relocated SDK inventories. Five input-gated port suites skip; they are not
new port acceptance. No dirty opt-in or previous-CLI bootstrap loop is used.

A retained external fixture also installs the same pinned SDK through that
SDK's freshly built CLI seed, then builds and runs static/shared C++ projects
under `projects space 한글 😀` with the original CRT/CLI trees hidden and no
network. It copies the identified Dev SDK consumer source and calls its
`utilities()` checks (streams/filesystem/JSON/SHA-2/xz/PAL), not its HTTPS entry
point. All nine CLI commands and the denial probe pass; cold builds execute,
warm builds reuse, and both app binding audits pass. This exercises CLI-owned
native compile policy rather than calling the shell wrappers. Exact CLI
identities, suite counts, fixture entry point and limits belong to
[consumer acceptance](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#macosarm64-pal-follow-up-sdk-consumer-replay-2026-11-23)
and its compatibility ledger. crt-vscode has no affected source change and no
Extension Development Host or debugger run is claimed.

#### Evidence and remaining gates

Retained root: `out/pal-replay-macos-20261123/`. `inputs.json`, `core-build.log`,
both `core-ctest*.log`, `core-consumers/result.json`, `core-binding-audit.json`,
`stdio-repeat.log`, `stdio-throughput.{json,log}`, `wide-boundary-test.cc`,
`crt_win32_wide.h`, the unit logs, `ci-input/`, `sdk-verification.json`,
`external-consumer/result.json` and `libcxx-smoke.log` retain exact inputs,
commands/results and the comparison binaries. `cli-contract/`,
`replay_cli_cpp.py`, `cli-cpp-consumer/` and `cli-cpp-binding-audit.json` retain
the external CLI commands, sources, denial probes and consumer results.
This is CI-artifact and local
execution evidence, not a signed release, pin adoption or editor acceptance.
Native Linux stdio execution, physical Windows/x64 follow-ups and Linux
partial-option Media/UI packaging remain separate gates. STATUS is unchanged.

### Native Windows/x64 PAL replay (2026-11-23)

Physical Windows/x86_64, build 26100, LLVM 22.1.8, Windows SDK
`10.0.28000.0`, Python 3.11.9. Reviewed CRT `52881f086c44ae22ea257e3d22839ff3b71e1ce7`,
CLI `6704aa8b82f22590700ca85d73f526c79eea6fd9` and extension
`119e894b520ca079c02faed61088741bbfd19cbe`. This closes the physical x64
follow-ups of the preceding ARM64/emulated-x64 records, with the newer
post-descriptor/stdio SDK. It does not replace their original identities.

**SDK input.** The successful [SDK Integration run 45159161995](https://github.com/webos21/crt/actions/runs/45159161995)
at CRT `52881f08` supplies the x64 Dev SDK. `ci_sdk_release.py verify` checks
the original release assets before extraction: manifest SHA-256
`b7eeda14c3b857564ebfc2042ed33fdd9fa0f9e23a6270ae8402c99b297f2be0`, archive
`7d170eaf66176a9961a59bdc25e811b69dc4e782a7052f8ac6ffcc8333172edd`
(73,153,429 bytes), installed content
`408024fb52a6904c53c0082a093e8765cfe3968eca506b481f616c2c2293cab9`.
The CI artifact is unsigned and unpromoted; no consumer pins change.

**Descriptor correctness and spawn.** A fresh Release C core build
(`CRT_USE_IMPORTED_LIBCXX=OFF`, optional Skia/FFmpeg/curl/LVGL disabled) passes
20 focused CTest cases; `fork_heap_snapshot_test_runs` retains its existing
skip. The 21-case selection includes all five `stdio*` suites, descriptor
concurrency/snapshot/adopt-handle, fork/signal/runtime reset, owned spawn
groups, UTF-8 narrow arguments/environment, long argv/status/kill, eventfd,
socket network and socketpair. The committed four-thread descriptor test
against the PAL-06 SDK from run `45142915867` fails all three runs (35, 34,
59 I/O or cleanup failures, exit 5). The fresh fixed executable passes five
consecutive runs: 400,000 open/read/close cycles, exact expected bytes, no
failures. These are independent descriptor lifetimes, not concurrent close
and use of the same descriptor. The explicit native-child hint policy
(PAL-03) is unchanged and both owned-group launcher modes pass.

**PAL-01 measurement.** `benchmark/stdio_throughput.c`, compiled `-O3`, uses
the baseline SDK's static libc and then the same SDK with only the fresh
Release `stdio.c.obj` supplied before the archive. Three interleaved samples
give these medians; units are MiB/s, using the benchmark's 64 KiB buffer and
temporary file:

| Operation | PAL-06 baseline | Block-transfer object |
| --- | ---: | ---: |
| Buffered `fwrite` | 163.3 | 273.2 |
| Buffered `fread` | 178.9 | 386.3 |
| Unbuffered descriptor `fwrite` | 0.3 | 2337.5 |

Baseline `libc.a` SHA-256 is
`7696582d55af2a1e3d19ea62448ff473d099923458aff10ca52a8df690d9e459`;
replacement object is
`f9d6731c7218cde94b44bf56205eb8aa76b49a829d68cf6de2af4e89f7881ec3`.
This is a local file microbenchmark, not application throughput. The ARM64
legacy-CLI stdio relay result above is retained; that private CLI variant
and the full public D1 workflow are not rerun here.

**PAL-02, PAL-05 and PAL-06 consumers.** `test_dev_sdk_external.py` passes
against the extracted SDK from a fresh private workspace with the producer
checkout/build and original SDK inaccessible to the restricted token. The
visibility probe checks descendant denial, static/shared HTTPS and inflate
pass with trust negatives, and the relocated SDK inventory remains unchanged
(2,738 entries). Its shared consumer includes direct `fstream(path)` and the
Unicode filesystem checks (U+1F600/U+20000 names). The CLI's separate C++17
replay passes 22/22 in each of `u 한글 é` and `u 한글 😀`, and its C
static/shared/DLL provider replay passes 36/36. Host-tools replay passes 18/18
from a relocated Hangul/emoji root. The public CLI's shell creates
`한글 é 😀.txt` with its exact host-visible name and bytes, and runs awk and
GNU make with empty inherited PATH. [CLI acceptance](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/sdk_install_acceptance.md#native-windowsx64-unicode-and-provider-replay-2026-11-23)
owns those CLI/bundle identities, commands and isolation limits.

**Reproduction and evidence.** The fresh core is
`out/pal-native-x64-20261123/core`; the local evidence root
`out/pal-native-x64-20261123/` retains `core-tests.xml`,
`measurement-commands.json`, `measurement-result.json`, both release
verification receipts, `sdk-external/result.json`, `unicode-bmp/result.json`,
`unicode-supplementary/result.json`, `c-shared/result.json` and
`shell-unicode-result.json`. Benchmark/replay orchestration and raw command
logs are there; private input/store/job roots are under `C:\Users\Lee\s16`.
Use the committed descriptor test and benchmark with the pinned baseline
and candidate objects above. SDK isolation is reproducible with
`python tools/test_dev_sdk_external.py --sdk-root <extracted-dev> --output <fresh-evidence> --work-root <fresh-private-root>`;
set the explicit Windows SDK library path and native LLVM tools as required
by the SDK. No runtime code or shared format changes in this replay.

The fresh C core uses `cmake --preset windows-host-ninja-debug -B <fresh-build>
-DCMAKE_BUILD_TYPE=Release -DCRT_USE_IMPORTED_LIBCXX=OFF -DCRTGFX_ENABLE_SKIA=OFF
-DCRTMEDIA_ENABLE_FFMPEG=OFF -DCRTMEDIA_ENABLE_CURL=OFF -DCRTUI_ENABLE_LVGL=OFF`.
Build the named test targets above, then select their `_test_runs` CTest names
with `--output-on-failure --output-junit <fresh-evidence>/core-tests.xml`.

The extension's typecheck and compilation cover its scaffold only; no editor,
clangd or debugger acceptance is inferred. PAL-04's ordinary Linux Media/UI
partial-option combinations remain a separate Linux gate. The Windows 10
1903 minimum, foreign-host UTF-8 manifest requirement and symlink-creation
privilege limits are unchanged. The macOS evidence merged at `cb3e0145`
and CLI `76a0f1a` closes the macOS stdio gate separately; see the
[Mac replay](#macosarm64-pal-follow-up-replay-2026-11-23). Only native Linux
stdio and PAL-04's Linux combinations remain in this focused work queue.
The original Mac/ARM64 records' statements that x64 was pending describe
their execution time; this section supplies the subsequent physical x64 result.

### Native Linux/x86_64 stdio replay (PAL-01, 2026-11-24)

Closes PAL-01's last gate. The unpublished Linux evidence recorded in crt-vscode's history for CRT `312fec9` (fresh Release core 172/172; the 23 `stdio*`,
`fd_*`, `fork*`, `spawn*`, `eventfd`, `socket*`, `memfd` and `timerfd` cases 20/20; `stdio_edge_test` passing against both the previous and the block-transfer
object; five-run buffered/unbuffered medians) is revalidated against current `main` `21a5509`, which differs from `312fec9` only in the PAL-04 packaging change
and documentation (`git diff 312fec9 21a5509 -- libc libm` is empty).

Host: Ubuntu 26.04.1, kernel 7.0.0-44, x86_64, Clang/LLD 21.1.8. A new `out/pal01-linux-20261124` tree (Ninja, Release, imported libc++ off) builds in 56 s and
passes **172/172** CTest cases; the 23 focused cases pass 20 consecutive repetitions. No runtime, SDK payload, pin or option is changed.

Not re-measured: the stdio throughput medians, which remain the earlier five-run Linux record; Windows slot-table behaviour (native Windows evidence), which
Linux does not execute.

### Sign-before-publishing qualification (2026-11-25)

Closes the SDK and CLI D6 signing gate. Both GitHub `release` environments
had required reviewers and a single allowed deployment branch, `main`.
Staging and finalization each required a separate owner approval. No private
signing key was given to CI. The hosted results on Linux/x86_64 were:

| Check | CRT SDK | CLI | Result |
| --- | --- | --- | --- |
| Dry-run stage | [45416825954](https://github.com/webos21/crt/actions/runs/45416825954) | [45510380183](https://github.com/webos21/crt-cli/actions/runs/45510380183) | Verified draft, no finalization receipt |
| Dry-run finalization | [45510263220](https://github.com/webos21/crt/actions/runs/45510263220) | [45512751143](https://github.com/webos21/crt-cli/actions/runs/45512751143) | `plan` refused the missing receipt; `finalize` skipped |
| Real stage | [45514066954](https://github.com/webos21/crt/actions/runs/45514066954) | [45513708388](https://github.com/webos21/crt-cli/actions/runs/45513708388) | Independent package replay passed; attempt 1 retained the exact unsigned draft receipt |
| Real draft, no signatures | [45518140100](https://github.com/webos21/crt/actions/runs/45518140100) | [45518151962](https://github.com/webos21/crt-cli/actions/runs/45518151962) | `plan` passed, approved `finalize` refused the signature inventory, drafts stayed non-public |
| Same drafts, signed | [45521346212](https://github.com/webos21/crt/actions/runs/45521346212) | [45521362159](https://github.com/webos21/crt-cli/actions/runs/45521362159) | After offline signing and new approvals, both finalized as non-latest prereleases and passed the post-publication download check |

The [SDK release](https://github.com/webos21/crt/releases/tag/v0.0.1-preview.20261125.linux.x64.1)
was published at `2026-11-25T00:53:00Z`, release ID `457496773`, at commit
`c89ae1ac720b258e7ee0e52829f900636283cb67`. Installed SDK content SHA-256:
`d2edb36c64f8f7c6d67603763e07a83d0cb4c2858c99e7957e00dde2d54dc921`.
The native hosted SDK smoke used the signed November 16 CLI Preview. The C
and C++ projects built, tested and ran; each executed three cold commands
and reused all three on the warm build.

| SDK payload | Bytes | SHA-256 |
| --- | ---: | --- |
| `crt-v0.0.1-preview.20261125.linux.x64.1-linux-x86_64-dev.tar.xz` | 7702804 | `e455d08c31d1bf5d3cb470c4b28f09fffa228545350dc04ed099e132da85744b` |
| `crt-v0.0.1-preview.20261125.linux.x64.1-linux-x86_64-dev-toolchain.json` | 403292 | `54bb35e014c59af90c1e2b73c3f544ebc7815edc958e704e15bef097dbedd2d1` |
| `crt-v0.0.1-preview.20261125.linux.x64.1-linux-02-cxx-source.tar.xz` | 9117712 | `3496dd191b82251a7e48bd59adcc0038ce3af024a237f50b21e01fe6eb3bc141` |
| `crt-v0.0.1-preview.20261125.linux.x64.1-linux-03-gfx-simple-source.tar.xz` | 841276 | `f901aa7d26856a6b36327bd6c5891a4f4e2673aecde95584292c732cc9910130` |
| `release-manifest-dev-linux-x86_64.json` | 1753 | `6adfa744c4739f25b5c7275316913081a644b3bfc6a185dc8ac2a8f774f2cbbe` |
| `SHA256SUMS-dev-linux-x86_64` | 541 | `4faa82a4417552499b8a335e2efba6bf7c134421505658f97903061284b22867` |

Independent verification on macOS downloaded all public files into fresh
directories using unauthenticated HTTPS. It compared payload names, byte
counts and SHA-256 values to `release-stage-receipt-1`, confirmed that the
release and Git tag still match the staged identity, checked the checksum
files, and verified all six SDK and both CLI RSA-PSS signatures against the
[pinned publisher key](../security/publisher_signing.md#the-publisher-key)
(SPKI SHA-256 `59218576956e493476bc36f7385d8e01a03ff9b92946a531b013ad3937d43fa2`).
The [CLI release record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/preview_acceptance.md#linuxx86_64-sign-before-publishing-preview-2026-11-25)
owns its payload digests and native replay details.

Wrong signatures and changed or extra assets are covered by the local
`tools/test_release_signing.py` controls, not additional hosted publication
attempts. This is a Linux/x86_64 hosted release qualification, not a new
native macOS or Windows build, a two-new-artifact compatibility test, pin
promotion, or OS code signing. Manual Host Tools publication follows the
same offline key policy outside this automated finalizer.


## Raspberry Pi ARM64 native compatibility (2026-11-25)

This closes the bounded native-compatibility P1-01 handoff to CLI CI-02.
It adds a physical-device result to the retained Ubuntu 26.04/glibc 2.43
ARM64 hosted record; other distributions and devices need their own evidence.
The consumer owns the [full replay record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#raspberry-pi-arm64-native-compatibility-ci-02-2026-11-25).
CRT source baseline for this documentation handoff is `9460fc87`; no producer
source, compiler policy, SDK payload or consumer lock was changed.

| Boundary | Exercised identity |
| --- | --- |
| Device | Raspberry Pi 3 Model B Plus Rev 1.3, native aarch64, 64-bit Debian 13.7 (trixie), kernel `6.18.50+rpt-rpi-v8` |
| Host libc/loader | glibc 2.41; `/lib/ld-linux-aarch64.so.1` resolves to `/usr/lib/aarch64-linux-gnu/ld-linux-aarch64.so.1`, SHA-256 `32f8643735b7bbc6375bdae3198376ef0e130be0006150fb1524f04c3528e07a` |
| External tools | Debian Clang/LLD 19.1.7, `/usr/lib/llvm-19/bin`; explicit compiler/linker/ar paths and hashes in the consumer host receipt |
| Public SDK | `v0.0.1-preview.20261110.linux.arm64.2`, producer `e6a94ab9e69b05497b3804328971d24d6071a53d`, archive SHA-256 `5c99dc59b747cb31cb623fa057264c3a4e7d5715f960203073dc1b34f664a1c4` |
| SDK content/policy | `cd2ab657615c0fa52a1804f301a57dfa21b1067e3e5ed5a9f9a07d86ae050cc6` / `a3df2fbd6b4d14d316b691a1d2831d0692aaba133e3b168076ee0ec7cb6434d4` |
| Public CLI | `v0.1.0-preview.20261116.linux-arm64.1`, archive SHA-256 `311bc451b0c20402f6298ba469e596326bef2c5ae526333ef861edff860e77aa`; executable `4b5109e99568fcf0f80d62f5e496748aec471d31dd8ea7ddc5e6235e339b3d3b` |

Public CLI/SDK archives passed size/digest and publisher signature checks.
The package verifier passed from a fresh private home in a path containing
spaces and Hangul: acquisition, doctor/wrong-pin rejection, C/C++ creation,
cold build (3 commands each), test/run and warm reuse (0 commands) with
unchanged project locks. The CLI ELF has no `DT_NEEDED` entry and uses the
declared OS loader. No SDK or source checkout was needed for its initial
version/doctor commands.

Independent C++17 probes exercised vector/iostream and exception throw/catch
with both static and shared CRT linkage. Both passed build/test/run and warm
reuse. Static maps contain only the executable and OS loader. Shared maps
contain the selected SDK's libc, libm, libdl, libc++, libc++abi and libunwind,
and the OS loader. No host glibc, libstdc++ or libgcc_s was mapped. ELF
`DT_NEEDED`, interpreter and version audits agree with those observed maps.
The corrected runtime receipt SHA-256 is
`b0d7538a8b6f235da3e2dedbb9d4f0d0ffecd73d4f86886612d1f351d3c86417`.
An initial extra probe edited an unused `main.cxx`; it is excluded from runtime
qualification and retained separately. The corrected fresh projects assert
the actual manifest source is compiled and require the runtime output marker.

This qualifies the identified Dev SDK/CLI pair and LLVM 19 combination on this
Pi. It does not qualify 32-bit Pi OS, older glibc releases, arbitrary ARM64
systems, Full SDK/graphics/device suites, or current CRT main source. The
older SDK's pure-C shared-provider boundary remains as previously recorded;
C++ shared execution here does not adopt the later provider contract.

Raw receipts, ELF audits and scripts are retained under the consumer's
`out/ci-monitoring-review-20261125/pi-native/`; the consumer acceptance record
owns reproduction commands and its archive identities. Existing x86_64 Ubuntu
24.04/glibc 2.39 and ARM64 Ubuntu 26.04/glibc 2.43 records retain their original
identities. This is native compatibility evidence, not a new release or pin.

## Linux/x86_64 Dev SDK 0.5.0 RC1 (2026-11-26)

First native producer candidate for R05-01/R05-02. Baselines reviewed together
are CRT `dc092e494fbdc682e8240fe201218eb24d730e8e`, CRT-CLI `8942a35`
and CRT VS Code `4b77290`. The candidate compile, base and producer commit
are the clean CRT revision above. Host Ubuntu 26.04.1, kernel
`7.0.0-44-generic`, glibc 2.43 and LLVM 21.1.8.

Configure a fresh tree with `linux-host-ninja-debug`, `CMAKE_BUILD_TYPE=Release`
and `CRT_RELEASE_TAG=v0.5.0-rc.1`. Keep Skia, FFmpeg, media curl and LVGL OFF
in the ordinary stage build. The Dev profile still supplies its declared curl
and TLS dependencies. Run `crt-dev-release` and independently run
`tools/ci_sdk_release.py verify` with the exact commit, version and Linux/x86_64
target, retaining the extracted archive. The local version is a build parameter.
The published release naming and version selection remain under R05-04.

| Artifact or identity | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7,698,020 | `9ad380bb112f83094a6a6d960bfec1d5f42e73cb22b68a5cceb6ff169992ccb0` |
| Dev manifest | 1,585 | `7f8327fe562f1e3348a367be51ba4aa4f72587ef15c8562c56a1c9748ce159e5` |
| Portable toolchain policy | 403,292 | `5377434eae0aecce763e656e36ebf63cb2a6239949fa96f69a6679ebcd582f7c` |
| Extracted SDK content | | `b4372ad21cfad4bb555cc70fe525a33242143c2614a90e7fff37165c0429341d` |
| Linux `02-cxx` source archive | 9,120,608 | `a5035da5f4c1876305aa42a289e37a5c8455659766a093ad3b9714d89863dccc` |
| Linux `03-gfx-simple` source archive | 841,028 | `645d7cc18eae215cbef0d64717f94cc530a422f8a283b6cec3b612225686fdf5` |

The baseline is the [signed November 25 Dev Preview](#sign-before-publishing-qualification-2026-11-25)
from `c89ae1ac`, SDK content
`d2edb36c64f8f7c6d67603763e07a83d0cb4c2858c99e7957e00dde2d54dc921`.
Run [the ELF comparison tool](../../tools/compare_dev_sdk_elf_abi.py) with
`--baseline`, `--candidate`, `--output` and `--nm` pointing at LLVM nm.
It verifies both distributions, checks target ELF and static archive members,
and records versioned exports, undefined dynamic symbols, native dependencies,
SONAMEs, runtime paths, loader and archive/startup definition names. All 122
files and 17 aliases agree in the captured metadata. Twenty-one files have
different binary SHA-256 values. This comparison covers the recorded link
surface and load metadata. API behavior and source compatibility require
their own consumer evidence.

The release collector's installed C provider gate passes. The separately
extracted SDK passes all five C provider cases with the host loader and the
[pinned 2.39 loader](sdk_split_acceptance.md#linux-pure-c-shared-provider-correction-2026-11-20).
This is not a native Ubuntu 24.04 run. The producer-hidden Dev consumer passes
static/shared C++ HTTPS, decompression and certificate failure cases. A separate
CLI installation of the archived candidate passes eight C/C++ compile/header
checks, both executable runs, warm reuse and lock refusal checks in
`tools/test_sdk_editor_policy.py`. The SDK inventory remains stable. The first
attempt supplied release files from inside the hidden producer tree and was
refused before installation. The successful retry uses byte-identical files
copied outside the checkout. The seed is the independently verified signed
November 25 CLI Preview.

The extracted SDK and published Host Tools pass distribution and inventory
checks. The SDK declares notices and provenance for 11 dependencies. Its two
source recipes pin the actual archive hashes, and both source archives record
the clean candidate commit. The retained Host Tools archive
`v0.1.0-hosttools.20261116.linux-x86_64.1` has SHA-256
`811748496ed027339916609fceaee1a78c806d9dbdbb3aaa8b3a035095972155`
and manifest SHA-256
`9bd3ddf18176c5a875e137846edc4f7e62dc2f178e1f1afcc97533a4cc5f192a`.
Its publisher signature and release record verify, and the native replay
passes 26/26. The focused producer suites pass 98 tests with three host skips.

The source-hidden port adapter builds CLI
`8942a356704cd74f98db41d66421ed5f746de07d` against this extracted SDK and
uses the verified Host Tools above. The rebuilt standalone executable
(SHA-256 `465c83233c6e8f336a4b194bdf60f638839125eb0081b767c023772a09a61476`)
passes SDK-free version/Doctor, all 82 `port-project-test` checks and 17/17
adapter gates. Both zlib 1.3.1 variants build and pass their roundtrip tests
from the pinned source archive. The real `port build` publishes
`8bf8bf2fdc6c9b30bf950c7a90a839974573e78ce7e9a36e75c83d479f144b30` once,
reuses it on the next invocation and verifies all 16 inventory entries. After priming
with the rebuilt CLI, the warm build executes 0 and reuses 22 commands.
The source, SDK and Host Tools inventories remain stable. This run selects
the zlib project suite and explicit port commands. The remaining standalone
CLI release tests belong to R05-03.

The exact local evidence is in
`/home/syszone/GitLocal/crt-release-050-linux-x64-20261126.JmDXrd`.
The archived inputs, ABI snapshots/diff and replay results remain separate
from the Git checkout. Signatures, publication and pin adoption for the
new SDK, native Ubuntu 24.04 replay of the new combination, and the other four
host artifact comparisons remain release work. The protected SDK workflow
currently derives its tags from the fixed `0.0.1` Preview base in
`tools/ci_sdk_publish.py`. R05-04 still needs the 0.5.0 public version/tag and
asset naming decision before running that workflow for the new SDK.


## Linux/aarch64 Dev SDK 0.5.0 RC1 (2026-11-26)

First native Linux/aarch64 producer candidate for R05-01/R05-02. Reviewed baselines are CRT
`dc092e494fbdc682e8240fe201218eb24d730e8e`, CRT-CLI `8942a356704cd74f98db41d66421ed5f746de07d` and CRT VS Code
`4b77290`. The candidate compile, base and producer commit are the clean CRT revision above (`producer_working_tree_dirty: false`;
both source archives record it and `working_tree_dirty: false`). Host: Ubuntu 26.04.1 aarch64 QEMU guest, glibc 2.43, LLVM 21.1.8.
The only later product-tree change on `main` is the ELF comparison tool of the x86_64 record, so the commit stays valid.

The candidate was built from a fresh Release tree with `CRT_RELEASE_TAG=v0.5.0-rc.1` and Skia, FFmpeg, media curl and LVGL OFF,
as for the Linux/x86_64 RC1 above. `ci_sdk_release.py verify` run independently with the full commit, the version and the
Linux/aarch64 target reports `ok` with no problems. The local version is a build parameter, not a release name; R05-04 still owns it.

| Artifact or identity | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7,638,112 | `3602059866a055df42008c0bbdac95cf3d82bcb878bbe08b04c203e6c34d3855` |
| Dev manifest | 1,590 | `af2fb9d91b7ceec4746f784f4bae187a930ae275f302d0b819a13fd985d1ac94` |
| Portable toolchain policy | 403,329 | `876d2639533164252951079db0c492e7582148ebf5abe7ed023398aadc813464` |
| Extracted SDK content | | `bb013e9de95fece2a4b36a7994c25fb40338d99a1f1417e55fcd2cb974a01ae9` |
| Linux `02-cxx` source archive | 9,120,608 | `a5035da5f4c1876305aa42a289e37a5c8455659766a093ad3b9714d89863dccc` |
| Linux `03-gfx-simple` source archive | 841,028 | `645d7cc18eae215cbef0d64717f94cc530a422f8a283b6cec3b612225686fdf5` |

The two Linux source archives are byte-identical to the x86_64 RC1's. The SDK has 2,796 entries (2,601 files, 17 symlinks) and declares
notices and provenance for the same 11 dependencies.

**ABI baseline.** The only published Linux/aarch64 Dev SDK is the signed Preview `v0.0.1-preview.20261110.linux.arm64.2` (content
`cd2ab657615c0fa52a1804f301a57dfa21b1067e3e5ed5a9f9a07d86ae050cc6`, source `e6a94ab`); its archive signature verifies with the published
publisher key (fingerprint `59218576...3fa2`, RSA-PSS command of the [signing record](../security/publisher_signing.md)). That Preview predates
the Dev profile's current capability records, so `verify_dist.py --profile dev` rejects it. [The ELF comparison tool](../../tools/compare_dev_sdk_elf_abi.py)
therefore gained `--baseline-predates-profile`, which skips the profile check of the **baseline only**, still verifies the candidate and records the
skip in `verification.json`. The comparison covers **122 images and archives on each side: none added or removed, no changed metadata (versioned
exports, undefined dynamic symbols, dependencies, SONAMEs, runtime paths, loader), no changed alias, and 103 files with different bytes**. The byte
differences are the code changes since 2026-11-10 (the baseline is much older than the x86_64 one, which had 21). This is the recorded link and load
surface; behavior and source compatibility need the consumer evidence below.

**Producer.** Core CTest passes **147/147**; the imported-libc++ runtime, string-ABI, iostream and EH-register smokes pass static and shared, and the shared-loader
regression (calloc, TLS descriptors, thread-local destruction, a cross-DSO exception) passes. The release collector's installed C provider gate passes all five
cases with the host 2.43 loader; **no pinned glibc 2.39 aarch64 loader was run** (the x86_64 record has one). The producer-hidden Dev consumer passes static and
shared C++ HTTPS, decompression and certificate-failure cases. The release-tool tests pass (109, three host skips).

**Editor policy replay.** `tools/test_sdk_editor_policy.py`, now native on aarch64 as well as x86_64 (its target was fixed to x86_64), installs the archived candidate with
the signed November 16 CLI Preview and passes **8 native C/C++ compile commands** over 20 steps: installation, `new`, refusal of an unsupported mode, `configure`, a cold build,
header checks for application (static and shared), archive and module outputs in C and C++, both executable runs, a warm build and the stale-contract lock refusal. The
installed SDK inventory is unchanged. The seed CLI (SHA-256 `4b5109e99568fcf0f80d62f5e496748aec471d31dd8ea7ddc5e6235e339b3d3b`) is the verified, signed Preview.

**Host Tools.** The published Preview `v0.1.0-hosttools.20261116.linux-aarch64.1` is reused (archive SHA-256
`7a4c26ada280e8a877d05d3adab9c76df2b6dc181a96cac42e8977030019c75f`, manifest SHA-256 `2ea7bff56cd784dd2dd5b6d5a858b59bf41a1585bf3f77e8b09e79c8b4b7b3c2`); its signature verifies with
the same key and its native replay passes **26/26**, including the CLI's fail-closed controls (changed alias, extra or missing file, escaping symlink, lost execute bit, wrong pin, unknown
promotion, wrong host). The CLI built from this SDK (below) runs the zlib D3 path against the extracted candidate and this bundle: pinned zlib 1.3.1 archive (SHA-256
`9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23`), all five port suites, one actual `port` publication reused by the next call and re-verified, no host shell or
interpreter executed, and unchanged SDK, Host Tools and source inventories: **25/25**.

**CLI built from the candidate.** The CRT-CLI contract replay builds the current CLI from the extracted SDK alone: cold **22 executed / 0 reused**, warm **0 / 22**, no
`DT_NEEDED`, interpreter `/lib/ld-linux-aarch64.so.1`, 36 distinct executed paths, SDK inventory unchanged, SDK-hidden help/version/doctor. All 11 suites exit 0: native **981**,
archive **221**, SDK-store **114**, port-recipe **147**, store-lock **9**, editor **389** checks and the port build, store, oracle, command and project suites. Executable SHA-256
`85e1cfdb1bdf8813ef9337b24dfcbad677c4ba762650c7e0ead3bab50c1c3e46` (24,540,544 bytes). A local package of it (`crt-cli-local-linux-aarch64-20261126.tar.xz`, 5,321,280 bytes,
SHA-256 `10ab8c8e9be6112db9e95aad09c11546bafe48c04e545948c9bf1d9938a6c994`; 30 files, manifest SHA-256 `ec56f0804e7121528cc6e0cc6a079126507b12a090f62e66be52cd8e0eb93416`)
extracts to a single executable with its notices, reports `0.1.0-dev`, runs doctor with no SDK, build or store root visible and imports no dynamic library. With that CLI, the HTTPS fetch
and signature replay passes **32** cases (including every negative publisher-key and signature case), and the packaged executable's explicit `sdk acquire` of the signed baseline Preview takes four downloads, each through one verified redirect to `release-assets.githubusercontent.com`, and reports `publisher_authentication: signature_verified`.
The CLI version is still the development value; its 0.5.0 identity is the CLI queue's R05-04.

**VS Code extension.** Node 24.22.3 for arm64 (SHA-256 matches the published `SHASUMS256.txt`) is kept in the evidence tree, not installed. The extension's typecheck and its three
protocol tests pass. **Linux/aarch64 is not one of the extension's advertised editor hosts** (Linux/x86_64, macOS/arm64, Windows/x64); no VS Code, clangd or VSIX replay was run here, so
nothing is claimed for an arm64 editor.

Raw evidence stays outside the checkout in `crt-release-050-linux-arm64-20261126/` and `crt/out/release-050-linux-arm64-20261126/` (build, tests, `abi-repo-tool/`, `editor-policy/`, `d3/`,
`cli-contract/`, the package and the signed inputs); nothing there is a release input. **Not done:** signatures and publication of the new SDK, adoption of its exact pin by the CLI,
a native Ubuntu 24.04 (glibc 2.39) aarch64 run, a 0.5.0 version/tag/asset-name decision (R05-04; `tools/ci_sdk_publish.py` still derives tags from the fixed `0.0.1` Preview base), and the
macOS and Windows candidates.


## macOS/arm64 Dev SDK 0.5.0 RC1 (2026-11-26)

First native macOS/arm64 producer candidate for R05-01/R05-02. The candidate commit is the clean CRT
`dc092e494fbdc682e8240fe201218eb24d730e8e` used for both Linux RC1s; later changes on `main` up to `8689b4c8` are tools and documentation only.
The CLI is `8942a356704cd74f98db41d66421ed5f746de07d` (only its TODO differs at `2644716`). Host: macOS 27.2.1 (26B131), arm64, Xcode 27.2,
Apple clang 21.0.0 with Xcode `ld-27106.1`, CMake 4.5.1, Python 3.15.2.

A fresh detached worktree and Release tree were configured from preset `macos-host-ninja-debug` with `CRT_TARGET_OS=macos`, `CRT_TARGET_ARCH=aarch64`,
`CRT_USE_IMPORTED_LIBCXX=ON`, `CRT_RELEASE_TAG=v0.5.0-rc.1` and Skia, FFmpeg, media curl and LVGL OFF. Building
`crt-development-sdk-test crt-c-test crt-cxx-test crt-dev-release crt-host-tools-test` exits zero: core CTest **146/146**, the imported-libc++
runtime, string-ABI, iostream and EH-register smokes static and shared, and the Dev static/shared HTTPS+inflate consumer with its trust
negatives. `ci_sdk_release.py verify` run independently with the full commit, version and macOS/aarch64 target reports `OK`. The version is a
build parameter, not a release name; R05-04 still owns it.

| Artifact or identity | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 6,141,304 | `f360105afa1477411dfcffa3eab938a23385fd59e04831c3bc43acef5a4a278d` |
| Dev manifest | 1,588 | `589a8559d0b09a483df46ff655cc271beea95117c92bfe21bf3c829153f598fc` |
| Portable toolchain policy | 403,193 | `b854b821d3a427ab65ba70091c439ae0681076a9792b5bc7e01231a963847173` |
| Extracted SDK content | | `6f64de079bdce8fc785834375711409de5dacbc7b5b7d9d99f9117ac3d57fb0f` |
| macOS `02-cxx` source archive | 9,015,048 | `0a716b472578fa401d5d40324e0f3f3bd6b1cd56243100329b5e00424735b576` |
| macOS `03-gfx-simple` source archive | 135,992 | `96610f5b0b8e598936d0fe7fa31964af67d61a5144159cf40ebce2a8952883a6` |

The SDK has 2,786 entries (2,598 files, 178 directories, 10 symlinks).

**ABI baseline.** The baseline is the published Preview `v0.0.1-preview.20261110.macos.1` (content
`e3dc7fb1810a3f78ab8ef33882225ccb562d21f6f5977a2037ab92819326bac8`, source `445f127d`). Its retained public bytes match the frozen pins, and
the later detached signature (fetched from that release, SHA-256 `58f8749aeb71e4382de7aa4c3aeecac62f78936c2668ace19940b472b2a4f6e1`) verifies with
the publisher key (fingerprint `59218576...3fa2`). The ELF tool cannot read Mach-O, so
[the Mach-O comparison tool](../../tools/compare_dev_sdk_macho_abi.py) captures exports (with weakness), undefined symbols with their
two-level-namespace provider, dylib dependencies, install names, RPATHs, build and dylib versions, and static archive and startup-object
definitions, and reuses the ELF tool's comparison. As on Linux/aarch64 the old baseline predates the current Dev profile
(`--baseline-predates-profile`, recorded in `verification.json`; the candidate is verified).

The comparison covers **118 images and archives on each side: none added or removed, 10 unchanged aliases and 105 files with different
bytes**. The only metadata change is `_memchr` added to the exports of the `awk` executable (the same file at `bin/`, `system/bin/` and
`usr/bin/`). No library export, import or dependency changed. Mach-O carries no export sizes, so data-object widths are not compared; this
is the link and load surface, not behavior. `comparison.json` SHA-256 `a5b6f31bb77aff697500d07c23268290ac777b3a87077c5f718bf670532eda9c`.

**Deployment target (support-scope item).** All 104 executables, dylibs and the startup object of the candidate declare
`LC_BUILD_VERSION minos 27.2`; the published baseline does the same. No deployment target is set, so the build host's version is recorded.
This is a declaration, not a measured minimum: nothing older than 27.2 was exercised with the candidate. An earlier
[hosted CLI replay](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#hosted-qualification-on-the-pr-branch)
on macOS 15.8.2 consumed the published Preview, which carries the same declaration, and passed 26/26 gates with static and shared zlib
consumers, so the declared value alone does not show that older hosts fail. It does not establish a supported minimum either. 0.5.0 must set
the deployment target deliberately before the final candidate and qualify that version on a matching host. The
[macOS 15.0 deployment target](#macos-150-deployment-target-2026-11-26) below does so.

**External consumers (D5-01, D6-01).** `tools/test_dev_sdk_external.py` passes under Seatbelt with the CRT checkout, the producer worktree and
the original extracted SDK unreadable: relocated static and shared C++ HTTPS+inflate and the trust negatives, SDK payload unchanged
(`result.json` `fa75b6eed4c49bdfad2330f9bef4d478334214a9f7005cbcac0da2fd842e4d7c`). The CLI-owned C provider replay
(`replay_c_shared_macos.py` with `libc/tests/sdk_c_provider_images_test.c` and `sdk_c_provider_dso.c`) passes **76/76** gates (`5e1001798ea57d79ba32aae98373227460460f64e055a1d206df58f8e8749d29`).
The SDK declares 11 redistributed dependencies; all 38 notice and provenance references exist in the extracted tree. The only external
prerequisite is `libSystem.B.dylib`, not bundled. The two stage recipes pin the actual source-archive hashes, and both archives record the
clean candidate commit.

**Editor compile policy.** `tools/test_sdk_editor_policy.py` now also runs natively on macOS (Seatbelt: no network, writes only to the evidence
directory, hidden trees, read-only installed SDK; explicit Xcode tools). With the signed `v0.1.0-preview.20261117.macos-arm64.1` CLI Preview
(archive signature verified; executable `afcdf9b6a368e0c9c2efbfc9f2d8ac18945c310c361c627ac6e0c0d3e0df0073`) it installs the candidate and passes
**8 native C/C++ compile commands** over four modes, the unsupported-mode and stale-contract refusals, both runs and a zero-compile warm
build (`16af6490b965dc4dcd0d71d272dc2819e9aa3101974e3dac9ed3d0253e7acdee`).

**CLI built from the candidate.** `replay_cli_contract_macos.py` builds the CLI from the extracted SDK alone: cold **22 executed / 0 reused**,
warm **0 / 22**; the bootstrap loop differs only in `LC_UUID` and `__LINKEDIT`; native **1016**, archive **221**, SDK-store **114**, recipe **147**,
store-lock **9** and editor **417** checks pass (the port suites report skipped there and run below); only `libSystem` is imported.
Executable SHA-256 `4e4b0ac317de4e9d4bd64e0017697493049fafd7562fa092a33b3ea0d9306a24` (4,523,752 bytes); result
`22faebafe082a0ee2b3e622f8939b49cb2819420f181d1c1a102b5217ba29fa1`.

**Host Tools and zlib D3 (D6-02).** The published `v0.1.0-hosttools.20261119.macos-aarch64.1` is reused (archive
`90c7585a92fc020e05ea69e7bcd752a4df67f060706c87f81822cb11b0c676a1`, manifest `27fac5efbb6f846041b471d8b0be8e8004608ef5839ce4a2ef23c62aae8e07b8`);
its signature verifies and its native replay passes **18/18**. `replay_port_macos.py` with the candidate SDK, this bundle, the candidate
CLI as seed and pinned zlib 1.3.1 (`9a93b2b7...df23`) passes **28/28** gates: the six port suites (447 checks: recipe 147, build 40, store 105,
project 81, command 33, oracle 41; none skipped), one actual publication reused by the next call and re-verified, a warm build of 0
executed / 22 reused and unchanged SDK, Host Tools and source inventories. As in earlier macOS D3 runs the differential oracle alone may
use the labeled host Python, shell, make and coreutils; loopback networking is enabled only for the HTTPS cases
(`a0115e4539f4a55aba7a334040ba132584ea1925ac1a796d28b9c9102564b98a`).

**Standalone CLI package (CLI D6-02/D6-03).** A local package (`crt-cli-local-macos-aarch64-20261126.tar.xz`, 1,272,304 bytes, SHA-256
`3b0555e093d1b5b194967492e04ae3e5976ae6cdabbe8fcb3dd936db95ed44d5`; 30 files, manifest `3fc8c8d205b129c2b80742a3aeb92247349c4650849448ba417bd97bfbc6abca`)
packs deterministically and extracts to the byte-identical executable (no `LC_RPATH`, ad-hoc linker signature only). With the checkouts,
the SDK trees, `~/.crt`, Xcode and the Command Line Tools unreadable, an empty `PATH` and no network, `--version`, self Doctor and pinned
resource Doctor (`pinned-file-match`) pass, a wrong pin is refused, and first build and project Doctor without tools name the missing
`--cc`/`--cxx`/`--linker`/`--ar` inputs. The same executable consumes the local handoff in `replay_preview_public_macos.py`: **54/54** with the
project-pin cases (`84f3a944ac0cc51a87dd46a83004901c469abeea09e57fc4ad6b98bdee3b0231`). The CLI version is still the development value.

**VS Code (V1-01, macOS part).** The extension `cadea6e` passes **54/54** checks in a VS Code 1.148.0 Extension Development Host with the
candidate CLI and SDK, clangd extension 0.6.0 and Apple clangd 21 without `--query-driver`: Restricted Mode and trust, build consent, C and
C++ Build/Test/Run/Doctor, Problems, the compilation database and clangd completion, definitions, headers and diagnostics. It used the
source checkout, not a VSIX. The [extension record](https://github.com/webos21/crt-vscode/blob/fd9eb308f70f6ef9a01857e0dc3a37279b7194ff/HISTORY.md#L219-L281)
owns the method, excluded attempts and limits. Before it, Node typecheck and the three protocol tests passed.

**Retained failures (test inputs and drivers, not product).** Contract replay r1: the Seatbelt execution allow list lacked the newer editor
suite's fixture directory. Editor policy r1/r2: the fixture accepted only the Linux target macro, and Apple clang lists the `-isysroot`
`SDKSettings.json` in its header trace (now excluded by that exact path; any OS SDK header still fails). Handoff consumer r1: a stale gate
expected an empty `.locks`, while the CLI keeps its per-content lock file by design. C provider r1: the Linux `/proc/self/maps` fixture was
selected by mistake instead of the macOS image-enumeration fixture. The ABI comparison's first run was refused by the baseline's old
profile. The changed Linux paths of the editor policy tool were not rerun on Linux.

Release-tool tests: 13 modules, 164 tests pass with 3 host skips. Raw evidence stays outside the checkouts in
`crt-release-050-macos-arm64-20261126/`; nothing there is a release input. **Not done:** signatures and publication of the new SDK and
CLI, acquisition of a signed candidate, adoption of its pin, any HTTPS fetch/redirect or real `sdk acquire` replay with the candidate CLI,
CLI D6-01 failure/cancel recovery cases, the deployment-target decision, a 0.5.0 version/tag/asset-name decision (R05-04), the VSIX
packaging and clean-profile install replay, and the Windows candidates.


## macOS 15.0 deployment target (2026-11-26)

The owner chose the oldest macOS used by the project's GitHub CI as the supported minimum: `macos-15` (CRT-CLI CI and release, CRT Host
Tools). CRT's own CI and SDK workflows build on `macos-latest` (macOS 26.7.2 on this date). CMake now defaults
`CMAKE_OSX_DEPLOYMENT_TARGET` to 15.0 and `crt-cc`/`crt-c++` pass `-mmacos-version-min=15.0` ahead of the caller's arguments, so ports,
libc++, the exported CLI policy and user programs carry it. The release collector refuses a macOS SDK unless every image declares exactly
15.0, no archive member declares a newer version and every exported compile and link command names the flag
(`tools/test_macos_deployment_target.py`). The `sdk-release` verify job and a new `macos-minimum` job of SDK integration run the
downloaded assets on `macos-15`.

**Local producer replay** on macOS 27.2.1 / Xcode 27.2 from clean `ce1808cdbd3083b72935ca99041a84332fd87957` as `v0.5.0-rc.2`
(manifest `d87793e72f3e534a44dcafb1134ed9fd640849598e8912287c533d3cdea40903`, content
`9e35624a8bf568e86b076efba23d60b63057d1ac0fd6561972e4e4131ffb507b`, archive `268cb416bdb7a5af94456c026b683b43a729b1c87d37f1a9eda58868f8029988`,
policy `09947bb265313efc3d5fbd932a5185081bc1f74c559bb2bc28175d3dd9fbd751`): CTest 146/146, no "built for newer macOS" linker warning, the new gate
and the independent asset verifier pass. A separate `otool` pass finds 104 images at 15.0; the arm64 members of the 13 CRT-built archives
declare 15.0 and Apple's copied `libclang_rt.builtins.a` declares 11.0 and 14.0. Against RC1 the Mach-O comparison changes **only
`minimum_os` on the 104 images**: no export, import, dependency, install name or alias differs. The source-hidden external consumer, the
editor compile policy (8 commands), the CLI handoff replay (54/54) and the C provider replay (76/76) pass with the RC1 CLI binary, and the
17 programs and libraries those CLI builds produced declare 15.0.

**Not established by this local replay:** execution on macOS 15 (the host is 27.2; see the hosted execution below). Zlib D3, the CLI contract replay,
Host Tools and the VS Code replay were run with RC1 and not repeated with RC2. RC2 supersedes RC1 as the macOS candidate input; the final
candidate needs the affected replays on its exact bytes.

### Hosted macOS 15 execution (2026-11-26)

[SDK integration run 45764867921](https://github.com/webos21/crt/actions/runs/45764867921), dispatched on the change branch at
`8f266ec85910f92aece048341bde3555637d9cab` (merged by `6bf8dc83`), succeeds in all seven jobs. `sdk (macos-aarch64)` builds the SDK on macOS
26.7.2 (25G332), Xcode 26.6, Apple clang 21.0.0, so it passes the new release gate; its log has no "built for newer macOS" warning.
`macOS minimum (macos-15)` then takes those downloaded bytes to macOS **15.8.2 (24H232)**, image `macos-15-arm64`, Xcode 16.4, Apple
clang 17.0.0:

- `ci_sdk_release.py verify` reports `OK` with no problems for `v0.0.1-ci.45764867921`: manifest
  `790016417510fa5fd3c1b4a58c94275dcdd906306dd54e296ed5d7299002d4e0` (1,658 bytes), content
  `b0e10c66d3e3d659db9352c31ffa0210a3b12c14839371a360e5934ff8af2890`, archive
  `6d7d1e63650aa130f9b71e27e4d679ecc683df881fd5d1fb2d14db9181212678`, policy
  `26883af957cd40b84f3cb178d77ac000eb5052711a9eef9640fd76c15bc09f7a`.
- `test_dev_sdk_external.py` passes: the relocated static and shared C++ HTTPS+inflate consumers run with the trust negatives while the
  producer checkout and original SDK are hidden. They are compiled by Apple clang 17 against this SDK.
- The pinned, signature-checked public CLI Preview `v0.1.0-preview.20261117.macos-arm64.1` installs the SDK, then builds (cold and
  warm), tests and runs a C and a C++ project.

Artifacts `15091847228` (SDK) and `15092004756` (receipts) expire after 14 days; the receipts and both job logs are also kept outside
the checkouts in `crt-release-050-macos-arm64-20261126/min15/hosted-45764867921/` (`sdk-verification.json`
`c74ce982c2dc9d306437cf915e4ced1552f54067cae9d4627a9101f0068e726e`, external `result.json`
`22bdd070b8d6e668398ac5f97262e41420bf6665aaf90cc2bc1186dad9746f94`, CLI smoke
`4b35c6259e426c70a7184ab3144feaae5fe6df492279496b57acb68c0fb05485`).

This closes the deployment-target item: 15.0 is set, enforced and executed on a matching host. These are CI bytes, not the local RC2
bytes or a release. Not run on macOS 15: an SDK build, core CTest, the C provider, editor compile policy, D3, CLI contract, Host
Tools and VS Code replays. The final candidate still needs its affected replays on its exact bytes, and the release notes state macOS
15.0 as the minimum.

## Windows/x64 Dev SDK 0.5.0 RC1 (2026-11-26)

First native Windows/x64 producer candidate for R05-01/R05-02. Reviewed baselines are CRT `8689b4c8df3f7bac38c33454a9a31c49aa591b54`, CRT-CLI `26447162c9f692128e24b4c01e148e7bdf4c5481` and CRT VS Code `cadea6e`.
The candidate compile, base and producer commit are the clean CRT revision (`producer_working_tree_dirty: false`). Host: Windows 11 Pro 10.0.26100 x64 (physical), LLVM 22.1.8, Windows SDK `10.0.28000.0`, Python 3.11.9.

The candidate was built in a detached clean worktree from a fresh Release tree (`windows-host-ninja-debug`, `CMAKE_BUILD_TYPE=Release`, `CRT_RELEASE_TAG=v0.5.0-rc.1`, imported libc++ ON, Skia, FFmpeg, media curl and LVGL OFF), reusing
only the verified-on-use download caches and pinned LLVM clones (29 minutes). Core CTest passes **170/170**; the installed C provider gate passes 4/4 (project DLL, static, shared, shared + project DLL). `ci_sdk_release.py verify` run independently with the full commit,
version, Windows/x86_64 target and `--forbid C:\Users\Lee` reports `OK`. The local version is a build parameter, not a release name; R05-04 still owns it.

| Artifact or identity | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive (`.zip`) | 73,155,157 | `f1e78b7d53548c6bc9f63bedcd5e0001c8461683ebf72d58670c18c4f51892aa` |
| Dev manifest | 1,646 | `cbe5630d858e15d199754e1829ab81ecf0187d1718d0144508da7b0400f03cdd` |
| Portable toolchain policy | 440,622 | `d7da0eabdfd8c6a38bd9d80baea6f64c8cec0e7d86c4f02613ada4c264e68a64` |
| Extracted SDK content | | `07e901ab0439d324702b298b51ff2946a3c4557976a3fc2121af367d30332831` |
| Windows `02-cxx` source archive | 9,131,600 | `e18df7dd3dc4262ee9edab394645bcbed3ee893ac01411fe1036e65c75a484ff` |
| Windows `03-gfx-simple` source archive | 135,532 | `9ed94f7714151ab33052cd39dad8e418ac5b2d0352058dbe8d514fe305f2aeb6` |

The extracted SDK declares notices and provenance for the same 11 dependencies as the Linux candidates; none is missing and `verify_dist.py --profile dev` passes.

**ABI baseline (R05-01).** New [PE comparison tool](../../tools/compare_dev_sdk_pe_abi.py), the Windows counterpart of the ELF tool (it reuses its static-symbol capture and diff; named and ordinal exports, normal and delay-load imports as (DLL, symbol) pairs, COFF machine checks of every image, object and archive member; four parser tests).
The baseline is the published `v0.0.1-preview.20261110.windows.1` SDK: its signed archive (SHA-256 `c71bb91e9f2c623d44e8154c7798a446b850781bdc1cf515eb9675dc04137be1`) verifies with the repository publisher key (RSA-PSS command of the [signing record](../security/publisher_signing.md)); content `5bb55372ec10e3cfa24c84de981a7130f56aeb57ef0d43d5da22a65036dec7ef`.
It predates the current Dev profile (missing capability records, non-empty consumer compile options, no persona shims), so `--baseline-predates-profile` skips the **baseline** profile check only and records it; the candidate is verified. Result: **255 images and archives on both sides, none added or removed, no changed alias, 204 files with different bytes, and
only two changed metadata entries**: `lib/libc++.a` and `lib/c++.lib` each **add** six static definitions (the wide-path `filebuf`/`ifstream`/`ofstream` `open` overloads, `__make_mdwstring` and the path-narrowing helpers of the PAL-05 fix). **No export, import, DLL dependency or static name is removed.** The candidate has 5,793 named PE exports and 20,714 import pairs over `kernel32`, `api-ms-win-core-synch-l1-2-0` and the SDK's own DLLs.
This covers the recorded link surface; behavior and source compatibility need the consumer evidence below.

**Consumers (R05-02, D5-01).** Producer-hidden Dev consumer (`test_dev_sdk_external.py`, restricted token, producer worktree hidden): relocated static and shared C++ HTTPS, decompression and certificate-failure cases pass. The first run was a harness input error (`CRT_WINDOWS_SDK_LIBPATH` unset) and is retained.
With the CLI built from this SDK (below): the C static/shared driver passes **36/36** (the loaded `libc.dll` equals the installed SDK's; static-runtime executable depending on a shared library refused), and the external C++17 persona consumer passes **22/22**, now writing through `std::ofstream(path)` directly, so the 2026-11-23 finding is closed on these bytes.

**Editor compile-policy replay.** `tools/test_sdk_editor_policy.py` now also runs natively on Windows: it installs the candidate from files outside the producer trees, then checks installation, `new`, refusal of an unsupported mode, `configure`, a cold build, the **8** C/C++ compile commands against the SDK contract with a header trace per command, both executable runs, a warm build with nothing executed, and the stale-contract lock refusal with an unchanged SDK inventory.
The Windows run uses a cleared environment, a private HOME and explicit LLVM tools; unlike the Linux bubblewrap run it **does not hide the producer trees or deny the network** (the producer-hidden evidence is the consumer replay above), and the result file says so. The fixture was Linux-only: it required `CRT_TARGET_OS_LINUX` and a `char` `path::value_type` (first Windows attempt retained); it now requires exactly one native target and the platform's path persona. The Linux command, sandbox and checks are unchanged but were not rerun on Linux here.
This ran before the macOS path reached `main`. The two paths are now one tool and the fixture requires exactly one of the three native targets; the merged
tool passes the same Windows inputs again with 8 compile commands (`s14/editor-merged/result.json` SHA-256
`19268855b9ae5d1a1c79f1e9a77e71f9e1b74243bb63cd23e894b48a58f846d6`). Neither the Linux nor the macOS path of the merged tool was run.

**CLI built from the candidate.** The CLI contract replay builds CLI `2644716` from the extracted SDK alone under the restricted token (753 recorded processes): cold **22 executed / 0 reused**, warm **0 / 22**, 11 suites exit 0 (`native-test`, `archive-test`, `sdk-store-test`, `store-lock-test`, `editor-test` and six input-gated `port-*` suites, whose substantive run is the D3 line below), only `kernel32.dll` and `api-ms-win-core-synch-l1-2-0.dll` imported and an unchanged SDK inventory.
Executable SHA-256 `95b6f99a355709d7d62f65575afdc59f106b4e782b5df235a5cded0008683d18` (48,401,408 bytes). `--version` is still the development `0.1.0-dev`; the 0.5.0 identity is the CLI queue's R05-04.
A local package of it (`crt-cli-local-windows-x86_64-rc1.tar.xz`, 5,732,712 bytes, SHA-256 `6e2afe192cac3cbdcbfafc8dd4655467efd0bfb2174ec184f554b43d09fd639d`; 30 files, manifest `f98cd6b0c421a0691ab91188359f9769655eef6b994244a7bd06b757196120c0`) passes `package_cli_archive.py verify` and `replay_cli_package_windows.py` **12/12** from the extracted directory with the producer, CLI and SDK trees unreadable: `--version`, help, self Doctor before SDK setup, doctor with the pinned resources, and refusal of a wrong pin, a changed notice and an extra file.

**Host Tools and D3 (D6-02).** The retained signed `v0.1.0-hosttools.20261119.windows-x86_64.1` (archive `bd65a2b8d1a5b7865110233bb47a1d13ea56724ad76593333cc349bb0980a210`, manifest `cd6cb75e91b8f9202cda82876de9898e19fb4aeb01be981ebcfde9eabb7b7e00`) is reused: its signature verifies with the same publisher key, `create_host_tools_release.py verify` passes and the native replay passes **18/18**.
With that bundle, this CLI and the candidate, `replay_port_windows.py` passes all six port suites (recipe **147**, build **36**, store **97**, project **83**, command **33**, oracle **21** checks) and one real `port build zlib` from the pinned archive (`9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23`), published as `351c404ad9458e645ec54e877c7e3fd7c1927009452c99636f3f050588d8019e`, with 0 undeclared process images in 5,823 recorded and unchanged SDK, Host Tools and source inventories; the SDK-hidden help/version/doctor/imports checks pass. This adapter publishes once; the cached-reuse check of the Linux records was not repeated.

**Not claimed.** Signature or publication of the candidate, so the CLI has not acquired a signed candidate; CLI pin adoption; version, tag and asset-name decision (R05-04; `tools/ci_sdk_publish.py` still derives tags from the fixed `0.0.1` base); Windows/arm64; a VSIX or clean installed editor profile (the source-checkout VS Code replay of this combination is the
[extension record](https://github.com/webos21/crt-vscode/blob/fd9eb308f70f6ef9a01857e0dc3a37279b7194ff/HISTORY.md#L195-L218)); Windows network or file-system denial beyond the restricted token; a hosted CI run of this candidate.
On this host four `tools.test_ci_sdk_release` fixtures fail identically on the clean candidate commit (a symlink fixture is reported as escaping the extracted SDK); the real candidate verification above passes, and the fixtures were not changed. Evidence (outside the repositories): `C:\Users\Lee\s14\` (`c/out/r050`, `rel`, `abi`, `ext2`, `editor2`, `contract`, `cshared-out`, `cpp17-out`, `ht-replay`, `d3`, `pkg-replay`).

## Windows/arm64 Dev SDK 0.5.0 RC1 (2026-11-26)

Native Release build on physical Windows arm64 (build 26300), LLVM 22.1.8 and
Windows SDK `10.0.28000.0`. Producer, base and compile provenance name clean
CRT `e1e379c00d298661c2a0feaaf9149053fe23afc4`. Reviewed CLI and VS Code
baselines are `4e4c96c80d0ab42d243ba7255857d56a65a32f14` and
`b272297471f700dec4a54ca990dbf363c43ad756`. The build uses
`windows-host-ninja-debug` with `CMAKE_BUILD_TYPE=Release`, imported libc++
enabled and Skia, FFmpeg, media curl and LVGL disabled.

| Artifact or identity | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive (`.zip`) | 69,781,079 | `768cfa084577192f22c8e260c5e014a5991fa5f09e96c2d09b6d937a6892c2f8` |
| Dev manifest | 1,651 | `927109dc1f44bb006e7a428d50cdc78879428274816ccbb554967319a07fa8d8` |
| Portable toolchain policy | 441,429 | `9b1919de43b987306186584758dcfe29480945e4f3bc23984d1743f429fdee67` |
| Extracted SDK content | | `7ed3afd11b02de097e524d1bb7ac60dacfca2d160bf30ccb90894707ac208b31` |
| Windows `02-cxx` source archive | 9,125,896 | `13e3a8857a372b7a5830c7c95389e947cdfc141a8905cf1224b235de56797b37` |
| Windows `03-gfx-simple` source archive | 135,884 | `4893ba911824c4ff6ff3b4d927fb6c9bba71c4fed2504900c29af77ed93d002b` |

`ci_sdk_release.py verify` passes on the local assets with the full producer
commit, `v0.5.0-rc.1`, Windows/aarch64 and `--forbid C:/Users/cmjo`. The ZIP
contains 2,738 files, 181 directories and zero symlinks. `verify_dist.py`
passes for the dev profile. Core CTest reports 169 passed, zero failed and
one skipped (`fork_heap_snapshot`). The focused run passes 10/10, including
concurrent file I/O, UTF-8 paths, owned-spawn groups, spawned environment and
stdio. The installed C provider gate passes 4/4 (project DLL, static,
shared, shared with project DLL). The in-tree installed C++ consumer passes
static and shared decompression, pinned HTTPS and wrong, missing and malformed
CA cases.

The first collector run stopped at portable policy export because its
environment lacked `CRT_WINDOWS_SDK_LIBPATH`. Calling the collector directly
with the ARM64 import-library directory reused the completed build. The first
retry through Ninja stopped on existing stage source outputs. Both failed
logs are retained alongside the successful collector and verifier logs.

**Signed inputs.** The `v0.0.1-preview.20261118.windows.arm64.1` publisher
signature verifies against the repository key (Dev archive SHA-256
`d3cd0a6491ffc1ef1c540092c41fcc06f2178de985f73889177ccbc8f7a070b6`, content
`3b251637845621ba28d6ba1d9c2f6a5e097f6b328f57054f7e7cb5c5eb52621f`).
The retained public Host Tools `v0.1.0-hosttools.20261119.windows-aarch64.1`
reverify with RSA-PSS and `create_host_tools_release.py verify` (archive
`c74ad50ea5f5008d515e1aac3581fa5d73d7acba276ae990a9d3df84599706ee`, manifest
`6f7225ac4ffafe4c5651bf025b47d7b58df0939c520dbf40b7a029aa2892b6f1`). The
native replay passes 18/18 in a relocated path with spaces and Hangul.

**PE ABI (R05-01).** `compare_dev_sdk_pe_abi.py` compares 255 images and
archives on each side. `--baseline-predates-profile` applies only to the
published Preview. 204 binaries differ in bytes. The only link metadata
changes are six added static definitions in both `lib/libc++.a` and
`lib/c++.lib`, for the PAL-05 wide-path streams and conversion helpers. No
image, alias, export, import, DLL dependency or static definition is removed.
The PE comparator's four parser tests pass.

**External Dev consumer (R05-02).** `test_dev_sdk_external.py` relocates the
candidate, verifies the installed profile and checks access under a restricted
token. The probe confirms that the original SDK and both producer and CLI
checkouts are unreadable. Static and shared HTTPS, decompression and trust
negatives pass from the relocated copy.

**CLI self-build and consumer inputs (R05-03).** The Windows replay builds
CLI `4e4c96c` from the extracted candidate using the restricted token and a
cleared `PATH`. The `build-visibility` probe passes. The self-built CLI
executes 22 commands on the cold replay and reuses all 22 on the warm replay.
All 11 aggregate suites exit 0 (739 recorded processes and an unchanged SDK
inventory). With the SDK, provider and source hidden, help, version and
bootstrap Doctor pass. The port suites that require external inputs get
their substantive coverage in the D3 run with those inputs supplied.
The standalone image has 48,407,552 bytes and SHA-256
`b982f755d2796cd99d1f35c3fea207eb485bee07c72b69159de2f6b63789f629`.
`llvm-readobj` reports `IMAGE_FILE_MACHINE_ARM64` and direct imports of
`KERNEL32.dll` and `api-ms-win-core-synch-l1-2-0.dll` only.
`test_sdk_editor_policy.py` checks eight native C/C++ compile commands, runs
the resulting programs and verifies warm reuse and stale-contract refusal.
The C++17 persona replay passes 22/22, including `std::ofstream(path)` and
the wide path persona in a relocated path with spaces, Hangul and U+1F600.
The C static/shared provider replay passes 36/36. The shared executable uses
the installed `libc.dll` and fails when it is absent. The mixed static/shared
dependency is rejected with its lock and outputs untouched. The first C
invocation used the wrong fixture directory. Its log is retained beside the
successful replay with the two tracked fixtures under `libc/tests`.

The standalone package `crt-cli-windows-aarch64-local-rc1.tar.xz` has 30
files (5,501,152 bytes, SHA-256
`af7f761c6fb5beabe9d6de0a00e9a13c8d5ae6b667603eb0c714ae65c022b4b1`, manifest
`138f4a950d4492ced4cdd4c2842e4852b570ba327de040682422380b9201a25d`). Archive
verification and the 12/12 restricted-token package replay pass with the
producer, CLI and SDK roots unreadable. The extracted CLI runs `--version`
(`0.1.0-dev`), help and self Doctor before SDK setup. Pinned-resource Doctor
reports the compiled-in candidate and `explicit-at-fetch` trust. A wrong
manifest pin, changed notice and extra file each fail closed. An earlier
CA-bearing test package passes 11/12 because it declares `explicit-ca-file`.
It is retained separately as the D1 resource fixture.

**Host Tools consumer (D1).** The candidate CLI and the same signed Host
Tools pass all 32 cases in `replay_host_environment_windows.py`. The cases
cover the large-output relay, normal and timeout cleanup, environment
selection and refusal of wrong pins, tampered tools and unauthenticated or
tampered resources. The harness uses a private workspace, a restricted token
and process records. Its CA-bearing fixture is separate from the standalone
release-shaped package.

**Host Tools and zlib (R05-02, D6-02).** With the same CLI and signed Host
Tools, `replay_port_windows.py` passes six input-complete suites (recipe 147,
build 36, store 97, project 83, command 33 and oracle 21 checks) and the
actual `port build zlib` from the pinned 1.3.1 source archive (SHA-256
`9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23`). The
build publishes a new local port item, key
`0376315ed5cd9bbd4355b170520cbc793172ec27ed7540bb829c01415ccbffa9`, and both
static and shared zlib round trips pass. There are zero undeclared images in
5,288 recorded processes. The SDK and Host Tools inventories are unchanged.
The separate SDK-hidden visibility, help, version, Doctor and imports checks
also pass. This pass exercises a fresh port build.

**Native editor.** On VS Code 1.147.0 ARM64 the `b272297` source extension
passes Restricted Mode and the trusted C++ task workflow with the RC1 CLI
and SDK. Build, Test, Run and Doctor exit 0. The four exported compile
commands and clangd's definition in the installed libc++ are checked.
[Extension host and scope](https://github.com/webos21/crt-vscode/blob/fd9eb308f70f6ef9a01857e0dc3a37279b7194ff/HISTORY.md#L134-L194).

`v0.5.0-rc.1` is a local, unsigned candidate. The public release version,
signing, publication and adoption of consumer pins remain under R05-04.
Windows isolation uses restricted tokens, private directories and job-object
process accounting. It checks access to the listed inputs and records child
images. Network and general executable launch denial are outside its scope.
Local evidence is under `C:\Users\cmjo\DevWorks\crt\out\rc050-arm64\`.


## macOS/arm64 RC2 follow-up (2026-11-26)

Closes the macOS replays that had only used RC1. The SDK is the local RC2 above (CRT `ce1808cd`, content
`9e35624a8bf568e86b076efba23d60b63057d1ac0fd6561972e4e4131ffb507b`); CRT and CLI product sources are unchanged between that build and the
`main` heads of this date (`3f50be90`, CRT-CLI `0b53ac5`). With the signed Host Tools
`v0.1.0-hosttools.20261119.macos-aarch64.1` and pinned zlib 1.3.1, `replay_port_macos.py` passes **28/28** gates (six port suites, 447 checks,
none skipped) with the RC1-built CLI (`d3/result.json` `6ed243a8926f8aa328cd0231f9c35eb7455c6c06236763ef0bd6ad2285d42d8c`). The editor
compile-policy replay, as changed by the Windows RC1 work, passes its 8 commands on macOS with RC2.

The CLI D6-01 replay on this SDK found and corrected a CLI cancellation defect; the CLI repository's
[acceptance record](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/lifecycle_acceptance.md#d6-01-cancellation-recovery-and-diagnostics-on-macosarm64-2026-11-26)
owns it, the first-build/selection and OS SDK diagnostics, and the D3 and handoff replays with the corrected CLI. The same work measured
that CRT's `raise()` and self-directed `kill()` only emulate delivery; that libc deviation is not changed by this record.
It was corrected on 2026-11-27 ([crt#38](https://github.com/webos21/crt/pull/38),
[signal delivery](../design/signal_delivery.md#sending-a-signal-and-default-actions-2026-11-27)). RC2 and the other RCs recorded
above predate that change and the accompanying `fork()` corrections, so their results describe the earlier runtime behaviour.

Not repeated with RC2: the CLI-package, Host Tools and VS Code replays recorded with RC1. These are local candidate bytes, not a release.
Evidence stays outside the checkouts in `crt-release-050-macos-arm64-20261126/rc2-followup/`.

## Linux/x86_64 Dev SDK 0.5.0 release rehearsal (2026-11-30)

Rehearsal [46350094512](https://github.com/webos21/crt/actions/runs/46350094512)
built CRT `93fb32233fc138a7497979f0a800984a7819f250` with SDK version
`v0.5.0` and draft tag `v0.5.0+linux.x64.2`, leaving serial 1 for the
first publication. The producer commit passed
[CI](https://github.com/webos21/crt/actions/runs/46341097532) and
[SDK integration](https://github.com/webos21/crt/actions/runs/46341097541).
The separate Ubuntu 26.04 verification runner installed the exact archive
with signed CLI Preview `v0.1.0-preview.20261116.linux-x86_64.1`. C and C++
each passed build, test and run, with 3 cold commands and 3 warm reuses.
After the environment reviewer approved staging, the six draft assets
downloaded by tag matched the six Actions artifact files byte for byte.
The dry run issued no finalization receipt.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7701308 | `0625d660c011e4d275b7f8d33b3ca04e54f031ea363078c4e359c85ff81256be` |
| Dev manifest | 1550 | `54dff1e22112d9278e9fc42fd9cac4fcae225d64c0f2b27af875da31262c3178` |
| Toolchain policy | 403131 | `91955587785ae5a1fa810c4ec22b3e2267ac850c73a5ddff551be21c6ca50949` |
| `02-cxx` source archive | 9131804 | `49028fa27106e116a94294ab863b2a9bed80cf5429b86e075f28ef3806079746` |
| `03-gfx-simple` source archive | 841420 | `af120f6b17e738f0de23a2d576544a847711b77f9dabc0db3514ded2d029f2da` |
| Checksums | 425 | `ee5696a81ebe1a8f4669efdfe3a6b9587410e2c1409ef4f885d6f9f06a05c333` |

The installed content SHA-256 is
`13ddf5aeb309d480b9787ede2555fed262dbf5a1865583f0c2fbe1e216c1d024`.
The local verifier matched the hosted receipt; both source archives carry
the producer commit and the extract's source recipes match their file
names, digests, sizes and rehearsal URLs. Distribution validation covered
the packaged dependencies and notices. The `03-gfx-simple` recipe
embedded in this `02-cxx` archive matches the SDK recipe, including its
host-specific URL. This observation triggered the common-source check
before selecting production bytes.

Against the signed November 25 Linux/x86_64 Preview, 122 ELF files and
archives and 17 aliases remain present. The sole link-surface delta is
three internal additions for the signal and fork fixes
(`__crt_signal_backend_raise`, `__crt_signal_backend_default_action`,
`__crt_linux_thread_tls_after_fork_child`). They appear in `libc.a`,
`libc.so` (at `CRT_1.0`) and bundled `curl`. No captured import, loader,
SONAME, runtime path or alias changed. One hundred binaries differ in bytes.

On Ubuntu 26.04.1, kernel 7.0.0-44 and LLVM 21.1.8, the same archive passed
the hidden-producer static/shared C++ HTTPS, decompression and trust cases,
and all five C provider cases with glibc 2.43 and the pinned 2.39 loader.
The packaged SDK also built and ran `signal_default_action_test`,
`fork_thread_test`, `pthread_detach_stress_test`, `pthread_rwlock_test`
and `pthread_rwlock_contention_test` in both link modes with glibc 2.43
and in an isolated Ubuntu 24.04.5 userland with glibc 2.39. Those runs share
the Ubuntu 26.04 host kernel. This bounds the older loader check to the
tested userspace and runtime cases.

The signed existing Host Tools `v0.1.0-hosttools.20261116.linux-x86_64.1`
passed 40 replay checks, including isolated Ubuntu 24.04 userspace and
CLI rejection controls. CLI `94681da`, built against the extracted SDK
using a verified CLI Preview as seed, passed 17/17 Linux port adapter
checks with that bundle and the pinned zlib 1.3.1 source. The second port
build reused the exact published store key. The SDK and Host Tools
inventories remained unchanged. These are rehearsal identities. Approval
of production assets, offline signatures and public-byte verification
require a separate run.

Local files, ABI snapshots and receipts are retained under
`/home/syszone/GitLocal/crt-release-050-linux-x64-20261130.RBWq4k`.

## Common source archives with per-host Dev SDK release tags (2026-11-30)

Linux/aarch64 rehearsal
[46351154615](https://github.com/webos21/crt/actions/runs/46351154615) built
the same producer commit with tag `v0.5.0+linux.arm64.2`. Package and independent
verification passed. The signed November 16 Linux ARM64 CLI Preview built,
tested and ran the C and C++ projects, each with 3 cold commands and 3 warm
reuses. The extracted SDK matches the hosted verification receipt. Against the
signed Linux ARM64 Preview, ELF comparison found the same three helper additions
as on x86_64 and no change to imports or aliases. The older baseline predates
current Dev profile checks. The rehearsal receipts and ABI data are retained
in `arm64-rehearsal/`.

The hosted Linux pair produced the same `03-gfx-simple` source archive.
For `02-cxx`, the ARM64 archive SHA-256 was
`792ec5241e1edb91dc15b27ff4a937c2014b2d22e0bff6a8b73de07193996c4d`, against
the x86_64 digest recorded above. The only difference in archive entries
was the host tag in the embedded `03-gfx-simple` recipe's URL. This breaks the
[common-source contract](../design/sdk_development_contract.md#common-source-stage-assets-adopted-2026-11-02)
when a single version ships for both architectures of an OS. The ARM64 run
was canceled at draft approval after retaining the verification artifacts.

For a per-host download tag, the producer embeds the successor recipe with
its archive filename as the locator. The source launcher verifies the
`02-cxx` archive, checks that its successor belongs to the same producer
and target OS, and resolves the `03-gfx-simple` URL in the pinned release
directory. It preserves the successor's filename, size and digest. This
keeps the per-host releases self-contained and the installed recipes in
schema v2, with an absolute URL. It uses the updated stage launcher for new
archives. The previous embedded absolute URL form still works.

On Linux/x86_64, the working-tree fix generated fresh assets for
`v0.5.0+linux.x64` and `v0.5.0+linux.arm64` using the same pinned sources.
Both tagged builds selected byte-identical archives.

| Common source archive | SHA-256 in the local fix replay |
| --- | --- |
| `crt-v0.5.0-linux-02-cxx-source.tar.xz` | `7f2d6ec096b8a5c65be85001d532eaa937200db204a4d83e95014d615a2fbe6a` |
| `crt-v0.5.0-linux-03-gfx-simple-source.tar.xz` | `879f5fd4802755d228ac3b8331a352d7ad0eba6612a3a214ad872980a7cb2ed3` |

The Linux/x86_64 `01-c` RC1 predecessor built isolated `02-cxx` through
the source launcher. Its emitted successor recipe matched the generated
Linux/x86_64 recipe byte for byte. Imported libc++ static and shared
tests and the shared-loader regression passed. That output then built
the exact pinned `03-gfx-simple` asset and passed distribution verification,
window smoke tests, and an external sample run. The focused source and
release tooling suite passed 86 tests. Local inputs and logs are in
`common-source-replay/` under the rehearsal evidence directory above.

These archives exercise the working-tree fix. Run a clean producer build
for both architectures of Linux and Windows. Compare the source archive
names, lengths and SHA-256 values for each OS before signing.

### Clean producer integration replay (2026-11-30)

[CRT #47](https://github.com/webos21/crt/pull/47) merged the source packaging
fix at `9164d0f3116d63bca99624e1ddc5e9b710ea3735`.
[CI](https://github.com/webos21/crt/actions/runs/46353426919) and
[SDK integration](https://github.com/webos21/crt/actions/runs/46353461272)
passed for Linux x86_64 and aarch64, macOS arm64, and Windows x64 and arm64.
All five downloaded archives passed the local asset verifier with the same
identities as the hosted receipts. The hosted source-hidden external consumer
and signed CLI Preview smoke passed on all five hosts. Each C and C++ project
executed three cold build commands and reused all three on the warm build.
The downloaded macOS artifact also passed the separate macOS 15 job.

The independently packaged x64 and ARM64 source assets are byte-identical
within Linux and within Windows at CI version `v0.0.1-ci.46353461272`.

| OS | Stage | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| Linux | `02-cxx` | 9122412 | `131dcbb636c9bcb863fb7e6da5ecbc4c20dc6ab55ea97fae4dc1ed42b281c946` |
| Linux | `03-gfx-simple` | 841472 | `da67733fc2ee8df88cac69e66970476539a19a96f8e5e051d6b0d8d8be9d3bc4` |
| Windows | `02-cxx` | 9131424 | `f3a8ac3dd46c25b16870664bf32da5c29074685d7d6d2c5ca2fce815616886c6` |
| Windows | `03-gfx-simple` | 135884 | `6c9a4d1ce7fe95892921e7c1f30e5d6b012c5d63e573789af9115b4a0b1dfc97` |

Local generation from the clean merge commit also verified that using each
OS's two different `v0.5.0+<host>.3` tags produces identical source archives
when the generation inputs are shared. The hosted artifacts above use one CI
tag. These two checks complement the comparison still required between the
native packages for the actual release tags.

The ABI comparisons against the signed Preview for each host covered 122
images and archives per Linux SDK, 118 on macOS and 255 per Windows SDK.
They found no removed binary, captured symbol or native import. Linux has
the three internal additions from the earlier rehearsals. macOS changes
include the 15.0 deployment declaration, build SDK version and the signal
and fork additions. Each Windows SDK has four CRT signal and fork additions
and the six libc++ wide-path definitions already seen in RC1. The packaged
zlib DLL copies now also import `TerminateProcess` from `kernel32.dll`.
Releases require the same review on their exact assets.

The selected Linux/aarch64, macOS/aarch64 and two Windows Host Tools
archives still match their recorded hashes and publisher signatures.
Static inspection of those bundles from Linux/x86_64 also checked the
installed manifest, payload inventory, target executable images and
Windows import closure. The prior native Host Tools runs above remain the
execution evidence. The final SDK and Host Tools combinations still
require their affected native replays.

Downloaded assets, verifier receipts and comparison outputs are in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/integration/`.

### Linux/x86_64 release rehearsal after the common-source fix (2026-11-30)

[Rehearsal 46396934710](https://github.com/webos21/crt/actions/runs/46396934710)
packaged commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` with SDK version
`v0.5.0` and tag `v0.5.0+linux.x64.3`. Independent verification on the
hosted runner passed, including C and C++ build, test, run and warm reuse
with the signed Linux x64 CLI Preview. The local receipt matched the hosted
receipt. The exact assets are:

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7697676 | `08b22bd38aeb6611e0b2ddb9e030569cab3d0cff94d030df5ff662ef2276dd9f` |
| Dev manifest | 1550 | `f567f604f669d279a4802ce29a9a414ee82c059dbdcc2a2819a79191e8b18989` |
| Toolchain policy | 403131 | `0a833cc3f041dfbf993d97a890ed32050c2e6117207944c4dcf323137bedb052` |
| `02-cxx` source archive | 9122380 | `1010cccdc95b13b2810254160c0d9d268783c45ac2c8007560fd91a9ed115898` |
| `03-gfx-simple` source archive | 841472 | `da67733fc2ee8df88cac69e66970476539a19a96f8e5e051d6b0d8d8be9d3bc4` |
| Checksums | 425 | `bf2e2a90102ee19277505ff7463dbda73b24259bcbf30588519116d2d3775f7b` |

Installed content SHA-256 is
`f6a887301210c818ff60b1f15dc2e2fe5a8b03103fecd6292825c934f2b48157`.
Both hosted source archives match the two local generations for the Linux
x64 and ARM64 release tags. The launcher from the release SDK built
`01-c → 02-cxx → 03-gfx-simple` with the downloaded source archives and the
local `01-c` RC1 predecessor. Its installed successor recipe matched the
release SDK's recipe byte for byte. The libc++ and shared loader smokes,
distribution verification and graphics example passed.

After the release environment approval, the six files downloaded from the
GitHub draft matched the verified Actions payload byte for byte. The draft
targets the pinned commit and the rehearsal retained no finalization receipt.

The C provider cases passed with the host and pinned 2.39 loaders. The
producer-hidden C++ HTTPS, decompression and trust cases passed after fresh
extraction. The stage launcher test had generated a Python bytecode cache
in its SDK copy, so the local C provider correctly refused that used copy
before testing. The clean copy was used for the installed-content and ABI
checks. Against the signed November 25 Preview, the ELF delta remains the
three internal additions in `libc.a`, `libc.so` and `curl` recorded above,
with no removed names, changed imports or changed loader paths.

CLI `94681da` built against this archive and passed all 17 Linux port adapter
checks with the previously selected signed Linux/x86_64 Host Tools and pinned
zlib 1.3.1. The second port build reused the exact store key. The SDK, Host
Tools and CLI source inventories were unchanged.

Evidence is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/linux-x64/`.

### Linux/aarch64 release rehearsal after the common-source fix (2026-11-30)

[Rehearsal 46401358452](https://github.com/webos21/crt/actions/runs/46401358452)
packaged the same clean commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735`
for `v0.5.0+linux.arm64.3`. Independent verification on the native runner
passed. The signed CLI Preview `v0.1.0-preview.20261116.linux-arm64.1`
installed the archive and ran both C and C++ projects after build and test.
Each used three cold build commands and reused all three on the warm build.
Local verification matched the hosted receipt.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7633200 | `02cbcfbdbbfb984ad3a9c509a05f127857f60371d3a78b1af2beaf7afd0b28e6` |
| Dev manifest | 1555 | `ad1f66b1eca75b64a1312710a0757d683fff3cc9cea70eba63596327fcec10b4` |
| Toolchain policy | 403168 | `d24059f2259cbf4027d0dedd816616e2a3326af9911ef8bdee27bedc669f7528` |
| Checksums | 427 | `57e3533fd9cff0b36a89cb6e2eaef1dae90a396917b6f449b3e6f8e0878bf77e` |

Installed content SHA-256 is
`0da6e15ad5c455ee789fce759f26c59ed223e03fc8f21e77230d541a9d5f3cb2`.
The native ARM64 package's `02-cxx` and `03-gfx-simple` source archives
match the verified x64 draft files above byte for byte, including their
sizes and hashes. Both archive manifests name the clean producer commit.
The ARM64 package's recipes point to its own release tag. Resolving the
embedded successor against the ARM64 parent URL reconstructs the exact
installed `03-gfx-simple` recipe. This validates the Linux cross-architecture
source identity for the two rehearsal tags that originally exposed the mismatch.

After approval, all six downloaded ARM64 draft files matched the verified
Actions payload. Comparing the two Linux drafts confirmed the same source
archive identities. The draft targets the pinned commit, and the rehearsal
retained no finalization receipt.

The ELF audit compared 122 files to the signed ARM64 Preview. It found the
same three libc helper additions from the earlier ARM64 rehearsal in
`libc.a`, `libc.so` and `curl`, and no removed symbol or change to native
imports or loader paths. The older Preview predates the current Dev profile,
so its historical profile qualification was retained.

Local verification data is in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/linux-arm64/`.

### macOS/arm64 release rehearsal after the common-source fix (2026-11-30)

[Rehearsal 46411707833](https://github.com/webos21/crt/actions/runs/46411707833)
packaged commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+macos.arm64.3`. On macOS 15.8.2 (24H232), the signed CLI Preview
`v0.1.0-preview.20261117.macos-arm64.1` installed the exact package and
built, tested and ran both C and C++ projects. Each executed three cold
build commands and reused all three on the warm build. The local
verification result matches the independent hosted receipt.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 6135236 | `250bdc94a0f013d582eb6756301307810e8a670b959f2353e567e702b9f1e50e` |
| Dev manifest | 1553 | `172d580ff933baae3cf6a41106af9759bb87c5e0702526ab2a022d8101d0e39d` |
| Toolchain policy | 403672 | `c278c5358be14727db96b7eb90fc75ce305fc49ab400ddf75866503d8ad30e3f` |
| `02-cxx` source archive | 9019220 | `812f469717f32873dea3e72572c1f3a1c266c1c87d45c647f0e3100d61aa9d2e` |
| `03-gfx-simple` source archive | 136324 | `6e583b48f7316301a3e0db8af99547fbaab81e9ef2f1055aed4d2bef1136e7d5` |
| Checksums | 427 | `fab359218905da06bf7cfb212780f2760581b5a5b400532dc1c16521cd54c44e` |

Installed content SHA-256 is
`eec2de829f76b6a6211f9d517a10a7e85dca78416b7d0013a6bbc7b0a0d2df7f`.
Both source archives and their recipe pins match the clean producer
commit. Resolving the embedded successor produces the installed
`03-gfx-simple` recipe. The local deployment check confirms 104 Mach-O
images and objects declare 15.0, the 14 static archives have no arm64
members declaring a newer minimum, and the exported compiler and linker
policy targets 15.0.

After approval, all six downloaded macOS draft files matched the verified
Actions payload. The draft targets the pinned commit and the rehearsal
retained no finalization receipt.

The Mach-O audit against the signed macOS Preview covered 118 images and
archives and found no removed symbol or import. The captured ABI metadata
changes match the clean integration replay. The older signed Host Tools
bundle has separate [macOS 15.8.2 execution evidence](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/ci_acceptance.md#hosted-qualification-on-the-pr-branch).
The selected bundle and the 0.5.0 SDK still need their affected native
replay together.

Local verification data is in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/macos-arm64/`.

### Windows/x64 release rehearsal after the common-source fix (2026-11-30)

[Rehearsal 46432692693](https://github.com/webos21/crt/actions/runs/46432692693)
packaged commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+windows.x64.3`. Independent verification ran on Windows Server 2025
x64 (10.0.26100). The signed CLI Preview
`v0.1.0-preview.20261117.windows-x86_64.1` installed the exact archive and
built, tested and ran both C and C++ projects. Each executed three cold
build commands and reused all three on the warm build. The local and
hosted verification receipts report the same asset and content identities.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 73278291 | `80fca899f6c9f752693c8c96bc9ae20b2fe737f4b563e12529fbfd3b62b68fc0` |
| Dev manifest | 1611 | `659c5d6ee833f72a7026d9a61c4362d835f63a89b02109aa979deb35b4bdcf5e` |
| Toolchain policy | 440456 | `15f36593cfe0b6f23f55c594c11fcbc192541701675926ac30dde20d8eb0aeca` |
| `02-cxx` source archive | 9131388 | `ed713e5997e564bc34648c863805a0a7b6a9b950832e16ba717f1bd64501a38f` |
| `03-gfx-simple` source archive | 135884 | `6c9a4d1ce7fe95892921e7c1f30e5d6b012c5d63e573789af9115b4a0b1dfc97` |
| Checksums | 434 | `0013b1dfb038168fa58a84af364451b2eb0ba45b10498e170f572cd186c8e455` |

Installed content SHA-256 is
`db2f36aceccc8f3d022e23f285031368e29e80a6105ca062586bd9d7b8e78bce`.
Both source archive manifests match the clean producer commit and the
packaged recipes pin the source bytes for this tag. Resolving the embedded
successor reconstructs the installed `03-gfx-simple` recipe. These are the
x64 archive identities for comparison with the native ARM64 rehearsal.

After approval, all six downloaded Windows x64 draft files matched the
verified Actions payload. The draft targets the pinned commit and the
rehearsal retained no finalization receipt.

The PE audit against the signed Windows x64 Preview covered 255 images
and archives. Its metadata changes match the clean integration replay,
with no removed symbols, imports or files. Local verification data is in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/windows-x64/`.

### Windows/arm64 release rehearsal after the common-source fix (2026-11-30)

[Rehearsal 46436464992](https://github.com/webos21/crt/actions/runs/46436464992)
packaged commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+windows.arm64.3`. Independent verification ran on Windows 11
Enterprise ARM64 (10.0.26200). The signed CLI Preview
`v0.1.0-preview.20261118.windows-arm64.1` installed the package and built,
tested and ran both C and C++ projects, each with three cold build commands
and three warm reuses. The local and native verifier receipts agree.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 69880176 | `0f2108d0cf9a6bb41ec5606b9390859b560d5daf6256eca9b62680d8da6f0776` |
| Dev manifest | 1616 | `8a4fb0f6a92d356f164fcd3fde6ead6e523fbf04f538bc39030c8d6807dfd53f` |
| Toolchain policy | 441263 | `1eb0cade6fc362afbe2113106fc0976b8f5af12af64c354e66ded123dff0befd` |
| Checksums | 436 | `fc5b4b93d5c09c8fa22eef641ab86f659f25ce2928b9a72ff7827789bbcd1098` |

Installed content SHA-256 is
`7cceb070beb557d171fd824222b9a521010929fcda2cb38a4625c10a5aa8e53f`.
The `02-cxx` and `03-gfx-simple` archives match the files in the approved
Windows x64 draft byte for byte. The pair shares the two sizes and hashes
recorded above. Each installed ARM64 recipe pins those assets under its
own tag. The embedded successor resolves to the installed ARM64
`03-gfx-simple` recipe.

The PE comparison against the signed Windows ARM64 Preview covered 255
images and archives. Its changes match the clean integration replay, with
no removed symbols, imports or files. The resource audit on the four
downloaded earlier drafts and this package verified the 11 redistributed
components, 27 notice references, provenance and both source assets on each
host. It complements the prior Host Tools checks. Production qualification
still uses the exact assets selected for release.

Local ARM64 verification is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/windows-arm64/`.

### Five-host Dev SDK 0.5.0 rehearsal closure (2026-12-01)

After approval, all six files downloaded from the Windows ARM64 draft
matched the verified Actions payload. This completes native packaging,
independent signed-CLI C/C++ verification and draft download checks for
the five rehearsals from `9164d0f3116d63bca99624e1ddc5e9b710ea3735`.
Both `02-cxx` and `03-gfx-simple` source archives match byte for byte
between the x64 and ARM64 drafts within Linux and within Windows.

The drafts use serial 3 and contain no finalization receipts. The first
production stage uses serial 1 and qualifies its own payload before
offline signing.

### Linux/x86_64 Dev SDK 0.5.0 production qualification (2026-12-01)

[Production stage 46536377553](https://github.com/webos21/crt/actions/runs/46536377553)
builds `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+linux.x64`. Package and independent native verification passed.
The pinned, signed Linux x64 CLI Preview installed the exact archive and
built, tested and ran both C and C++ projects. Each used three cold build
commands and reused all three on the warm build. The local verifier
matched the hosted receipt and validated the installed recipes and
source archive provenance. The two source archives match both Linux
rehearsal drafts byte for byte.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7700768 | `c3d94b06320f86cf96181e8266975c14222c44af6a28ca6b89114f9022083946` |
| Dev manifest | 1550 | `1ba372990a668d52f51d87c06c7c01579deb55d37ac043d5f319a1ea5c43e630` |
| Toolchain policy | 403131 | `d8077461a5b1ffd3d990f759fde4760f0b7c4603debb4ea9990fe18d84ac1afa` |
| `02-cxx` source archive | 9122380 | `1010cccdc95b13b2810254160c0d9d268783c45ac2c8007560fd91a9ed115898` |
| `03-gfx-simple` source archive | 841472 | `da67733fc2ee8df88cac69e66970476539a19a96f8e5e051d6b0d8d8be9d3bc4` |
| Checksums | 425 | `3ca10873b803f228aa59f28c736215a61f6a064e25418bc785b44e61438aa72d` |

Installed content SHA-256 is
`5598a6a5cf6e90e679756a822dd45cc747d3c4c10cced2132a3bda9f4d17dbba`.
Distribution verification and the ELF comparison against the signed
Linux Preview passed. The 122 images and archives have the same captured
link and load metadata as the `.3` rehearsal, including the three
internal additions relative to Preview. Eight binaries differ from the
rehearsal in their GNU build IDs and inactive build-directory strings
left in the dynamic string table after runtime-path relocation. The
active runtime paths and executable code match.

The extracted production SDK passed all five C provider cases with both
the host loader and the pinned glibc 2.39 loader. The producer-hidden
external C++ HTTPS, decompression and trust tests passed, as did the
editor-policy fixture with eight native C/C++ compile commands. The
selected signed Linux x64 Host Tools archive and manifest match their
recorded identities and passed 40/40 checks, including the Ubuntu 24.04
userland replay and CLI rejection controls.

CLI `94681da` built against this production SDK and passed 17/17 port
adapter checks with the same Host Tools and the pinned zlib 1.3.1 source.
The second port build reused the verified store key. The original and
copied SDK and Host Tools inventories remained stable.

The approved stage created the unsigned GitHub draft for the pinned
producer and issued the
[finalization receipt](https://github.com/webos21/crt/actions/runs/46536377553/artifacts/15435597124)
for attempt 1. The six downloaded draft files match the Actions assets
and the receipt's names, sizes and SHA-256 values. The release metadata
and asset IDs match the receipt before and after download.

The first six detached signatures were uploaded to the `.3` rehearsal
draft. The two source archive signatures also verified against the
byte-identical production archives and were copied to the production
draft. The owner uploaded production signatures for the other four
files. Saving the draft changed the notes from LF to CRLF, which the
verification rejected. Restoring the approved notes by release ID also
reset the stored tag when the request omitted it. The repair restored
the original tag and producer commit on the same draft ID and matched
the approved notes digest. All six downloaded detached signatures
verified against the exact staged bytes with the pinned publisher key.
The finalizer sends the verified tag and commit in the publication
request and checks both again after publication.

The [approved finalizer](https://github.com/webos21/crt/actions/runs/46548799707)
published the [Linux/x86_64 release](https://github.com/webos21/crt/releases/tag/v0.5.0%2Blinux.x64)
at 09:55 KST on 2026-12-01. The Git tag points directly to the recorded
producer commit. Anonymous downloads from the exact tag returned the six
original payloads and all six signatures. The release ID, asset IDs, byte
counts, SHA-256 values, RSA-PSS signatures and installed SDK content all
matched the staged release. These are the Linux/x86_64 identities available
for an explicit CLI pin.

GitHub displayed this release as **Latest** and its `/releases/latest` API
returned the same release ID even though the finalizer requested
`make_latest=false`. Consumers select the host-specific tag and the pinned
manifest digest.

Local qualification data is in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/linux-x64/`.

### Linux/aarch64 Dev SDK 0.5.0 production qualification (2026-12-01)

[Production stage 46539667997](https://github.com/webos21/crt/actions/runs/46539667997)
uses the same producer commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735`
for `v0.5.0+linux.arm64`. Independent verification on ARM64 passed the
C and C++ build, test, run and warm reuse checks with the pinned signed
CLI Preview. The local verifier matches the hosted receipt. The two
source archives match the Linux x64 production draft and both rehearsal
drafts. The installed recipes identify the clean producer, pin those
archives and resolve their URLs to the ARM64 production tag.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 7636292 | `a981ebc87719ec0507b55f944cffa0981e4a925b03c2af390c5bea6d95308058` |
| Dev manifest | 1555 | `91b6b84e5851b7f03ce3692db075919cd24d9b77f03c8c8519a1b67a813ac517` |
| Toolchain policy | 403168 | `07b8e397a7aa3cdafcabb64a417e93baa7da92b05b186049a90279b023dd3380` |
| Checksums | 427 | `058bcf93df0331acaaa90c4fd02b7d9551e9c555645af160d82314fc7403d858` |

Installed content SHA-256 is
`4d8ec73145428ba04cc295b4985129ef3141cd9f0bff7bfed287c1c85e760c15`.
Distribution verification and the comparison of 122 ELF images and archives
against the signed ARM64 Preview passed. The link and load deltas match
the rehearsal's three internal additions. The source archive sizes and
digests are the two Linux values in the x64 production record above.

After approval, all six downloaded draft files matched the Actions
payload and the
[finalization receipt](https://github.com/webos21/crt/actions/runs/46539667997/artifacts/15435887965).
The [native production replay](https://github.com/webos21/crt/actions/runs/46553132932/artifacts/15442737417)
on Ubuntu 26.04 ARM64 used CLI source `94681da`, the signed Host Tools
`v0.1.0-hosttools.20261116.linux-aarch64.1` and pinned zlib 1.3.1.
The Host Tools checks passed 26/26 and the port adapter passed 27/27,
including all six port suites, the exact zlib build and warm store reuse.
The rebuilt CLI's warm build reused all 22 commands. SDK, Host Tools
and source inventories remained unchanged. All six detached signatures
for the exact staged files verified with the pinned publisher key.

The [approved finalizer](https://github.com/webos21/crt/actions/runs/46582671487)
published the [Linux/aarch64 release](https://github.com/webos21/crt/releases/tag/v0.5.0%2Blinux.arm64)
at 14:25 KST on 2026-12-01. The Git tag points directly to the recorded
producer commit. Anonymous downloads of the six originals and their
six signatures verified against the stage receipt and publisher key.
The release metadata, asset IDs, byte counts, hashes and installed SDK
content matched the verified signed draft. GitHub still listed the
macOS release as Latest after this publication.

Evidence is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/linux-arm64/`.

### macOS/arm64 Dev SDK 0.5.0 production qualification (2026-12-01)

[Production stage 46541121088](https://github.com/webos21/crt/actions/runs/46541121088)
uses commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+macos.arm64`. Independent verification on macOS 15.8.2 (24H232)
passed C and C++ build, test, run and warm reuse with the signed Mac ARM64
CLI Preview. The local verifier matches that hosted receipt. The two
source archives match the rehearsal's exact source bytes, and the
installed recipes bind them to the production tag.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 6136144 | `a9f482b7ce90a2cb77767552be1e18070c2679792c252c771ac7bf555311b14f` |
| Dev manifest | 1553 | `1222ae975b3bdbcd12122669d8826cc4691f52808ea953057daf8c9287090304` |
| Toolchain policy | 403672 | `3b3b6f946cde955d12982cc72b605997fa97f85065c4da5cc3bbaec02f1cf736` |
| `02-cxx` source archive | 9019220 | `812f469717f32873dea3e72572c1f3a1c266c1c87d45c647f0e3100d61aa9d2e` |
| `03-gfx-simple` source archive | 136324 | `6e583b48f7316301a3e0db8af99547fbaab81e9ef2f1055aed4d2bef1136e7d5` |
| Checksums | 427 | `a1884c817812dc8c23793d15250d9ee0d2a45540e1dd3917ec366c54750dc7bf` |

Installed content SHA-256 is
`5c46d25618332ebba83af9db462148d28586320c76552330a3d7e990f7e614ef`.
The macOS 15.0 declaration passed for 104 Mach-O images and objects, 14
static archives and the exported compile and link policy. The Mach-O
link and load comparison against the signed Preview has the same deltas
as the rehearsal.

After approval, all six downloaded draft files matched the Actions
payload and the
[finalization receipt](https://github.com/webos21/crt/actions/runs/46541121088/artifacts/15438332188).
The [native production replay](https://github.com/webos21/crt/actions/runs/46553132932/artifacts/15442843170)
on macOS 15 ARM64 used CLI source `94681da`, the signed Host Tools
`v0.1.0-hosttools.20261119.macos-aarch64.1` and pinned zlib 1.3.1.
The Host Tools checks passed 18/18 and the port adapter passed 28/28,
including all six port suites, the exact zlib build and warm store reuse.
The rebuilt CLI's warm build reused all 22 commands. All six detached
signatures for the exact staged files verified with the pinned publisher
key. On the ARM64 Linux and macOS drafts, saving the signed drafts
changed the approved notes to CRLF. Restoring the approved LF body with
the original tag and commit preserved the drafts and all asset IDs.

The [first replay run](https://github.com/webos21/crt/actions/runs/46552178013)
also ran the unrelated SDK store and native CLI suites. The macOS SDK store
suite exited successfully with 114 checks and Linux native CLI with 993
checks. The adapter rejected their success messages because their labels
differed from the target names. The successful run explicitly selected the
six port suites and verified the real zlib command on both hosts.

The [approved finalizer](https://github.com/webos21/crt/actions/runs/46581133259)
published the [macOS/arm64 release](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bmacos.arm64)
at 14:22 KST on 2026-12-01. The Git tag points directly to the recorded
producer commit. Anonymous downloads from the exact tag matched the
stage receipt and all six pinned-key signatures. The release metadata,
12 asset IDs, byte counts, hashes and installed SDK content matched the
verified signed draft. GitHub listed macOS as Latest after publication
even though the finalizer requested `make_latest=false`.

Evidence is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/macos-arm64/`.

### Windows/x64 Dev SDK 0.5.0 production qualification (2026-12-01)

[Production stage 46549650262](https://github.com/webos21/crt/actions/runs/46549650262)
uses commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+windows.x64`. The signed Windows x64 CLI Preview
`v0.1.0-preview.20261117.windows-x86_64.1` installed the exact archive on
the native runner and passed the C and C++ cold and warm builds, tests and
run checks.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 73278292 | `3899a1836278866f74ef8afa0ebc3cae0580bd30fac115435e09f5d8e865bfcb` |
| Dev manifest | 1611 | `d9c038ce077e9a1e0c5dea73a4d8400d8a92a6882125d8fbf125eaf35cf36ca7` |
| Toolchain policy | 440456 | `daaa90df1bdb04c1700a63134d44ca0c68dbb5994f532aefd483b5e99c56973d` |
| `02-cxx` source archive | 9131388 | `ed713e5997e564bc34648c863805a0a7b6a9b950832e16ba717f1bd64501a38f` |
| `03-gfx-simple` source archive | 135884 | `6c9a4d1ce7fe95892921e7c1f30e5d6b012c5d63e573789af9115b4a0b1dfc97` |
| Checksums | 434 | `c77fe8e2ca06c1da0a9f18a2dc9c771085955b1a9e4ed8eaf1981ac36e72161e` |

The installed content SHA-256 is
`e7c941e95d20e32ac57e74db170b164c717361446bfc17446b42a9eeb97ac774`.
After approval, all six files downloaded from the draft matched the
[stage receipt](https://github.com/webos21/crt/actions/runs/46549650262/artifacts/15439859297)
and the hosted verification. Both source archives match the rehearsals.
The embedded `03-gfx-simple` recipe resolves to the installed recipe and
both installed source recipes pin this release's archives. Development SDK
profile verification passed. The PE comparison against
the signed x64 Preview covered 255 images and archives and reproduced
the rehearsal's ten link and load metadata deltas.

The [native port replay](https://github.com/webos21/crt/actions/runs/46552851585/artifacts/15443825025)
used CLI source `94681da`, the signed Host Tools
`v0.1.0-hosttools.20261119.windows-x86_64.1` and pinned zlib 1.3.1.
Host Tools passed 18/18 and the port adapter passed 32/32, including all
six suites and the actual zlib build. The rebuilt CLI reused all 22 warm
build commands and imported only the allowed Windows interfaces. The
restricted-token checks and all input inventory checks passed. Evidence is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/windows-x64/`.

The [approved finalizer](https://github.com/webos21/crt/actions/runs/46583994804)
published the [Windows/x64 release](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bwindows.x64)
at 14:46 KST on 2026-12-01. The Git tag points directly to the recorded
producer commit. Anonymous downloads matched all six staged payloads
and their six pinned-key signatures. The release metadata, 12 asset
IDs, byte counts, SHA-256 values and installed SDK content matched the
verified signed draft.

### Windows/arm64 Dev SDK 0.5.0 production qualification (2026-12-01)

[Production run 46551889179](https://github.com/webos21/crt/actions/runs/46551889179)
packaged commit `9164d0f3116d63bca99624e1ddc5e9b710ea3735` for
`v0.5.0+windows.arm64`. The signed Windows ARM64 CLI Preview
`v0.1.0-preview.20261118.windows-arm64.1` installed the exact archive and
passed the C and C++ cold and warm builds, tests and run checks.
Local verification of the Actions package passed.
The two source archives match the Windows x64 production files and both
Windows rehearsals byte for byte.

| Payload | Bytes | SHA-256 |
| --- | ---: | --- |
| Dev archive | 69880027 | `ac2d3710c9257178e37a91259be7083477978850dac57e33bace79bd1a37cc21` |
| Dev manifest | 1616 | `9c7a6b57690bfeee2ffe924477bb4ba393746f8b39be85889d0a3f4183620535` |
| Toolchain policy | 441263 | `f22d8feb180003a606a6c492837e4eda9f0c2ba353d7892cc5185e5e646887da` |
| Checksums | 436 | `8f740409344fc95719f014966b7702778195489fab6a1226ff13fd5d68ecf105` |

The installed content SHA-256 is
`cf220f9b80cfc03a5eb59d9504d977bf61c92acdb008655c3869b3b423eab558`.
After approval, the six downloaded draft files matched the
[stage receipt](https://github.com/webos21/crt/actions/runs/46551889179/artifacts/15443755090)
and the hosted verification.
Development SDK profile verification passed. The PE comparison against
the signed ARM64 Preview covered 255 images and archives and reproduced
the rehearsal's ten link and load metadata deltas.

The [native port replay](https://github.com/webos21/crt/actions/runs/46555005386/artifacts/15452336622)
used CLI source `94681da`, the signed Host Tools
`v0.1.0-hosttools.20261119.windows-aarch64.1` and pinned zlib 1.3.1.
Host Tools passed 18/18 and the port adapter passed 32/32, including all
six suites and the actual zlib build. The rebuilt CLI reused all 22 warm
build commands and imported only the allowed Windows interfaces. The
restricted-token checks and all input inventory checks passed. Evidence is under
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/windows-arm64/`.

All six detached signatures verified for each Windows production draft.
Saving the signed drafts changed the approved notes to CRLF. Restoring
the approved LF body with the original tags and producer commit preserved
both draft identities and their original payload and signature asset IDs.

The [approved finalizer](https://github.com/webos21/crt/actions/runs/46585625111)
published the [Windows/arm64 release](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bwindows.arm64)
at 14:49 KST on 2026-12-01. The Git tag points directly to the recorded
producer commit. Anonymous downloads matched all six staged payloads
and their six pinned-key signatures. The release metadata, 12 asset
IDs, byte counts, SHA-256 values and installed SDK content matched the
verified signed draft.

### Dev SDK 0.5.0 public releases and CLI handoff (2026-12-01)

All five production tags point directly to
`9164d0f3116d63bca99624e1ddc5e9b710ea3735`. Each release contains six
payloads and six publisher signatures, all independently verified after
anonymous download. Each qualification record provides the exact manifest
size and digest, archive digest, toolchain policy digest and installed
content digest for the CLI's host-specific pins.

| Host | Public release | Exact pin inputs and replay |
| --- | --- | --- |
| Linux x64 | [`v0.5.0+linux.x64`](https://github.com/webos21/crt/releases/tag/v0.5.0%2Blinux.x64) | [Qualification](#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01) |
| Linux ARM64 | [`v0.5.0+linux.arm64`](https://github.com/webos21/crt/releases/tag/v0.5.0%2Blinux.arm64) | [Qualification](#linuxaarch64-dev-sdk-050-production-qualification-2026-12-01) |
| macOS ARM64 | [`v0.5.0+macos.arm64`](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bmacos.arm64) | [Qualification](#macosarm64-dev-sdk-050-production-qualification-2026-12-01) |
| Windows x64 | [`v0.5.0+windows.x64`](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bwindows.x64) | [Qualification](#windowsx64-dev-sdk-050-production-qualification-2026-12-01) |
| Windows ARM64 | [`v0.5.0+windows.arm64`](https://github.com/webos21/crt/releases/tag/v0.5.0%2Bwindows.arm64) | [Qualification](#windowsarm64-dev-sdk-050-production-qualification-2026-12-01) |

Use the exact host tag and the pinned [publisher key](../security/crt-release-publisher.pub).
Each selected signed Host Tools bundle retains its separate release
identity. CLI adoption and the exercised consumer matrix belong in the
[CLI compatibility ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#adoption-and-exercised-combinations).

### Dev SDK 0.5.0 production resources and source provenance (2026-12-01)

All five exact staged archives passed the `02-cxx` Development profile
distribution verifier. Each SDK's manifest declared 11 redistributed
dependencies with present, nonempty notices and parseable provenance.
Both source archives on each host recorded the frozen producer with a
clean tree. Installed recipes identify the matching source asset names,
sizes and hashes for each production tag. The successor recipe in the
`02-cxx` archive resolves to the installed `03-gfx-simple` recipe on every
host. Linux shares its two source archives across architectures, as does
Windows.

The five retained signed Host Tools bundles matched their selected
CLI manifest pins and installed content inventories. Their notices and
provenance are present for each recorded component, including the GNU make
`COPYING` and the AOSP source recipe. Raw results are in
`/home/syszone/GitLocal/crt-sdk-050-hosted.E8PjoZ/production/resource-provenance-verification.json`.

### Dev SDK 0.5.0 production runtime and compatibility closeout (2026-12-02)

The five production `package` logs record
`Development SDK consumer: static/shared HTTPS+inflate and trust negatives pass`
before release collection. This runs the C++17 consumer with the SDK's static
and shared curl, mbedTLS, zlib, cJSON and liblzma inputs and checks the import
closure. Each mode uses the supplied test CA and rejects a wrong, missing or
malformed CA; the macOS consumer also audits Mach-O bindings. The separate
`verify` jobs ran the pinned signed CLI Preview against the **actual archive**
on each host: fresh C and C++ projects built, tested and ran, and their warm
builds reused the outputs. The released downloads match those staged archives.

| Host | Production package and archive consumer | Signed Host Tools and native zlib 1.3.1 replay |
| --- | --- | --- |
| Linux/x86_64 | [46536377553](https://github.com/webos21/crt/actions/runs/46536377553) | [40/40 Host Tools, 17/17 port](#linuxx86_64-dev-sdk-050-production-qualification-2026-12-01) |
| Linux/aarch64 | [46539667997](https://github.com/webos21/crt/actions/runs/46539667997) | [26/26 Host Tools, 27/27 port](#linuxaarch64-dev-sdk-050-production-qualification-2026-12-01) |
| macOS/arm64 | [46541121088](https://github.com/webos21/crt/actions/runs/46541121088) | [18/18 Host Tools, 28/28 port](#macosarm64-dev-sdk-050-production-qualification-2026-12-01) |
| Windows/x64 | [46549650262](https://github.com/webos21/crt/actions/runs/46549650262) | [18/18 Host Tools, 32/32 port](#windowsx64-dev-sdk-050-production-qualification-2026-12-01) |
| Windows/arm64 | [46551889179](https://github.com/webos21/crt/actions/runs/46551889179) | [18/18 Host Tools, 32/32 port](#windowsarm64-dev-sdk-050-production-qualification-2026-12-01) |

This closes the production runtime-resource review (D6-01) together with the
[package, notice and source checks](#dev-sdk-050-production-resources-and-source-provenance-2026-12-01).
The broader producer-hidden static/shared, link and load checks remain the
recorded D5-01 candidate evidence; the Linux/x86_64 production record also
includes a producer-hidden replay. This review is not a claim that every
candidate fixture was rerun from every released archive.

For D7-02, the [public SDK identities](#dev-sdk-050-public-releases-and-cli-handoff-2026-12-01)
match the five [CLI adoption rows](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#cli-050-release-artifacts-with-the-public-dev-sdk-050-on-five-hosts-2026-12-02).
The signed Host Tools and their provenance remain separate from the SDK and
CLI identities. The [published VSIX evidence](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#vsix-050-identity-and-the-verified-editor-hosts-2026-12-02)
covers Linux/x86_64, macOS/arm64 and Windows/x64 only. Full/upper SDK stages,
additional editor hosts and unexercised runtime modes are outside this
closeout. No asset was replaced and no supported mode was added.

## Dev SDK ABI gate first run (P1-02, 2026-12-07)

[The gate](../guides/sdk_ci.md#abi-gate-against-the-signed-baseline) pins the
five published 0.5.0 Dev SDKs. All five archives were downloaded from their
releases; their publisher signatures verify and their digests match the
publication records. Host: Linux/x86_64, LLVM 21.

**Candidate comparison (Linux/x86_64 only).** A clean Release build of
`32f847a011be` (product sources of `4a08c637`) passes against v0.5.0
(`9164d0f3116d`): 122 baseline images and archives, 123 in the candidate, 110
with different bytes, **no incompatible difference**. The 16 review items are
six new `__crt_*` definitions in `libc.a`, the same six exported by `libc.so`
(three of them also by `bin/curl`) and the new `system/bin/timeout`. With the
two snapshots swapped, the classification reports one removed image, nine
removed exports and six removed definitions.

**Baseline parsing (not a candidate comparison).** The capture reads each
baseline and a comparison with itself is empty: Linux 122 images on each
architecture, Windows 255 on each, macOS/arm64 118. The macOS parse ran on
Linux with LLVM `nm` and `otool`, and a stub in place of `lipo` because
`llvm-lipo -archs` crashes on the SDK's `libc++.a` there. Candidate
comparisons on Linux/aarch64, macOS and Windows have not run.

**Hosted runs on five hosts.** [The first `sdk-integration` run](https://github.com/webos21/crt/actions/runs/47809492391)
of `4120b032` built and consumed the SDK on every host; both Linux gates passed.
macOS/arm64 failed on 93 exports removed from executables (copies of toybox,
mksh, awk and make); `libc.a` and `libc.dylib` removed nothing. Each Windows
host failed on seven entries for `__crt_windows_check_sigchld_pending`, renamed
in `d1c9da3d` and imported by no 0.5.0 SDK image. Consumers outside the SDK were
not inspected.

[The second run](https://github.com/webos21/crt/actions/runs/47837310584) of
`c41c1583`, with program exports reported for review and the rename accepted,
passes on all five hosts; the [CI gate](https://github.com/webos21/crt/actions/runs/47837321239)
also passes.

| Host | Images and archives (0.5.0 / candidate) | Incompatible | Accepted | For review |
| --- | --- | ---: | ---: | ---: |
| Linux/x86_64 | 122 / 123 | 0 | 0 | 16 |
| Linux/aarch64 | 122 / 123 | 0 | 0 | 16 |
| macOS/arm64 | 118 / 119 | 0 | 0 | 930 |
| Windows/x64 | 255 / 257 | 0 | 7 | 1,726 |
| Windows/arm64 | 255 / 257 | 0 | 7 | 1,726 |

Review items are mostly additions: on Windows, 1,413 newly imported
`kernel32` and synch API-set symbols with no new DLL; on macOS, 816 added
exports and the 93 executable exports above. These reports compare link and
load surfaces, not behavior or source compatibility.

## libc.so export manifest (P1-01, 2026-12-08)

`libc.so` on Linux exports the 903 names of
[`libc/libc.map.txt`](../../libc/libc.map.txt) instead of everything, still as
`CRT_1.0`: 838 public in Bionic's `libc.map.txt` (commit
`731631f300090436d7f5df80d50b6275c8c60a93`, SHA-256
`a3baec1c7204236538a5c30fbcf42663aaa35b190c65fc2c0affb4970b75f7fe`), 60 declared
by CRT headers and 5 runtime entry points. Against v0.5.0, 198 names disappear
on x86_64 and 197 on aarch64: `__crt_*` internals and 19 gdtoa, stdio and regex
helpers. `libc.a`, Windows and macOS are unchanged.

Host: Linux/x86_64, LLVM 21.

- CTest 230/230 (five device tests skipped). The new manifest check fails, naming
  the symbol, when `pselect` is left out of the list.
- No dynamic image of the Debug or Release build tree (1,181) references a
  hidden name. No 0.5.0 image that needs `libc.so` imports one, on either
  architecture (12 images each).
- Release candidate: the C provider cases, the relocated static and shared C++
  consumer, and the ABI gate (0 incompatible, 198 accepted) pass.
- **Consumers built with the signed 0.5.0 SDK**, run with only its `libc.so`
  replaced: the four shared-runtime C provider programs and the shared C++
  consumer (HTTPS, decompression, three certificate rejections) pass with
  `LD_BIND_NOW=1`.
- `bin/curl` links `libc.a` and also loads `libc.so` through `libcurl.so`, the
  two-copy layout described in the
  [boundary rules](../design/host_abi_firewall.md). Old, new and old `curl` with
  the new `libc.so` each fetch from a local HTTP server. This does not exercise
  every function that `libc.so` itself still serves in that process.

Binaries outside the SDK that declared an internal name themselves would no
longer load.

**Header-declared exports on the other hosts.** The same check, without the
export list, covers `libc.dylib` and `libc.dll`. Run on Linux against the signed
0.5.0 binaries and their CRT headers, it finds no gap among about 890
declarations on Windows/x64, Windows/arm64 and macOS/arm64; with `libm.dll` in
place of `libc.dll` it fails. Those two libraries still export their internal
names ([ABI-01](../../TODO.md#shared-libc-exports-on-macos-and-windows)).

**Hosted results.** [SDK integration](https://github.com/webos21/crt/actions/runs/47958468908)
of `c1613648` passes on all five hosts. On both Linux architectures the ABI gate
reports no incompatible difference (198 accepted on x86_64, 197 on aarch64), and
[programs built with the signed 0.5.0 SDK](../guides/sdk_ci.md#abi-gate-against-the-signed-baseline),
four shared C and one shared C++, run with only `libc.so` replaced.
[CI](https://github.com/webos21/crt/actions/runs/47959651486) of `3189ad45`
passes on all five hosts, with `crt_libc_exports_runs` passing natively on each.

## Dev SDK 0.6.0 candidate qualification (R06-02, 2026-12-10)

Candidate commit `18efe628` (PR #67: zlib 1.4, curl 8.24.0, `v0.6.0` driver and notes). Scope is `dev` at `02-cxx`.

**Hosted checks.** [CI](https://github.com/webos21/crt/actions/runs/48283514099) and
[SDK integration](https://github.com/webos21/crt/actions/runs/48283514116) of `18efe628` pass on all five hosts, the
minimum macOS 15 job and the verifier tests. That covers the ABI gate against the signed 0.5.0 SDK (the zlib and
libcurl-internal differences are `accepted` with reasons), the older-consumer test on Linux, the relocated C and C++
consumers, and starting the packaged `bin/curl`. The ABI gate's first run is in
[HISTORY.md](../../HISTORY.md#prepare-dev-sdk-060-zlib-14-curl-8240-and-the-release-driver-r06-01).

**Staging rehearsals.** `sdk-release.yml` with `dry_run=true`, serial 90, passed `plan`, `package`, `verify` and
`stage draft` for every host: [linux-x64](https://github.com/webos21/crt/actions/runs/48287412698),
[linux-arm64](https://github.com/webos21/crt/actions/runs/48294349683),
[macos-arm64](https://github.com/webos21/crt/actions/runs/48317961568),
[windows-x64](https://github.com/webos21/crt/actions/runs/48325404728) and
[windows-arm64](https://github.com/webos21/crt/actions/runs/48423817103). The drafts `v0.6.0+<host>.90` are rehearsals,
unsigned and not for publication. Within an OS the common source archives are identical across architectures
(GitHub's digests): Linux `02-cxx` 9125776 bytes and `03-gfx-simple` 841788 bytes, Windows `02-cxx` 9120944 bytes and
`03-gfx-simple` 136568 bytes; macOS has one architecture.

**Packaged `curl` from the draft bytes** (archive SHA-256 equal to the manifest, `source_commit` `18efe628`; run
without the producer tree, signatures not checked on drafts). Each host reports `curl 8.24.0 ... mbedTLS/3.6.7
zlib/1.4`, fetches `http://example.com/` by name (200) and `https://example.com/` with a CA file (200, verify 0).

| Host | Run on | Notes |
| --- | --- | --- |
| linux-x64 | the producer's Linux host | also a gzip response with `--compressed`; no CA file: exit 60 |
| linux-arm64 | Ubuntu 24.04 container on an arm64 Mac | |
| macos-arm64 | macOS 27.2.1; `minos` 15.0, `@executable_path/../lib` | the host's `/etc/ssl/cert.pem` lacks the roots of the `example.com` chain, so HTTPS passed with the exported system roots; wrong, expired and self-signed certificates are rejected |
| windows-x64 | Windows 11 x64 (10.0.26100), `PATH` limited to System32 | no CA file and an expired certificate: exit 60 |
| windows-arm64 | Windows/arm64, SDK in a path with spaces and Korean text | wrong CA, no CA, wrong host name: exit 60; `test_dev_sdk_programs.py` and the static and shared C++ HTTPS/inflate consumers pass |

The SDK carries no CA bundle (the release notes say so). Windows `curl.exe` is now the real program; on the 0.5.0
Windows SDK it is Libtool's launcher and does not run. The Windows zlib DLL is named `libz.so.1.4`, so programs linked
against the 0.5.0 import library must be relinked.

**Not done.** Signatures of the drafts (they are unsigned rehearsals); the C-only consumer and the ABI comparison were
not repeated on the Windows/arm64 host (the hosted runs cover them); the Windows/arm64 consumer test ran with the producer
checkout on the same machine. The advisory review covered zlib and curl only. The Windows `curl.exe` was not run
against a local HTTP server, and no host ran the C++ consumer beyond those in the table.

## Dev SDK 0.6.0 public releases (R06-03, R06-04, 2026-12-10)

Per-host releases `v0.6.0+<host>`, non-prerelease, tags pointing directly at `18efe628a15da038da3ed28c91944693001b223f`.
The owner signed the six payloads of each host offline; each finalizer run took the receipt of the staging run.

| Host | Staging run | Finalizer run | Manifest bytes, SHA-256 | Installed SDK content SHA-256 |
| --- | --- | --- | --- | --- |
| linux-x86_64 | [48435583786](https://github.com/webos21/crt/actions/runs/48435583786) | [48455647951](https://github.com/webos21/crt/actions/runs/48455647951) | 1550, `f3f314fbbccacb8cc0d43d163c776bbe07ed7bb8e56bd98bad747d852c97cab0` | `7c6ee50d6d2ea9005830d4a45a1311ed6230ee2e46b93f893479e40088ab3ad3` |
| linux-aarch64 | [48437504676](https://github.com/webos21/crt/actions/runs/48437504676) | [48455926871](https://github.com/webos21/crt/actions/runs/48455926871) | 1555, `c95766dafa4ecb45b71a45c449c22fb28bf3a7f3dc0d934aaebfc855cabf483d` | `eaa0f9a61d8fe542aac80f8b42cf660d47631c74b930b067b5e5b422272498a0` |
| macos-aarch64 | [48440729845](https://github.com/webos21/crt/actions/runs/48440729845) | [48456383136](https://github.com/webos21/crt/actions/runs/48456383136) | 1553, `ceee657d83e2fe8ea1ce1dea0b0aa5c80d3ce69d7a45c04f92b8e6be0720268a` | `0a60afc9e65b0ab7e1d953ebfb247b7e4eccf435ea23b6f1b5eeaea89dd7ff32` |
| windows-x86_64 | [48444362741](https://github.com/webos21/crt/actions/runs/48444362741) | [48456624774](https://github.com/webos21/crt/actions/runs/48456624774) | 1611, `5615fb8124f6ba8079e2fe76b4fa38405acaeb653bd6ed8553fe40bd8795a824` | `51dcee3de97b73ecb314d3ff0b15baee7599de7dc005ce84adce60fc27da4461` |
| windows-aarch64 | [48447401469](https://github.com/webos21/crt/actions/runs/48447401469) | [48456825382](https://github.com/webos21/crt/actions/runs/48456825382) | 1616, `90b01b5ee5e8cb85e53bbce770dd8428dfc34866bae68fbaf1a577150e7d2fd1` | `6edf33f78239f4333a4a3c93a9737e8898421a936cb2eb142d2ad68addb5becf` |

| Host | Archive | Bytes | SHA-256 |
| --- | --- | --- | --- |
| linux-x86_64 | `crt-v0.6.0-linux-x86_64-dev.tar.xz` | 7665952 | `7f9fe53e67b3c390a00b8fd08df932b9de2b4d279f3bc724622c1e686a714fea` |
| linux-aarch64 | `crt-v0.6.0-linux-aarch64-dev.tar.xz` | 7609236 | `96807af594c0421998f6801e161e81021bb822dd66ab5580ff7bc54c7fb8786e` |
| macos-aarch64 | `crt-v0.6.0-macos-aarch64-dev.tar.xz` | 6164096 | `d3b0035573662978ba679a3f9245377201245b7982144b50a698997ee63c8dc4` |
| windows-x86_64 | `crt-v0.6.0-windows-x86_64-dev.zip` | 76605446 | `305f164dab8a4da40148ef25030075bfc9dfb4fbee62a70d3bf6ace8a75c81d0` |
| windows-aarch64 | `crt-v0.6.0-windows-aarch64-dev.zip` | 73206821 | `b4f8ec5f7e6d6e1fcc6bf03e398bae3b37b656eb4e82312e810df27bcc6e2da6` |

**Public-byte verification.** All 60 assets were downloaded without authentication into a fresh directory. Each matched
GitHub's size and digest; all 30 payload signatures verified with the key whose SPKI fingerprint is
`59218576956e493476bc36f7385d8e01a03ff9b92946a531b013ad3937d43fa2`; every `SHA256SUMS` matched; every manifest names
`18efe628` and `v0.6.0` and has the digest the staging run's verification reported. The public linux-x86_64 `bin/curl`
reports curl 8.24.0, mbedTLS 3.6.7, zlib 1.4 and fetched `http://` and `https://example.com/` (host CA file). The
`curl` checks on the other hosts ran on the [rehearsal drafts](#dev-sdk-060-candidate-qualification-r06-02-2026-12-10),
not on these archives.

**Exercised combinations** (consumer smoke of the production staging runs: the published CLI installed the archive and
built, tested and ran C and C++, cold and warm): linux-x86_64 CLI `v0.1.0-preview.20261116.linux-x86_64.1`,
linux-aarch64 `v0.1.0-preview.20261116.linux-arm64.1`, macos-aarch64 `v0.1.0-preview.20261117.macos-arm64.1`,
windows-x86_64 `v0.1.0-preview.20261117.windows-x86_64.1`, windows-aarch64 `v0.1.0-preview.20261118.windows-arm64.1`
(the pins in [`sdk-pins.json`](../../.github/ci/sdk-pins.json)). The Host Tools and port replay recorded for 0.5.0 was
not repeated for 0.6.0.

**Incident.** The first linux-x86_64 finalizer run
([48455237150](https://github.com/webos21/crt/actions/runs/48455237150)) refused: saving the signed drafts in the web
editor had turned the notes' line endings into CRLF on all five, as in 0.5.0. The approved LF bodies were restored by
release ID, sending the original tag, commit and title; asset IDs were unchanged and the finalizer then passed.

## Windows ARM64 console Ctrl-C Dev SDK replacement (2026-12-12)

[`v0.6.0+windows.arm64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bwindows.arm64.2)
is the Windows/aarch64 Dev SDK replacement for the console Ctrl-C fix. Its tag points to
`3d051f66e499b5d87d2c493d10a5165353a767c0` (CRT [#71](https://github.com/webos21/crt/pull/71)).
Version `v0.6.0`, profile `dev` and stage `02-cxx` identify the package.

[Staging run 48922249903](https://github.com/webos21/crt/actions/runs/48922249903) verified the exact package
with the publisher-verified CLI `v0.1.0-preview.20261118.windows-arm64.1` on native Windows ARM64. The CLI
installed the SDK and built, tested and ran C and C++ projects. Each cold build executed three actions and
each warm build reused all three. The owner approved the draft and signed the six payloads offline.
After upload, 40 CRLF line endings in the notes were restored to LF by release ID. The restored body SHA-256
`a487e2fb070625f0bc39b7a5967128e3d43be26aeed61b78f4f08064d1de9490` matched the stage receipt.
[Finalization run 48937329338](https://github.com/webos21/crt/actions/runs/48937329338) passed the separate
`release` approval and published the draft.

A fresh unauthenticated download of all 12 files matched the signed draft and public asset inventory.
Each detached RSA-PSS signature was verified with publisher SPKI SHA-256
`59218576956e493476bc36f7385d8e01a03ff9b92946a531b013ad3937d43fa2`.
The manifest, checksum file, archive, contract, and recomputed installed content passed `tools/ci_sdk_release.py`
verification. Installed content SHA-256 is `777b0f1cbfb8f8a7fff2ae028c3b8d89b9669ddbbf7722c7a9ee51f3161aa352`.

| Payload | Bytes | Payload SHA-256 | Detached signature SHA-256 (256 bytes) |
| --- | ---: | --- | --- |
| `crt-v0.6.0-windows-02-cxx-source.tar.xz` | 9133792 | `d0effc49f9a6a550bbf10bd122a73c4bcbf69221e13bf44d5224e91883db8db2` | `3a5383c0a3bb20cff01cefce7b1da81ce8d811d796f60b34fdd4c2f0228dd337` |
| `crt-v0.6.0-windows-03-gfx-simple-source.tar.xz` | 136596 | `1898773878c2cf88137da1e369925ad704f9855da2c471b017de73b02ecc7b15` | `7cb92ee139289e5f0328abbc83c601f505413a420fee8ac49e15f245d235768e` |
| `crt-v0.6.0-windows-aarch64-dev-toolchain.json` | 441934 | `313e6f2cd417092fcfa05544208a675a83b42c26bce11823104ee77a41b8ea20` | `d9f323d727a195f25ec831e1cc1ebebcabc3f9b7e9948e736391ce38b40838ba` |
| `crt-v0.6.0-windows-aarch64-dev.zip` | 73262261 | `235fce0d2290d17753693e6c3a998e5a2fb5185816d86e2b216a2ccc703e9bec` | `b3059a4286c5e8be32bee028a45879771d17a734dc9a71599ca5638882ca8f11` |
| `release-manifest-dev-windows-aarch64.json` | 1616 | `2830e2caef8741519324e9ebd6e4200cb749797c77ee23c0f0713efe09a6c854` | `b6f38017cc4d1ad0f3fc62c4f45812d380e533f5dfcca2503e462f0813bad159` |
| `SHA256SUMS-dev-windows-aarch64` | 436 | `ed75d947c75e15bead0e9e92cd1ca3943678ff7581c4b38e169c3e6cea99fcf3` | `877daf80e7e377c77933cc7c4ea3c1944aaa2168c1a48218a6dba2a1190f4e17` |

The [CLI cancellation replay](https://github.com/webos21/crt-cli/actions/runs/48920733831) exercised the corrected
candidate SDK on both Windows architectures. The first ARM64 zlib rerun hang remains open in the
[consumer acceptance record](https://github.com/webos21/crt-cli/blob/e8f0564a52af9c1529b8f8995c6b88f8bc615981/docs/acceptance/ci_acceptance.md#windows-console-ctrl-c-candidate-cli06-01-2026-12-11).

## Windows x64 console Ctrl-C Dev SDK replacement (2026-12-12)

[`v0.6.0+windows.x64.2`](https://github.com/webos21/crt/releases/tag/v0.6.0%2Bwindows.x64.2)
is the Windows/x86_64 Dev SDK replacement for the console Ctrl-C fix. Its tag points to
`3d051f66e499b5d87d2c493d10a5165353a767c0`, the same producer commit as the ARM64 replacement.
The SDK is `v0.6.0`, profile `dev` at stage `02-cxx`.

[Staging run 48937579901](https://github.com/webos21/crt/actions/runs/48937579901) installed the exact package with the
publisher-verified CLI `v0.1.0-preview.20261117.windows-x86_64.1` on a native x64 Windows runner. Both C and C++
projects built, tested and ran. Each cold build executed three actions and each warm build reused all three.
The owner approved staging and signed the six files offline. The 40 CRLF line endings in the draft notes were
restored to LF. The restored body SHA-256 `b2a4c80d0bdf2c098d1211c8430ad554c1160fbcea97c261da30d54b448e5bab`
matched the stage receipt. [Finalization run 48941218902](https://github.com/webos21/crt/actions/runs/48941218902)
passed the separate approval and published the draft.

An unauthenticated download of all 12 files matched the signed draft. All six detached RSA-PSS signatures verified
against publisher SPKI SHA-256 `59218576956e493476bc36f7385d8e01a03ff9b92946a531b013ad3937d43fa2`.
The manifest, checksum file, archive, contract and extracted SDK passed `tools/ci_sdk_release.py` after publication.
Installed content SHA-256 is `0f6e1a9c8fc4ebd256aaa2db30fe3840b4acb32e404bc265dbb2a80215035bf0`.

| Payload | Bytes | Payload SHA-256 | Detached signature SHA-256 (256 bytes) |
| --- | ---: | --- | --- |
| `crt-v0.6.0-windows-02-cxx-source.tar.xz` | 9133792 | `d0effc49f9a6a550bbf10bd122a73c4bcbf69221e13bf44d5224e91883db8db2` | `f4104a5a7b9a1128cb09dc2e66c689995702b8d84181ba48cc46d1d8b72ba9c8` |
| `crt-v0.6.0-windows-03-gfx-simple-source.tar.xz` | 136596 | `1898773878c2cf88137da1e369925ad704f9855da2c471b017de73b02ecc7b15` | `5d3151a1092ecbda1902b61e191dba8a5eb730dc7ea2ad1f3e4b34aa68e17f11` |
| `crt-v0.6.0-windows-x86_64-dev-toolchain.json` | 441127 | `ea6d978c6f9496d17fcda746a1729caf372879399c5befa3b88fb794ae6565ac` | `d1168187ba003707a4aeb056b0df0d2b5db58a56ebc9616801f01ecd931df564` |
| `crt-v0.6.0-windows-x86_64-dev.zip` | 76669219 | `007f8eff6173b48dd211ef9580a7d79503c887d8047ac4507d26bf2f6723ec6c` | `f8209be58d3159673f3e1d8dc2ea0f308a3404a0a33eeefc1688a47549d5afb2` |
| `release-manifest-dev-windows-x86_64.json` | 1611 | `4b5d33b217795f0a4f9aa8e806680d3247242dabb4b2b82b1677e0b4549c8988` | `47b7e9263f05fce0bacb51c43dca302fa0ed51510f66c4c36ef2dd13c3525c37` |
| `SHA256SUMS-dev-windows-x86_64` | 434 | `41c9615679e6688574276190f37fd668227052073e34e522763c3eb408f8cc3d` | `fb79cb9a4e04dd69d2a59c56687a1d6c68e5e1ac617fb3569f5d4575a09a480a` |

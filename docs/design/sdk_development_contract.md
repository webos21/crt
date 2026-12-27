# CRT SDK Development Contract

Design baseline: 2026-10-20. This document defines the **target contract**
between SDK producers and `crt-cli`/`crt-studio` consumers. It does not claim
that the proposed bundles, manifest extensions, profiles, or CLI commands
already exist or have been released. Current distribution procedures and
measured acceptance evidence belong to the
[distribution guide](../guides/distribution.md) and the relevant acceptance documents.

Related designs: [CRT-CLI](crt_cli.md), [CRT Studio](crt_studio.md).

## 1. Purpose and Product Boundaries

Developers should build CRT applications without copying startup sources or
manually assembling `-ffreestanding`, `-nostdlib`, sysroots, C++ exception
options, link order, or DLL/worker paths. The authoritative rules belong to
the **SDK wrappers, toolchain, and deployment contract**, not the CLI.

| Repository/product | Owns | Does not own |
| --- | --- | --- |
| `webos21/crt` / SDK | libc/PAL, C++ runtime, GFX/Media/UI/Web, startup, wrappers, host tools, official port recipes and technical validation | IDE policy, CLI project UX |
| `webos21/crt-cli` | SDK installation/selection, development environments, port resolution/local builds, project build/run/package | A separate implementation of CRT ABI/link rules |
| `webos21/crt-studio` | CRT-native IDE and editing/debugging UX | A duplicate SDK installer or recipe engine |

The separate CLI repository now contains a bounded native bootstrap and the
Studio repository remains design-only. Their local designs own
subsequent product decisions; CRT's CLI/Studio documents retain the original
integration baseline. Initially, develop `crt` and `crt-cli` together; Studio
workflow integration follows available CLI capabilities.

Build dependencies flow from Studio to the public CLI contract/SDK and from
the CLI to the SDK. Consumer bug reports and requirements may flow back to the
producer, but CRT runtime builds must not require CLI or Studio sources.
Product assembly jobs that bundle an external CLI remain separate from
runtime/SDK production jobs.

## 2. SDK Stages and Port Packages Are Different Layers

Keep the existing cumulative stage IDs. User-facing descriptions such as
`gfx-ui` or `libc++` do not introduce new stage IDs. A profile is only a UX
name that selects an existing stage.

| Proposed profile | Existing stage selected | Cumulative content |
| --- | --- | --- |
| `c` | `01-c` | libc/libm/libdl, PAL, startup, shell and utilities |
| `cxx` | `02-cxx` | C plus imported libc++/libc++abi/libunwind |
| `gfx` | `03-gfx-simple` | C++ plus window/input/software framebuffer |
| `media` | `04-gfx-media` | Simple graphics plus Skia/GPU/FFmpeg/media |
| `ui` | `05-ui` | Media plus CRT-owned UI and private LVGL |
| `web`, `full` | `06-web` | UI plus WebKit/JSC/WebView and helper processes |

Initially, download **existing, validated cumulative archives**. A C++
developer must not have to download WebKit. Adding an upper stage means
installing/selecting a separate immutable SDK, not overwriting an existing
SDK. Check actual manifest options/capabilities even for the same profile;
a profile name alone does not prove that an optional feature is enabled.

Each project selects an exact SDK version/profile/target/content identity;
different projects may select different SDKs without changing one another.
SDK profiles describe content/capabilities, independently of Debug/Release
build settings. CLI owns storage/acquisition and now selects shared immutable
SDK payloads with exact project references. First configure/build acquires a
missing SDK; new creates sources without downloading one. Handoff/test copies
remain separate from an implemented general project-local storage mode. Neither storage optimization nor CLI self-upgrade may silently
change a project's lock or assemble an unvalidated runtime/ABI mixture.

Distinguish the following concepts:

- SDK: one validated runtime/ABI combination. Do not mix arbitrary `libc` and
  `libc++` versions.
- Port: an external library added above the SDK, such as the existing zlib,
  `sqlite-amalgamation`, and libpng recipes. Upstream versions and recipe
  revisions have separate identities.
- Host tools: mksh/toybox/awk/make and generators that **execute on the build
  machine**.
- External toolchain: Clang/LLD and required OS/vendor SDKs; SDK-producer
  CMake/Ninja and optional port generators are separate roles.
  Preserve the existing policy of not bundling compilers in CRT SDKs.

SDK production order, port dependencies, and deployment runtime closures are
separate graphs. A recipe's `make` dependency, for example, is a host
execution requirement, not an application link library. WebKit's private
Skia/OpenSSL/FFmpeg dependencies do not automatically become public port packages.

Future SDK delta-component archives require explicit file ownership,
duplication/conflict, alias, license, and runtime-closure rules. Components
assembled from the same approved build must have the same byte/alias inventory
as the cumulative archive. This optimization is not a prerequisite for the
initial CLI or source-first port engine.

## 3. Existing Foundations and Required Extensions

| Existing foundation | Initial consumer use | Additional contract needed |
| --- | --- | --- |
| `manifest.json`, `VERSION`, `crt-toolchain.cmake` | SDK-only CMake configuration after stage/target/capability checks | Machine-readable development contract and compatibility negotiation |
| `tools/crt-cc`, `crt-c++`, platform launchers | Delegate startup/sysroot/ABI/link policy | CLI diagnostics and tool-selection adapters |
| `tools/crt-env.*`, `tools/crt-target.sh` | Interpret existing environment/target information | Independent host/target selection and explicit environment profiles |
| CRT shell/tools in `system/bin`, `bin`, `usr/bin` | Preserve the existing rootfs namespace | Independent Host Tools Bundle and host execution manifest |
| `porting/recipes/*.json`, tests/shims, packaged port driver | Reuse recipe execution and validation | Versioned registry, dependency-role separation, immutable store |
| SDK examples and upper imports | Technical baseline for external project templates | Public target inventory and transitive dependency contract |
| `verify_dist.py`, ELF/Mach-O/PE and Host ABI checks | SDK/application/port validation foundation | Stable consumer interface for port/runtime closures |

Reusing existing APIs/wrappers does not make internal Python module APIs or
build trees public contracts. The owner selected native CLI execution on
2026-10-28. CLI control/self-build and generated app build/test/run consume declarative SDK policy and invoke
LLVM directly, with no Python/shell/CMake prerequisite. CRT SDK production
keeps its existing tools. A native port-recipe executor must preserve reviewed
JSON semantics and fixtures; optional upstream shell/make tools remain explicit.

## 4. Proposed SDK Build Contract v1 Contents

Do not silently change existing `manifest.json` semantics or the stage recipe
schema. Introduce the development contract through a versioned sidecar
(proposed path: `share/crt/contracts/development.json`) or an explicitly
versioned manifest extension. The location/schema require joint review during
the first implementation.

The first **packaging profile** now occupies that path (see the implementation
boundary below). It is not the general SDK Build Contract v1 specified by this
section; CLI adoption and the remaining build/run/capability fields stay open.

The producer must supply at least:

1. **Identity:** source commit, release/build ID, stage, target OS/architecture,
   archive digest/size, and SDK content fingerprint. Normalize input aliases
   such as `x64/amd64/arm64`, but record existing canonical architecture IDs
   in locks.
2. **Compatibility:** contract schema/version, capabilities and link modes,
   minimum OS, compiler/OS SDK requirements, C/C++ runtime and exception/TLS ABI
   conditions. Do not assume an as-yet undefined public `crt_abi` number
   exists. Conservatively bind v1 compatibility to exact SDK content identity.
3. **Build:** SDK-relative wrapper/toolchain paths, language standards,
   startup/link modes, declarative native compiler/link arguments, optional
   CMake compatibility interfaces, and
   compiler-rt requirements.
4. **Run/deploy:** runtime libraries, aliases, workers/resources by executable
   type, package-local search policy, and explicit OS/framework/driver
   prerequisites.
5. **Host execution:** host tuple, tool/applet names and actual paths,
   interpreters/runtime closures, CRT rootfs requirements, and native
   generator/external-tool roles.
6. **Provenance:** redistributed dependencies, source hashes, notices/SBOM,
   source offer and source correspondence, following existing production and
   verification policy.

Record normalized paths relative to installation roots. Keep actual host
absolute paths only in local execution records for selected external tools.
`latest` and Git branch names are not artifact identities; a checksum alone
does not authenticate the publisher. Do not claim signing/provenance
mechanisms are available before they are implemented.

SDK wrappers select `crt1.o`, Windows DLL startup, and other startup artifacts
by purpose. Do not require users to copy/compile `crt0.c`. Preserve the
Windows C++ DWARF/Itanium/libunwind contract; do not mix MSVC/GNU C++ runtimes.
Allow CRT-controlled OS boundaries, not convenient exposure of host standard
headers/libraries.

### Linux C static/shared provider policy (Tranche 6.4, 2026-11-20)

For native provider format 1, `executable-static.link_c` selects SDK
`libc.a`/`libm.a`/`libdl.a`; `executable-shared.link_c` selects the corresponding
SDK `.so` files. Both executable modes retain `crt1.o` and
`crt1_init_array.o`; `shared-library.link_c` uses the existing PIC/DSO policy
without executable startup. The wrapper honors `CRT_RUNTIME_LINKAGE`, falling
back to the legacy `CRT_CXX_RUNTIME_LINKAGE` hint and then `static`. The exporter
supplies these hints; native application builds consume its declarative argv,
without executing the wrapper or adding corrective compiler flags in the CLI.

Shared executable search order preserves explicit project/port library paths
before the SDK `lib` fallback. A matching host SONAME is not an acceptable
substitute for an SDK or explicitly selected port provider. Shared project,
SDK and port libraries require a shared-runtime executable across the complete
project dependency closure; unsupported static-runtime/shared-library mixes
must fail before configure publishes a binding or build creates outputs.
Choosing SDK static libraries with a shared runtime remains supported.

The Linux collector executes the installed C policy against static/shared SDK
zlib, a project DSO and an explicit same-SONAME provider before accepting assets.
Link maps, ELF dependencies and actual loaded images must agree. This changes
policy argv and validation, not the provider/lock schema or public ABI.
[Native Linux evidence and remaining qualification](../acceptance/sdk_split_acceptance.md#linux-pure-c-shared-provider-correction-2026-11-20)
limit the current acceptance: an unpromoted dirty packaging candidate does not
qualify a clean new SDK or other native hosts.

## 5. Host Tools Bundle

### Adopted Native Consumer Boundary (2026-10-29)

Consumers minimize OS/architecture preprocessor branches and use the public
CRT/POSIX PAL. Missing neutral queries are producer-owned
[CRT extensions](platform_queries.md), not private headers or direct host API
declarations in the CLI. The common default SDK store is
`$USER_HOME/.crt/sdks/` on Linux, macOS and Windows; this supersedes earlier
per-OS CLI data-root proposals for SDK installation.

The experimental native provider format **1** adds independent target kinds
(`executable`, `static-library`, `shared-library`) and runtime linkage
(`static`, `shared`) plus producer-owned artifact/library choices and argv.
The CLI product's single-executable goal does not restrict application outputs
to static executables. Shared libraries use PIC/shared-runtime policy; an
explicit native archiver is pinned for static libraries. This is still not the
general SDK Build Contract v1. Old format-0 providers are not silently upgraded.
Uncommitted producer candidates require explicit local dirty-SDK opt-in and
retain their true provenance/full inventory; no release/pin promotion follows.

An independent bundle is a **new distribution design**. Do not arbitrarily
move existing tools out of SDKs or flatten everything into one `bin/`.
Preserve `/system/bin`, `/bin`, and `/usr/bin` as interpreted through
`CRT_ROOTFS`, together with wrapper/native-tool invocation relationships.

For each host OS/architecture, inventory:

- mksh and its `sh` aliases, toybox and supported applets, separate awk and GNU make.
- Each applet's alias type/target, executable permissions, file hashes, and
  runtime-library closure.
- Required native-tool bridges, wrappers/configuration, and each tool's
  source/license/provenance.
- POSIX/native path conversion rules and writable scratch/rootfs locations.

Bundling toybox does not provide every Unix command or make. Enumerate commands
and support according to the [applet status](../porting/toybox_applet_status.md).
Test alias/launcher behavior through actual native processes.

Windows build/source-stage hosts retain **Developer Mode as a mandatory
constraint**. Do not replace real symlinks with MSYS markers, shortcuts, or
deep copies, and do not let the CLI change this setting automatically.
Do not promise a new alias mechanism without separate validation.

Independent-bundle acceptance first requires mksh/awk/make and applet execution
and configure-like child-process creation without a target development SDK or
CRT source/build tree. The separate zlib static/shared build-and-run gate
requires a pinned target SDK, but no CRT source/build tree; host tools must
remain selected independently of that SDK. Also test paths containing spaces and
Korean characters, colliding DLL/tool names on PATH, and update failure/recovery.
Do not claim unfinished process-signal or interactive job-control capabilities.

Host tools must match the execution host. Do not execute make/scanners from an
aarch64 target SDK on Linux/x86_64. Run target-compiled test binaries only during
native validation or through an explicitly supported runner.

## 6. Bootstrapping a CRT-built CLI

Linking the CLI against CRT is different from requiring a development SDK at
runtime. Initially, build the independent `crt-cli` repository against a pinned
SDK and distribute a **bootstrap archive containing the CLI and its actual
minimal runtime closure**. Users must be able to extract it with OS facilities,
run the CLI, and install SDKs.

```text
CRT source -> approved SDK + Host Tools
                     |
pinned crt-cli source + pinned SDK -> CLI bootstrap archive
                                             |
                                 installation/management without an SDK
```

### Full SDK and Development SDK (adopted direction, 2026-10-22)

Building the CLI needs a development SDK; running it must not. For each native
pair CRT therefore produces two kinds of SDK, plus a runtime closure, from the
same sources, stage outputs and port recipes:

| Artifact | For | Content |
| --- | --- | --- |
| **Full SDK** | End users and CRT application developers (installed by the CLI) | The existing validated cumulative stage archives `01-c` .. `06-web`; "Full" is `06-web`, which also carries the Development SDK's cJSON, nlohmann/json and xz ports from the next release |
| **Development SDK** | `crt-cli` developers and CI | The `02-cxx` stage plus zlib, Mbed TLS (including SHA-2), libcurl, cJSON (static/shared), nlohmann/json (header-only), and xz/liblzma (`archive-xz-1`), with startup, toolchain files and notices. No graphics, media, UI or Web content |
| **CLI executable/runtime closure** | End users, no SDK installed | Single-executable distribution is the goal; CRT supplies static/shared libraries and the closure contract, while CLI owns linking, resources and packaging policy |

The Development SDK is a reduced packaging of verified `01-c`/`02-cxx` and port
outputs, not a second build system, ABI or recipe set, and it is not a cumulative
prefix of `03-gfx-simple`. Its manifest keeps `stage: 02-cxx` with the ports as
declared redistributed dependencies; the `dev` profile identity belongs to the
development-contract sidecar, not to a new stage ID. Its shared runtime files
(libc, libm, libdl, libc++, libc++abi, libunwind and their startup objects) must
be byte-identical to those of the Full SDK from the same release. The ports are
produced and validated by CRT; `crt-cli` neither ports them nor vendors CRT
headers or libraries, and consumes only the pinned Development SDK identity.
The runtime closure is computed from the CLI's actual ELF/Mach-O/PE imports,
never from a guessed list. The product target is one CLI executable with
non-OS CRT/C++/HTTP/TLS dependencies linked into it, subject to native technical
validation. Declared OS/PAL dependencies remain allowed. External LLVM, SDKs
and host tools remain separate build assets, not contents of that executable.
A minimal static-link feasibility check starts in D0; SDK-free native execution
and real HTTPS remain D1 gates. An unproven or failed single-file target must
be recorded as a gap, not silently replaced by a passing dynamic-bundle claim.
Existing dynamic SDK/runtime evidence remains valid for its original scope.

The owner-approved criterion allows OS dependencies, data/cache/certificates,
previous versions and temporary update helpers, with no permanent auxiliary
launcher. Exact trust provisioning, notices/resources and update activation
still require CLI-owned implementation and native evidence. No CA bundle is baked
into the curl port. The producer reference contract requires a **consumer-supplied
explicit CA file**, peer verification and hostname verification. It does not
inherit ambient CA environment variables or disable verification. The eventual
CLI trust-store selection, distribution and updating policy remain CLI work.

#### Implemented packaging profile boundary

The producer's `share/crt/contracts/development.json` uses `format: 1` and
`profile: dev`; this version belongs only to the reduced packaging profile,
not to SDK manifest format 1, stage recipe version 2, port recipe version 1,
or the proposed general development contract. Manifest `stage` remains
`02-cxx`. Current fields describe target/version, producer and base-source
identity, retained compile provenance, the base-manifest SHA-256, inherited
runtime digests, explicit-CA policy and SDK-owned consumer compile options.
Unknown predecessor identity is retained as unknown, not guessed from HEAD.
Metadata-only retries must not upgrade unknown/dirty compile provenance into
a clean build. `verify_dist.py --profile dev` checks this profile and the
ordinary distribution gates together.

Linux shared C++ consumers use the OS ELF interpreter for TLS.
The TLSDESC policy in [C++ runtime design](cxx_runtime.md#linux-shared-runtime-loader-imports)
removes the former explicit loader import; the interpreter prerequisite remains.
The canonical `linux-elf-loader` prerequisite therefore starts at `02-cxx`
and is inherited by the Development profile and all later Full stages.
Its component is selected by target architecture and stays outside the SDK.
This corrects an earlier declaration limited to `06-web`, without adding
host libc dependencies or a new schema version. Producer/verifier migration
requires regenerating older candidates; CLI/Studio adoption remains separate.

The shared networking build and dependency-record implementation is the same
one used by `04-gfx-media`. No graphics/media/UI/Web dependency is installed.
Windows consumers see the bundled C libraries in the POSIX/Bionic persona they
are built with, rather than host Winsock headers, and `consumer_compile_options`
is empty on every target (capability `public-header-persona-1`). The persona is
scoped to the headers whose declarations change with the Windows platform macros
(`curl/curl.h`, `mbedtls/platform.h`): CRT-owned shim headers drop `_WIN32` and
its aliases only while the upstream header, kept byte for byte beside it as
`*_crt_upstream.h`, is parsed, and libc++ is made to decide its own persona
first. The consumer keeps `_WIN32`, as libc++ (`std::filesystem::path` is
`wchar_t`) is built for it; the former global `-U_WIN32 ...` option made the
consumer's `path` a `char` string against a `wchar_t` library, which linked and
returned wrong paths. The profile records each shim and the digest of its
upstream header (`public_header_personas`) and `crt_dev_profile.check` verifies
them. Windows zlib's `.so` spelling is intentionally preserved:
the shared-runtime check reads PE's DLL characteristic instead of mistaking
an import archive for a DLL. The profile ships dependency notices, the Apache
choice for Mbed TLS and `share/crt/development-sbom.spdx.json`; it has no FFmpeg
or WebKit and therefore no LGPL source offer for those absent components.

The local archive is `crt-<tag>-<os>-<arch>-dev.{zip,tar.xz}`, extracting to
`dev/`. Its collector emits `SHA256SUMS-dev-<os>-<arch>` and
`release-manifest-dev-<os>-<arch>.json`; `VERSION` must equal the actual tag.
`crt-dev-release` compares runtime digests and known clean source/compile
identities with the Full `02-cxx` baseline before assembly. `crt-full-release`
collects the cumulative `06-web` Full SDK through existing release/security/
source-offer gates, additionally comparing its inherited runtime with Dev.
The clean collector checkout must match the producer commit. New Full collection
also requires explicit clean creation provenance in the pinned Web source asset's
`stage.json`; old/dirty local assets are not upgraded to release-grade by a later
clean checkout. This additive source-asset fact does not change stage recipe
schema version 2 or provide publisher authentication.
The other Full stage archives remain available through their existing
procedures; this target does not weaken isolated `04` release checks. Neither
target uploads, signs, changes a tag, or grants new owner approval.

#### Install metadata (format 1, CRT 3.1)

Each SDK archive entry of `release-manifest-dev-<os>-<arch>.json` carries an `install` object computed from the
*extracted* archive (`tools/crt_sdk_install_metadata.py`): `archive_format`, `root` (the single top-level directory,
`dev`), `version`, `stage`, `profile`, `target`, `content_sha256`, `entries`/`files`/`directories`/`symlinks` (the root
counts as a directory), `uncompressed_bytes`, `max_file_bytes`, `max_path_bytes` and `max_depth` (paths relative to the
archive top). `content_sha256` is the same value as the toolchain provider's `sdk_content_sha256`: SHA-256 of the compact
inventory of files (SHA-256) and symlinks (link text), sorted component-wise and case-sensitively; directories and modes
are not part of the identity. The metadata is not a signature. A consumer pins the manifest's digest, takes the archive
digest and size from it, bounds extraction by the numbers before starting, and proves afterwards that exactly this tree
arrived (`crt-cli sdk install --release-manifest`). Format changes bump `format`; consumers refuse unknown formats.
Development SDK metadata keeps this form. The original published Full SDK
archives do not carry it; new Full candidates use the binding below. This
does not make the current Dev-only CLI accept a Full archive.
On Windows the Development archive is a zip and the xz runtime is `bin/liblzma-5.dll` with the import libraries `lib/lzma.lib`/`lib/liblzma.dll.a` ("lzma" link name).

#### Portable toolchain contract (CRT 3.1, Stage 2)

The same archive entry names, in `contract`, another asset of the release: `crt-<version>-<os>-<arch>-dev-toolchain.json`,
the `crt.experimental.native-toolchain` format 1 document produced by `tools/export_cli_toolchain.py --portable` from the
*extracted* archive. It binds the SDK's content identity (`sdk_content_sha256` equals `install.content_sha256`; the
collector refuses a mismatch) to the compile/link argv policy and holds no machine path. On Linux it is identical to the
unflagged export. On macOS and Windows the Xcode SDK / Windows SDK import-library location is recorded as `@OS_SDK@` and
`os_sdk.kind` (`macos-xcode-sdk`, `windows-um-import-libraries`) says how a consumer finds it on its own host
(`xcrun --sdk macosx --show-sdk-path`, `CRT_WINDOWS_SDK_LIBPATH`); `external_os_sdk` is absent. The unflagged export keeps
the host-specific form for the existing replay scripts. The asset's digest and size are the manifest's; a consumer stores
the document beside the installed SDK (`.contracts/<directory>.json`) and never changes it. Collecting a macOS or Windows
release needs the same OS SDK inputs as the export (Xcode, `CRT_WINDOWS_SDK_LIBPATH`). The original Linux-first tests are
followed by [five-pair native release/consumer records](../acceptance/sdk_split_acceptance.md), including Windows/x64;
each keeps its own producer/CLI snapshot and artifacts.

#### Full profile sidecar (SDK-02.4a)

The `06-web` stage adds cJSON, nlohmann/json and xz (liblzma) after its Web
build (`tools/crt_utility_ports.py`, shared with the Development SDK), so that
WebKit and its dependencies do not configure against them. It then writes
`share/crt/contracts/full.json` (`tools/crt_full_profile.py`): format 1,
`profile: full`, with the identity, runtime digest, TLS trust and public-header
persona fields of the Development sidecar, the Development capabilities and
`crtgfx-1`, `crtmedia-1`, `crtui-1` and `crtweb-1`. `verify_dist.py` checks it.
The [five-host Full profile qualification](../acceptance/release_qualification.md#full-profile-and-utility-port-qualification-sdk-024a)
uses unpublished CI candidates, not the original public Full 0.6.0 assets.

#### Portable Full toolchain contract (SDK-02.4b)

`tools/export_cli_toolchain.py --portable --sdk-root <extracted-06-web> --output <new-json>`
exports the format-1 native vectors for the installed SDK and adds a `full`
object only for `share/crt/contracts/full.json`. Dev output has no `full`
object and keeps the same library lookup, placeholders and argv. A consumer
must select the Full profile explicitly, match its target and SDK content
identity, and reject missing Full policy or unavailable linkage. Do not fall
back to the Dev profile or an unqualified host library. Release asset binding
and CLI parsing are separate increments (SDK-02.4c and CLI P2).

- **Base C/C++.** The same `modes` carry the installed compiler's public
  headers, resource directory, exception/RTTI policy, startup objects,
  compiler builtins and libc/libm/libdl or C++ runtime link inputs.
  `static-library` archives objects only; resolve their SDK dependencies at
  the final executable or DSO link.
- **Upper components.** `full.components` names GFX window/GPU/Skia, Media,
  UI and its vector/Skia/MediaView companions, and the Web C API and header-only
  WebView. Compile with the appropriate C/C++ vector; apply a component's
  `compile_cxx` through `@EXTRA@` for its C++ sources only. If any component
  requires the C++ linker driver, use `link_cxx` even when other objects are C.
  Expand its selected `linkage` entry's ordered `link_argv` at `@LIBRARIES@`
  and pass `system_link_argv` after the expanded link command. Preserve the
  order and ELF archive group boundaries. Use one CRT linkage across the
  process: `static` selects `executable-static`; `shared` selects
  `executable-shared` or `shared-library`. The Skia companions can use
  shared UI/GFX/Media dependencies and do not embed another CRT. The vector
  companion requires the static UI closure: the shared UI library correctly
  hides its private LVGL allocator symbols.
- **OS boundary.** `full.external_prerequisites` is the packaged runtime
  manifest's list, not a list of compiler headers or link flags. Static-link
  options name only the required host frameworks or import libraries.
  Linux resolves `@HOST_LIBDIR@` to the native multiarch OS library directory
  named by `full.host_library_directory`; that token is a link-time PAL
  search path only, not a host sysroot or a process RUNPATH. macOS and
  Windows use the existing `@OS_SDK@` discovery. Shared application imports
  use the SDK's `lib/` runpath on Unix; Windows must make `bin/` DLLs
  discoverable before loading the executable or DSO. Per-component
  `shared_runtime` lists direct SDK runtime files, not the whole deployment.
- **Web.** `crtweb` has no static variant. Link only the public DSO or the
  Windows `lib/libcrtweb.dll.a` import archive, never the private WebKit
  libraries. The header-only `crtweb_view` instead launches `crtweb_host`.
  `full.web_runtime` records that host, Web/Network processes, GPU worker,
  private library directory, fontconfig and font files, notices, SBOM,
  security and source correspondence/offer. Resolve them from the installed
  SDK root and keep that layout, including symlinks. For the C API point
  `process_directory` at the recorded process directory; for WebView pass
  the recorded host executable to `launch()`. Set `FONTCONFIG_FILE` to the
  packaged config for the Web processes (use a CRT path on Windows), and
  on Windows make the recorded `worker_dll_search` directories available to
  the worker processes. A Windows application that directly imports
  `libcrtweb.dll` also needs the Web component's ordered `dll_search` before
  process startup: PE loads the private imports before `main()`. For
  applications using another build of a Web dependency (for example curl),
  use the separate-process WebView instead of mixing the two providers.
  The SDK bundles no trusted CA; supply explicit CA input to use HTTPS.
  Never use the private worker DLL directory as a generic SDK link or DLL
  search path outside the two Web launch cases.

#### Full release install binding (SDK-02.4c)

An installation candidate uses the existing Full release manifest with
`profile: full`, `target` and `source_commit` declared explicitly. Its
single native SDK asset is a `06-web/` archive. That asset's format-1
`install` object records its extraction counts, bounds and content SHA-256
plus `profile_sidecar: {path, sha256}` for `share/crt/contracts/full.json`.
The same asset's `contract` names the separate
`crt-<version>-<os>-<arch>-06-web-toolchain.json` asset. The release manifest
and SHA256SUMS cover the archive and toolchain bytes; the unpacked profile
and the toolchain inventory must agree with the extracted content identity.

Export is opt-in for local producers via `CRT_FULL_SDK_CLI_INSTALLABLE=ON`
(`crt-full-release`). The producer verifies the extracted archive, not the
build tree. Full SDK CI enables this mode for every new build and a fresh
runner verifies its asset set, extracts it with declared bounds under
independent caps, recomputes its identity and verifies the profile and
toolchain before running the native UI/Web gates. The protected release
workflow requires a matching installation binding in the qualification
receipt as well as identical asset bytes. The original Full stays a
standalone archive; missing metadata cannot promote it to a CLI candidate.
The Dev `dev/` root and manifest are unchanged. CLI adoption and publication
under a new serial follow separately.

#### SDK input to the editor workflow

The selected format-1 provider's per-mode `compile_c` and `compile_cxx` argv,
installed headers, and declared compiler resource directory supply compile
policy for editor consumers. The CLI owns the actual command expansion,
resolved working directory and per-source project arguments. Derive the
compilation database from that build plan, including on warm builds. Keep link
and archive commands out of the database. Linux may use the native driver
default for the target and explicit SDK include roots rather than emitting
a separate `--target` or `--sysroot` switch. Target identity comes from the
verified SDK selection.

The SDK content and portable contract digests, profile, target and producer
commit are available through existing metadata. The CLI owns read-only project
state and errors for missing or incompatible selections. The extension
consumes the CLI contract. See the
[installed Linux C/C++ fixture](../acceptance/sdk_split_acceptance.md#linuxx86_64-sdk-compile-policy-for-the-first-editor-workflow-2026-11-25)
for the exact tested combination and the boundary of the producer evidence.

#### Installation-time contract pin handoff (CRT 3.1)

The existing pinned release manifest already supplies the archive identity,
install bounds and referenced contract size/SHA-256. No new producer asset,
SDK payload file or metadata format is needed for the CLI's installation
receipt. CLI owns `crt-cli.sdk-install-receipt`, format 1, in its store's
`.receipts/<directory>.json`: exact SDK identity and either no contract or the
required contract's original digest. It is outside the SDK content identity.
The [consumer reference](https://github.com/webos21/crt-cli/blob/main/docs/reference/bootstrap_contract.md#installation-receipt-cli-owned-format-1)
owns its validation, lifetime and explicit repair command.

Store-based verify/fresh configure must check this installation-time pin, not
silently pin current bytes. Legacy missing-receipt stores require an explicit
repair using the original archive plus independently pinned release manifest
and its contract asset; SDK payload/identity and project locks stay unchanged.
A known pin cannot change behind that SDK identity. Producer receipt support
therefore reuses the existing format-1 assets and identity rule; it requires
focused consumer proof, not a new Full/Web build or production promotion.

This is an implemented producer candidate, not consumer adoption. The review
baselines are CRT `1033c86`, CLI `5fcdc995d231fe2f9dbab4292000a81e0b4fce93` and
Studio `27548e1c6d29b5a63d7eb6adce8aaf47b2f5d807`. The consumer ledger was read;
no lock, consumer repository or runnable compatibility record was changed.
CLI must adopt the promoted producer artifact in its own ledger, after the
remaining native gates, not label this working-tree candidate compatible.
Evidence and pending Windows/other-host gates are in the
[build-system acceptance record](../acceptance/build_system_acceptance.md).
The current split matrix and source/build-tree-hidden consumer gate are owned
by [SDK split acceptance](../acceptance/sdk_split_acceptance.md).

Do not introduce a cycle in which CRT runtime/SDK builds require the CLI.
If CRT product assembly includes the CLI, explicitly supply the external source
revision/hash and an already produced SDK. CLI source vendoring, unpinned
submodules, and sibling-checkout paths are unnecessary.

The initial implementation target is CRT-native C/C++ (C++17 baseline).
The earlier proposal requiring a host-native Go/Rust CLI is not adopted.
The C99 core policy is unchanged; CRT SDK-producer Python/CMake tools remain
allowed. This does not make them prerequisites for native CLI/app workflows.

Explicitly validate the CRT-built ports needed for minimal CLI TLS/download
support. Do not make the whole UI/Web SDK a runtime prerequisite or silently
link host libcurl. TLS trust/download-stack selection belongs to the early
bootstrap review. Windows imported DLLs must resolve during initial loading,
using validated placement such as app-local deployment. Merely placing them
under `runtime/` does not guarantee PATH-based resolution.

Bootstrap acceptance must exercise an actual HTTPS metadata fetch and artifact
download on a clean host without the development SDK, producer build tree, or
globally installed CRT DLLs. Record the shipped runtime inventory, TLS stack,
trust inputs, publisher-authentication policy, and negative cases separately
from later SDK installation/transactions. CLI's D1-07 acceptance owns these
consumer measurements; writing this requirement is not execution evidence.

## 7. Change, Validation, and Release Principles

Local producer/consumer development does not require a public SDK release.
One authorized session may work on adjacent CRT and CLI checkouts. CRT source
and build results supply producer development, candidate generation and failure
diagnosis; the CLI consumes only a produced SDK's public wrappers, headers,
libraries, toolchain and declared resources. Copy/extract the candidate to an
immutable handoff outside the producer checkout/build tree and validate the
CLI without access to those producer trees. Direct object-library links,
private headers and sibling `add_subdirectory` shortcuts do not satisfy this
boundary.

Identify each local candidate by its producer source/build provenance, actual
clean/dirty snapshot, archive size/digest and content identity, target and tools;
record the CLI snapshot and result separately. Changed inputs require a new
candidate identity and replay, not replacement under an existing identity.
Local experiment records are not promoted consumer locks or public-release
acceptance. The CLI-owned development guide describes the handoff procedure;
its `docs/compatibility.md` owns adoption and links original execution evidence.

Keep early producer/consumer changes narrow and ordered:

1. Jointly review use cases, reproducer fixtures, public contracts, errors,
   and lifetimes.
2. Test the CRT change and produce a source/content-hash-pinned SDK.
3. Run consumer tests in a CLI candidate against that artifact alone.
4. Merge CRT first, verify/promote the SDK from the merged commit, then update
   the CLI lock. A successful PR-candidate artifact does not automatically
   validate the merge-commit artifact.
5. On failure, retain the previous lock/installation. Never replace an
   existing artifact under the same identity.

CRT acceptance owns ABI/tool validation; future `crt-cli` acceptance owns CLI
installation/port/project validation; future `crt-studio` acceptance owns
end-to-end Studio UX. Joint reports link both commits, artifact digests,
host/target identities, and results without duplicating the original evidence.
Follow the [CLI joint sequence](crt_cli.md#9-joint-development-sequence)
for the detailed development order.

SDK/CLI/Studio versions and publication times are independent. Coordinate a
public SDK/CLI combination by promoting the producer artifact first, verifying
that actual artifact, then adopting its exact identity and publishing the CLI;
simultaneous public releases are not a version-pin requirement.
A consumer design or development
snapshot alone does not authorize publication. The `05-ui`/`06-web` release
tooling, source/notices/SBOM obligations and continuing security checks belong
to [Web acceptance](../acceptance/crtweb_acceptance.md) and the
[release guide](../guides/release_preview.md). Tranche 10's owner approval is
recorded there; this SDK/CLI design does not independently approve a consumer
product or publish artifacts. [TODO](../../TODO.md) owns the next producer work.

### Change Impact and First User Workflow (Adopted 2026-11-05)

Existing local Development-SDK install/portable-contract/project-selection
evidence on the five native pairs is a bounded technical baseline. Preserve
the original per-host revisions/artifacts and the later Linux-only verify
increment; documentation agreement is not a new common-latest-commit replay.
CLI owns the [execution sequence and validation gates](https://github.com/webos21/crt-cli/blob/main/docs/design/crt_cli.md#execution-priorities-adopted-2026-11-05).

Prioritize the remaining local-store contract pin/collision checks, then a
first Linux app build using an installed SDK, then explicitly pinned remote
metadata/archive/contract acquisition through the existing installer. External
LLVM and required OS SDKs remain declared user prerequisites. Dev is the current
consumer profile; generic cxx/Full selection needs its own producer/consumer
increment. Full 06-web install metadata, general updates and CLI self-upgrade
are not prerequisites for this flow or the parallel D3 zlib adapter.

CRT supplies pinned artifacts, portable compiler/recipe policy and notice/
trust metadata; CLI owns store receipts, first-build binding, downloads and
project locks. Review any changed shared format before parallel streams
implement it. The Dev SDK already ships zlib: D3 must distinguish SDK-provided
reuse from actual isolated source-build/store consumption without overwriting
SDK bytes or mixing duplicate ABIs. Its native Windows CRT-shell/make static/
shared gate remains required for full D3 closure.

Use focused module/regression checks per change, relevant consumer integration
before feature merge and native matrix gates for feature bundles/release
candidates. Parser, transaction, contract-trust, PAL/filesystem and ABI changes
still require their affected hostile-input, tamper, interruption/recovery and
native-boundary checks before merge. Other changes do not automatically reopen
an unchanged Web/GFX stack. Repeat passed gates only for changed inputs,
failures or unresolved concerns, retaining original evidence and exact identities.

A first Linux-only preview candidate qualifies its declared native scope;
existing results on other architectures are preserved rather than promoted to
new-feature support or discarded. Wider releases must qualify each advertised
pair. Current CRT CI is push/PR/manual and CLI has no CI workflow: periodic/
nightly automation needs separate implementation. General default downloads
need approved official trust inputs and actual producer promotion before
consumer adoption/publication. This planning update defines no new schema,
production pin, compatible artifact combination or release authorization.

### Common Source-stage Assets (Adopted 2026-11-02)

The owner selected **one common source asset per version, target OS and stage**,
without an architecture suffix:

```text
crt-<version>-<os>-<stage>-source.tar.xz
```

Different target architectures use the same selected archive bytes and exact
recipe size/SHA-256 for that tuple. Architecture-specific source files may
coexist in the archive; the stage build selects the appropriate implementation.
Binary SDK archives remain architecture-specific. Target architecture, external
tools and generated target configuration still belong to build/SDK identity;
they are not alternative source-asset names.

The common entry point reads the predecessor SDK's target OS/architecture to
select startup objects, compiler options, source implementations and loader
declarations. CPU-specific code remains explicitly selected inside the archive;
sharing an archive does not make binary SDKs interchangeable. A cache containing
repeated patch guards is invalid source state, not a CPU variant. The
[canonical-cache policy](cxx_runtime.md#canonical-imported-source-caches) and
[selected Linux candidate](../acceptance/release_qualification.md#common-source-candidate-selection-2026-11-02)
record enforcement and affected-scope evidence.

Freeze the CRT source revision, upstream pins, approved recipe patches,
generated source inputs and successor recipe identities before selecting the
common archive. A CPU, local cache history or compressor difference does not
permit another public payload under the same asset name. Independently
generated candidates must be compared; select and reuse the frozen common
archive rather than silently accepting different hashes. Changed selected
content requires a new version/asset identity and matching recipes, not
overwriting an already accepted or published artifact.

Old conflicting candidates retain their original provenance and hashes. They
must not both enter one promoted asset set. This naming decision does not
repair stale source caches, regenerate archives, promote a candidate or adopt
a consumer lock. Those implementation/validation steps remain Tranche 1.7;
the [comparison record](../acceptance/release_qualification.md#source-asset-comparison-checkpoint-2026-11-02)
owns the measured evidence and limits. Existing stage recipe schema version 2
and OS-only source target metadata do not change with this decision.

### Explicit developer HTTPS handoff (2026-11-06)

The [Linux technical handoff](../acceptance/sdk_split_acceptance.md#linux-pinned-https-sdk-handoff-2026-11-06)
uses existing release assets, archive install metadata format 1 and named
portable-contract assets. The release envelope has no required top-level
`format`; version 1 belongs to the selected archive's `install` object.
The [macOS replay](../acceptance/sdk_split_acceptance.md#macosarm64-selection-first-build-and-https-handoff-replay-2026-11-06)
corrected a consumer assumption about that field without changing producer
assets or assigning a new schema. CLI owns implemented source format 0 and commands/selection; its
[contract](https://github.com/webos21/crt-cli/blob/main/docs/reference/bootstrap_contract.md#explicit-pinned-https-sdk-source-experimental-format-0)
records explicit URL/CA/metadata/content pins, limits and rejection/reuse rules.
No URL channel or official publisher authority is inferred from an SDK version.
An explicit dirty developer candidate remains distinct from producer promotion
and approved public/default trust. Compatibility and native evidence stay in
the consumer ledger and linked acceptance, rather than copying its schema here.

### D3 Source-port Adapter: Producer Obligations (2026-11-06)

The CLI-owned [design record](https://github.com/webos21/crt-cli/blob/main/docs/design/source_port_adapter.md) fixes the
first slice: the reviewed `zlib` recipe executed natively on Linux/x86_64 into a separate port store. It changes no SDK,
recipe or archive format. CRT's part:

- Keep `porting/recipes/zlib.json` (`schema_version: 1`) and `crt-port-build.py` as the reference semantics and the
  differential oracle. They are not a runtime dependency of the CLI and their internal Python APIs stay non-public.
- Review the CLI's **adapter table**, keyed by the recipe file SHA-256: which `dependencies` are host tools (zlib: `make`),
  which are target ports (none), the SDK stage requirement and the supported variants. Roles must not be guessed from names;
  no field is added to the recipe JSON for this.
- Review the accepted field and placeholder subset (`@PORT_PREFIX@`, `@PORT_PREFIX_POSIX@`, `@PORT_PREFIX_MAKE@`, `@CC@`) against
  the oracle, including the generated-`Makefile` `post_configure_patch`, which is a recorded workaround and not an upstream
  source patch.
- Keep `tools/crt-cc` / `crt-c++` stable as the `CC`/`CXX` a recipe's `configure` sees until a CLI compiler bridge is
  separately adopted. Whether `crt-cc` runs under the host-tools bundle's `mksh`: shown on Linux/x86_64 on 2026-11-08 (compile/link/run with a
  bundle-only `PATH`; the linker must be passed explicitly and `make`'s `SHELL` path cannot contain spaces; CLI record
  `docs/acceptance/sdk_install_acceptance.md`). The [macOS replay](../acceptance/sdk_split_acceptance.md#macosarm64-d3-public-sdk-handoff-2026-11-09)
  also exercises the public wrapper under the independent bundle, with explicit `SDKROOT`, declared ar/sibling ranlib
  and a CLI adapter-owned relocatable install name. No `crt-cc` change was needed or made. The later [Windows/x64 qualification](../acceptance/sdk_split_acceptance.md#windowsx64-cli-source-port-implementation-handoff-2026-11-09)
  supplies its own implementation/PE/provider/oracle evidence.
- The Dev SDK's own zlib is not replaced, patched or reused as proof of a source port; any later change to an SDK-shipped
  library's bytes follows the normal change-impact policy above.

The bounded digest-keyed zlib adapter is **approved** on 2026-11-09 for the exercised
Linux/x86_64, macOS/arm64 and Windows/x64 combinations. The
[producer decision](../acceptance/sdk_split_acceptance.md#d3-adapter-contract-approval-2026-11-09)
records the reviewed fields, roles, OS policies, key/store behavior and limits; the
[CLI ledger](https://github.com/webos21/crt-cli/blob/main/docs/compatibility.md#d3-bounded-adapter-adoption-2026-11-09)
owns adoption. This is technical contract approval, not artifact promotion.

`crt_review: approved` is publication-time metadata excluded from the build key.
Existing `pending` manifests remain byte-identical and reusable with their original
project pins; do not migrate or rewrite them. Policy changes still need new keys
and affected-host evidence. Windows/arm64 D3 is a separate qualification target.

The first preview joins Dev SDK and CLI; Full delivery is not an installation
capability implied by that preview. Reuse existing Full assembly/owner approvals
for their original inputs, then recheck the final candidate's changes/validity.
D4 adds a SQLite amalgamation adapter and libpng -> zlib dependency handling;
it does not retroactively enlarge D3 or block first-preview qualification.

## 8. Cross-repository Contract Review

The local Tranche 2 increment implements a separate
[host-tools contract](host_tools_contract.md), `crt.experimental.host-tools`,
format 1. This is independent of the target SDK/native-provider formats and
has no production adoption. Producer assembly/notice evidence belongs to
[host-tools acceptance](../acceptance/host_tools_acceptance.md); CLI adoption
and native execution remain in its compatibility/acceptance ledger.

`crt-cli` owns the shared adoption record at `docs/compatibility.md` in the
[CLI repository](https://github.com/webos21/crt-cli). It links original evidence;
it does not replace producer SDK acceptance or Studio's native UX acceptance.
Keep the original design baseline separate from the exact SDK/tool artifacts,
CLI command/JSON version, and combinations actually exercised by Studio.

For changes to shared contracts, each repository's review must:

1. Identify the contract owner and the affected producer/consumer paths and
   immutable baseline commits. Record changed ownership explicitly.
2. Distinguish existing wire/schema fields from proposed versions and
   capabilities. Existing SDK manifest `format: 1`, port recipe
   `schema_version: 1`, and isolated-stage recipe `schema_version: 2` are
   separate formats, not a common SDK/CLI contract version.
3. Describe compatibility/errors/lifetimes, migration and fallback/rejection;
   link proposed commands to their actual implementation/capability status.
4. Link the owning TODO step, acceptance case/fixtures, and original native
   evidence (or **Not run**). A documentation baseline or fixture pass does
   not approve a runnable SDK/CLI/Studio combination.
5. Review affected repositories and update the adoption record through linked
   changes. Validate/promote the producer first, then update consumer locks;
   preserve previous working identities and failed results.

Apply this as a manual review checklist now. Lightweight future automation can
check pinned references, owner/version links, declared vs implemented commands,
and TODO-to-acceptance links once concrete metadata exists. Do not enforce
identical Markdown text across owners or add a second full build for doc edits.

## Experimental Native Compiler Provider (2026-10-28)

The CLI owner selected `crt.json`, C/C++ `src/main` and `src/test`, internal
compiler-driver modules and direct LLVM execution. CRT still owns SDK ABI,
startup objects, runtime order and flags. The implementation bridge is
[`export_cli_toolchain.py`](../../tools/export_cli_toolchain.py): a producer-only
migration tool captures installed wrapper argv for bounded native Linux/x86_64
and macOS/arm64
static/hosted/exceptions/RTTI policy. Python/shell remain producer dependencies;
CLI does not execute this exporter or wrappers in the app path.

The separately hashed provider `crt.experimental.native-toolchain`, format 0,
binds the existing SDK's complete inventory, clean producer provenance, wrapper
bytes and exporter hash. It stays beside the immutable SDK; exporting does not
modify or relabel old SDK content. SDK and provider identities are separate
explicit inputs. This is not the general development contract v1, a packaged
new SDK schema, three-host support or a promoted consumer lock. The CLI's
`docs/reference/bootstrap_contract.md` owns expansion/selection behavior;
`docs/compatibility.md` owns actually exercised combinations. A provider change
requires fresh consumer evidence; producer artifacts are promoted before final
consumer lock adoption. Existing wrappers/CMake consumers remain available.
The current Linux consumer record is owned by
[CLI native acceptance](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/bootstrap_acceptance.md#native-json-builder-on-linuxx86_64-2026-10-28);
its compatibility ledger records the final source commits separately from the
SDK build baseline.

Native directory-inventory replay exposed a Linux getdents64 decoding defect:
`d_type` is byte 18, not legacy record-tail padding. Fix commit `64b447b` changes
no public ABI. The Bionic reference reads the corresponding field directly
([dirent implementation](https://raw.githubusercontent.com/aosp-mirror/platform_bionic/main/libc/bionic/dirent.cpp),
[public layout](https://raw.githubusercontent.com/aosp-mirror/platform_bionic/main/libc/include/dirent.h)).
The previous Dev SDK stays immutable and failed evidence is retained. A fresh
clean-source Dev candidate is required for the native builder; no CLI inventory
workaround or host-runtime fallback is accepted.

### macOS native provider replay (2026-10-29)

The macOS variant captures the installed wrappers with an explicit Xcode OS SDK
(`external_os_sdk` and `-isysroot`) and selects real native Clang/Apple ld.
This avoids compiler-launcher SDK lookup during isolated app builds; the
captured Bionic header paths, `-nostdinc`/`-nostdinc++`, static C++ runtime order
and libc/PAL startup remain producer-owned. The OS SDK is for declared vendor
linker/libSystem discovery, not a host C/C++ runtime substitute. The provider is
still experimental format 0, separate from the immutable SDK, not general
development contract v1 or a promoted lock. Linux exports retain their original
command policy; native Linux execution of this change is not claimed here.

The CLI owner records the exact macOS candidate, source delta, native self-build,
generated C/C++ workflows, process/Unicode negatives and SDK-free runtime audit
in [macOS acceptance](https://github.com/webos21/crt-cli/blob/main/docs/acceptance/bootstrap_acceptance.md#native-json-builder-on-macosarm64-2026-10-29).
Review baselines are CRT `17de3510c37cdb07e3c5c98583b22ebe4e1463ec`, CLI
`0f14ed3bee6b6512a6969b6118dcbd82c1c564b7` plus its identified local source patch,
and unchanged Studio `27548e1c6d29b5a63d7eb6adce8aaf47b2f5d807`. SDK/port/stage
manifest formats are unchanged; CLI compatibility/adoption remains owned by its
ledger. No consumer lock, source tag or public artifact is promoted by this replay.

# CRT Development SDK {{TAG}} ({{TARGET}})

This is the native `02-cxx` Development SDK (`dev`) for the target above.
Compared with 0.5.0 it adds Windows process-signal and child-reporting
corrections (`SIGCHLD`, group `SIGTERM`, `raise()` masks, `nanosleep()` remaining
time), `setjmp()` signal-mask saving, a DNS resolver that follows the host's
servers and resolves AAAA records with TCP fallback, an explicit export list for
the Linux `libc.so`, and `bin/curl` linked with one CRT (on Windows `bin/curl.exe`
is now the real program; the 0.5.0 file was Libtool's launcher and does not run).
The bundled zlib is **1.4** and curl is **8.24.0**.
It does not include the upper graphics, media, UI or Web SDK stages.
Host Tools, the CLI and the editor extension have separate release identities.

[Producer source](https://github.com/webos21/crt/commit/{{COMMIT}}) ·
[Release page](https://github.com/webos21/crt/releases/tag/{{TAG}}).

## Downloads and trust

Verify the manifest against an independently trusted pin and verify each
required file's detached `<asset>.sig` against the independently pinned
[publisher key](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/security/publisher_signing.md).
The owner signs all six payloads offline before the separate finalizer can
publish the release. A signature authenticates its file, not the other assets
or their safety. This release is not selected implicitly by `latest`.

- Manifest SHA-256: **{{MANIFEST_SHA256}}** ({{MANIFEST_BYTES}} bytes).
- Installed SDK content SHA-256: `{{CONTENT_SHA256}}`.

{{ASSET_TABLE}}

## Qualification and limits

The release workflow independently checks the packaged bytes and uses the
target's signed CLI Preview to install those bytes and build, test and run
C and C++ projects, including warm rebuilds. See the
[qualification records](https://github.com/webos21/crt/blob/main/docs/acceptance/release_qualification.md)
for exact inputs, native host limits and the separate ABI and distribution checks.
The ABI check compares the SDK with the signed 0.5.0 release; every accepted
difference, including the 198 Linux `libc.so` names no longer exported, is
listed with its reason in the repository. Programs built with the 0.5.0 SDK
were run against the new Linux `libc.so`.
On macOS the minimum supported version is 15.0. External compiler and OS
SDK requirements are in the
[installation guide](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/guides/dev_sdk_preview.md).

zlib 1.4 changes some behavior from 1.3.1 (for example `z_off_t` is `long`
again and `deflateReset()` resets the gzip header); see the
[upstream release notes](https://github.com/madler/zlib/releases/tag/v1.4).
The packaged `curl` carries no CA bundle; pass one with `--cacert`.
This is not a blanket security qualification. Install the SDK alongside
existing versions and select the exact identity explicitly; existing project
locks do not migrate.

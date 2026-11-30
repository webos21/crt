# CRT Development SDK {{TAG}} ({{TARGET}})

This is the native `02-cxx` Development SDK (`dev`) for the target above.
The 0.5.0 source includes the signal-delivery, `fork()`, thread-lifetime,
TLS and reader-writer lock corrections recorded in the producer history.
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
On macOS the minimum supported version is 15.0. External compiler and OS
SDK requirements are in the
[installation guide](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/guides/dev_sdk_preview.md).

The bundled zlib remains **1.3.1**. This release does not include the zlib
1.4 security fixes; see the [upstream release notes](https://github.com/madler/zlib/releases/tag/v1.4)
when evaluating compressed input from untrusted sources. This is not a
blanket security qualification. Install the SDK alongside existing versions
and select the exact identity explicitly; existing project locks do not migrate.

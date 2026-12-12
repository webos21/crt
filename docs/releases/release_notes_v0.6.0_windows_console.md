# CRT Development SDK {{TAG}} ({{TARGET}})

This Windows `dev` SDK contains stage `02-cxx` and updates the 0.6.0 Windows build.
CRT handles `CTRL_C_EVENT` through its signal pump so a compatible CLI can
receive `SIGINT` while it owns a job. This build retains zlib 1.4 and curl 8.24.0.
Install alongside earlier SDK builds and select the exact content identity.

[Producer source](https://github.com/webos21/crt/commit/{{COMMIT}}) ·
[Release page](https://github.com/webos21/crt/releases/tag/{{TAG}}).

## Downloads and verification

Verify the manifest against an independently trusted pin. Verify each payload's
detached signature against the pinned publisher key.
[Publisher key and verification procedure](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/security/publisher_signing.md).

- Manifest SHA-256: **{{MANIFEST_SHA256}}** ({{MANIFEST_BYTES}} bytes).
- Installed SDK content SHA-256: `{{CONTENT_SHA256}}`.

{{ASSET_TABLE}}

## Validation scope

The SDK release workflow verifies the packaged bytes and runs the native
C and C++ installation and consumer smoke. In earlier candidate testing,
`crt-cli` built against this CRT change passed console cancellation and rerun
on Windows x64 and arm64. The second full replay passed 40/40 on each host.
An earlier ARM64 zlib rerun hung and its cause remains open.
[Native candidate evidence](https://github.com/webos21/crt-cli/blob/d4bde65ec0f80e602bb699013bb072fc6c8fda45/docs/acceptance/ci_acceptance.md#windows-console-ctrl-c-candidate-cli06-01-2026-12-11).

The published CLI 0.5.0 predates the zlib 1.4 port adapter. A compatible CLI
build and explicitly selected Host Tools are required for that port workflow.
The console test covers the native event in an isolated console. Existing
project locks continue to name the SDK content they selected.
[Installation guide](https://github.com/webos21/crt/blob/{{COMMIT}}/docs/guides/dev_sdk_preview.md).

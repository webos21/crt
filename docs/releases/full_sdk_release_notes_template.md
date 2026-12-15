# CRT Full SDK {{TAG}} ({{TARGET}})

<!-- Copy this template to a reviewed release notes file at the producer commit.
     Record the exact qualification run and host-specific limits. Keep every token. -->

The Full profile contains cumulative stage `06-web`, including CRT graphics,
media, application UI and CRT-Web. It uses an external toolchain.

[Producer source](https://github.com/webos21/crt/commit/{{COMMIT}}) ·
[Release page](https://github.com/webos21/crt/releases/tag/{{TAG}}).

## Downloads

- Release manifest SHA-256 `{{MANIFEST_SHA256}}` ({{MANIFEST_BYTES}} bytes)
- Installed SDK content SHA-256 `{{CONTENT_SHA256}}`

{{ASSET_TABLE}}

Every listed asset carries a detached signature. Follow the
[publisher signature verification procedure](https://github.com/webos21/crt/blob/main/docs/security/publisher_signing.md)
using the independently pinned key. The source bundle and stage-source archives
are included in the asset table.

## Qualification

Record the Full SDK CI run and attempt, the native build and extracted SDK
replay, the WebKit source pin and the supported host/toolchain minimum.
Describe CLI or editor compatibility only if the exact combination was replayed
and recorded by the corresponding consumer repository.

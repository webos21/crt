# WPE WebKit provenance

The CRT Web Runtime (`06-web`, [`docs/acceptance/crtweb_acceptance.md`](../../../docs/acceptance/crtweb_acceptance.md))
is a **WebKit CRT Port** (`PlatformCRT`). WPE WebKit is the reference it is built
from and compared against. This directory holds the **pin**, not the source:
no upstream source is vendored here. Native evidence for earlier pins remains
in Web acceptance. The 2.54.6 replay is tracked in
[release qualification](../../../docs/acceptance/release_qualification.md).

| Field | Value |
| --- | --- |
| Version | WPE WebKit 2.54.6, stable micro release (2026-12-23) |
| Tag / commit | `wpewebkit-2.54.6` (signature-verified annotated tag `3f11a9ff0034290a77c3b135a091f1e80f2b2819`) / `3f1dfdf6ae597b63ac06e648857e7bb259fd6767` |
| Archive | `https://wpewebkit.org/releases/wpewebkit-2.54.6.tar.xz` |
| Archive size | 49,602,648 bytes |
| Archive SHA-256 | `4f13364740c9fb2d406fb838f5d0369cfc7e9e8037fee5f42b3c7283ac36ffcb` |
| Signatures | Both detached `.tar.xz.asc` and annotated Git tag verify under key `5AA3BC334FD7E3369E7C77B291C559DBE4C9123B` (DSA-1024, expires 2027-03-16; signer Adrian Perez de Castro, not web-of-trust certified). Complete tarball/commit correspondence is measured independently |
| License | mixed per-file LGPL and BSD plus bundled components; 64 license/notice files inventoried in `license-inventory.json`; per-file headers of the product source scanned in `license-scan.json` |
| Bundled | its own Skia (milestone **154**; CRT uses m148), ANGLE, pdf.js, gtest, libsysprof-capture, xdgmime, unifdef |

`recipe.json` is the machine-readable record, including what is still unverified.
`tools/fetch_webkit.py` downloads the archive and verifies size and SHA-256
(`tools/test_fetch_webkit.py` covers it); `tools/scan_webkit_licenses.py` regenerates
`license-inventory.json` from the verified archive. `tools/fetch_webkit_commit.py
--correspondence` hashes every tarball file against the commit tree. It found
34,459 byte-identical files, 130 CRLF-only differences and zero content
differences. `license-scan.json` classifies 69,605 files from the product source.

## Why 2.54

It is the current stable series (the development series is 2.53.92 at the time
of writing). Its release notes make WPEPlatform the stable, default embedding API,
deprecate the libwpe-based API, move the web-process compositor from TextureMapper
to Skia (Cairo is removed), require Ninja, and add `WPEProcessManager` /
`WPEProcessLaunchOptions` for embedder control of auxiliary processes.
The 2.54.6 pin passes the advisory preflight through WSA-2026-0008.

## Policy

- **Never patch upstream.** A missing CRT/PAL surface is fixed in CRT
  (`AGENTS.md`). A carried patch needs a row in
  [`docs/porting/crtweb_porting.md`](../../../docs/porting/crtweb_porting.md) with its upstream
  reference and removal condition.
- **No WebKit/WPE/GLib type in a public CRT header.** `tools/verify_dist.py` will
  enforce this for the `06-web` stage as it does for LVGL in `05-ui`.
- **Security and bumps.** See Tranche 0 in `docs/acceptance/crtweb_acceptance.md`.

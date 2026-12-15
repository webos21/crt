# WPE WebKit provenance

The CRT Web Runtime (`06-web`, [`docs/acceptance/crtweb_acceptance.md`](../../../docs/acceptance/crtweb_acceptance.md))
is a **WebKit CRT Port** (`PlatformCRT`). WPE WebKit is the reference it is built
from and compared against. This directory holds the **pin**, not the source:
no upstream source is vendored here. Native evidence for earlier pins remains
in Web acceptance. The 2.54.5 replay is tracked in
[release qualification](../../../docs/acceptance/release_qualification.md).

| Field | Value |
| --- | --- |
| Version | WPE WebKit 2.54.5, stable micro release (2026-12-14) |
| Tag / commit | `wpewebkit-2.54.5` (signature-verified annotated tag `e2174b47af58a91eb3136bc16b9348bc714f8b49`) / `9210bc95b3f361491b2e5db814b4a6882807c7e0` |
| Archive | `https://wpewebkit.org/releases/wpewebkit-2.54.5.tar.xz` |
| Archive size | 49,598,020 bytes |
| Archive SHA-256 | `f9b8bad19d2873a5a433b2d69877319ad1d910cb10fce7d35e2ae8ac42f6f77c` |
| Signatures | Both detached `.tar.xz.asc` and annotated Git tag verify under key `5AA3BC334FD7E3369E7C77B291C559DBE4C9123B` (DSA-1024, expires 2027-03-16; signer Adrian Perez de Castro, not web-of-trust certified). Complete tarball/commit correspondence is measured independently |
| License | mixed per-file LGPL and BSD plus bundled components; 64 license/notice files inventoried in `license-inventory.json`; per-file headers of the product source scanned in `license-scan.json` |
| Bundled | its own Skia (milestone **154**; CRT uses m148), ANGLE, pdf.js, gtest, libsysprof-capture, xdgmime, unifdef |

`recipe.json` is the machine-readable record, including what is still unverified.
`tools/fetch_webkit.py` downloads the archive and verifies size and SHA-256
(`tools/test_fetch_webkit.py` covers it); `tools/scan_webkit_licenses.py` regenerates
`license-inventory.json` from the verified archive. `tools/fetch_webkit_commit.py
--correspondence` hashes every tarball file against the commit tree. It found
34,456 byte-identical files, 130 CRLF-only differences and zero content
differences. `license-scan.json` classifies 69,603 files from the product source.

## Why 2.54

It is the current stable series (the development series is 2.53.92 at the time
of writing). Its release notes make WPEPlatform the stable, default embedding API,
deprecate the libwpe-based API, move the web-process compositor from TextureMapper
to Skia (Cairo is removed), require Ninja, and add `WPEProcessManager` /
`WPEProcessLaunchOptions` for embedder control of auxiliary processes.
The 2.54.5 pin passes the advisory preflight through WSA-2026-0007.

## Policy

- **Never patch upstream.** A missing CRT/PAL surface is fixed in CRT
  (`AGENTS.md`). A carried patch needs a row in
  [`docs/porting/crtweb_porting.md`](../../../docs/porting/crtweb_porting.md) with its upstream
  reference and removal condition.
- **No WebKit/WPE/GLib type in a public CRT header.** `tools/verify_dist.py` will
  enforce this for the `06-web` stage as it does for LVGL in `05-ui`.
- **Security and bumps.** See Tranche 0 in `docs/acceptance/crtweb_acceptance.md`.

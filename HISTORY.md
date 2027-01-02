# HISTORY: CRT Resolved Work Log

Reverse-chronological record of completed work on the CRT shell/rootfs/porting
loop and PAL, one dated entry per resolved item (grouped by the commit(s) that
landed it). Current/open work lives in `TODO.md`. This file contains the
current month's detailed entries. [December](docs/history/HISTORY-2026-12.md)
and earlier months are in the
[monthly archive](docs/history/README.md), with pinned Git sources and recovery
instructions. Dates are the git author date of the commit that introduced or last
substantively updated each entry, so an entry whose investigation spanned
multiple days is dated by its span (`start..resolved`) or by its last
substantive update.

## 2027-01-02

### Keep `/`-rooted paths `/`-rooted in Windows `realpath()` so WebView draws text

The released Windows x64 Full SDK 0.6.0 serial 2 WebView painted pages without
any text. `share/crt/web-fonts.conf` names its fonts relative to itself, and
fontconfig resolves that through `realpath()`, which returned `C:\...` for a
`/c/...` input. Fontconfig takes only `/`-rooted paths as absolute, so it looked
under the current directory and registered no fonts. `realpath()` now answers a
`/`-rooted input with a `/c/...` result; drive-spelled and relative inputs are
unchanged. `opendir()` resolves the host path itself, because it passes that
path to Win32.

The gates had not caught this: the browser observer rewrote the relative
`<dir>` to an absolute path, and the sample checked only a background pixel. The
observer now runs the shipped configuration with `HOME` in its run directory,
and the sample requires dark heading pixels (`text=pass`).

Verified on Windows x64 (LLVM 22.1.8): the extended `file_path_test` failed
before each of the two libc changes and passes with them, and 198 core tests
passed. One earlier full run hung in `syscall_futex_test`; it passed five runs
alone and in the repeated full run. With a copy of the released Full SDK and the
rebuilt sample, the observer reported `text=FAIL` with the released `libc.dll`
and passed with a Release `libc.dll` from this change. Linux, macOS, Windows
ARM64 and a new SDK were not run or produced.

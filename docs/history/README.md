# Monthly history archive

The root [HISTORY](../../HISTORY.md) retains the current month's detailed
completed work. Closed months are summarized here, preserving decisions, root
causes, validation evidence, and limitations rather than every debugging step.

| Month | Source and scope |
| --- | --- |
| [July 2026](HISTORY-2026-07.md) | Git-log backfill: 117 commits, July 27–31. The original work log has no July entries. |
| [August 2026](HISTORY-2026-08.md) | Original work log, August 2–31: shell/PAL/porting, imported C++, graphics foundations. |
| [September 2026](HISTORY-2026-09.md) | Original work log, September 1–30: isolated SDKs, graphics/media, and UI Tranches 0–3. |
| [October 2026](HISTORY-2026-10.md) | Original work log, October 1–31: UI, WebKit, SDK build and release qualification, native CLI and PAL. |
| [November 2026](HISTORY-2026-11.md) | Original work log, November 1-30: common SDK sources, Host Tools, signing, PAL fixes and the 0.5.0 rehearsal. |
| [December 2026](HISTORY-2026-12.md) | Dev and Full SDK releases, ABI and signal gates, UI/Web qualification and the Windows long-temp fix. |

## Exact source and recovery

The immutable August/September pre-archive source is commit
`4e5eead68048723c37e46c22d80bca43915ac093`:

- [Original August record, lines 12620–23242](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md#L12620-L23242).
- [Original September record, lines 1108–12619](https://github.com/webos21/crt/blob/4e5eead68048723c37e46c22d80bca43915ac093/HISTORY.md#L1108-L12619).
- [Original October record, lines 1262–5966](https://github.com/webos21/crt/blob/88b172cf153a8b786fc98a8e17872ebce8b0efa2/HISTORY.md#L1262-L5966),
  from pre-archive commit `88b172cf153a8b786fc98a8e17872ebce8b0efa2`.
- [Original November record, lines 90-1846](https://github.com/webos21/crt/blob/9ab11eda0da0dd5bc9895fb5aa63c74af515901d/HISTORY.md#L90-L1846),
  from pre-archive commit `9ab11eda0da0dd5bc9895fb5aa63c74af515901d`.
- [Original December record, lines 40-1318](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L40-L1318),
  from pre-archive commit `317d49bcdc73bb255c0dc320a34209dd90e46d77`.

From a checkout containing that commit, recover the complete source without
changing the working tree:

```sh
git show 4e5eead68048723c37e46c22d80bca43915ac093:HISTORY.md > /tmp/crt-history-before-archive.md
```

Select a month (the source is reverse chronological):

```sh
sed -n '/^## 2026-08/,$p' /tmp/crt-history-before-archive.md
sed -n '/^## 2026-09/,/^## 2026-08/{ /^## 2026-08/q; p; }' /tmp/crt-history-before-archive.md
git show 88b172cf153a8b786fc98a8e17872ebce8b0efa2:HISTORY.md |
  sed -n '/^## 2026-10-31$/,$p'
git show 9ab11eda0da0dd5bc9895fb5aa63c74af515901d:HISTORY.md |
  sed -n '90,1846p'
git show 317d49bcdc73bb255c0dc320a34209dd90e46d77:HISTORY.md |
  sed -n '40,1318p'
```

Read the complete dated entry, including later corrections, before reusing a
root-cause claim. For actual reproduction, inspect the implementation revision
named by that entry and its recipes/presets, then build in a separate checkout
with the recorded host/device/toolchain prerequisites. An archive snapshot is
a source citation, not a claim that its code reproduces every earlier bug.
Source archives without Git can use the immutable links above. Historical
commands and paths in that original file intentionally retain their old names.

## Maintenance

Archive a completed month only after comparing its summary with the detailed
record. Preserve the final cause/decision, rejected or superseded explanations,
regression or acceptance entry points, host/configuration limits, and an exact
source commit. Keep current status in the appropriate live document; these
monthly records describe the state and evidence at the end of their month.

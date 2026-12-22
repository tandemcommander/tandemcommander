---
title: FTP and Renamer refuse long local paths and names
type: improvement
status: in-progress
severity: 3
area: ftp
source: manual
who: agent
created: 2026-10-20
updated: 2026-12-22
verified: 2026-12-22 9234eae93
effort: L
feature: 529
related: [renamer-long-new-name-limits, renamer-the-new-name-field-holds-only-519-bytes-of-a-typed]
depends-on: []
reason: -
---

# FTP and Renamer refuse long local paths and names

## Problem

Part of `ftp-long-name-and-path-leftovers` (split at 4c6fd132). The FTP plug-in's local disk work (download targets, upload sources, View's cache file, files to close) keeps local paths and names in MAX_PATH (260-byte) buffers. Since feature 215 a longer path is refused ("file name is too long", `TooLong`) and a longer name of a created file is cut at a whole letter and marked (`NameCut`) - nothing wrong is written, but a user cannot download into or upload from a folder whose local path is 260+ bytes, or a file whose name is that long, although the core works with such paths since the long-path features.

Merged from `renamer-long-new-name-limits` (Renamer: a new name is capped at 259 bytes; a subfolder item refused at 260):

Recorded by 207's review (refusals, not cuts): a new name is capped at 259 bytes of UTF-8 (`newName[MAX_PATH]` and the related buffers), so a long item cannot be renamed to another long name - only Undo restores it; an item found through "Include subdirectories" is refused at 260 bytes while a selected one is accepted.

Merged from `renamer-the-new-name-field-holds-only-519-bytes-of-a-typed` (Renamer: the New name field holds only 519 bytes of a typed pattern):

Feature 282 (branch 282-renamer-long-new-name, blocked - not merged) makes the Renamer build a new
name of any length the file system accepts, but even then the pattern typed into the New name field is still limited to 519 bytes of UTF-8 (Search for 519,
Replace with 259): a literal new name of 175+ CJK letters (or a relative path "L\L.txt" of two
90-letter names, 545 bytes) is refused by the field itself with the system text of error 206 ("The
file name or extension is too long"). Refused, never cut; a long name is still reachable through the
pattern's variables (`$(Name)` etc.).

## Evidence

By reading at 4c6fd132: `src/plugins/ftp/operats.h:791-806` `CFTPDiskWork` (`Path[MAX_PATH]`, `Name[MAX_PATH]`, `TooLong`, `NameCut`), `:859` `CFTPFileToClose` (`FileName[MAX_PATH]`), `src/plugins/ftp/datacon.h:212` `TgtDiskFileNameTooLong`; the disk thread `operats3.cpp` / `operats5.cpp`, `datacon1.cpp`. Measured by feature 215 (`specs/215-ftp-long-name-command/fix-log.md`, *Measured (before)* rows DL-LONG / UP-LONG, *Work*: "the local side's paths of 259 bytes (long-path support would need `CFTPDiskWork`, `CFTPFileToClose`, `nameBackup` widened together)"); probe `specs/215-ftp-long-name-command/probe/ftp215_probe.ps1`.

Merged from `renamer-long-new-name-limits` (Renamer: a new name is capped at 259 bytes; a subfolder item refused at 260):

Migrated from specs/NEXT-WORK.md §A item 11 (L319) (at 7993914c). specs/207-renamer-long-source-path/fix-log.md, *Review* (~lines 55-58). At 7993914c: `src/plugins/renamer/rendlg2.cpp` ~196 `char newName[MAX_PATH]`.

Merged from `renamer-the-new-name-field-holds-only-519-bytes-of-a-typed` (Renamer: the New name field holds only 519 bytes of a typed pattern):

Measured in feature 282 (`specs/282-renamer-long-new-name/fix-log.md`, *Measured (before)*, "Probe
traps met"): the first long-rel row with "L\L.txt" got a "Batch Rename" box with the 206 text and
nothing renamed. Sites at the head of branch 282-renamer-long-new-name: `src/plugins/renamer/crenamer.h`
`CRenamerOptions::NewName[2 * MAX_PATH]`, `SearchFor[2 * MAX_PATH]`, `ReplaceWith[MAX_PATH]`,
`CRenamer::ReplaceWith[MAX_PATH]`; `rendlg.cpp` `Transfer` (`ti.EditLine(IDC_NEWNAME, ...,
2 * MAX_PATH)` and the histories); `renamer.cpp` `LoadHistory(..., 2 * MAX_PATH)`; `crenamer.cpp`
`CRenamerOptions::Load` (`GetValue(..., 2 * MAX_PATH)`).

## Expected

Download into and upload from a local folder of 260+ bytes, and of a file name up to the file system's limit, works (`\\?\` forms where the Win32 calls need them); a path that the file system cannot hold is still refused, never cut. Probe rows DL-LONG / UP-LONG of 215 pass with a deep local folder.

Merged from `renamer-long-new-name-limits` (Renamer: a new name is capped at 259 bytes; a subfolder item refused at 260):

A new name of any length the file system accepts is built on the heap (never cut); selected items and items from subdirectories follow the same limit.

Merged from `renamer-the-new-name-field-holds-only-519-bytes-of-a-typed` (Renamer: the New name field holds only 519 bytes of a typed pattern):

The New name field (and Search for / Replace with) accepts a pattern as long as the longest name
it can produce needs - at least the longest component (255 UTF-16 units, 765 bytes) plus room for a
relative path - stored, loaded and kept in its history at that length; a longer one refused as now.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Widen `CFTPDiskWork`, `CFTPFileToClose` and the name backups together (heap or `CSalMaxPathBuffer`-sized), use the core's long-path wide calls for create / open / delete / attributes; keep the autorename's deliberate shortening. Measure first with 215's probe and a target folder of ~300 bytes.

## Notes

Not a cut today - a refusal (215). Severity 3: deep local folders are rare and the refusal says why. The core's `SalIsValidFileNameComponent` limit (222) may meet it first for names of 86+ CJK letters - check.

2026-12-20: confirmed by an outside review (`src/plugins/ftp/operats3.cpp:337`, `operats5.cpp:798` at f48b4167). Use the length rule of `one-path-length-rule-and-the-recycle-bin-limit`.

Merged from `renamer-long-new-name-limits` (Renamer: a new name is capped at 259 bytes; a subfolder item refused at 260):

2026-12-20: use the length rule of `one-path-length-rule-and-the-recycle-bin-limit` (UTF-16 units, not bytes).

Merged from `renamer-the-new-name-field-holds-only-519-bytes-of-a-typed` (Renamer: the New name field holds only 519 bytes of a typed pattern):

The stored values keep their registry names; only longer strings are written - no layout change,
but an older build reading a longer value fails to load it (its `GetValue` with 520 bytes) -
check how `GetValue` behaves then before raising the size.

2026-12-20: part of the long-path series that starts with `one-path-length-rule-and-the-recycle-bin-limit`.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-10-20 — created (source manual)
- 2026-10-20 — moved to Next position 40
- 2026-10-23 — related item ftp-long-name-and-path-leftovers closed: split into: ftp-pwd-and-created-path-cut (done in 277), ftp-escaped-path-does-not-fit-decision, ftp-local-long-paths, ftp-mask-letters-by-server-encoding - the parts replace it; maintainer 2026-10-23
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — Problem of renamer-long-new-name-limits merged in
- 2026-12-20 — Evidence of renamer-long-new-name-limits merged in
- 2026-12-20 — Expected of renamer-long-new-name-limits merged in
- 2026-12-20 — Notes of renamer-long-new-name-limits merged in
- 2026-12-20 — Problem of renamer-the-new-name-field-holds-only-519-bytes-of-a-typed merged in
- 2026-12-20 — Evidence of renamer-the-new-name-field-holds-only-519-bytes-of-a-typed merged in
- 2026-12-20 — Expected of renamer-the-new-name-field-holds-only-519-bytes-of-a-typed merged in
- 2026-12-20 — Notes of renamer-the-new-name-field-holds-only-519-bytes-of-a-typed merged in
- 2026-12-20 — merged with renamer-long-new-name-limits, renamer-the-new-name-field-holds-only-519-bytes-of-a-typed to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-22 — verified at 9234eae93: still present at 9234eae93: ftp529 probe 5 PASS / 16 FAIL (down/up/move with local folders of 300-3000 chars: 0 files); Renamer long new name refused (ren529 probe)
- 2026-12-22 — run started, feature 529

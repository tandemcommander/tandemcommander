---
title: Recycle Bin: half-done delete unreported, limit counted in bytes not as Windows
type: bug
status: in-progress
severity: 6
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 1ff0b90a6
effort: M
feature: 518
related: [259-byte-limits-kept, cloud-placeholder-deep-path-onedrive, fixed-path-buffers-in-the-core-replaced-by-a-path-type, recycle-bin-delete-that-ends-half-done-is-not-reported]
depends-on: []
reason: -
---

# Recycle Bin: half-done delete unreported, limit counted in bytes not as Windows

## Problem

Many checks compare the number of UTF-8 bytes with 260, but Windows counts UTF-16 units. A folder path of
87 Chinese or 130 Cyrillic letters is refused although Windows would accept it. The most visible case is
Delete to the Recycle Bin, the default way of deleting.

Merged from `recycle-bin-delete-that-ends-half-done-is-not-reported` (Deleting to the Recycle Bin can end half done without any message):

When Windows deletes only part of the selection (deep folders, names it cannot handle), the program
says nothing. Windows asked the user to confirm permanent deletion, the user agreed, and part of the
files stayed on the disk. The user believes they are gone.

## Evidence

By reading at f48b4167:

- `src/fileswn8.cpp`, `DeleteThroughRecycleBin`: `strlen(itemsFolder) + 1 >= MAX_PATH` refuses the
  whole operation; the call below it is the wide `SHFileOperationW`.
- `src/worker.cpp:6594`: `strlen(name) >= MAX_PATH` gives `ERROR_FILENAME_EXCED_RANGE` (deleting by
  mask).
- `src/worker.cpp`, around line 7286: an empty folder over the limit is deleted permanently instead of
  going to the Recycle Bin.

A Sandbox test deleted a file with a long name (366 bytes, 172 units) correctly, because its folder was
short. The refusal by the folder length was not driven.

Merged from `recycle-bin-delete-that-ends-half-done-is-not-reported` (Deleting to the Recycle Bin can end half done without any message):

Windows Sandbox test of the released 0.6.1 (2026-12-20): deleting a tree with long paths left 115 items
in one run and 320 in another, with no message from Windows or the program.

At f48b4167: `src/fileswn8.cpp`, `DeleteThroughRecycleBin`: the result of `SHFileOperationW` is stored in
`ret`, then not used; `fAnyOperationsAborted` is not read. `src/finddlg2.cpp`, `CFindDialog::OnDelete`
ignores the result as well. Which result Windows returned in the test is not known.

## Expected

One function decides whether a path fits, counts UTF-16 units and knows the limit of the target (shell
operation, Windows path, file system name). Delete to the Recycle Bin works up to the limit of Windows.
Over it the user is told, and nothing is deleted permanently without a question. The rule "lengths are
counted as Windows counts them" is added to the standing rules in `CLAUDE.md`.

Merged from `recycle-bin-delete-that-ends-half-done-is-not-reported` (Deleting to the Recycle Bin can end half done without any message):

After the operation the user learns that something was not deleted, with the number or the names.
A deletion the user cancelled does not show an error. Both the panel and the Find window do this.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

A header in `src/common/` with `saltests`, then the three places above. Measure what the shell does at
259 and 260 units for both values of `LongPathsEnabled`. Other places move to the function in
`fixed-path-buffers-in-the-core-replaced-by-a-path-type`.

Merged from `recycle-bin-delete-that-ends-half-done-is-not-reported` (Deleting to the Recycle Bin can end half done without any message):

Measure first what `SHFileOperationW` returns in this case. If it reports success, check which selected
items still exist afterwards. Consider `IFileOperation`, which reports each item; it needs its own
measurement with long paths.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `recycle-bin-delete-that-ends-half-done-is-not-reported` (Deleting to the Recycle Bin can end half done without any message):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — related to the reopened limits
- 2026-12-20 — rule for CLAUDE.md added
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better
- 2026-12-20 — Problem of recycle-bin-delete-that-ends-half-done-is-not-reported merged in
- 2026-12-20 — Evidence of recycle-bin-delete-that-ends-half-done-is-not-reported merged in
- 2026-12-20 — Expected of recycle-bin-delete-that-ends-half-done-is-not-reported merged in
- 2026-12-20 — Approach of recycle-bin-delete-that-ends-half-done-is-not-reported merged in
- 2026-12-20 — Notes of recycle-bin-delete-that-ends-half-done-is-not-reported merged in
- 2026-12-20 — merged with recycle-bin-delete-that-ends-half-done-is-not-reported to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — verified at 1ff0b90a6: still present at 1ff0b90a6: byte checks in fileswn8/worker, results of SHFileOperationW ignored (panel, Find); shell measured: long-path-aware process nukes 260+ units silently with FOF_NOCONFIRMATION
- 2026-12-21 — run started, feature 518

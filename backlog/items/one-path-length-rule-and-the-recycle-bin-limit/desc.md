---
title: Path length counted in bytes: Recycle Bin refuses short Chinese paths
type: bug
status: open
severity: 5
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [recycle-bin-delete-that-ends-half-done-is-not-reported, fixed-path-buffers-in-the-core-replaced-by-a-path-type, 259-byte-limits-kept]
depends-on: []
reason: -
---

# Path length counted in bytes: Recycle Bin refuses short Chinese paths

## Problem

Many checks compare the number of UTF-8 bytes with 260, but Windows counts UTF-16 units. A folder path of
87 Chinese or 130 Cyrillic letters is refused although Windows would accept it. The most visible case is
Delete to the Recycle Bin, the default way of deleting.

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

## Expected

One function decides whether a path fits, counts UTF-16 units and knows the limit of the target (shell
operation, Windows path, file system name). Delete to the Recycle Bin works up to the limit of Windows.
Over it the user is told, and nothing is deleted permanently without a question. The rule "lengths are
counted as Windows counts them" is added to the standing rules in `CLAUDE.md`.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)

## Approach

A header in `src/common/` with `saltests`, then the three places above. Measure what the shell does at
259 and 260 units for both values of `LongPathsEnabled`. Other places move to the function in
`fixed-path-buffers-in-the-core-replaced-by-a-path-type`.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — related to the reopened limits
- 2026-12-20 — rule for CLAUDE.md added
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better

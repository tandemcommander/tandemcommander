---
title: Fixed 260-byte path buffers in the core replaced by a path type
type: tech-debt
status: in-progress
severity: 4
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-22
verified: 2026-12-22 c206c9616
effort: L
feature: 525
related: []
depends-on: []
reason: -
---

# Fixed 260-byte path buffers in the core replaced by a path type

## Problem

The core holds hundreds of fixed path buffers. Each one a user's path flows through is a limit of 259
bytes, or a possible cut or overflow. The opposite fix, a 98 KB buffer on the stack for each path, risks
running out of stack in nested calls.

## Evidence

Counted on the source of f48b4167: about 780 `char[MAX_PATH...]` arrays in the core (1,200 with plug-ins)
and 439 uses of `SAL_MAX_PATH_UTF8` (98,302 bytes). The compiler's analysis reported stack frames of up
to 204 KB (`src/worker.cpp:7586`, `src/shellsup.cpp:1462`; not checked again).

Further limits by reading: `src/common/salpath.cpp`, `SalPathToWExtAlloc` refuses a relative path that
expands to 520 or more units; `src/shellib.cpp`, around line 2500, refuses a picked folder over 259 bytes.
`CSalPathBuf` (`src/common/salpath.h`) and `CSalHeapString` already exist.

## Expected

- A list says for each fixed buffer whether a user's path flows through it.
- Those that do, use a path type on the heap; a failed allocation is handled as an error, not ignored.
- Recursive functions hold no 98 KB buffer on the stack.
- A check fails when the number of fixed path buffers grows.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Start with the check, so that the number can only fall. Convert by route (change path, copy and move,
delete, view and edit), each with `saltests` or a probe. The limits of features 097 and 101 are handled by
`259-byte-limits-kept`. If the whole does not fit one run, close it with the check and the main routes and
record the rest as a list in a new item.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — the limits of 097 and 101 are open again
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — dependency one-path-length-rule-and-the-recycle-bin-limit done in feature 518
- 2026-12-22 — related item 259-byte-limits-kept done in feature 524
- 2026-12-22 — verified at c206c9616: counted at c206c9616: 829 source lines declare a MAX_PATH character array in the core, 119 a SAL_MAX_PATH_UTF8 one
- 2026-12-22 — run started, feature 525

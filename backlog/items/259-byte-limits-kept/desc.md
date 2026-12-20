---
title: Remaining path limits count bytes instead of characters as Windows does
type: bug
status: open
severity: 4
area: long-paths
source: leftover:097
who: agent
created: 2026-10-03
updated: 2026-12-20
verified: -
effort: L
feature: -
related: [one-path-length-rule-and-the-recycle-bin-limit, plug-in-interface-for-long-paths, fixed-path-buffers-in-the-core-replaced-by-a-path-type]
depends-on: [one-path-length-rule-and-the-recycle-bin-limit]
reason: -
---

# Remaining path limits count bytes instead of characters as Windows does

## Problem

Several limits were kept at 259 or 519 bytes of UTF-8 (features 097 and 101). Windows does not count
bytes: it counts characters, exactly UTF-16 units. A path of 87 Chinese or 130 Cyrillic letters is
therefore refused although Windows and the external program would accept it. Some of these limits do not
exist in Windows at all for a program that supports long paths, as this one does.

## Evidence

specs/NEXT-WORK.md item 5, *An archive whose path is longer than 259 bytes could not be opened* - *Left by 097, each with its reason* (L1532-1542 at 7993914c); `specs/097-archive-long-path/fix-log.md`; `specs/101-small-leftovers/fix-log.md` (the relative path refusal at about level 129, ~L264). Migrated from specs/NEXT-WORK.md §C *Decided - not to do* (L478, at 7993914c).

At f48b4167, by reading:

- External archivers: `src/pack1.cpp` (listing and unpacking) and `src/pack2.cpp` (packing) hold archive,
  folder and list-file names in `char[MAX_PATH]` and refuse a longer name in bytes.
- `-L`, `-R`, `-A`: `src/tasklist.h`, `CCommandLineParams` has `char[2 * MAX_PATH]` for each path; the
  structure lies in memory shared between running instances, also of different versions.
- Hot paths: `SetUnescapedHotPath` in `src/fileswn1.cpp` and the callers of `GetExpandedHotPath` work
  with `2 * MAX_PATH` bytes.
- The program declares `longPathAware` (`src/manifest.xml`) and uses the `\\?\` form for its own work.

## Expected

Lengths are the ones of Windows, counted in UTF-16 units:

| Where | Limit |
|---|---|
| The program's own work with files; `-L`, `-R`, `-A`; hot paths | the long-path limit of Windows, about 32,767 units |
| A place where Windows itself has the short limit, or an external program without long-path support | `MAX_PATH`: 260 units with the terminating zero, so 259 usable |
| One file or folder name on a disk | what the file system allows, 255 units on NTFS |

- A path of 259 Chinese letters works wherever a path of 259 English letters works.
- A path over the limit is refused with a message, never cut.
- Two running versions of the program still hand paths over to each other; an older one gets a path it
  cannot hold refused, not cut.
- The only byte limit left is the buffer of a plug-in built for an interface older than 107.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- The limits kept by features 097 and 101 are open again (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)

## Approach

1. Use the length function of `one-path-length-rule-and-the-recycle-bin-limit`; add no second one.
2. Enlarge the buffers before changing a check: 259 units can take 777 bytes of UTF-8. A check changed
   first would turn a refusal into an overflow.
3. External archivers: measure with the supported programs what each accepts at 259 and 260 units, also
   as working folder and inside a list file. Where a program supports long paths, do not limit it. A
   16-bit archiver keeps its own rules.
4. Command-line paths: the shared structure may only grow at its end and by raising its `Version`
   (comment in `tasklist.h`), and an older running instance has created a smaller block. Measure new with
   old in both directions.
5. Test at 259 and 260 units with English, accented and Chinese names and with an emoji, which counts as
   two units in Windows.

## Notes

- Windows counts UTF-16 units, not visible characters: an emoji is two units, a decomposed accent one more.
- Folder paths inside an archive, names relative to a packed folder and paths of plug-in file systems
  depend on the plug-in interface: `plug-in-interface-for-long-paths`.
- A plug-in built for an interface older than 107 has buffers of 260 bytes in its own code. Handing it more
  would overwrite its memory, so this one limit stays in bytes for such plug-ins only.
- Clipboard copy from and drop into an archive with a long name were done by feature 160.
- The slug keeps the old wording because slugs never change.

## Log

- 2026-10-03 — feature 097: external archivers, older plug-ins and the inner path stay at 259 bytes, -L/-R/-A and hot paths at 519 bytes
- 2026-10-17 — migrated from specs/NEXT-WORK.md §C and 'Recorded, deliberately not on the list' (feature 242)
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Next position 18 (reopened: reopened: lengths must be counted and limited the way Windows does it, compatibility with Windows has priority; maintainer 2026-12-20)
- 2026-12-20 — severity 3 -> 4: short Chinese or Cyrillic paths are refused although Windows accepts them
- 2026-12-20 — rewritten: lengths follow Windows
- 2026-12-20 — present places listed
- 2026-12-20 — rewritten: lengths follow Windows
- 2026-12-20 — maintainer decision 2026-12-20 recorded
- 2026-12-20 — added
- 2026-12-20 — brought in line with the decision
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better

# Closing report - 514-diskmap-block-table
Backlog item: disk-map-writes-past-its-block-table-on-a-huge-folder - Disk Map writes past its block table when it scans a very large folder
Outcome: closed

## What changed

- `Utils.CRegionAllocator.h`: Open Salamander's `a201fa3` (blocks in a vector, `std::bad_alloc`), copyright kept.
- The layout (`CDiskMap::PrepareView`) and the scan (`CZRoot::PopulateThreadProc`) each catch a failed memory
  request once; the window shows "Not enough memory to show the map..." (`IDS_DISKMAP_NOMEMORY_TITLE`, 47,
  translated into the 8 enabled languages) in the place of "File search cancelled...".
- `Utils.CNoMemoryScope.h`: inside the scan and the layout a failed request fails at once instead of opening
  the core's "Insufficient memory" box; the scan's and the window's thread get their stack (1.5 MB) at start.
- Fixed on the way: `ZoomIn` without a selection, the log's count, a scan cancelled at once leaking its root,
  a thread that could not start, the black window when the screen copy failed, old blocks kept through a
  rescan, `GetDiskFreeSpaceA` with a UTF-8 path.

CHANGELOG entry (the tree has no `## [Unreleased]` section - the newest is the published 0.6.1; the maintainer
adds it where the next release puts it):

```text
- **Disk Map corrupted the program's memory on a folder with millions of files** (feature 514): from about
  5.5 million files the map wrote past an internal table, and the program crashed or stopped responding.
  The number of files is now limited only by the computer's memory. When the memory runs out, Disk Map ends
  the scan or the drawing and says "Not enough memory to show the map..." in its window; Ctrl+R tries again.
  Maps of ordinary folders look exactly as before.
```

## Measurements (before / after, commands)

Harness `specs/514-diskmap-block-table/probe/diskmap_nomem_harness.cpp` (`build_harness.cmd <root> <out>`):

- `fill 6000000`: before `0xC0000374` (heap corruption) -> after 275 blocks, heap intact.
- `all` (every allocation of a scan and a layout failed once): before 50 of 58 crashes or defects -> after
  55 / 55 and 4 / 4 clean refusals, 0 leaks; with a stand-in for the core's handler the box opened 59 of 59
  times on commit 9750f73e, 0 times now.
- `cancel` (200 scans cancelled at once): 1,000 leaked blocks -> 0. `deep` (363 levels): the stack grew by
  600 KB -> 0. Layout of 1 M files: 92-109 ms before, 89-98 ms after.

GUI probe `probe/diskmap514_probe.py` (portable copy, hidden desktop, job-object memory limit; 30,000 files
rescanned under the limit): before - black windows without a word, the program ends with `0xC000012D` and a
crash report; after - 15 of 15 rows PASS in Debug (`result_after.txt`) and Release (`result_release.txt`),
also with 1 MB and 5 MB left; `compare.py`: maps identical.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd full`, `build.cmd full portable`, `build.cmd full release portable` -> BUILD SUCCEEDED.
- `saltests` -> `661858 checks, 0 failed` (on the old store: 1 failed).
- Translations: 1 gap per language, 288 characters, 0 validation failures, `slt --verify` byte-exact (306 files).

## Reviews (findings and what was done)

- Round 1: no MUST; SHOULD (a failed screen copy left a black window, the probe passed on it) fixed with a
  probe row that fails on the old code; NOTEs 1-3 fixed, 4 accepted, 5 = these records.
- Round 2: no MUST; one SHOULD (tests cannot tell the two texts apart) and two NOTEs, all severity <= 3 -> the
  Inbox item below (maintainer's rule for low-severity rounds).
- The outside helper `agy` gave no answer in its time.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: Disk Map on a real, very large drive.
- Add the CHANGELOG entry above (no `## [Unreleased]` section in the tree).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

See *What changed* and `fix-log.md`, *Findings fixed on the way*.

## New Inbox items (slug - title)

- `disk-map-out-of-memory-tests-cannot-tell-its-message-from` - Disk Map out-of-memory: tests cannot tell its message from the cancel text

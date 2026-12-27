# Implementation Plan: No lost file after Cancel or Retry, no hang on a server

**Branch**: `559-cancel-retry-server` | **Date**: 2026-12-27 | **Spec**: [spec.md](spec.md)

## Summary

1. The clean-up after an unpack by an external program follows one rule: the content of the temporary folder is listed once, when the
   program has ended, and only listed, same, unchanged files go. Of a new target folder only the folders the program made itself go, by
   number and when empty. The next unpack only stops what is pending.
2. *Retry* after a failed write opens the file again without emptying it and checks it (`salreopen.h`).
3. While an unpack by an external program needs its target, every call to the disk is made on a helper thread; the main thread waits with
   a window that has *Cancel* and answers. The move of the files runs in a thread of its own, which can be left alone.

Maintainer decisions followed: everything is repaired in one feature, nothing split; stability and security come first (in doubt a file
stays, a file gets the mark); tests in proportion - what changes while working, the whole set once at the end.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: Windows API only
**Storage**: none (no stored value changes)
**Testing**: `saltests` (`clean559_tests.inc`, `reopen559_tests.inc`, `answer559_tests.inc`; `mark558_tests.inc` adapted), hidden-desktop probes `freeze559` and `clean559`, the probe of 558 adapted
**Target Platform**: Windows 11 x64
**Project Type**: desktop application
**Performance Goals**: main window answers within 1 s in every phase; *Cancel* gives the program back within 5 s; local unpack not slower
**Constraints**: plug-in interface unchanged; no new text (no `.slt` refresh); the code of the clean-up gets smaller
**Scale/Scope**: core only: `arcmark.*`, `salzonework.h`, `salzonerun.h`, `salreopen.h`, `salanswer.h`, `salfileio.cpp`, `safefile.cpp`, `pack1.cpp`, `pack3.cpp`, `fileswn6.cpp`, `fileswn7.cpp`, `salamdr3.cpp`, `salamdr5.cpp`, `zip.cpp`

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass: no new dependency |
| II Backward compatibility | pass: no stored value, no change of a command of the user (FR-011) |
| III Incremental modernization | pass: rules in tested headers under `src/common/`, code removed |
| IV Windows commitment | pass |
| V Plugin architecture | pass: interface untouched |
| VI UI consistency | pass: the existing wait window, progress window and texts |

After the design: unchanged.

## Design

1. **`salzonework.h`**: `CSalZoneRemover` lists once (each item is opened, not read from the listing) and removes by the list (R1, R2).
   `CSalZoneMadeFolders`: the folders made for a target, removed deepest first (R3).
2. **`salzonerun.h`**: `RemoveTemp` waits for the program, lists once, tries again with the same list for up to 5 minutes.
3. **`arcmark.*`**: `KeepNewUnpackFolders`, the hand-over and the waiting for other temporary folders go. New: `SetNewUnpackFolders`
   (after they were made), `StopNewUnpackFolders` (a new unpack begins), `RemoveNewUnpackFolders` (the unpack failed).
4. **`salreopen.h`, `safefile.cpp`**: R4.
5. **`salanswer.h`** (rule, tested) + a small part in `pack3.cpp` (window): a scope on the main thread; the wrappers of `salfileio.cpp` used
   for the target ask it. A call that takes longer than a moment is waited for with the window; after *Cancel* at most 3 s, then the scope is
   *given up*: every further call fails at once with `ERROR_CANCELLED`, what the late call has made is undone by the helper (R5).
6. **`fileswn7.cpp`, `pack1.cpp`, `zip.cpp`, `salamdr3.cpp`, `salamdr5.cpp`**: the scope around both ways to unpack; a given-up scope ends the
   operation without further messages.
7. **`fileswn6.cpp` `MoveFiles`**: questions to the volume in one job; the progress window in a thread of its own, modal to the main window
   (as for Find, 542); after *Cancel* it is left alone when it does not end (R6). The temporary folder is removed after that thread ended.

Data: [data-model.md](data-model.md). Checks: [quickstart.md](quickstart.md). No contract: nothing outside the program sees it.

## Project Structure

```text
specs/559-cancel-retry-server/   spec, plan, research, data-model, quickstart, tasks, fix-log, probe/
src/common/                      salzonework.h, salzonerun.h, salreopen.h (new), salanswer.h (new), salfileio.cpp
src/                             arcmark.*, safefile.cpp, pack1.cpp, pack3.cpp, fileswn6.cpp, fileswn7.cpp, salamdr3.cpp, salamdr5.cpp, zip.cpp
src/saltests/                    clean559_tests.inc, reopen559_tests.inc, answer559_tests.inc, mark558_tests.inc
```

## Complexity Tracking

No violation.

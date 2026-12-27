# Implementation Plan: Unpacked files get the mark while the window answers

**Branch**: `557-mark-without-freeze` | **Date**: 2026-12-27 | **Spec**: [spec.md](spec.md)

## Summary

The marking of files from external unpackers moves from the main thread to a thread of its own, while the wait window of the
unpacker stays, says what goes on and can be cancelled. The same change finds the files in the other folders a command writes to,
marks each file once and tells the user when a mark could not be written.

The design and the code come from the stopped run 556; this run has them reviewed, repairs what the review finds and measures the result.

Maintainer decisions followed: everything is repaired and working; stability and security come first
(so the exact way to tell files of other programs, which leaves a trace on the user's files, is not used - research R1).

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: Windows API only
**Storage**: alternate data stream `Zone.Identifier`
**Testing**: `saltests` (`mark557_tests.inc`), hidden-desktop probe `mark557_probe.ps1`, Windows Sandbox for ReFS
**Target Platform**: Windows 11 x64
**Project Type**: desktop application
**Performance Goals**: window answers within 0.5 s with 8,000 files; half of the time per file on a network folder
**Constraints**: plug-in interface unchanged; an archive without a mark costs nothing
**Scale/Scope**: core only: `arcmark`, `pack1`, `pack3`, `packers`, five headers of `src/common`, three of them new (`salzonework.h`, `salzonerun.h`, `salcmdpaths.h`); 4 strings in 11 languages

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass: no new dependency |
| II Backward compatibility | pass: no stored value, no change of a command's meaning |
| III Incremental modernization | pass: header rules with tests, one class replaces two calls |
| IV Windows commitment | pass |
| V Plugin architecture | pass: interface untouched |
| VI UI consistency | pass: the existing wait window, themed as before |

After the design: unchanged.

## Design

1. `salzonemark.h`: one file marked in one go; the volume question can be answered by the caller.
2. `salzonework.h` (new): progress with Cancel and the stopping of open calls, work on several threads, walk of folders, removal of the
   temporary folder; `salzonerun.h` (new): the run itself (temporary folder or watched folders).
3. `salzonewatch.h`: `Stop` (read to the end) and `Collect` (what to mark) instead of marking in `Finish`; ReFS rule.
4. `salcmdpaths.h` (new): the paths a command line names (scripts are not read, fix-log *Review 3*).
5. `arcmark`: `CArchiveMarkRun` - the thread, shared state with a count of owners, the message; `CArchiveMarkScope` counts failures.
6. `pack3.cpp` `PackRunArchiver(..., CArchiveMarkRun*)`: create suspended, window, prepare, resume, wait, end what is left of the
   job, mark, close the window. Without a mark: the old order.
7. `pack1.cpp`, `packers.cpp`: the callers make the run; the temporary folder is removed by the thread when the run was cancelled.
8. Four strings in `texts.rc2`, `.slt` refresh, `PRIVACY.md`, `CHANGELOG.md`.

Data: [data-model.md](data-model.md). Checks: [quickstart.md](quickstart.md). No contract: nothing outside the program sees it.

## Project Structure

```text
specs/557-mark-without-freeze/   spec, plan, research, data-model, quickstart, tasks, fix-log, probe/
src/common/                      salzonemark.h, salzonewatch.h, salzonework.h (new), salzonerun.h (new), salcmdpaths.h (new)
src/                             arcmark.*, pack.h, pack1.cpp, pack3.cpp, packers.cpp, lang/texts.rc2, texts.rh2
src/saltests/                    mark557_tests.inc (new)
translations/<language>/         salamand.slt
```

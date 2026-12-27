# Implementation Plan: Mark only files unpacked into the target folder

**Branch**: `558-mark-target-only` | **Date**: 2026-12-27 | **Spec**: [spec.md](spec.md)

## Summary

The program marks only what an external unpacker leaves in the target folder. The reading of command lines, the named places, the following of
moved files and the search of the target for links go. What stays is one watch for one folder with a search by time when the watch cannot
tell. Everything that can wait for a disk or a server - reading the archive's mark, the watch, the marking, ending waiting calls, waiting
for ended processes, removing the temporary folder - is on threads of the run; the main thread only pumps messages.

Maintainer decisions followed: only the target folder is marked; files in named folders or beside the archive get no mark; everything
is repaired and working; stability and security come first (every doubt: the file gets the mark or the user the message).

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: Windows API only
**Storage**: alternate data stream `Zone.Identifier`
**Testing**: `saltests` (`mark558_tests.inc`, replaces `mark557_tests.inc`), hidden-desktop probes of 554, 557 and 558, Windows Sandbox (ReFS, exFAT, policy)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application
**Performance Goals**: main window answers within 0.5 s in every phase, 8,000 files on a network folder
**Constraints**: plug-in interface unchanged; nothing held open that stops a script; fails closed
**Scale/Scope**: core only: `arcmark.*`, `pack1.cpp`, `pack3.cpp`, `pack.h`, `packers.cpp`, `salzonework.h`, `salzonewatch.h`, `salzonerun.h`; `salcmdpaths.h` removed; one text in 11 languages

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass: no new dependency |
| II Backward compatibility | pass: no stored value; the mark of named folders was never released |
| III Incremental modernization | pass: code is removed, rules stay in tested headers |
| IV Windows commitment | pass |
| V Plugin architecture | pass: interface untouched |
| VI UI consistency | pass: the existing wait window |

After the design: unchanged.

## Design

1. `salzonework.h`: `CSalZoneProgress::Cancel` sets the flag and gives every registered thread a canceller thread of its own; the walk
   keeps only "all files" or "changed since", with skipped folders; no list of links.
2. `salzonewatch.h`, written anew: `CSalZoneWatch` for one target below the root of its volume (research R1, R2, R4, R5).
3. `salzonerun.h`, written anew: `CSalZoneRun` = temporary folder + target: `Prepare` (mark, numbers, time, watch), `Finish` (target, then
   temporary folder), `RemoveTemp` (waits for the processes first).
4. `arcmark.*`: `CArchiveMarkRun` for every external unpack; the thread takes orders as bits and does them in a fixed order: prepare,
   finish, remove, end.
5. `pack3.cpp` `PackRunArchiver`: the processes are given to the run; the wait after *Cancel* pumps messages for every kind of run.
6. `pack1.cpp`: every removal of the temporary folder after the run began goes through the run; also of the list file when the processes
   have not ended yet.
7. `salcmdpaths.h` and its tests removed, also from the projects.
8. The note of the wait window says what is marked; `.slt` refresh; `PRIVACY.md`, `CHANGELOG.md`.

Data: [data-model.md](data-model.md). Checks: [quickstart.md](quickstart.md). No contract: nothing outside the program sees it.

## Project Structure

```text
specs/558-mark-target-only/      spec, plan, research, data-model, quickstart, tasks, fix-log, probe/
src/common/                      salzonework.h, salzonewatch.h, salzonerun.h (salcmdpaths.h removed)
src/                             arcmark.*, pack.h, pack1.cpp, pack3.cpp, packers.cpp, lang/texts.rc2
src/saltests/                    saltests.cpp, mark558_tests.inc (mark557_tests.inc removed)
translations/<language>/         salamand.slt
```

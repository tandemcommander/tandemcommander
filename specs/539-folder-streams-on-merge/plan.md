# Implementation Plan: A folder's own streams survive a move into an existing folder

**Branch**: `539-folder-streams-on-merge` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The operation's preparation reads a folder's streams for an existing target folder too, and the worker, when it finds
the folder already there, merges the streams into it: what the target lacks is added, what it has with the same data
is left, what differs is asked about as a file that exists. A skipped stream keeps the source folder. Maintainer
decisions followed: the item is done whole, never split (binding); the other one is about the procedure.

## Technical Context

**Language/Version**: C++20, MSVC v143, MSBuild
**Primary Dependencies**: Win32 streams (`CreateFileW` on `folder:stream`, `NtQueryInformationFile`); nothing new
**Testing**: `saltests` for the rule; a probe in Windows Sandbox with virtual FAT32 / NTFS disks (`probe/ads539_sbx.ps1`)
**Target Platform**: Windows 11 x64
**Constraints**: plug-in interface, stored data and texts unchanged; no new dialog
**Performance**: one more open per merged source folder - what a new target folder costs already

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - one header added |
| II Backward compatibility | PASS - folders without streams and new target folders take the same path as before |
| III Incremental modernization | PASS - the existing stream copy is extended, not replaced |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - existing questions only |

Re-checked after the design: PASS.

## Structure

- `src/common/saldirstreams.h` - the rule for one stream (see `research.md`)
- `src/saltests/dirstreams539_tests.inc`, `saltests.cpp`, `src/vcxproj/saltests/saltests.vcxproj` - its checks
- `src/fileswn6.cpp` - `BuildScriptDir`: the streams are read whatever the state of the target
- `src/worker.h`, `src/worker.cpp` - `DoCopyADS` (merge into an existing folder), `DoCreateDir`, `ThreadWorkerBody`
- `help/src/hh/salamand/basicwork_move.htm` - what happens with streams, if the page speaks of merging
- `specs/539-folder-streams-on-merge/probe/` - the probe and its results

## Complexity Tracking

None.

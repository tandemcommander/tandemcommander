# Implementation Plan: Custom unpackers work as before feature 554

**Branch**: `555-custom-unpacker-as-before` | **Date**: 2026-12-26 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/555-custom-unpacker-as-before/spec.md`

## Summary

Follows the maintainer's decision: feature 554 must not cost anything that worked before it.

A command that does not name its target runs again exactly as at 731b3b2a9: in the target, unchanged. The mark is carried over afterwards: the target folder
is watched while the program runs, and what is new or was written to gets the mark the archive had at the start (research R2). When the watch cannot tell, the
folder is searched for files changed since the start.

The first design (a temporary folder with the command rewritten: `../` before the archive's name, `-o` for 7-Zip, a second run in the target after a failure)
was built, tested and dropped: research R1.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI only
**Storage**: none (the stored commands are not changed)
**Testing**: `saltests` for the watch on real files (both ways), new rows of `specs/554-mark-of-the-web/probe/motw554_probe.ps1` on three builds
**Target Platform**: Windows 11+, x64
**Project Type**: desktop application (core)
**Performance Goals**: cost by the number of unpacked files, none for an unmarked archive
**Constraints**: no new UI text, plug-in interface unchanged, a path is never cut
**Scale/Scope**: one new header, two core files (`arcmark`, `packers.cpp`)

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass |
| II Backward compatibility | pass: it is the purpose; commands that name the target are untouched |
| III Incremental modernization | pass: the watch in a tested header |
| IV Windows commitment, V Plug-in architecture, VI UI consistency | pass: nothing changes |

Re-check after design: unchanged.

## Project Structure

```text
src/common/salzonewatch.h     CSalZoneWatch: what a program writes into a folder gets the mark (new)
src/arcmark.cpp, .h           CArchiveTargetWatch: the same with the program's paths and the Windows setting
src/packers.cpp               CUnpackerConfig::ExecuteUnpacker: the run of 731b3b2a9 and the watch around it
src/saltests/saltests.cpp     TestZoneWatch555
specs/554-mark-of-the-web/probe/motw554_probe.ps1   rows X-*, LONG-*, ERR-cwd
CHANGELOG.md                  the limits that are gone
```

## Complexity Tracking

None.

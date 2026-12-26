# Implementation Plan: Custom unpackers work as before feature 554

**Branch**: `555-custom-unpacker-as-before` | **Date**: 2026-12-26 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/555-custom-unpacker-as-before/spec.md`

## Summary

Follows the maintainer's decision: feature 554 must not cost anything that worked before it - no difference is left as a limit in the changelog.

A command that does not name its target still unpacks into a temporary folder in the target (mark and questions of 554). What it lost there is given back:

- the bare archive name is written as a path from that folder (`../a.tar`), so it leads to the same file as before (research R1, R2);
- a 7-Zip command gets `-o"$(TargetPath)"` and runs in the target, as before 554, so a long target fits (R3);
- the temporary folder has a name of 2 characters instead of 11 (R4);
- what was unpacked before an error code or Cancel is marked and moved to the target (R5).

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI only
**Storage**: none (the stored commands are not changed)
**Testing**: `saltests` for the rules on the command text, new rows of `specs/554-mark-of-the-web/probe/motw554_probe.ps1` on three builds
**Target Platform**: Windows 11+, x64
**Project Type**: desktop application (core)
**Performance Goals**: none slower
**Constraints**: no new UI text, plug-in interface unchanged, a path is never cut
**Scale/Scope**: one new header, two core files

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass |
| II Backward compatibility | pass: it is the purpose; commands that name the target are untouched |
| III Incremental modernization | pass: the text rules in a tested header |
| IV Windows commitment, V Plug-in architecture, VI UI consistency | pass: nothing changes |

Re-check after design: unchanged.

## Project Structure

```text
src/common/salunpackcmd.h     pure rules on the text of an unpack command (new)
src/packers.cpp               CUnpackerConfig::ExecuteUnpacker: which way the command runs
src/pack1.cpp, src/pack.h     PackUniversalUncompress: the short folder, what is kept after an error
src/saltests/saltests.cpp     TestUnpackCommand555
specs/554-mark-of-the-web/probe/motw554_probe.ps1   rows X-*, LONG-*, ERR-cwd
CHANGELOG.md                  the limits that are gone
```

## Complexity Tracking

None.

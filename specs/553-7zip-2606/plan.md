# Implementation Plan: Current 7-Zip engine (26.06)

**Branch**: `553-7zip-2606` | **Date**: 2026-12-26 | **Spec**: [spec.md](spec.md)

## Summary

Replace the vendored subset of 7-Zip 26.03 with the same files of the published 26.06 source archive, re-apply the one
local patch (`C/Threads.c`), prove with the 087 probes and new ones (PPMd RAR archives, a read error in the middle of
an archive, both directions between the engines) that nothing changed for the user, and make every document name the
version - guarded by `tools/check_vendored_versions.py`. The item has no maintainer decisions.

## Technical Context

**Language/Version**: C / C++ (engine, vendored), C++20 plug-in, MSVC v143, MSBuild
**Primary Dependencies**: 7-Zip 26.06 source (LGPL 2.1+, RAR decoder with the unRAR restriction), vendored
**Testing**: `specs/087-7zip-2603-rar/probe` (engine driver, `7z.exe` 22.01 as the reference), new probe in `probe/`, `saltests`, 7zip GUI probes on the hidden desktop
**Target Platform**: Windows 11 x64
**Constraints**: build options and exports of `7za.dll` unchanged; plug-in interface 113 unchanged; no new warnings

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - sources in the tree; origin, checksum and the update steps in `TC-PATCHES.md` |
| II Backward compatibility | PASS - 7z archives go both ways between the engines (probe) |
| III Incremental modernization | PASS - library files and one patch, no restructuring |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | n/a - no UI change |

Re-checked after the design: PASS.

## Structure

- `src/plugins/7zip/7za/{C,CPP,DOC}` - the changed files of the 527-file subset; `C/Threads.c` keeps its patch (upstream did not change the file)
- `src/plugins/7zip/7za/TC-PATCHES.md` - version, archive, SHA-256, commit, what 26.04-26.06 changed
- `tools/check_vendored_versions.py` and its test - 7-Zip added
- `doc/third_party.txt`, `README.md`, `architecture/02`, `04`, `09`, `12`, `13`, `CHANGELOG.md`
- `specs/087-7zip-2603-rar/probe/7zdrive.cpp` - option `-failat` (reads fail while extracting)
- `specs/553-7zip-2606/probe/` - `engine553_probe.py`, fixtures, results

No `contracts/` (no interface changes); the engine build contract stays `specs/087-7zip-2603-rar/contracts/engine-build.md`.

## Complexity Tracking

None.

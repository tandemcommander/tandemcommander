# Implementation Plan: Files unpacked from an archive keep the Mark of the Web

**Branch**: `554-mark-of-the-web` | **Date**: 2026-12-26 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/554-mark-of-the-web/spec.md`

## Summary

Follows the maintainer's decision: the mark is propagated always, without a policy or an option of ours.

Every shipped archive plug-in creates each file it unpacks with one service of the core, `SafeFileCreate` (enumerated in research.md). So the core reads the archive's `Zone.Identifier` once, when it calls the plug-in's `UnpackArchive`, `UnpackOneFile` or `UnpackWholeArchive`, and `SafeFileCreate` writes it to each file it creates while that call runs. External archivers unpack into a temporary folder of ours; the files there are marked before they are moved into the target. The plug-in interface does not change.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI only
**Storage**: the alternate data stream `Zone.Identifier` of unpacked files; no configuration
**Testing**: `saltests` (pure rules and real files), hidden-desktop probe, Windows Sandbox for the Windows policy
**Target Platform**: Windows 11+, x64
**Project Type**: desktop application (core)
**Performance Goals**: at most 1 ms more per file (SC-004, amended after the measurement)
**Constraints**: interface 113 unchanged, no new UI text, wide API only, paths of any length
**Scale/Scope**: one new header, one new core file, four call sites

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass: one new `.cpp` in `salamand.vcxproj`, nothing vendored |
| II Backward compatibility | pass: unmarked archives behave as before; no stored setting |
| III Incremental modernization | pass: pure rules in a tested header |
| IV Windows commitment | pass: Windows' own mark and its own policy |
| V Plug-in architecture | pass: no interface change; older plug-ins get it as well |
| VI UI consistency | pass: no UI |

Re-check after design: unchanged.

## Project Structure

```text
src/common/salzonemark.h      pure rules + reading, writing a mark, marking a folder (wide API, header-only)
src/arcmark.h, src/arcmark.cpp   CArchiveMarkScope: the archive's mark while a plug-in unpacks; the Windows policy
src/safefile.cpp              SafeFileCreate marks the created file
src/plugins1.cpp              the scope around the three plug-in calls
src/pack1.cpp                 external archivers: the temporary folder is marked before the move
src/saltests/saltests.cpp     TestZoneMark554
src/vcxproj/                  the new files
PRIVACY.md, CHANGELOG.md, architecture/13-enterprise-readiness.md
```

**Structure Decision**: core only; the plug-ins need no change.

## Complexity Tracking

None.

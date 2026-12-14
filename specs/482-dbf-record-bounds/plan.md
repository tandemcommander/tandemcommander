# Implementation Plan: DB Viewer refuses a DBF whose fields do not fit its record

**Branch**: `482-dbf-record-bounds` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/482-dbf-record-bounds/spec.md`

## Summary

The DB Viewer's DBF reader (`cDBF`, `src/plugins/dbviewer/dbflib/dbflib.cpp`) lays the fields out by
summing their declared lengths and never compares the result with the header's record size; the viewer
allocates exactly the record size and `CParserInterfaceDBF::GetCellText` reads at each field's position.
The open now refuses (`DBFE_NOT_XBASE`; the viewer then falls back to its CSV reader as for every file that
is not a DBF, unchanged) a record size of 0, a header length below the fixed header plus terminator, and any field whose position
plus the larger of its declared length and the bytes the viewer reads for its type exceeds the record.
The rule is header-only in `src/common/saldbflayout.h` (shared by the plug-in and `saltests`);
`GetCellText` checks the same rule again before reading (defence in depth: an empty cell). The dead
`cDBF::GetMemoField` and the memo-file lookup only it used are removed.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; header-only rule under `src/common/`
**Storage**: N/A (read-only viewer)
**Testing**: `saltests` (`TestDbfLayout482`), the ASan harness of the measurement (`probe/harness.cpp`,
`probe/make_dbf.py`), a hidden-desktop GUI probe `probe/dbv482_probe.ps1` (F3 on the fixtures)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`dbviewer.spl`)
**Performance Goals**: one comparison per field at open - unmeasurable
**Constraints**: plug-in cannot compile a `.cpp` of `src/common` -> header-only rule; no new UI strings
**Scale/Scope**: up to 2,046 fields (header length is 16-bit)

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency; `build.cmd` unchanged |
| II. Backward compatibility | well-formed files open as before (controls in harness and probe); only files whose layout overruns their record are refused |
| III. Incremental modernization | local change in one plug-in + one header |
| IV. Windows commitment | unchanged |
| V. Plugin architecture | plug-in ABI untouched (`dbflib` is internal to the plug-in) |
| VI. UI consistency | the existing refusal path (CSV fallback, else the existing box); no new string, no `.slt` refresh |

Gate: PASS (pre- and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/482-dbf-record-bounds/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/dbf-layout.md
├── fix-log.md
├── probe/  (make_dbf.py, harness.cpp, build_harness.cmd, run_all.ps1, dbv482_probe.ps1, results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/saldbflayout.h                 # new: the pure rule
src/plugins/dbviewer/dbflib/dbflib.cpp    # open: checks; GetMemoField + memo lookup removed
src/plugins/dbviewer/dbflib/dbflib.h      # GetMemoField, fmemo, memoBlockSize removed
src/plugins/dbviewer/parser.cpp           # GetCellText: the same rule before reading
src/saltests/dbf482_tests.inc, saltests.cpp
```

**Structure Decision**: existing layout; the rule follows the header-only pattern of `salzipname.h` (481).

## Complexity Tracking

None.

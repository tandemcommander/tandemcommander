# Implementation Plan: ISO plug-in - a file is read by the file system of the track it was listed from

**Branch**: `505-uniso-hfs-listed-track` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/505-uniso-hfs-listed-track/spec.md`

## Summary

`CISOImage::UnpackFile` (`src/plugins/uniso/isoimage.cpp`) opens the track whose file system extracts a
file by `GetTrackFromExtent(CFilePos::Extent)`, as if every reader stored a disc sector there. Only ISO
9660 does; HFS+ stores a catalog record index, UDF an ICB location plus its track's offset, Xbox a
volume-relative sector. In a multi-track image the file is handed to another track's reader (measured:
another session's data written under the name and the image deleted). The fix:

1. A pure rule `SalIsoReadTrack` in `src/common/salisotrack.h` (FR-006, `saltests`): an ISO 9660 file
   (a disc address) -> the track its sector lies in (`SalIsoTrackOfExtent`, unchanged); any other file
   -> the track it was listed from; -1 (refuse) when that track is unknown, outside the track table or
   above 255 (FR-002, FR-003).
2. `CISOImage::CFilePos` gets `int ListedTrack` (default -1 = unknown); `CISOImage::GetOpenedTrack()`
   returns the track being listed; every reader that creates a `CFilePos` (`hfs.cpp`, `udf.cpp`,
   `xdvdfs.cpp`, `iso9660.cpp`) records it (FR-001).
3. `CISOImage::UnpackFile` uses `SalIsoReadTrack`; a refused file shows the message of a track that does
   not open (`IDS_UNKNOWN_TRACK_TYPE`) and returns `UNPACK_ERROR` (FR-003; every way out of the image -
   whole Unpack, F5 / F3 - goes through it).
4. `CUDFISO::UnpackFile` refuses a file whose part (ISO / UDF / HFS) is not open on the track (FR-004,
   finding F2).
5. `CUDFISO::ListDirectory` appends the HFS+ folder to the session path like the ISO 9660 / UDF parts
   (FR-005, finding F1).

Maintainer decisions followed: "Stability and security come first; no regression ..." - binding: every
case of *Expected* measured before / after by `iso505_probe` (rows R-MIX, R-MS, R-MS2, R-SAME, R-FLAT,
R-F5, R-F5MIX, controls R-SEED, R-UDF), the regression probes of the area (list in `research.md` R4),
negative controls (the plug-in built before the change; mutants of the rule in `saltests`), an
independent review that re-runs the measurements; every result in `fix-log.md`.

No UI string, no plug-in API change (`CFilePos` is the plug-in's own data), no stored data, no network.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new (plug-in `uniso`, header `src/common/salisotrack.h`)
**Storage**: N/A
**Testing**: `saltests` (pure rule), hidden-desktop probe `iso505_probe.ps1` + regression probes
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`uniso.spl`)
**Performance Goals**: no measurable change (one integer per listed file)
**Constraints**: plug-in ABI untouched; header-only shared rule (the plug-in cannot compile a `.cpp` from `src/common`)
**Scale/Scope**: 6 source files of `src/plugins/uniso/`, 1 header, `saltests`

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency; `build.cmd` unchanged - PASS |
| II. Backward compatibility | single-track images and ISO 9660 files read as before; the only listing change is a later session's HFS+ folder under its session folder (a fix); config untouched - PASS |
| III. Incremental modernization | local change in the plug-in, pure rule tested - PASS |
| IV. Windows commitment | N/A - PASS |
| V. Plugin architecture | no change to `spl_*.h` / `LAST_VERSION_OF_SALAMANDER` - PASS |
| VI. UI consistency | no new string or dialog - PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/505-uniso-hfs-listed-track/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── checklists/requirements.md
└── probe/ (iso505_probe.ps1, mkimg505.sh, img505.py, result_*.txt, regress_*.txt)
```

### Source Code (repository root)

```text
src/common/salisotrack.h              SalIsoReadTrack (new)
src/saltests/saltests.cpp             TestIsoReadTrack_505 (new)
src/plugins/uniso/isoimage.h          CFilePos::ListedTrack, CISOImage::GetOpenedTrack
src/plugins/uniso/isoimage.cpp        UnpackFile uses SalIsoReadTrack
src/plugins/uniso/hfs.cpp, udf.cpp, xdvdfs.cpp, iso9660.cpp   record ListedTrack
src/plugins/uniso/udfiso.cpp          UnpackFile NULL guards; HFS+ folder appended to the path
```

**Structure Decision**: existing plug-in and shared-header layout.

## Complexity Tracking

None.

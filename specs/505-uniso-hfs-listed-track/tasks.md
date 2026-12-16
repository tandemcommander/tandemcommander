# Tasks: ISO plug-in - a file is read by the file system of the track it was listed from

**Input**: `specs/505-uniso-hfs-listed-track/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: requested by the maintainer decision (measure before / after, regressions, negative controls).

## Phase 1: Setup

- [X] T001 Record the before measurement and the regression baseline plan in specs/505-uniso-hfs-listed-track/fix-log.md (probe/result_before.txt, research.md R4)

## Phase 2: Foundational

- [X] T002 Add the pure rule `SalIsoReadTrack` (ISO 9660 -> the track of its sector; other kinds -> the listed track; -1 for unknown / out of the table / above 255) in src/common/salisotrack.h
- [X] T003 Add `TestIsoReadTrack_505` (every branch, plus agreement with `SalIsoTrackOfExtent` for disc addresses) and register it in src/saltests/saltests.cpp
- [X] T004 Add `int ListedTrack` (default -1) to `CISOImage::CFilePos` and `int GetOpenedTrack()` to `CISOImage` in src/plugins/uniso/isoimage.h

## Phase 3: User Story 1 - an HFS+ file of a multi-track image extracts with its own data (P1)

**Independent test**: iso505_probe rows R-MIX, R-MS, R-MS2, R-FLAT, R-F5, R-F5MIX.

- [X] T005 [P] [US1] Record `ListedTrack = Image->GetOpenedTrack()` where `CHFS::ListRecord` creates its `CFilePos` in src/plugins/uniso/hfs.cpp
- [X] T006 [P] [US1] Record `ListedTrack` where `CUDF::AddFileDir` creates its `CFilePos` in src/plugins/uniso/udf.cpp
- [X] T007 [P] [US1] Record `ListedTrack` where `CXDVDFS` creates its `CFilePos` in src/plugins/uniso/xdvdfs.cpp
- [X] T008 [P] [US1] Record `ListedTrack` where `CISO9660::AddFileDir` (and any other ISO 9660 `CFilePos`) is created in src/plugins/uniso/iso9660.cpp
- [X] T009 [US1] Choose the reading track with `SalIsoReadTrack` in `CISOImage::UnpackFile` (an `int`, no byte wrap) in src/plugins/uniso/isoimage.cpp

## Phase 4: User Story 2 - a file whose track cannot be told is refused (P1)

**Independent test**: saltests `TestIsoReadTrack_505`.

- [X] T010 [US2] Refuse (-1) in `CISOImage::UnpackFile` with `Error(IDS_UNKNOWN_TRACK_TYPE)` and `UNPACK_ERROR` before any file is created in src/plugins/uniso/isoimage.cpp
- [X] T011 [US2] Refuse a file whose part is not open (`ISO` / `UDF` / `HFS` NULL) in `CUDFISO::UnpackFile` in src/plugins/uniso/udfiso.cpp (finding F2)

## Phase 5: User Story 3 - each session's HFS+ part in its session folder (P2)

**Independent test**: iso505_probe rows R-MS, R-MS2, R-SAME.

- [X] T012 [US3] Build the HFS+ folder into `partPath`, make it safe, append it to `path` in `CUDFISO::ListDirectory` in src/plugins/uniso/udfiso.cpp (finding F1)

## Phase 6: Polish & verification

- [X] T013 Encoding guard `python tools/check_encoding.py --strict`, `.\build.cmd`, saltests 0 failed; record in specs/505-uniso-hfs-listed-track/fix-log.md
- [X] T014 Run iso505_probe after -> specs/505-uniso-hfs-listed-track/probe/result_after.txt (18 / 0)
- [X] T015 Negative controls: saltests mutants of `SalIsoReadTrack`; the probe with the plug-in built from main -> the defect rows fail; record in specs/505-uniso-hfs-listed-track/fix-log.md
- [X] T016 Regression probes of research.md R4 before (main's plug-in) and after -> specs/505-uniso-hfs-listed-track/probe/regress_<NNN>.txt; no row that passed before fails
- [X] T018 Review 1 S1: `SalIsoTrackTakesDiscAddress` in src/common/salisotrack.h (+ saltests in src/saltests/saltests.cpp), `IsoReaderKind` + the refusal in src/plugins/uniso/isoimage.cpp `CISOImage::UnpackFile`; probe row R-XISO (img505.py `wipeiso` / `setext`) before S1 / main / after
- [X] T019 Review 1 NOTE 1: `Copy-Row` of specs/505-uniso-hfs-listed-track/probe/iso505_probe.ps1 serves until the program is idle
- [X] T020 Review 1 S2: Inbox item `iso-plug-in-earlier-session-hfs-lost-without-session-folders` (source review:505)
- [ ] T021 Review 1 M1: specs/505-uniso-hfs-listed-track/probe/regress505.ps1 extended with every probe of the area that reaches the changed code; each run after and with main's plug-in; compared row by row in specs/505-uniso-hfs-listed-track/fix-log.md
- [ ] T017 A person check of a real Mac multi-session / mixed-mode image added to the release checklist item; closing records (FEATURE-HISTORY, CHANGELOG, closing-report.md)

## Dependencies

T002 -> T003; T004 -> T005..T009; T009 -> T010; T005..T012 -> T013 -> T014..T016 -> T017.
US1 and US2 share `UnpackFile` (T009 / T010 in order); US3 is independent of both.

## Parallel examples

T005, T006, T007, T008 (different files). T011 and T012 touch one file: in order.

## Implementation strategy

MVP = US1 + US2 (the data-loss fix and its fail-closed rule); US3 is the listing fix met on the way; then
the full verification of Phase 6 (the maintainer's decision).

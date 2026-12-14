# Tasks: A .gz stored name and tar / cpio member names never leave the target folder

**Input**: `specs/478-gz-stored-name-escape/` (spec.md, plan.md, research.md, data-model.md, contracts/name-rules.md, quickstart.md)
**Tests**: required by the project (pure rules in `saltests`, GUI probe on the hidden desktop).

## Phase 1: Setup

- [ ] T001 Start `specs/478-gz-stored-name-escape/fix-log.md` with the measurement of 89cbd960 (probe `name478_probe.ps1` 10 FAIL rows, `probe/result_before.txt`) and the caller enumeration of `SetOldName`, `GetOldName`, `SalTarNormalizeNameU8`

## Phase 2: Foundational (the shared rule)

- [ ] T002 Add `SalArcCleanPathComponentsU8` and `SalArcStoredFileNameU8` to `src/common/salarcname.h` per `contracts/name-rules.md`
- [ ] T003 Add `TestArcNames478` to `src/saltests/saltests.cpp`: table cases (each forbidden character, trailing dot / space, device names with and without extension, folder mark kept, `/` input, empty, buffer too small, NULL), a property sweep over all short names of a small alphabet (no forbidden character, no component ending in `.` / space, no device component, separator count kept, idempotent, safe names byte for byte), and the stored-name cases (`..\..\x`, `up/..\..\x`, `..`, `.`, `dir/`, `dir\`, `Con.txt.`, `plain.txt`, UTF-8 letters)

## Phase 3: User Story 1 - a hostile .gz stays inside the target (P1)

**Independent test**: probe rows GZ-BS-UNP, GZ-MIX-UNP, GZ-BS-COPY, GZ-PLAIN-UNP, GZ-NONAME-UNP.

- [ ] T004 [US1] In `src/plugins/tar/fileio.cpp` `CDecompressFile::SetOldName`: after `ConvertNameToU8`, grow the buffer to `strlen + 2`, call `SalArcStoredFileNameU8`; on false drop the stored name (`OldName = NULL`, the archive's name is built by `GetOldName`)
- [ ] T005 [US1] In `src/plugins/tar/gzip/gunzip.cpp` remove the `:`-only replacement and its FIXME (the rule of T004 covers it); comment the new contract

## Phase 4: User Story 2 - no usable stored name -> the archive's name (P2)

**Independent test**: probe rows GZ-DOTDOT-UNP, GZ-EMPTY-UNP.

- [ ] T006 [US2] Confirm by the probe that T004's false branch lists and extracts `data478.bin` (no code beyond T004; record in fix-log)

## Phase 5: User Story 3 - safe tar / cpio member and link names (P3)

**Independent test**: probe rows TAR-NAMES-UNP, TAR-NAMES-COPY, TAR-LINK-UNP, CPIO-NAMES-UNP, GZ-DEV-UNP.

- [ ] T007 [US3] In `src/plugins/tar/untar.cpp` `ReadArchiveHeader`: after `SalTarNormalizeNameU8(header.Name, tmpName)` clean the result by `SalArcCleanPathComponentsU8` into a buffer of `2 * len + 2` bytes and use it in place of `tmpName`
- [ ] T008 [US3] In the same function clean the normalized link name (the branch without `..`) the same way

## Phase 6: Polish and checks

- [ ] T009 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [ ] T010 `.\build.cmd` -> BUILD SUCCEEDED; `saltests.exe` -> 0 failed
- [ ] T011 Probe `name478_probe.ps1` after -> all rows PASS (`probe/result_after.txt`)
- [ ] T012 Regression probes 396 (`dotdot_probe.ps1`), 309 (`link309_probe.ps1`), 306 / 308 -> as recorded (`probe/regress_*.txt`)
- [ ] T013 Negative control: saltests with the rule disabled fail; the probe against the plug-in without the call sites fails the rows again (record in fix-log)
- [ ] T014 fix-log.md: before / after, commands, results

## Dependencies

T001 -> T002 -> T003 -> (T004, T005) -> T006; T002 -> (T007, T008); all -> T009..T014.
T004/T005 and T007/T008 touch different files and can be done in parallel after T002.

## Implementation strategy

MVP = Phase 3 (the escape, severity 8); Phases 4 and 5 ride on the same rule in the same build.

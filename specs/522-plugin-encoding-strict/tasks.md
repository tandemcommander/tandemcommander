# Tasks: Plug-in encoding defects fixed and the strict plug-in scan in the build

**Input**: `specs/522-plugin-encoding-strict/` (plan.md, spec.md, research.md, contracts/, quickstart.md)
**Tests**: required by the item (each defect gets a test that fails before the fix; FR-009).

## Phase 1: Setup

- [X] T001 Start `specs/522-plugin-encoding-strict/fix-log.md` with the measurement of step 3 (scan 18 findings, 8 shipped)
- [X] T002 Write the fixture generator `specs/522-plugin-encoding-strict/probe/img522.py` (TAR with a WTF-8 name and a cp1250 control; patch of xorriso HFS+ / Joliet images to the lone surrogate) and `probe/mkimg522.sh` (WSL xorriso seeds)
- [X] T003 Write the hidden-desktop probe `specs/522-plugin-encoding-strict/probe/enc522_probe.ps1` (rows: H-HFS, J-JOLIET, T-TAR, T-CP control, R-RENAMER, D-DBVIEWER; registry backup / restore)

## Phase 2: Foundational

- [X] T004 Run the probe on the build of `main` (before) and record `probe/result_before.txt` in fix-log.md (each defect row FAIL)

## Phase 3: User Story 1 - names inside ISO / TAR images keep their name (P1)

**Independent test**: probe rows H-HFS, J-JOLIET, T-TAR, T-CP; `saltests` checks of `splnameread.h`.

- [X] T005 [P] [US1] Create header-only `src/plugins/shared/splnameread.h` (`SplStoredNameIsU8`: NULL / ASCII / WTF-8 -> keep the bytes)
- [X] T006 [US1] Use it in `src/plugins/tar/tardll.cpp` `ConvertNameToU8`
- [X] T007 [US1] Use it in `src/plugins/uniso/uniso.cpp` `EnsureU8Name`
- [X] T008 [US1] `src/plugins/uniso/hfs.cpp` `GetRootName` and `ListRecord`: `SplWToU8` instead of the lenient conversion
- [X] T009 [US1] `src/plugins/uniso/udfiso.cpp`: HFS+ label buffer `3 * 255 + 1`, `partPath` large enough, the label refused (`\HFS`) when the folder part would exceed `SAL_LISTING_PATH_MAX_BYTES`; never cut
- [X] T010 [US1] `saltests` checks in `src/saltests/saltests.cpp`: `SplStoredNameIsU8` (the item's bytes kept, code-page bytes not, old strict probe rejects the WTF-8 cases = negative control), the HFS+ conversion of a 255-unit non-ASCII name and a lone surrogate into the new buffer size

## Phase 4: User Story 2 - texts shown correctly in DB Viewer and Renamer (P2)

**Independent test**: probe rows R-RENAMER, D-DBVIEWER; `saltests` checks of `fieldlen.h`.

- [X] T011 [P] [US2] Create header-only `src/plugins/dbviewer/fieldlen.h` (`DbvSizeTextToW`)
- [X] T012 [US2] `src/plugins/dbviewer/dialogs.cpp` `CColumnsDialog::SetLVTexts`: length through `DbvSizeTextToW` + `ListView_SetItemTextW`
- [X] T013 [US2] `src/plugins/renamer/preview.cpp` `GetDispInfo`: `SplU8ToW` first, code-page fallback kept
- [X] T014 [US2] `saltests` checks of `DbvSizeTextToW` (Czech NBSP + cp1250 word; ASCII; number not found; old whole-text code-page conversion differs = negative control)

## Phase 5: User Story 3 - the build refuses a new encoding defect in a shipped plug-in (P1)

**Independent test**: `check_encoding.py --plugins --strict` exit 0 at the tree, exit 1 with a planted line (self-test), build passes.

- [X] T015 [US3] Mark the askpass lines in `src/plugins/gitclient/askpass/tcgitaskpass.cpp` (`encoding-check: allow lossy-lenient-at-intake - <reason>`)
- [X] T016 [US3] `tools/check_encoding.py`: `--plugins --strict` per `contracts/strict-plugin-scan.md` (shipped set from `check_cp_calls`, project findings fail closed, tags, `SHIPPED:` line), a `--self-test-plugins` negative control (planted lines in a temporary copy: shipped -> 1, off -> 0, shared not built -> 0)
- [X] T017 [US3] `build.cmd`: run `check_encoding.py --plugins --strict` after the core's scan, output only on failure
- [X] T018 [US3] Update the docstring / help of `tools/check_encoding.py` (feature 239's "report only" now amended)

## Phase 6: Polish & checks

- [X] T019 `python tools/check_encoding.py --strict` and `--plugins --strict` -> 0 / SHIPPED 0
- [X] T020 `.\build.cmd` -> BUILD SUCCEEDED; `saltests` -> 0 failed
- [X] T021 Run the probe after the fix (`probe/result_after.txt`), every row PASS
- [X] T022 Log on `tar-wtf8-names-read-in-code-page` that feature 522 fixed its site (`BL log`)
- [X] T023 fix-log.md complete (before / after, commands, findings on the way)

## Dependencies

T001-T004 first (the before measurement needs the unchanged build). US1, US2 and the askpass marker
(T015) are independent; T016-T017 last among the stories (the gate passes only after the fixes).
Phase 6 after all.

## Parallel opportunities

T005 / T011 (new headers), T006-T009 / T012-T013 (different plug-ins).

## Implementation strategy

Fix the defects first (US1, US2), then switch the gate on (US3) so that the build stays green.

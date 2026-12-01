# Tasks: The portable registry-site check also scans the plug-ins

**Input**: `specs/443-portable-regsites-plugins/` (spec.md, plan.md, research.md, contracts/check-cli.md)
**Tests**: requested by the spec (FR-006) - one unit test file with a negative control.

## Phase 1: Setup

- [X] T001 Record the measurement before (done at f257310a) in specs/443-portable-regsites-plugins/fix-log.md

## Phase 2: Foundational

- [X] T002 Add `--root <dir>` (exit 2 on bad usage) and skip missing scan folders in tools/check_portable_regsites.py per contracts/check-cli.md

## Phase 3: User Story 1 - an unmarked plug-in / header site fails (P1)

**Independent test**: fixture tree with an unmarked site in `src/plugins/a/b/x.cpp` and `src/common/y.h` -> exit 1 listing both.

- [X] T003 [US1] Write tools/test_check_portable_regsites.py (unittest, temp fixture trees; cases: nested plug-in .cpp/.c/.h, src/common .h, marked passes, comment / block comment / string literal / longer identifier ignored, RegOpenCurrentUser counted, src/common/dep not scanned, --help exit 0, bad usage exit 2); env `NEG_CHECK` points it at another script for the negative control
- [X] T004 [US1] Extend SCAN in tools/check_portable_regsites.py: `src/common` (.cpp, .h), recursive `src/plugins` (.c, .cpp, .h), sorted walk; token `\b(HKEY_CURRENT_USER|RegOpenCurrentUser)\b`; update the module docstring
- [X] T005 [US1] Run the test on the new check (all pass) and against the f257310a check (plug-in / header cases fail); record in fix-log.md

## Phase 4: User Story 2 - the tree passes, each site with its reason (P1)

- [X] T006 [P] [US2] Marker in src/plugins/mdview/viewer.cpp (system read of the OS theme)
- [X] T007 [P] [US2] Marker in src/plugins/pictview/render2.cpp `SetAsWallpaper` (Windows setting on the user's request, PRIVACY.md)
- [X] T008 [P] [US2] Marker in src/plugins/regedt/fs.cpp `PredefinedHKeys` (the editor's roots: the user's own registry edits)
- [X] T009 [US2] Markers in src/plugins/regedt/fs5.cpp (HKCR halves, identity reads, RegOpenCurrentUser, SafeDeleteHkcrHalf, OpenActiveFolder LastKey on the user's request)
- [X] T010 [P] [US2] Marker in src/plugins/zip/iosfxset.cpp `HKeys` (SFX target spec name, read by the SFX on the target machine)
- [X] T011 [US2] Run the check on the tree: exit 0, count 33 + plug-in sites, timing <= 2 s; update the comment of the check's step in build.cmd

## Phase 5: User Story 3 - OpenActiveFolder never writes through an invalid key (P3)

- [X] T012 [US3] In src/plugins/regedt/fs5.cpp `OpenActiveFolder` write `LastKey` only when `RegCreateKeyEx` returned ERROR_SUCCESS; regedit starts in both cases

## Phase 6: Polish

- [X] T013 `python tools/check_encoding.py --strict` -> TOTAL: 0; `build.cmd` -> BUILD SUCCEEDED (regedt, pictview, mdview, zip rebuilt)
- [X] T014 Update architecture/12-project-reference.md (the check now covers plug-ins and src/common headers) and fix-log.md (after)

## Dependencies

T002 -> T003 -> T004 -> T005; T006-T010 independent of each other, before T011; T012 after T009 (same file); T013/T014 last.

## Implementation strategy

US1 is the MVP (the check). US2 must land in the same commit series so the build stays green.

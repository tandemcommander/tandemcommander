# Tasks: PictView's Exif library brought up to date (libexif 0.6.26)

**Input**: `specs/485-pictview-libexif-update/` (plan.md, spec.md, research.md, data-model.md,
contracts/exif-dll-exports.md, quickstart.md)
**Tests**: measurement harness, listing comparison and GUI probes (the spec's success criteria
require them).

## Phase 1: Setup

- [X] T001 Create `specs/485-pictview-libexif-update/fix-log.md` with the measurement of step 3 (version diff, the three ASan reproductions, the mutation crash at iteration 1033)
- [X] T002 [P] Copy the harness into the feature: `specs/485-pictview-libexif-update/probe/exif_asan_harness.c`, `build_harness.ps1`, `make_cve_inputs.py` (add an IFD 0 offset near 4 GB input for the 132 guard)
- [X] T003 Build the harness against HEAD 26410254's library (`%TEMP%\tc_libexif\out_head`) and record the "before" results in `specs/485-pictview-libexif-update/probe/result_harness_before.txt`

## Phase 2: Foundational (the library replaced)

- [X] T004 Replace `src/plugins/pictview/exif/libexif/` with upstream `v0.6.26` `libexif/` (no `apple/`, no Makefiles, `.sym`, `.gitignore`); keep the local `_stdint.h`; UTF-8 BOM handling as the encoding guard requires
- [X] T005 Re-apply the local patches in `src/plugins/pictview/exif/libexif/`: `i18n.h` `_()` -> `TranslateText`; `exif-mem.c` `<crtdbg.h>`; `exif-loader.c/.h` `exif_loader_write_file_w` (142); MSVC warning pragmas only where /W3 warns
- [X] T006 Write `src/plugins/pictview/exif/libexif/VENDORED.md`: upstream URL, tag, commit, date, omitted files, the patch list (file, what, why), and why the 132 guard is not re-applied
- [X] T007 Update the file lists of `src/plugins/pictview/vcxproj/exif/exif.vcxproj` and `exif.vcxproj.filters` (add `exif-gps-ifd.c/.h`, `exif.h`, `exif-system.h`, `exif-data-type.h`, `exif-mnote-data-priv.h` where missing)
- [X] T008 `EXIF_DLL_VERSION` 8 -> 9 in `src/plugins/pictview/exif/exif.h` and `VERSION 9.0` in `src/plugins/pictview/exif/exif.def`
- [X] T009 Build (`build.cmd`) - BUILD SUCCEEDED without new warnings in the exif project; `dumpbin /exports` of `exif.dll` equals the contract

## Phase 3: User Story 1 - crafted photos cannot crash (P1)

- [X] T010 [US1] Build the harness against the tree, run the crafted inputs: all `ok`; record in `specs/485-pictview-libexif-update/probe/result_harness_after.txt`
- [X] T011 [US1] Mutation run of at least 1,000,000 mutants over the 91 photos (several seeds) against the tree - no crash; the same seeds against HEAD crash (negative control); record in `probe/result_fuzz.txt`
- [X] T012 [US1] GUI probe `specs/485-pictview-libexif-update/probe/pv485_probe.ps1` (in the style of 267's `pv267_probe.ps1`): crafted photos with a real picture and the crafted Exif blocks; open each in PictView and run the Exif command; before (EXIF.DLL of HEAD): the program ends; after: the window opens and the program runs; results `probe/result_before.txt`, `probe/result_after.txt`

## Phase 4: User Story 2 - real photos show the same information (P2)

- [X] T013 [US2] Listing mode in the harness (`list <file>`: every entry as number / title / value) and `specs/485-pictview-libexif-update/probe/compare_listings.py`: old vs new over the 91 photos; no entry lost, same numbers; every difference explained in fix-log.md (fix EXIF.DLL's numbering if a number moved)

## Phase 5: User Story 3 - other uses keep working (P3)

- [X] T014 [US3] Run 132's `thumb132_probe.ps1` (with `-UniRoot` on a volume without short names, so the 142 wide-name rows run) and 267's `pv267_probe.ps1` against the new build; results into `probe/regress_thumb132.txt`, `probe/regress_pv267.txt`

## Phase 6: Polish

- [X] T015 [P] `doc/third_party.txt`: libexif version 0.6.26 and the copyright line
- [X] T016 [P] `python tools/check_encoding.py --strict` - TOTAL: 0
- [X] T017 saltests (unchanged core; run once to confirm) and fix-log.md completed (before / after, commands, numbers)

## Dependencies

T001-T003 -> T004-T009 -> US1 (T010-T012), US2 (T013), US3 (T014) in any order -> T015-T017.
Parallel: T002 with T001; T015 / T016 with the stories.

## Implementation strategy

MVP = the library replaced plus US1's proof; US2 and US3 guard against regressions.

# Tasks: Current 7-Zip engine (26.06)

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Record the state before in `specs/553-7zip-2606/fix-log.md`: 087 probe and read-error rows on the 26.03 Debug and Release engines (copies kept in `%TEMP%\tc7z2606\base`)
- [X] T002 Add the option `-failat=<offset>[:<hr>]` to `specs/087-7zip-2603-rar/probe/7zdrive.cpp`

## Phase 2: Foundational

- [X] T003 Store the PPMd fixtures of libarchive in `specs/553-7zip-2606/probe/fixtures/` with their origin

## Phase 3: User Story 1 - the current engine (P1)

**Goal**: the shipped engine is 26.06. **Independent test**: file version, 3 formats, 087 probe.

- [X] T004 [US1] Replace the changed files of the subset in `src/plugins/7zip/7za/{C,CPP,DOC}` from the verified 26.06 archive; `C/Threads.c` keeps its patch; compare the whole tree with the archive
- [X] T005 [US1] Update `src/plugins/7zip/7za/TC-PATCHES.md` (version, archive, SHA-256, commit, changes that matter here, how to upgrade)
- [X] T006 [US1] Build `7za.dll` (Debug and Release) and `7zip.spl` (Debug; Release built by the review); no new warning; file version 26.06, exports unchanged

## Phase 4: User Story 2 - nothing else changes (P1)

**Goal**: same results as before. **Independent test**: `probe/engine553_probe.py`.

- [X] T007 [US2] Write `specs/553-7zip-2606/probe/engine553_probe.py`: formats, PPMd archives against the reference, read errors, both directions between the engines, updating, thread trampoline
- [X] T008 [US2] Run the 087 probe and the 553 probe on both engines and both configurations, compare the time of listing 10,000 entries (SC-004); results in `specs/553-7zip-2606/probe/`
- [X] T009 [US2] Run existing 7zip GUI probes on the hidden desktop with the new build; results in `specs/553-7zip-2606/probe/`

## Phase 5: User Story 3 - the documents tell the truth (P2)

**Goal**: every place names 26.06 and the build guards it. **Independent test**: `tools/test_check_vendored_versions.py`.

- [X] T010 [P] [US3] Name 26.06 in `doc/third_party.txt`, `README.md`, `architecture/02-solution-structure.md`, `04-dependencies.md`, `09-plugin-catalog.md`, `12-project-reference.md`, `13-enterprise-readiness.md`
- [X] T011 [US3] Add 7-Zip to `tools/check_vendored_versions.py`; run `tools/test_check_vendored_versions.py`

## Phase 6: Polish

- [X] T012 Encoding guard, `build.cmd full`, `saltests`, checks of the licence files and third-party notices
- [X] T013 `CHANGELOG.md` entry; complete `specs/553-7zip-2606/fix-log.md`

## Dependencies

T001-T003 -> T004 -> T005, T006 -> T007-T009; T010 -> T011; all -> T012, T013. US3 can run beside US2.

## Strategy

MVP is US1 with T008; US3 follows from the same change.

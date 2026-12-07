# Tasks: The packages carry every licence text and notice their third-party parts require

**Input**: `specs/456-third-party-notices/` (spec.md, plan.md, research.md, data-model.md,
contracts/third-party-notices.md, quickstart.md)
**Tests**: requested by the spec (US4, SC-004) - the check's unit tests and negative controls.

## Phase 1: Setup

- [ ] T001 Start `specs/456-third-party-notices/fix-log.md` with the measurement of step 3 (the audit table of research.md R5/R6, the coverage numbers, the engine hash) and save the audit outputs under `specs/456-third-party-notices/evidence/`

## Phase 2: Foundational

- [ ] T002 Store the fetched TextMate-permissive licence texts of the 9 grammars (url, spdx, text) in `tools/codeview/manual-licence-texts.json`
- [ ] T003 Add `"notice_npm": {"vscode-oniguruma": "1.7.0"}` to `tools/codeview/pins.json`

## Phase 3: User Story 1 - every referenced licence text is in the package (P1)

**Independent test**: every `doc\license\...` reference of `doc/third_party.txt` resolves in `doc/license/`.

- [ ] T004 [P] [US1] Add the SPDX texts `doc/license/license_apache2.txt`, `doc/license/license_mpl2.txt`, `doc/license/license_infozip.txt`, `doc/license/license_ms-pl.txt`
- [ ] T005 [P] [US1] Copy the vendored texts to `doc/license/webview2_license.txt`, `doc/license/md4c_license.txt`, `doc/license/libssh2_license.txt`, `doc/license/bzip2_license.txt` (byte-equal to their sources)

## Phase 4: User Story 2 - the Code Viewer is attributed (P1)

**Independent test**: 236 of 236 shipped assets have a block; the engine hash matches.

- [ ] T006 [US2] Write the generator `tools/codeview/build_notices.py` (contract: Code Viewer notice file; installs the pinned packages into a work folder unless `--work` is given; block parser that starts a block only at a `=` line followed by `Files:`; refuses when a shipped asset has no text or the installed onig.wasm differs from the one in `engine.js`; `--help`)
- [ ] T007 [US2] Generate `doc/license/codeview_third_party.txt` and record the generator run in `fix-log.md`; run it a second time and confirm the output is identical
- [ ] T008 [US2] Document the regeneration step in `tools/codeview/README.md`

## Phase 5: User Story 3 - the notice describes exactly what ships (P2)

**Independent test**: each audit row of research.md R5 has its entry; R6 handled.

- [ ] T009 [US3] Rewrite `doc/third_party.txt`: Tandem Commander title; references only to shipped files; new entries (WIL, Allen diff, Info-ZIP marked as modified and not an Info-ZIP release, AGG line in nanosvg, WTL/MS-PL, Code Viewer engine and assets with the MPL source statement, Gladman under the GPL alternative); libssh2 to its full notice; libexif as LGPL 2.1 with the source location; OpenSSL corrected; cmark-gfm and github-markdown-css removed; Multimedia Viewer, CHMLIB and the UnRAR plug-in moved to "Not part of these packages"
- [ ] T010 [US3] Record the WTL / MS-PL compatibility question as a `decision` item (`/tandem-backlog` add, source `measure:456`)

## Phase 6: User Story 4 - the notice cannot drift (P3)

- [ ] T011 [P] [US4] Write `tools/check_third_party_notices.py` (contract: the four failure rules, `--root`, `--help`, exit codes 0/1/2)
- [ ] T012 [P] [US4] Write `tools/test_check_third_party_notices.py`: the tree passes; negative controls fail - a missing asset block, an excluded asset listed, a changed engine hash, a dangling `doc\license` reference, a `src\` reference
- [ ] T013 [US4] Run the check from `build.cmd` after the licence file check

## Phase 7: Polish and verification

- [ ] T014 Confirm `PRIVACY.md` *Installing and uninstalling* stays true; no change expected
- [ ] T015 Add the CHANGELOG entry under `## [Unreleased]` in `CHANGELOG.md`
- [ ] T016 Run `python tools/check_encoding.py --strict`, `python tools/check_licence_files.py`, the new check and its tests, `python tools/test_bin_help.py`
- [ ] T017 Build `build.cmd` (Debug) and the release packages (`build.cmd full release portable`); list the ZIP's licence files, resolve every reference of its `doc\third_party.txt` (SC-001), and compare its licence set with the installer's by the 441 installer probe on the hidden desktop (SC-002); record in `fix-log.md`

## Dependencies

T001 → T002/T003 → (US1 T004-T005 ∥ US2 T006-T008) → US3 T009-T010 → US4 T011-T013 → T014-T017.

## Parallel opportunities

T004 ∥ T005; T011 ∥ T012.

## Implementation strategy

US1 + US2 make the packages carry what the licences require (the item's main point); US3 makes the
notice true; US4 keeps it true.

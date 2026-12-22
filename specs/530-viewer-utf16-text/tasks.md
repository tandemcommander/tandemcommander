# Tasks: UTF-16 text and letters outside the code page (530)

**Input**: `specs/530-viewer-utf16-text/` - spec.md, plan.md, research.md (D1-D10), data-model.md, contracts/text-rules.md, quickstart.md
**Tests**: `saltests` checks of the pure rules (CLAUDE.md working method), GUI probe, speed measurement.

## Phase 1: Setup

- [ ] T001 Start `specs/530-viewer-utf16-text/fix-log.md` with the measurements before (probe 11 / 13, speed, the way they were run) and the maintainer decisions

## Phase 2: Foundational (blocking)

- [ ] T002 Encoding rules (detection, decoding, character start, cells, fold, word character) in `src/common/saltextenc.h`
- [ ] T003 Text search by variants per encoding, forward and backward, whole words, in `src/common/saltextsearch.h`
- [ ] T004 Expression engine on code points in `src/common/salregexu.h`
- [ ] T005 Line layout stepper in `src/common/saltextlayout.h`
- [ ] T006 `saltests` checks of T002-T005, the engine compared with `CRegularExpression` on ASCII samples, in `src/saltests/textenc530_tests.inc`, `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - Read a UTF-16 file in the viewer (P1)

**Goal**: UTF-16 content is readable text in the viewer. **Independent test**: probe rows `Pic-*`, `V-*`.

- [ ] T007 [US1] Detection through the shared rule, whole-file knowledge, UTF-16 accepted at opening and refresh, in `src/viewer2.cpp`, `src/viewer.h`
- [ ] T008 [US1] Line ends, wrapping and lines backwards on characters in `src/viewer2.cpp`
- [ ] T009 [US1] Painting of decoded lines with cells and selection in `src/viewer.cpp`
- [ ] T010 [US1] Offset <-> column, mouse, keyboard and double-click selection on characters in `src/viewer2.cpp`, `src/viewer3.cpp`
- [ ] T011 [US1] Find, find next / previous, whole words, expressions in wide content in `src/viewer3.cpp`, `src/viewer.cpp`
- [ ] T012 [US1] Copy, drag and Copy to file of wide content, the 4 GB size fix, in `src/viewer2.cpp`, `src/viewer3.cpp`
- [ ] T013 [US1] The two encodings in the Convert menu, their commands and marks, one switch function, in `src/viewer3.cpp`, `src/resource.rh2`

## Phase 4: User Story 2 - Find Files finds text in any encoding (P1)

**Goal**: content search in UTF-8, UTF-16 and code page, any letters. **Independent test**: probe rows `Grep-*`, `speed530.ps1`.

- [ ] T014 [US2] Prepared search forms in `CGrepData` in `src/find.h`, `src/finddlg1.cpp`
- [ ] T015 [US2] Content test by detected encoding, text and expressions, in `src/find.cpp`

## Phase 5: User Story 3 - DB Viewer's Find with any letters (P2)

**Goal**: Unicode cells are searched as Unicode. **Independent test**: probe rows `Db-*`.

- [ ] T016 [US3] Find text and history as UTF-8 in `src/plugins/dbviewer/dialogs.cpp`, `src/plugins/dbviewer/dialogs.h`, `src/plugins/dbviewer/dbviewer.cpp`
- [ ] T017 [US3] Search of Unicode and code-page cells, messages, in `src/plugins/dbviewer/renmain.cpp`

## Phase 6: User Story 4 - Files without a mark and large files (P2)

**Goal**: a file without a mark is recognised when certain, else chosen by hand; large files open at once. **Independent test**: probe rows `V-nobom-*`, `V-menu-*`, `V-large`.

- [ ] T018 [US4] Verify and correct files without a mark, wrong choice and return, block borders, half pairs, odd sizes, in `src/viewer2.cpp`, `src/viewer3.cpp`

## Phase 7: Polish & verification

- [ ] T019 New probe rows (wrap, big-endian, no mark, CJK, selection, menu, expressions, whole words, code page, hex, UTF-32, large file, DB Viewer) in `specs/530-viewer-utf16-text/probe/utf530_rows.ps1`
- [ ] T020 Encoding guard, the build's checks, `.\build.cmd`, `saltests`; probe after; speed after on Release; regression probes 446, 398, 397, 311; results in `specs/530-viewer-utf16-text/fix-log.md`
- [ ] T021 [P] Manual pages of the viewer and Find in `help/src/hh/salamand/`
- [ ] T022 `CHANGELOG.md` entry, `specs/FEATURE-HISTORY.md` entry (at close, SKILL step 8)

## Dependencies

T002 before T003-T005; T006 after them; Phase 2 before all stories. US1 before US4 (same code). US2 and US3 depend only on Phase 2.

## Parallel opportunities

US1, US2 and US3 touch different files after Phase 2; T021 is independent.

## Implementation strategy

MVP: US1. Then US2, US3, US4; one build and its probe rows after each story.

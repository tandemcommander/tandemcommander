# Tasks: The language list shows every language by its own name

**Input**: spec.md, plan.md, research.md

## Phase 1: Setup

- [X] T001 Measure the state before with a portable build of 4285cec6e and `specs/551-native-language-names/probe/names551.ps1`; record it in `fix-log.md`

## Phase 2: Foundational

- [X] T002 Write `src/common/sallangname.h`: first letter by the language's rule, native name of a LANGID
- [X] T003 Write `src/saltests/lang551_tests.inc` and include it in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - the list (P1)

- [X] T004 [US1] Use the header in `CLanguage::GetLanguageName` in `src/salamdr2.cpp`; correct the comment in `src/dialogs2.cpp`
- [X] T005 [US1] Fit the columns to the names after each filling in `src/dialogs2.cpp`
- [X] T006 [US1] Probe: 12 names, order, selection, cut names, scroll bar, in English, Czech, Russian and Chinese, Light and Dark; the list of a plug-in

## Phase 4: User Story 2 - the configuration page (P2)

- [X] T007 [US2] Probe: the field equals the list's row, also after another language was chosen

## Phase 5: Polish

- [X] T008 Encoding guard, `build.cmd full`, `saltests`, `translator.vcxproj` (Release|Win32) from scratch
- [X] T009 Independent review, closing records

**Dependencies**: T001 before T004; T002 before T003 and T004; T006 and T007 after T005 and run in parallel copies. **MVP**: User Story 1.

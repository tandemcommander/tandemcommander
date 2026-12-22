# Tasks: Remaining code-page conversions: fix the lossy ones, sort the rest

## Phase 1: Foundation

- [X] T001 [FR-008] `SalLegacyToWAlloc` / `SalLegacyToW` in `src/common/salunicode.*`: valid UTF-8 exactly, other bytes by the code page, low memory = NULL
- [X] T002 [FR-001] `src/common/salstreamlist.h`: stream names as one heap text, the ignorable lists
- [X] T003 [FR-006] `src/common/salshellname.h`: a shell display name as whole UTF-8 on the heap
- [X] T004 [FR-004] `src/common/salcomspec.h`: the shell's command line, its limit in UTF-16 units, the name the policy is asked about
- [X] T005 `src/saltests/cp526_tests.inc` for T001-T004

## Phase 2: User story 1 (P1)

- [X] T010 [US1] [FR-001] [FR-002] `src/fileswn6.cpp`, `src/dialogs6.cpp`: the question before streams are lost

## Phase 3: User story 2 (P1)

- [X] T011 [US2] [FR-004] [FR-005] `src/editwnd.cpp`: both COMSPEC sites, the policy

## Phase 4: User story 3 (P2)

- [X] T020 [US3] [FR-003] `src/shares.cpp`, `src/dialogs6.cpp` DeleteShare
- [X] T021 [US3] [FR-006] `src/shellib.cpp` GetSHObjectName and its two callers; the two name comparisons
- [X] T022 [US3] [FR-007] `src/pack1.cpp`, `src/pack2.cpp` PackListName and its messages
- [X] T023 [US3] [FR-008] `geticon.cpp`, `shellib.cpp`, `salamdr2.cpp`, `salshelllink.h`, `fileswn1.cpp`, `shiconov.cpp`, `codetbl.cpp`
- [X] T024 [US3] [FR-008] texts: `packac.cpp`, `dialogs.cpp`, `mainwnd3.cpp`, CF_TEXT of `CTextDataObject`, PictView's message

## Phase 5: User story 4 (P2)

- [X] T030 [US4] [FR-009] `code-page-lines.tsv` + `check_lines.py`
- [X] T031 [US4] [FR-010] `recommendation.md`

## Phase 6: Checks

- [X] T040 Encoding guard, code-page call check, path buffer check, build, saltests
- [X] T041 The sandbox probe on the after build
- [ ] T042 Independent review
- [ ] T043 History, changelog, closing report, backlog

Dependencies: phase 1 before 2-4; T010, T011 and T020-T024 touch different functions; T030 after all code.

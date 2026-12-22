# Tasks: Fixed path buffers in the core replaced by a path type

## Phase 1: Foundation (US3 first - the number can only fall)

- [X] T001 `tools/check_path_buffers.py`: scanner, list compare, heap rules, self-test
- [X] T002 `src/common/salpathbuf.h`: `CSalHeapArray<T, N>`; included by `src/precomp.h`
- [X] T003 [US1] `src/common/salpath.cpp`: a relative path resolved whole (FR-007)
- [X] T004 [US1] `MakeCopyWithBackslashIfNeeded` on the heap; `src/snooper.cpp` watches a path of any length

## Phase 2: Classing and conversion, by route (US1, US2; FR-001 - FR-004, FR-006, FR-008) - rules in contracts/path-buffer-rules.md

- [X] T010 [P] view, edit, find: fileswn5, fileswn4, viewer*, find*, execute (group A)
- [X] T011 [P] change path, panel: fileswn0-3, filesbx1, filesmap, stswnd, editwnd (group B)
- [X] T012 [P] copy, move, delete scripts, tree, tabs: fileswn6-b, fileswnt, paneltabs, fileswnd.h (group C)
- [X] T013 [P] core services: salamdr1-7, src/common, snooper, shares (group D)
- [X] T014 [P] worker, shell, main window: worker, shellib, shellsup, salshlib, mainwnd1-5, safefile (group E)
- [X] T015 [P] dialogs, configuration, drives (group F)
- [X] T016 [P] plug-in glue, archivers, cache, the rest (group G)

## Phase 3: Together

- [X] T020 Merge the inventory into `tools/path_buffers.tsv`; `build.cmd` runs the check; `architecture/08-code-standards.md`
- [X] T021 Build; `saltests` with `pb525_tests.inc`
- [X] T022 [US2] `frames.py` after: no frame of 90,000 bytes or more
- [X] T023 [US1] GUI probe `probe/pb525_probe.ps1`, before and after
- [X] T024 [US3] Negative control: an added buffer fails the build, a removed one asks for the list
- [X] T025 Encoding guards; `check_cp_calls`; other checks of `build.cmd`

## Phase 4: Closing

- [X] T030 Independent review, findings fixed
- [X] T031 History, changelog, closing report, backlog

Dependencies: Phase 1 before 2; T010-T016 touch disjoint files; T020 needs all of them.

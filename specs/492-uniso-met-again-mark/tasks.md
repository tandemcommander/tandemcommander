# Tasks: An ISO 9660 folder met again marks the listing incomplete

**Input**: `specs/492-uniso-met-again-mark/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: the project requires them for pure decisions (saltests) and a probe for user-visible behaviour.

## Phase 1: Setup

- [ ] T001 Start `specs/492-uniso-met-again-mark/fix-log.md` with the measurement at 7da5092f (401 probe rows IS-HLINK, IS-LOOP: image deleted) and the consumers of the met-again path in `src/plugins/uniso/iso9660.cpp` (fit walk, listing walk, `CountUnder`)

## Phase 2: Foundational

- [ ] T002 Add `SalIsoMetAgainMarks(bool quietWalk)` (feature 492) to `src/common/salisowalk.h`

## Phase 3: User Story 1 - an image with a folder met again is never deleted by a whole unpack (P1)

**Goal**: the listing walk marks the listing when it meets a folder again.
**Independent test**: probe row IS-HLINK keeps the image.

- [ ] T003 [US1] In `CISO9660::ListDirectoryRe` (`src/plugins/uniso/iso9660.cpp`) mark `Image->ListingLeftOut.SetIncomplete()` when `SalIsoMetAgainMarks(FitCheck != FALSE)` on a folder met again; update the comments there and in `CISO9660::ListDirectory`
- [ ] T004 [P] [US1] Add `TestIsoWalk492` to `src/saltests/saltests.cpp` (the rule; a model of a listing walk with a quiet count walk sharing its visited set: IS-HLINK and IS-LOOP marked, IS-SHARE / IS-MANY not, a count walk meeting a folder of the listing walk not marked) and call it after `TestIsoWalk401`
- [ ] T005 [P] [US1] Write `specs/492-uniso-met-again-mark/probe/iso492_probe.ps1` from 401's probe (images by `specs/401-uniso-share-length/probe/img401.py`): IS-HLINK and IS-LOOP with `-KeepImage`

## Phase 4: User Story 2 - well-formed images unchanged (P1)

- [ ] T006 [US2] Run the probe rows IS-SHARE, IS-SHARE2, IS-MANY (image deleted) and the regression probes of 328 and 400 on the built tree; record in `specs/492-uniso-met-again-mark/fix-log.md`

## Phase 5: User Story 3 - loops bounded, quiet walks quiet (P2)

- [ ] T007 [US3] Negative controls: a mutant of `SalIsoMetAgainMarks` (always true / always false) fails `TestIsoWalk492`; 328's LOOP rows pass; record in `specs/492-uniso-met-again-mark/fix-log.md`

## Phase 6: Polish

- [ ] T008 Encoding guard `python tools/check_encoding.py --strict`, `.\build.cmd`, saltests; record numbers in `specs/492-uniso-met-again-mark/fix-log.md`
- [ ] T009 Probe before (main's build: IS-HLINK, IS-LOOP fail) and after (all PASS) into `specs/492-uniso-met-again-mark/probe/`

## Dependencies

T001 → T002 → T003 → (T004, T005 in parallel) → T006 → T007 → T008 → T009. MVP = US1 (T002-T005).

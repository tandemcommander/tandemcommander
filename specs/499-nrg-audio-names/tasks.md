# Tasks: NRG audio track names made UTF-8 and safe

**Input**: Design documents from `specs/499-nrg-audio-names/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/listed-name.md, quickstart.md

**Tests**: requested by the project rules (pure decisions get `saltests` checks; the GUI is proven by
a hidden-desktop probe, stop-rules §2.5 / §2.7).

## Phase 1: Setup

- [X] T001 Start `specs/499-nrg-audio-names/fix-log.md` with the measurement before (build at 9bf6ad47, `nrg499_probe` 8 PASS / 2 FAIL, `probe/result_before.txt`)

## Phase 2: Foundational

- [X] T002 Add `SalNrgTextIsStrictUtf8`, `SalNrgLabelToU8Alloc` and `SalNrgAudioTrackListedNameAlloc` to `src/common/salnrgcdtext.h` (include `salarcname.h`; header comment updated) per `contracts/listed-name.md`

## Phase 3: User Story 1 - unsafe characters (P1)

**Goal**: a title `..\..\X` / `a:b|c` lists as `01 .._.._X` / `02 a_b_c`.
**Independent Test**: probe rows L-BSLASH and L-PLAIN.

- [X] T003 [US1] `CAudio::ListDirectory` in `src/plugins/uniso/audio.cpp` builds the name with `SalNrgAudioTrackListedNameAlloc` (comment: feature 499)
- [X] T004 [P] [US1] `saltests` group `TestNrgAudioName499` in `src/saltests/saltests.cpp`: cleaning checks (`..\..\X`, `a:b|c`, trailing dot / space, control bytes, empty title, ASCII names byte for byte, long titles whole)

## Phase 4: User Story 2 - Latin-1 titles (P1)

**Goal**: a Latin-1 title lists as the right UTF-8 characters; a UTF-8 title is kept.
**Independent Test**: probe rows L-LATIN1, L-UTF8, L-EMPTY.

- [X] T005 [US2] `TestNrgAudioName499` in `src/saltests/saltests.cpp`: the strict UTF-8 test (overlong, surrogates, above U+10FFFF, cut sequences, 4-byte forms; agrees with `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS)` - `EnsureU8Name`'s test - for every 1-3-byte sequence and the 4-byte boundaries) and the ISO 8859-1 conversion (every byte 0x00-0xFF, a 4096-byte title whole, result always strict UTF-8)
- [X] T006 [US2] Mutants: skip the conversion / skip the cleaning / keep invalid UTF-8 - each makes checks of `TestNrgAudioName499` fail; record in `specs/499-nrg-audio-names/fix-log.md`

## Phase 5: Polish & verification

- [X] T007 `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [X] T008 `.\build.cmd` -> `BUILD SUCCEEDED`; `saltests` -> 0 failed
- [X] T009 Probe after: `nrg499_probe` -> 10 PASS / 0 FAIL (`specs/499-nrg-audio-names/probe/result_after.txt`); regression probe `specs/350-nrg-cuex-bounds/probe/nrg350_probe.ps1` (`probe/regress_350.txt`)
- [X] T010 Record before / after, commands and results in `specs/499-nrg-audio-names/fix-log.md`

## Dependencies

T001 -> T002 -> (T003, T004) -> T005 -> T006 -> T007..T010. US1 and US2 share the rule of T002; both
stories are proven by the same probe.

## Parallel opportunities

T003 (audio.cpp) and T004 (saltests.cpp) touch different files.

## Implementation strategy

MVP = T002 + T003 (both stories come from the one rule); then the tests and the probe.

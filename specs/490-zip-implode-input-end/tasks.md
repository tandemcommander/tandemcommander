# Tasks: ZIP decoders stop at the end of a member's compressed data

**Input**: `specs/490-zip-implode-input-end/` (plan.md, spec.md, research.md, contracts/input-end.md)
**Tests**: requested by the item (harness / probe evidence) - included.

## Phase 1: Setup

- [X] T001 Start `specs/490-zip-implode-input-end/fix-log.md` with the measurement at HEAD 7ec78f9c (480 harness rerun: explode 51 findings)
- [X] T002 [P] Copy the 480 harness to `specs/490-zip-implode-input-end/probe/mutate490/` (harness.cpp, stubs, runner `mutate490.py`); its refill calls the plug-in's `InputAtEnd` (falls back to the old behaviour when built against code without it, for the before run); add the 16 KiB-cut Deflate row and a valid-Implode family to the runner
- [X] T003 [P] Write the test Implode encoder `specs/490-zip-implode-input-end/probe/mkimplode490.py` (4 KiB / 8 KiB window, with / without literal tree, matches with and without extra length byte, a stream ending at exactly 16,384 compressed bytes with a last code that needs look-ahead, a short stream with a large declared size) writing raw streams and ZIP archives; confirm every valid archive with `7z t`

## Phase 2: Before measurements

- [X] T004 Build the unchanged tree (`build.cmd`) and write the GUI probe `specs/490-zip-implode-input-end/probe/zip490_probe.ps1` (from `specs/480-zip-unshrink-bounds/probe/zip480_probe.ps1`): VALID-UNP, VALID-COPY, SHORT-UNP, SHORT-COPY, MIXED-UNP, each with an END row
- [X] T005 Run the probe before the fix -> `probe/result_before.txt`; run the harness before (`probe/result_harness_before.txt`)

## Phase 3: User Story 1 - a crafted Implode member cannot crash or leak (P1)

- [X] T006 [US1] Add `INPUT_END_PAD` and the `InputAtEnd` declaration to `src/plugins/zip/inflate.h`; define the read-only zero block and `InputAtEnd` in `src/plugins/zip/inflate.cpp`
- [X] T007 [US1] `Refill` in `src/plugins/zip/extract.cpp`: call `InputAtEnd` at the end of the data, on a read error, on the MAC read error and on the MAC mismatch
- [X] T008 [US1] Explode's `NEEDBITS` in `src/plugins/zip/explode.cpp`: return 4 at `IDS_EOF` once the zero block is used up (contract item 4)

## Phase 4: User Story 2 - valid members byte-identical (P1)

- [X] T009 [US2] Run the valid-Implode family of the harness (before and after) and the VALID probe rows; record in fix-log.md

## Phase 5: User Story 3 - the other refill routines (P2)

- [X] T010 [P] [US3] `VerifyRefill` in `src/plugins/zip/extract.cpp`: `InputAtEnd(IDS_EOF)` when nothing is left
- [X] T011 [P] [US3] `InflateBufferRefill` in `src/plugins/zip/common.cpp`: `InputAtEnd(1)`

## Phase 6: Polish

- [X] T012 `build.cmd`, encoding guard, harness after (`probe/result_harness_after.txt`: 0 findings, Deflate cut clean, valid family identical; the unreduce / inflate families' return codes and output hashes identical before and after - FR-005), GUI probe after (`probe/result_after.txt`)
- [X] T013 Negative control: the harness with Explode's new `NEEDBITS` check removed must hang/produce to the declared size (bounded by OUT_CAP) - recorded in fix-log.md
- [X] T014 fix-log.md complete: before / after, commands, results

## Dependencies

T001-T003 -> T004-T005 (before) -> T006-T008 -> T009 -> T010-T011 -> T012-T014. US1 is the MVP.

# Tasks: ZIP - a crafted Shrink member stays inside the decoder's tables

**Input**: `specs/480-zip-unshrink-bounds/` (plan.md, spec.md, research.md, data-model.md, contracts/salunshrink.md)
**Tests**: required by the spec (FR-008, SC-001..SC-004).

## Phase 1: Setup

- [ ] T001 Record the HEAD measurement (harness, results) in specs/480-zip-unshrink-bounds/fix-log.md and probe/before/ (done before the spec; verify it is complete)

## Phase 2: Foundational

- [ ] T002 Write the bounded decoder `SalUnshrink` per contracts/salunshrink.md in src/common/salunshrink.h (int codes; refusals BAD_CODESIZE / BAD_CODE / BAD_CHAIN / BAD_FREE_NODE / BAD_FULL; 5.20 valid-stream behaviour: full-range partial clear, ignored escapes, KwKwK for any free code, trailing-code and end-of-stream handling)

## Phase 3: User Story 1 - a crafted Shrink member is refused (P1)

**Goal**: every crafted stream is a data error, nothing outside the tables is touched.
**Independent test**: saltests fixtures in guard zones; the GUI probe's crafted archives.

- [ ] T003 [US1] Replace the body of `Unshrink` in src/plugins/zip/unshrink.cpp with an adapter over `SalUnshrink` (reader: NextByte2 + Input->Error -> EOF / READ_ERROR; writer: OutBuf + Flush; result 0 / 1 / 2 / 3 = bad data); remove `partial_clear` and the READBITS macro
- [ ] T004 [US1] Handle result 3 in `CZipUnpack::UnShrinkFile` in src/plugins/zip/extract.cpp: `ProcessError(IDS_ERRCOMPDATA, 0, FileNameDisp, PE_NORETRY | DialogFlags, &SkipAllDataErr)` -> DEC_SKIP / DEC_CANCEL + IDS_NODISPLAY, as the EOF branch
- [ ] T005 [P] [US1] Write the reference encoder (mirrors the decoder's dictionary; code-size escapes; partial clear when full; optional forced clear every N codes; never a self-linked / unreachable code) in src/saltests/unshrink480_encoder.inc
- [ ] T006 [US1] Write `TestUnshrink480` in src/saltests/unshrink480_tests.inc: guard-zoned tables; one crafted fixture per refusal (code size 14 and 16, self-linked orphan, orphan with a cleared parent, full dictionary, a chain longer than the stack through a self-loop and through a two-node loop); the edge cases of the spec (code size 13 accepted, unknown escape ignored, escape at the end, first code > 255, trailing partial code); an instrumented copy of the 5.20 decoder that reports every out-of-table index; include and call it from src/saltests/saltests.cpp

## Phase 4: User Story 2 - valid shrunk files byte for byte (P1)

**Goal**: valid streams decode exactly as before.
**Independent test**: round trip + old decoder + 7-Zip.

- [ ] T007 [US2] Add to `TestUnshrink480` in src/saltests/unshrink480_tests.inc: valid streams (one byte, KwKwK runs, text, random 200 KiB with all code sizes and >= 3 partial clears, forced clears every N codes) - new decoder == original data == instrumented old decoder (no violation); a 10,000-stream random campaign (guards intact; when the new decoder accepts, the old one gives the same bytes)
- [ ] T008 [US2] Write specs/480-zip-unshrink-bounds/probe/mkshrink480.cpp: writes ZIP archives (method 1 members from the encoder: valid text / random / forced-clear; crafted: code size, self-loop, orphan, full dictionary; a mixed archive with a crafted and a stored member) into a folder; run `7z t` on each and record the result in probe/result_7z.txt
- [ ] T009 [US2] Write the hidden-desktop GUI probe specs/480-zip-unshrink-bounds/probe/zip480_probe.ps1 (style of specs/113-zip-read-error-skip/probe/zipskip_probe.ps1, registry backup / restore): extract the valid archive (files byte-identical, no box), extract each crafted archive (the data-error box, no crash, no hang), Skip in the mixed archive extracts the other member; run before (main build, if feasible) and after

## Phase 5: User Story 3 - mutation pass (P3)

- [ ] T010 [US3] Write and run the guarded harness in specs/480-zip-unshrink-bounds/probe/mutate480/ over the plug-in's explode.cpp, unreduce.cpp, inflate.cpp (Deflate64) with random / mutated streams; record findings and apply the severity rule (<= 5 fixed here with a check, >= 6 Inbox) in fix-log.md

## Phase 6: Polish

- [ ] T011 Run `python tools/check_encoding.py --strict`, `.\build.cmd`, saltests; record in fix-log.md
- [ ] T013 [US2] Time the new decoder against the measurement harness's old decoder on a valid stream of at least 1 MiB (probe/before harness extended, or a timing harness in probe/); record in fix-log.md (FR-010: at most 1.5x)
- [ ] T012 Add the release-checklist line: real PKZIP 1.x shrunk archives extract byte-identically (feature 480)

## Dependencies

T002 -> T003, T004, T006, T007; T005 -> T006, T007, T008; T003 + T004 + T008 -> T009; T010 independent.

## Parallel examples

T005 alongside T002; T010 alongside T008 / T009.

## Implementation strategy

MVP = Phases 2-3 (the defect closed and tested); then US2 (compatibility proven), then US3.

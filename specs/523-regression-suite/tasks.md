# Tasks: Repeatable test of long paths and Unicode names in the running program

**Input**: `specs/523-regression-suite/` (plan.md, spec.md, research.md, data-model.md, contracts/)

## Phase 1: Setup

- [X] T001 Create `tools/regression/` and `specs/523-regression-suite/fix-log.md` (measurement of step 3 recorded)

## Phase 2: Foundational

- [X] T002 [P] Native helper `tools/regression/native.cs`: windows of a pid, class / wide text, children, post / send with timeout, wide WM_SETTEXT / WM_GETTEXT, IsHungAppWindow, PrintWindow capture, cross-process list-view count and item text, `\\?\` file ops (exists, kind, mkdirs, write, read, copy tree, remove tree, list tree, SHA-256), GetACP / GetOEMCP / RtlAreLongPathsEnabled
- [X] T003 [P] Data generator `tools/regression/make_testdata.ps1`: the attachment translated to English; categories u, n, w, s, c, b, lf, ld, lp (259, 260, 261, 300, 1,000, 32,000), lu, dp, t, z, plus `x` (unpaired surrogate names: a lone high and a lone low surrogate, file and folder); manifest with `RelHex` / `RelEsc`; `-Verify` comparing UTF-16 units, reporting MISSING / EXTRA / mismatches; `-Clean` guarded by the signature file
- [X] T004 Library `tools/regression/lib.ps1`: logging, start the program (`-l`/`-r`/`-p`), wait for windows, send keys to the left list, commands, dialog serving (answers Skip / Yes / Yes to all / OK, records texts and captures), location through Change Directory, walk down a chain, close the program and crash evidence (process, WM_NULL, fatal windows, exit code, bug reports, WER dumps, Application-log events), verdict per contracts/results.md including `known-failures.json`

## Phase 3: User Story 1 - one command runs the ten operations (P1)

**Independent test**: `run-regression.ps1 -States cp1250-lpe1` ends with a summary of rows for browse, copy, move, delete, rename, find, view, compare, pack, unpack.

- [X] T005 [US1] Tests in `tools/regression/suite.ps1`: browse (each name category: names seen by the program through select-all + Copy (CF_HDROP) compared with the disk; walk down ld/lp/lu chains to 300, 1,000 and 32,000 checking the location), copy and move (unicode group and long group, verified against the manifest; move also leaves the source empty), delete (both groups, default mode = Recycle Bin, the permanent-delete question answered Yes; nothing left), rename (accented -> mixed, emoji -> mixed, NFC -> NFD, unpaired surrogate, a file in a 300-character folder; the new name on the disk), find (names with Chinese, accented, emoji, surrogate, `F32000_*`, `F1000_*`; content in UTF-8 / UTF-16 / cp1250; results read from the list), view (UTF-8, UTF-16, cp1250 content, Chinese name, 255-unit CJK name, the 1,000 and 32,000 files with the long line - the viewer closed with WM_CLOSE while its question may be open), compare (unicode folder with one changed file; long folders), pack (unicode and long groups into ZIP, extracted and verified), unpack (unicode.zip, longpath.zip, legacy_cp852.zip, verified; ZIP browsed and copied out)
- [X] T006 [US1] In-sandbox state script `tools/regression/sbx-state.ps1`: copy the build to the sandbox disk, WER LocalDumps on, set `LongPathsEnabled`, record the measured state, generate the data once per sandbox boot, warm-up start (fresh configuration), run the suite, copy event log (`wevtutil epl`), event text, dumps and bug reports to the output, write `DONE`
- [X] T007 [US1] Host command `tools/regression/run-regression.ps1`: comment-based help, refusals (101-105), start the sandbox with the configuration of research R1, share folders, connect on the hidden desktop, set the code page and restart, run states in order, overall time limit, summary and exit code, stop the sandbox in `finally`
- [X] T008 [US1] `tools/regression/known-failures.json` (empty list) and `tools/regression/README.md`

## Phase 4: User Story 2 - a crash is never reported as passed (P1)

**Independent test**: the 0.6.1 portable build fails the long-line view row with a `crash:` reason.

- [X] T009 [US2] Negative control: run `-Tests view` with the 0.6.1 portable build -> FAIL with crash; with the current build -> PASS; record in fix-log and `specs/523-regression-suite/probe/`
- [X] T010 [US2] Negative control: `-Tests copy` with a manifest holding one added item -> FAIL `disk: MISSING`; a known-failures entry matching a crash row leaves it FAIL

## Phase 5: User Story 3 - four states (P2)

**Independent test**: a default run lists every row in four states with measured ACP and LongPathsEnabled.

- [X] T011 [US3] Full run of the four states with the current Release build; results summary copied to `specs/523-regression-suite/probe/`; every FAIL analysed: a product defect of severity 5 or less fixed here, 6 or more an Inbox item (`measure:523`), a by-design limit with an owning item a `known-failures.json` entry, a suite defect fixed; the run's duration recorded against SC-005 (two hours)
- [X] T012 [US3] Host unchanged check: registry key export hash and clipboard text before / after a run (SC-004)

## Phase 6: Polish

- [X] T013 Encode all new files UTF-8 with BOM (scripts ASCII-only content); `python tools/check_encoding.py --strict`; `.\build.cmd`
- [X] T014 `decision` item: add the suite's run to the release steps (`backlog/RELEASE.md`)? (item *Approach*)
- [X] T015 fix-log, FEATURE-HISTORY entry, closing report

## Dependencies

T001 -> T002, T003 (parallel) -> T004 -> T005 -> T006 -> T007 -> T008 -> T009, T010 -> T011 -> T012 -> T013..T015.
US2 and US3 need US1's command. MVP: US1 with one state.

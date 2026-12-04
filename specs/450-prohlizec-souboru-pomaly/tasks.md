# Tasks: F3 shows an empty viewer window for about 10 s before the content appears

**Input**: `specs/450-prohlizec-souboru-pomaly/` - spec.md, plan.md, research.md, data-model.md,
contracts/webhost-datafolder-settings.md, quickstart.md
**Tests**: requested (the maintainer's decision: "above all test - before and after the fix, and
for regressions"): the guard's unit tests, the feature probe, the pair test, the regression probes.

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup

- [X] T001 Start `specs/450-prohlizec-souboru-pomaly/fix-log.md` with the step-3 measurements (evidence table, runs `run`-`run6`) and the R2 pair experiment (both orders + control), and record that the before build is preserved in `build/tandemcommander/Debug_x64_before450` (copied from the Debug build of 9a274c0c, sources = main 4e4ebfa9 for `src/`)

## Phase 2: Foundational (the probe that measures every story)

- [X] T002 Write `specs/450-prohlizec-souboru-pomaly/probe/netlog450.py`: reads a net-log JSON and a JSON list of F3 events (`{"label", "kind": "code"|"md", "t_ms"}` in Unix ms), converts net-log times with `constants.timeTickOffset`, prints one row per F3 (label, F3 -> first content request after it: `https://codeview.invalid/text` or `https://mdview.invalid/doc.html`, in ms, or MISSING) and the count of URL requests to hosts ending in `smartscreen.microsoft.com`; `--limit-ms N` makes it print PASS/FAIL per row and overall (content <= N and zero SmartScreen requests); exit 0 PASS, 1 FAIL, 2 usage; `--help`
- [X] T003 Write `specs/450-prohlizec-souboru-pomaly/probe/f3probe450.ps1` (from the evidence `f3probe.ps1`): parameters `-Exe`, `-Work`, `-Scenario keeper|nokeeper|burst|rearm`; creates the fixtures (`a.txt`, `b.txt`, `c.md` with a heading, a link and a code block) in `<Work>\fx`; backs up `HKCU\Software\Tandem Commander` to `<Work>\reg_before.reg` and restores it at the end (also on error), then compares an export hash; for `nokeeper` sets `KeepReady=0` for CODEVIEW and MDVIEW under `...\Settings\Plugins Configuration` before the start; views a.txt, b.txt, a.txt, c.md, b.txt (keeper/nokeeper: 5 views, SC-002), 10 quick views alternating a/b right after the start (burst), or kills the engine's browser process between two views (rearm); records each F3 post time into `<Work>\f3events.json`; checks that 60 s after the last viewer closes the engine still runs (keeper; US3 scenario 2) and that no `#32770` dialog appears; prints the engine process list per step
- [X] T004 Write `specs/450-prohlizec-souboru-pomaly/probe/run450.cmd`: argument `before|after` and scenario; sets `WEBVIEW2_USER_DATA_FOLDER` to a fresh folder per run, `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS` to the product's argument set + `--log-net-log=<file>` + `--host-resolver-rules="MAP codeview.invalid tcnope7731.local, MAP mdview.invalid tcnope7731.local"` (lookup slowed), runs f3probe450.ps1 against `Debug_x64_before450` or `Debug_x64`, then netlog450.py with `--limit-ms 500`

**Checkpoint**: the probe reproduces the defect on the before build (FR-008).

- [X] T005 Run `run450.cmd before keeper` and `before burst` on the hidden desktop; record in fix-log.md (expected: content late on the views, SmartScreen requests > 0)

## Phase 3: User Story 1 + 2 - content at once, nothing sent to SmartScreen (P1)

**Goal**: every controller has reputation checking off; no view waits on the lookup.
**Independent test**: `run450.cmd after keeper|nokeeper|burst` PASS.

- [X] T006 [US1] Add `bool TcWebApplyDataFolderSettings(ICoreWebView2* webview)` to `src/common/webhost/webhost.cpp` (contract: sets `ICoreWebView2Settings8::put_IsReputationCheckingRequired(FALSE)`, reads it back, `TRACE_E` on mismatch in Debug, returns whether in force; NULL-safe) and declare it in `src/common/webhost/webenvopts.h`
- [X] T007 [US1] Replace the 021 lines in `ApplyControllerReady` (`src/common/webhost/webhost.cpp`) with a call of the helper inside the lockdown block
- [X] T008 [US1] Call the helper in `CTcWebKeeper::ControllerReady` (`src/common/webhost/webkeeper.cpp`) right after `get_CoreWebView2` succeeds, before handlers and `TrySuspend`; comment why (folder-wide effect, GitHub #38)
- [X] T009 [US1] Build (`.\build.cmd`), then run `run450.cmd after keeper`, `after nokeeper`, `after burst`, `after rearm`; record in fix-log.md (SC-001, SC-002, SC-004)

## Phase 4: User Story 3 - no regressions (P1)

**Goal**: everything the shared host serves behaves as before.
**Independent test**: the regression probes give the same rows on both builds.

- [X] T010 [P] [US3] Write `specs/450-prohlizec-souboru-pomaly/probe/f3pair450.ps1` (+ `runpair450.cmd`): the before build starts with its keeper and views a file, the fixed build views two files in the same data folder, the before build views again, both in both orders; PASS = no `#32770` dialog, a viewer window with a title in each (FR-004, SC-005); run it and record
- [ ] T011 (081 done 24/24 before and after; 262, 408, 424, 430 NOT DRIVEN - they refuse while the maintainer's instance runs; owed to a person, see fix-log) [US3] Run the regression probes of 081 (`specs/081-mdview-shared-webhost/probe/mdview_probe.ps1`), 262 (`specs/262-codeview-code-tables/probe/cvtab262_probe.ps1`), 408 (`specs/408-mdview-code-copy/probe/copy408_probe.ps1`), 424 (`specs/424-webview-dpi-awareness/probe/dpi424_probe.ps1`) and 430 (`specs/430-mdview-reload/probe/reload430_probe.ps1`) against the before build and the fixed build on the hidden desktop (registry backed up and restored); compare the rows in fix-log.md (SC-003)

## Phase 5: Guard and contract (FR-006, FR-007)

- [X] T012 [P] Write `tools/check_webview_settings.py` (contract G1-G3, `--root`, `--help`, exit 0/1/2, docstring in the style of `check_portable_regsites.py`)
- [X] T013 [P] Write `tools/test_check_webview_settings.py` (fixture trees: the good tree passes; keeper without the call fails; a second `put_IsReputationCheckingRequired` in a plug-in fails; one in a comment or string passes; a third creator without the call fails; no creator at all fails; the argument literal in two files fails; `NEG_CHECK` hook as in `test_check_portable_regsites.py`) and run it; run the check against `main`'s tree as a negative control (expected: G2 fails for webkeeper.cpp)
- [X] T014 Hook the guard into `build.cmd` after `check_licence_files.py` (comment `:: Feature 450: ...`, `if errorlevel 1` block)
- [X] T015 [P] Update `architecture/11-webview2-integration.md`: §2.2 - arguments of a later environment are not silently ignored: measured in 450, a differing set makes the later instance's viewers fail (engine unavailable), so extending the set breaks running older instances; §2.3 - reputation checking is per data folder in effect and set only through `TcWebApplyDataFolderSettings()`; §2.4 keeper bullet - the keeper applies the folder settings first; the guard named in §2.2 / §2.3
- [X] T016 [P] Check `PRIVACY.md`: the SmartScreen sentence is now true; text unchanged (FR-007) - note in fix-log.md

## Phase 6: Polish

- [X] T017 Run `python tools/check_encoding.py --strict`, `.\build.cmd`, `saltests`; record numbers in fix-log.md; record the edge cases covered by reading the code: no portable-specific branch in `src/common/webhost` (only the folder path differs; every probe run uses its own folder), a runtime without `ICoreWebView2Settings8` skips the setting (QueryInterface), FR-003 left out per research R2
- [X] T018 Copy the item's `evidence/` (scripts and outputs) into `specs/450-prohlizec-souboru-pomaly/evidence/` so the record survives the item's removal

## Dependencies

- T001 → T002-T004 → T005 (before measurement, needs only the preserved build) → T006-T008 → T009.
- T010, T011 need the fixed build (after T009); T012/T013/T015/T016 are independent of the code change and can run in parallel with Phase 3.
- T014 after T012-T013; T017 last.

## Parallel example

T012, T013, T015 and T016 touch different files and can be written while the build of T009 runs.

## Implementation strategy

MVP = Phase 3 (the code change, 3 tasks) proven by the probe of Phase 2. Phases 4-5 are the
stability evidence and the guard the maintainer asked for; nothing closes before all of them.

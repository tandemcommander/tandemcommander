# Tasks: a WebView2 helper-process exit no longer closes the web viewers or drops the keeper

**Input**: `specs/497-webview-helper-exit/` (spec.md, plan.md, research.md, data-model.md,
contracts/webhost-process-failed.md, quickstart.md)
**Tests**: required by the project (pure rule → `saltests`; GUI → hidden-desktop probe).

## Phase 1: Setup

- [X] T001 Start `specs/497-webview-helper-exit/fix-log.md` with the measurement of step 3 (before table, commands, probe changes, the PrintWindow negative control that did not fail, the registry writes of a probe instance)
- [X] T002 Re-run the final probe on the before build: `probe/run_wvfail.cmd before all` → `specs/497-webview-helper-exit/probe/result_before.txt` (replaces the draft run)

## Phase 2: Foundational (the rule)

- [X] T003 Create the pure rule `src/common/salwebprocfail.h` (UTF-8 BOM, SPDX header): kind constants 0..9, `SalWebViewerProcFailAction`, `SalWebKeeperProcFailAction`, `SalWebReloadBudget`, `SalWebViewerProcFailDecide(kind, budget, nowMs)`, `SalWebKeeperProcFailDecide(kind)` per contracts/webhost-process-failed.md
- [X] T004 Add `TestWebProcFail497` to `src/saltests/saltests.cpp` (include the header, call it from the test list): every known kind for viewer and keeper, unknown 10 / -1, budget window (2 reloads, the third fails, a new window after 60 s, ignore kinds do not consume it)
- [X] T005 Negative control: build saltests with the rule answering fail / disarm for every kind and record that `TestWebProcFail497` fails (fix-log), then restore

## Phase 3: User Story 1 + 2 - helper exits leave the viewer and the keeper alone (P1)

**Goal**: GPU / utility (and the other non-fatal kinds) exits: no box, viewer open, keeper armed.
**Independent test**: probe rows gpu-code, gpu-md, utility-code.

- [X] T006 [US1] `src/common/webhost/webhost.cpp`: in the `ProcessFailed` handler read `get_ProcessFailedKind` (failure → -1), decide with `SalWebViewerProcFailDecide` and the impl's budget; `SWPF_IGNORE` → trace only; `SWPF_FAIL` → `cb.OnProcessFailed()`; compile-time asserts that the header constants equal `COREWEBVIEW2_PROCESS_FAILED_KIND_*`
- [X] T007 [US2] `src/common/webhost/webkeeper.cpp`: `ProcessFailed` handler reads the kind and posts `TC_KEEPER_DIED` only for `SWKF_DISARM`; `BrowserProcessExited` unchanged

## Phase 4: User Story 3 - a renderer exit reloads the page (P2)

**Goal**: renderer exit / unresponsive / sub-frame exit → page reloaded (≤ 2 per 60 s), then fail.
**Independent test**: probe rows renderer-code, renderer-md, renderer-limit.

- [X] T008 [US3] `src/common/webhost/webhost.h` + `webhost.cpp`: optional `Callbacks::OnPageReloading`; `SWPF_RELOAD` → `webview->Reload()`; success → `OnPageReloading` (if set), failure → `OnProcessFailed`
- [X] T009 [P] [US3] `src/plugins/codeview/viewer.cpp`: `cb.OnPageReloading` clears `PageReady`
- [X] T010 [P] [US3] `src/plugins/mdview/viewer.cpp`: `cb.OnPageReloading` calls `ScrollKeep.Reset()`

## Phase 5: Polish & verification

- [X] T011 `architecture/11-webview2-integration.md`: the keeper bullet (re-arm after a fatal kind only) and a line on the host's process-failure rule (497, contract)
- [X] T012 Encoding guard `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`; `tools/check_webview_settings.py` passes (part of the build)
- [X] T013 `build.cmd` → `BUILD SUCCEEDED`; `saltests` → 0 failed
- [X] T014 Probe after: `probe/run_wvfail.cmd after all` → `probe/result_after.txt`, every CHECK PASS
- [X] T015 Regression: 081 probe keeper-crash / keeper-warm through `specs/450-prohlizec-souboru-pomaly/probe/regress450.ps1` (or recorded NOT DRIVEN with the reason)
- [X] T016 fix-log.md: after table, commands, results; CHANGELOG entry under `## [Unreleased]`

## Dependencies

T003 → T004 → T005; T003 → T006, T007; T006 → T008 → T009, T010; all → T011–T016.
US1/US2 (T006, T007) are the MVP; US3 builds on T006's handler.

## Parallel examples

T009 and T010 (different plug-ins). T006 and T007 (different files) once T003 is done.

## Implementation strategy

MVP = Phase 2 + Phase 3 (the item's main point: helper exits ignored, keeper kept). Then US3
(reload). Verify with the probe before / after, then the review.

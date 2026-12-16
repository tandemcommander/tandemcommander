# Fix log - 508 Git Client: a tab read in the background shows its History

Backlog item `git-client-tab-loaded-in-background-shows-empty-history` (severity 5). Maintainer
decisions: none. Attachment: the maintainer's screenshot (`tandemcommander-web` tab, empty History,
"0 commits", header "10 files").

## Measurement before (main at 4a6fbb65, Debug x64 build of that commit)

Probe `probe/probe508.ps1` on the hidden desktop (fixture `C:\tc508_probe`: alpha 5 commits, bravo
3 commits with 2 files in the last, charlie no commit; the 455 slow-git wrapper as the Git path; the
product key backed up and restored - identical SHA-256):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\508-git-history-background-tab\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\508-git-history-background-tab\probe\probe508.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -ShotDir specs\508-git-history-background-tab\probe\shots_before"
```

`result_before.txt`: FAIL rows 4 -

| Row | Before |
|---|---|
| SWITCH-DURING-LOAD | alpha opened (its `git status` slowed 3 s), bravo active at once, alpha's read ended in the background: back on alpha **0 rows** (5) |
| RESTORE-START | alpha restored (slowed 6 s), window opened at bravo (look-up 0.4 s a call): titles New > alpha 0.6 s > bravo 1.9 s; back on alpha **0 rows** (5) - the maintainer's report |
| HEADER-CLEARED | bravo ("2 files") -> charlie first visit: header empty (the first read's history load clears it); bravo -> charlie second visit (charlie loaded, not read again): header **still "2 files"** |
| FILTER-SWITCH | bravo filtered by author `nobody-508` (0 rows) -> alpha: the field **still shows `nobody-508`** over alpha's unfiltered list; back on bravo: the field `nobody-508`, **0 rows** (the filter the program had cleared) |

Leaks, exit codes, bug reports: PASS. Probe development (recorded): the first draft read the filter
field with `GetWindowText` (cross-process: the caption, always empty) - replaced by `WM_GETTEXT`;
HEADER-CLEARED's first form (one visit) passed before the fix - a negative control that did not fail,
the second visit was added; RESTORE-START's first timing (bravo's look-up slowed 1.5 s a call) let
alpha's read end before bravo came - retimed.

## Decisions (plan)

- The completion of `Refresh` keeps the skipped history load (`CGcTabRepo::HistoryWanted`); the
  activation loads it - no `git log` for tabs nobody looks at (item Approach, first form).
- Pure rules `SalGitHistoryOnRead` / `SalGitActivateHistory` in `src/common/salgitpage.h`, saltests
  `git508_tests.inc`.
- The switch clears the changed-files header and the filter fields; a list loaded with a filter is
  loaded again on activation.

## Findings fixed on the way

- FILTER-SWITCH (severity 3): the switch cleared the program's history filter but not its two fields;
  same symptom class (an empty History that F5 / a reload fixes) at the same place - fixed here.

## Implementation

- `src/common/salgitpage.h`: `SalGitHistoryOnRead(asked, refsChanged, wanted, shown)` -> none / load
  / keep; `SalGitActivateHistory(loaded, stale, wanted, filteredList)` -> none / read / read with
  history / load (contract `contracts/history-rules.md`).
- `src/plugins/gitclient/gcframe.h`: `CGcTabRepo::HistoryWanted`.
- `src/plugins/gitclient/gcframe.cpp`:
  - `Refresh`'s completion: the hidden tab keeps `HistoryWanted` before its early return; the shown
    tab loads on `sghrLoad` (asked, refs changed, or a kept wish);
  - `LoadHistory` clears `HistoryWanted`;
  - `ActivateTab`: notes `GraphMode == sggmFiltered` before clearing the filters, clears the two
    filter fields (only when they hold text; their `EN_CHANGE` -> the 500 ms timer ->
    `ApplyHistoryFilters` finds field == filter == "" and does nothing), clears the changed-files
    header with its list, and reads / loads by `SalGitActivateHistory` (the rows of a tab that
    wants nothing are the old ones: `Refresh(repo, !Loaded)` when stale or never read, else the focus).
- `src/saltests/git508_tests.inc`: every row of both rules, the rows unchanged from before 508, the
  item's scenario driven through both rules - new rules load the history; the pre-508 rules, and
  either rule alone with the other pre-508, do not (negative controls inside the test).

## Checks

| Check | Command | Result |
|---|---|---|
| encoding guard | `python tools/check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| build | `.\build.cmd` (Debug x64) | `BUILD SUCCEEDED` |
| unit rules | `build\tandemcommander\Debug_x64\saltests\saltests.exe` | `saltests: 660198 checks, 0 failed` |
| probe after | probe508 -> `probe/result_after.txt` | **FAIL rows 0**: SWITCH-DURING-LOAD alpha 5 rows, RESTORE-START alpha 5 rows (titles New > alpha 0.7 s > bravo 1.9 s, the same order as before), HEADER-CLEARED second visit none, FILTER-SWITCH alpha 5 rows / field empty, bravo 3 rows / field empty; leaks, exits, bug reports PASS; registry restored identical |

No UI string, menu or dialog changed: no `.slt` refresh (stop-rules §2.13 does not apply).
| regression 462 | `specs/462-git-tab-order-drag/probe/probe462.ps1` -> `probe/regress_462.txt` | FAIL rows 0 (MOUSE-REAL NOT DRIVEN, as in 462) |
| regression 459 | `specs/459-git-window-always-tab/probe/probe459.ps1` -> `probe/regress_459.txt` | FAIL rows 0 (START-NOPATH, MOUSE-PAINT NOT DRIVEN, as in 459) |

## Review

### Review 1 (refute-first agent, 2026-12-16): no MUST, 1 SHOULD, 4 NOTES

Re-measured by the reviewer: negative control (gitclient.spl of 2a36ca4c in a copy of the runtime)
probe508 4 FAIL as `result_before.txt`; HEAD 0 FAIL; probe462 0 FAIL; saltests 660198 / 0;
encoding 0; registry identical after every run.

- **SHOULD (severity 3) - fixed.** `CloseTab` of a tab in the background ran `Active = -1;
  ActivateTab(a)` on the tab that stayed active; with 508's `ActivateTab` that cleared the active
  tab's filter fields and reloaded its filtered list (before 508 it cleared the filter quietly and
  the selection - an inconsistency the user did not see). Now a background close keeps the active
  tab as it is: the index moves, `SaveOpenTabs` (the saved active index moved), `UpdateTabs`,
  `UpdateTitle` (as the page branch above it does; 452's rule "a tab that is active already is not
  activated again"). Probe row CLOSE-BACKGROUND added (bravo filtered, alpha closed by a middle
  click on its strip item: bravo keeps `nobody-508` and 0 rows, 2 tabs left, alpha gone).
- NOTE 1 (a history load that fails in the background is not retried on activation): an older
  defect of another cause (`LoadHistoryMore`'s completion shows the error only for the shown tab);
  severity 2 - not in this feature's scope; recorded here only (the reviewer marks it as pre-existing
  and of a different cause).
- NOTE 2 (a background read that sees the references change now reloads that tab's history on the
  return - one `git log`): intended (contract row `sghrKeep` for `refsChanged`).
- NOTE 3 (probe tooling: `run_on_hidden_desktop.ps1` started from pwsh 7 passes `PSModulePath` to
  Windows PowerShell; `Get-FileHash` in `Restore-Reg` then fails after `reg import` ran): the runs of
  this feature clear `PSModulePath` before the launch from now on; the shared library is not changed
  here.
- NOTE 4 (`$ended` computed but unused in SWITCH-DURING-LOAD): the verdict now requires it.

Checks after the fix: `build.cmd` BUILD SUCCEEDED; saltests 660198 checks, 0 failed; encoding
`TOTAL: 0 finding(s)`.
Probe after the review-1 fix (run once the maintainer's own copy of the program had closed - it ran
from 20:37; this run did not probe while it ran; review 2's reviewer ran its probes 20:48 - 20:50 and
20:56 - 20:59, after it had ended, and none overlapped this run's probe started 20:55 - every probe
refuses to start while any copy runs): `probe/result_review1.txt` FAIL rows 0 - every row PASS,
CLOSE-BACKGROUND: tabs 3 -> 2, bravo active, field `nobody-508`, 0 rows, alpha gone; registry
restored identical (its hash differs from the earlier runs: the maintainer's copy saved its
configuration when it closed).

### Review 2 (refute-first agent, 2026-12-16): no MUST, 1 SHOULD (severity 2), 3 NOTES

Re-measured by the reviewer: probe508 at HEAD (its own build of `gitclient.spl` in a copy of the
runtime) FAIL rows 0; negative control with the plug-in of 7c1dcc03 (before the review-1 fix): only
CLOSE-BACKGROUND fails ("author edit '' (want nobody-508); rows 3 (want 0)") - the row proves the
review-1 fix; saltests 660198 / 0; encoding 0; every `ActivateTab` / `CloseTab` / `LoadHistory`
caller enumerated; nothing the skipped `ActivateTab` did is needed on a background close (strip,
title and tab count by `UpdateTabs` / `UpdateTitle`; status bar, toolbar, sidebar are the active
tab's; 451 run windows by `AckRun`; 452/459 page cases unchanged; 463 drag keyed by id; 462 saved
active index by the second `SaveOpenTabs`).

The round has only findings of severity 1-3: by the maintainer's rule (2026-12-06 / 12-08) nothing more
is fixed; the rest goes to the Inbox.

- **SHOULD (severity 2): the `index < Active` branch of the fix was untested, and a benefit was not
  recorded** - closing any background tab replaced the commit message being typed in the active tab
  with its old draft (`Active = -1; ActivateTab(a)` skipped `LeaveActiveRepo` and then
  `SetCommitText(repo->DraftMessage)`; on `main` too). The review-1 fix ends that. Taken over: the
  reviewer's probe row **CLOSE-LEFT** (charlie active at index 1, a typed commit message
  `draft-508-left`, bravo at index 0 closed by a middle click: charlie stays active, strip item
  1 -> 0, the message kept) - reviewer's runs `probe/result_review2_reviewer_head.txt` PASS,
  `probe/result_review2_reviewer_neg_7c1dcc03.txt` FAIL (commit text ''). No product change.
- NOTE 1 (the first `SaveOpenTabs` of `CloseTab` saves a wrong active index for a moment; the second
  call corrects it at once): no effect - recorded.
- NOTE 2 (stale + wanted + a read running at activation: two history loads) and review 1's NOTE 1
  (a failed background load not retried / shown) -> Inbox item
  `git-client-history-load-leftovers-of-508-a-failed-background` (severity 2).
- NOTE 3 (the timing sentence above) - corrected.

Final probe (all rows, CLOSE-LEFT included): `probe/result_final.txt` **10 PASS, FAIL rows 0**;
registry restored identical.

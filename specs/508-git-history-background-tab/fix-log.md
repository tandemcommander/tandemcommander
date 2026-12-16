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

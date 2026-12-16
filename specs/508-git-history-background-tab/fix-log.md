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

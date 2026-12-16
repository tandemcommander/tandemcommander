# Closing report - 508-git-history-background-tab
Backlog item: git-client-tab-loaded-in-background-shows-empty-history - Git Client: a restored tab can show an empty History until it is reopened
Outcome: closed

## What changed

- A Git Client tab whose read ends while another tab is active keeps the history load it asked for
  (`CGcTabRepo::HistoryWanted`); activating the tab loads it - by the read activation starts anyway,
  or directly. A tab that wants nothing is not read again (as before). Pure rules
  `SalGitHistoryOnRead` / `SalGitActivateHistory` (`src/common/salgitpage.h`, saltests
  `src/saltests/git508_tests.inc`, contract `contracts/history-rules.md`).
- A tab switch clears the changed-files header with its list, and the two history filter fields with
  the filter the switch already cleared; a list that was loaded with a filter is loaded again.
- Closing a tab in the background leaves the active tab as it is (review 1): before, it was
  re-activated - its selection cleared, and the commit message being typed replaced by its old draft.
- Maintainer decisions: none (the item had none).

CHANGELOG entry (the tree has no `## [Unreleased]` section - it carries the prepared 0.6.1 - so the
maintainer adds it under the next version's heading):

```text
- **A Git Client tab could show an empty History until it was reopened** (feature 508): a tab whose
  first read ended while another tab was active - typically a tab restored at the start that the
  panel's repository replaced a moment later, or a tab the user left while it was loading - listed no
  commits ("0 commits") until F5. It now loads its history when the user returns to it. The same tab
  switch no longer leaves the previous tab's file count over the changed-files list or its text in the
  history filter fields, and closing a tab in the background no longer resets the active tab (it lost
  its history filter and the commit message being typed). Still open: a history load that fails while
  its tab is in the background is not shown or retried when the user returns (F5 does).
```

## Measurements (before / after, commands)

Probe (hidden desktop; fixture `C:\tc508_probe`; the 455 slow-git wrapper slows one repository's
`git status`; the product key backed up and restored identical every run):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\508-git-history-background-tab\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\508-git-history-background-tab\probe\probe508.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -ShotDir <dir>"
```

| Row | Before (4a6fbb65) | After |
|---|---|---|
| SWITCH-DURING-LOAD | alpha 0 of 5 commits | 5 of 5 |
| RESTORE-START (the maintainer's report) | alpha 0 of 5 | 5 of 5 |
| HEADER-CLEARED | second visit: "2 files" stays | empty |
| FILTER-SWITCH | field keeps `nobody-508` on alpha; bravo 0 of 3 | fields empty; 5 / 3 rows |
| CLOSE-BACKGROUND (review 1) | (7c1dcc03) field cleared, 3 rows | `nobody-508`, 0 rows |
| CLOSE-LEFT (review 2) | (7c1dcc03) commit text '' | `draft-508-left` kept |

Final run `probe/result_final.txt`: 10 PASS, FAIL rows 0. Before: `probe/result_before.txt` 4 FAIL.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `build.cmd` (Debug x64): `BUILD SUCCEEDED`.
- saltests: `saltests: 660198 checks, 0 failed` (`TestGit508`: every rule row; the item's scenario
  loads the history under the new rules and not under the pre-508 rules or either rule alone).
- probe508: 10 PASS / 0 FAIL; regressions probe462 0 FAIL (MOUSE-REAL NOT DRIVEN as in 462),
  probe459 0 FAIL (START-NOPATH, MOUSE-PAINT NOT DRIVEN as in 459).
- No UI string, menu or dialog changed: no `.slt` refresh.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD (severity 3) - a background close re-activated the active tab, which
  with 508 cleared its filter: fixed (`CloseTab`), probe row CLOSE-BACKGROUND (negative control
  7c1dcc03 fails it). NOTES: a failed background load (pre-existing) -> Inbox; the extra load after a
  background references change is intended; probe tooling `PSModulePath` -> cleared before launches;
  an unused `$ended` -> now in the verdict.
- Review 2: no MUST; only severity 1-2. SHOULD - the `index < Active` branch untested and the fixed
  loss of typed commit text unrecorded: the reviewer's row CLOSE-LEFT taken over (HEAD PASS,
  7c1dcc03 FAIL), recorded. NOTE 2 (a double load in a rare stale case) -> Inbox; NOTE 1 harmless;
  NOTE 3 a timing sentence of the fix-log corrected. By the maintainer's rule nothing more was fixed.

## Owed to a person (the lines added to the release checklist)

None: every probe row was driven. The maintainer adds the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The history filter fields kept the left tab's text over another tab's unfiltered list, and the
  filtered list came back with no filter shown (severity 3, measured by FILTER-SWITCH) - fixed.
- Closing any background tab replaced the commit message being typed in the active tab with its old
  draft (pre-existing, found by review 2) - fixed by review 1's `CloseTab` change (CLOSE-LEFT).

## New Inbox items (slug - title)

- `git-client-history-load-leftovers-of-508-a-failed-background` - Git Client: history load leftovers
  of 508 - a failed background load, a double load

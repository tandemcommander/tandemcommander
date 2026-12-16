# Fix log - 504-git-diff-peak-memory

Backlog item `git-client-a-170-mb-diff-grows-the-peak-working-set-by-262` (source `measure:493`).
Maintainer decision (binding): stability and security first, no regression - every case measured before and
after, the area's regression probes, negative controls, an independent review that re-runs the measurements.

## Measurement before (main 249e9dcc, Debug x64)

- `specs\455-git-client-audit\probe\probe455_e.ps1` on the hidden desktop: **P8-BIGDIFFMEM FAIL**, working set
  before 96 MB, peak after 357 MB, **growth 261 MB** (`probe/result_before_455e.txt`); again 261 MB
  (`result_before_455e_2.txt`); with the D10 row removed 262 MB, without the shell seam 262 MB
  (`result_before_455e_noD10.txt`, `result_before_455e_noSeam.txt`) - the earlier rows of the run do not matter.
- The wrapper's log of the second run: **one** `git diff ... -U3 -M -- big.txt` for the row - no repeated read.
- **The 455 fixture is one line.** `probe455_e.ps1` writes each version with a single-quoted format
  (`'line {0:0000000} ... version one`n'`): the backtick-n stays two characters, so `big.txt` is one line of about
  85 MB and the diff two lines of 85 MB. The feature's probe `probe/probe504.ps1` first wrote the change as
  1.7 million real lines: unstaged / staged / untracked / commit, idle or not (`-NoIdle`, the 455 order), all
  **+86 MB, PASS** (`result_before_lines_idle.txt`, `result_before_lines_noidle.txt`). The probe now has both
  forms: UNSTAGED / STAGED / UNTRACKED / COMMIT with the one-line fixture of 455, LINES with the real lines, and
  SMALL (a small diff shown whole) as the control.

## Cause (bisect)

The Git Client plug-in (+ its English language module and tcgitaskpass) of each commit built in a scratch
worktree (`probe/bisect/buildplug.ps1`, msbuild Rebuild, `OPENSAL_BUILD_DIR` under `%TEMP%`) and swapped into
a **copy** of the Debug program (`%TEMP%\tc_p8m\tree`; the working build is never touched), the one-line
UNSTAGED row each (`probe/bisect/result_bisect_<commit>.txt`):

| Commit | What | Growth |
|---|---|---|
| f3e29b76 | 455 review round 2 (455's own PASS) | +63 MB PASS |
| 665bd81c | 458 review 1 | +70 MB PASS |
| **1ffac1b9** | **458 review 2: "the log redacts before it cuts"** | **+198 MB FAIL** |
| e95fa774 | 458 round 12 probe | +230 MB FAIL |
| 4a437cd9 | 458 review 17 | +262 MB FAIL |
| 249e9dcc | HEAD | +262 MB FAIL |

(The 665bd81c and 1ffac1b9 runs also showed a leak box at the exit - mid-458 plug-ins with today's program;
not this feature's subject, gone at 4a437cd9 and HEAD.) 1ffac1b9 made `SalGitLogExcerpt` (the command log's
excerpt of a run's output, `src/common/salgitcred.h`, called by `GcRunRaw`) take the text to the end of the
line its 16 KiB limit falls in and redact all of it; round 13 added the 1 MiB look-ahead. For a line without
an end in the 32 MiB the diff window keeps, that is all 32 MiB - copied by `GcConfigLogOut` (a copy for every
run), `substr`, `SalGitDropInternalLines` and every redaction pass (`SalGitRedactUrls`,
`SalGitRedactSecretLines`, `SalGitRedactCommandEchoes`); later rounds added passes (198 -> 230 -> 262).
The same unbounded redaction: `SalGitRunMessage` (the message of a failed run) for its stdout - up to 256 MiB
(the default `OutLimit`) for any run.

## Fix

- `SalGitExcerptEnd` (new, `salgitcred.h`): the part an excerpt reads is at most limit + 1 MiB + 1 MiB
  (`SALGIT_EXCERPT_LINE_MAX`); identical to before whenever a line end is within reach; a line going on past
  it is left out whole (never cut through - 458 V2-4), the excerpt marked cut.
- `SalGitLogExcerpt` and `SalGitRunMessage` read through it (the message with its 64 KiB).
- `GcRunRaw` / `GcConfigLogOut` (`gcprocess.cpp`): the log reads the run's output itself unless the run is a
  configuration read - no copy of the whole output.
- Accepted cost (spec Clarifications): a failed run with an empty stderr and more than ~1.06 MiB of stdout
  gets its message from a cut text - 458's rule then hides its lines that are not Git's own (the command log
  already did so before 504). Precisely (review 2): a merge, a pull's merge step, a cherry-pick or a rebase
  writes its conflicts to stdout with stderr empty - one with more than about 10,000 conflicts shows `***` lines
  in its message instead of the first 64 KiB of them; the progress window's output pane still shows Git's lines.

## Checks

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED (gitclient.spl and saltests rebuilt).
- saltests: **660,040 checks, 0 failed** (before: 659,853 + the 504 checks). The memory check prints
  `504 excerpt peak growth: one line 0 KiB, lines 10522 KiB, message 0 KiB; before 504: 196608 KiB, message
  163840 KiB` - the old rule (a copy kept in the test) is the positive control: the measurement does see a
  whole-text redaction (192 MiB for the 32 MiB line, 160 MiB for the message).

## Measurement after (branch 504, Debug x64)

`probe/probe504.ps1 -Repeat 2` (`probe/result_after.txt`), every case in its own program start:

| Case | Before (249e9dcc) | After |
|---|---|---|
| UNSTAGED (455's one-line fixture) | +262 MB FAIL | +63 MB, +63 MB PASS |
| STAGED (one line) | +262 MB FAIL | +63 MB, +63 MB PASS |
| UNTRACKED (one line, `diff --no-index`) | +262 MB FAIL | +63 MB, +63 MB PASS |
| COMMIT (one line, from History, `git show`) | +262 MB FAIL | +63 MB, +63 MB PASS |
| LINES (1.7 million lines) | +86 MB PASS | +65 MB, +65 MB PASS |
| SMALL (control: shown whole, 238 rows) | +1 MB PASS | +1 MB PASS |

Every big case shows one notice row (the too-large notice, screenshots under `%TEMP%`), the window answers
(WM_NULL), one `git diff` / `show` run each. `-NoIdle` (the 455 order: the diff at once, the tab still
loading): UNSTAGED +63 MB, LINES +65 MB PASS (`result_after_noidle.txt`). **455 part E**
(`result_after_455e.txt`): P8-BIGDIFFMEM **PASS, growth 63 MB** (before 261 MB) - 455's own number; all its
rows 0 FAIL, registry restored identical.

## Negative control

- The plug-in of 249e9dcc built in the scratch worktree and swapped into the program copy
  (`probe/result_negative.txt`, gitclient.spl 35B2EE67A31704C8): UNSTAGED, STAGED, UNTRACKED, COMMIT **FAIL
  +262 MB each**; LINES PASS +86 MB (no line of the bound's length: not the defect's condition); SMALL PASS.
  FAIL rows: 4 - the probe tells the old plug-in from the new one.
- saltests: the old excerpt and the old message (copies in `git504_tests.inc`) measured with the same
  debug-heap high-water function grow 192 MiB / 160 MiB on the 32 MiB line; the new 0 KiB.

## Regression probes of the area (T009)

`probe/regress/run_regress.ps1` - every probe of the Git Client area that drives Git runs (each run's command
log and each failed run's message go through the changed code), one after another on the hidden desktop,
the working build after the fix (`-Label after`); every probe with a FAIL again on the program copy with the
plug-in of 249e9dcc (`-Label before`). Results `probe/regress/result_<probe>_<label>.txt` (461 / 503 write
their own files: moved to `probe/regress/461_*`, `503_*`). Every run restored the registry identical.

| Probe | After 504 | Before 504 (249e9dcc plug-in) | Verdict |
|---|---|---|---|
| 449 `probe_i1`-`probe_i4` | 0 FAIL each | - | pass |
| 451 `probe451` | 9 FAIL (QUICK, FETCH-WINDOW, PULL-STEPS, COMMIT-HOOK, PUSH-FAIL, PUSH-FAIL-ICON, BACKGROUND, REOPEN, OPTION-OFF) | the same 9 rows FAIL, every verdict identical | pre-existing - Inbox item `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the` (451 written before 461 / 503 changed the window's timing) |
| 452 `probe452` (review 1) | 5 FAIL (MENU-ROUTE, CTRL-TAB, PAGE-OPEN-ALREADY, ESC, CTRL-W) | the same 5 rows FAIL | pre-existing - the same Inbox item `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the` |
| 459, 460, 462, 463 (review 1) | 0 FAIL each | - | pass |
| 455 `a`, `b`, `d`, `e`, `f` | 0 FAIL each (e: P8 +63 MB) | - | pass |
| 455 `c` | 1 FAIL: G3-LOCALUPSTREAM | the same row FAILs | pre-existing timing-fragile row (493 traced it); fixed on the way, below -> 0 FAIL on both |
| 457 `signin` | 21 rows, 1 FAIL: Q5 (the next pull after Remember did not pull) | the same row FAILs | pre-existing - Inbox item `probe-457-signin-ps1-row-q5-fails-since-461-the-kept-pull` |
| 457 `flicker` | 0 repaints, 0 WinEvents over 8 s | - | as 457 / 503 |
| 458 `probe458` (with the portable edition) | 32 PASS, 0 FAIL, 1 NOT DRIVEN (G2-R1-2, elevation - 458's own person row) | - | pass, as 458 |
| 461 `probe461` | 0 FAIL; NOT DRIVEN R2, R9, R14 and the icon look (461's own) | - | pass |
| 483 `probe483` | 0 FAIL | - | pass |
| 503 `probe503 -Runs 1` | 8 / 8 PASS | - | pass |

No row fails after 504 that passes before it.

## Findings fixed on the way

- (severity 2, a probe row) **455c G3-LOCALUPSTREAM fails by timing on any plug-in**: the row answered the
  first new window - since 461 the pull's progress window, appearing 300 ms after the start - with button 1
  while the fetch (a cancellable step) still ran, which cancelled it. 493 traced and fixed the row on its
  unmerged branch (`493-git-trust-stale`, blocked); its change is taken here unchanged (`git apply` of the
  file's diff): the pull is posted, the row waits until `work` = `main` (15 s), then describes and closes the
  windows left. Before: FAIL with 504's and with 249e9dcc's plug-in (`result_455c_after.txt`,
  `result_455c_before.txt`); after: PASS with both (`result_455c_after_g3fix.txt`, `result_455c_before_g3fix.txt`).

## Review

### Review 1 (refute-first, independent agent, commit 1065d42e)

Its own runs: build SUCCEEDED; saltests 660,040 / 0 (the same peak numbers); `probe504.ps1` 0 FAIL (one-line
cases +63 MB, LINES +65 MB, SMALL 238 rows); its own negative control (its own worktree, build folder and
program copy with the 249e9dcc plug-in): UNSTAGED and COMMIT +262 MB FAIL, LINES +86 MB and SMALL PASS;
`probe455_e.ps1` P8 PASS +63 MB. No code defect; security of `SalGitExcerptEnd` checked (cut only at a line
start, a cut text hides at least what the whole text hid, stderr always within the bound - the 458 matrix
byte-identical); `GcConfigLogOut` equivalent, the returned reference valid.

- MUST 1 (a record gap under the binding decision): the probes of 452, 459, 460, 462, 463 open repositories
  and so run Git, but were not in the regression set. Fixed: added to `plan.md`, `tasks.md` and
  `run_regress.ps1`, run here (`regress/result_{452,459,460,462,463}_after.txt`): 459 / 460 / 462 / 463 0 FAIL;
  452 5 FAIL, the same 5 rows with the 249e9dcc plug-in (`result_452_before.txt`) - the reviewer measured
  the same in its own runs.
- NOTE: the failed-run message's accepted change (spec Clarifications) - no change needed.
- NOTE: `clang-format --dry-run` found 6 layout warnings in `git504_tests.inc`: formatted (`clang-format -i`),
  rebuilt, saltests 660,040 / 0.
- NOTEs without change: the boundary detail of contract row 4 (consistent with the contract); the G3 probe
  edit is byte-identical to 493's (no conflict when 493 merges).

### Review 2 (refute-first, independent agent, commit 0eb6451d)

No MUST, no SHOULD. Its own runs: build SUCCEEDED; saltests 660,040 / 0 (the same peak numbers);
`probe504.ps1` 0 FAIL (one-line cases +63 MB, LINES +65 MB, SMALL +1 MB / 238 rows); `probe455_e.ps1` P8 PASS
+63 MB. Its own negative control, different from review 1's: HEAD with only `salgitcred.h` taken from main
(504's `gcprocess.cpp` kept) - UNSTAGED and COMMIT FAIL +230 MB, SMALL PASS: the probe sees the excerpt fix on
its own, and the `GcConfigLogOut` change saves one 32 MiB copy (262 - 230). A property check (its own harness,
1,500 random outputs mixing echo lines, `\r: line N:` pieces, addresses with tokens, `password=` and
`Authorization:` lines, then a 3 MiB line): no token the old excerpt or message hid shows in the new ones, no
byte of the long line reaches the excerpt. Callers enumerated (two `SalGitLogExcerpt` sites, `SalGitRunMessage`
only from `CGcResult::Message`); the regression set complete (the probes outside it - 466 diagnostics, 457
`rm_askpass`, 458 `stress458` - do not run the changed code).

- NOTE 1: the spec's reason for the accepted message change was partly wrong (conflicts of merge / pull /
  cherry-pick / rebase go to stdout). Fixed: the spec's clarification and the *Fix* section say precisely which
  run loses readability (more than about 10,000 conflicts) - accepted (fails closed, security before
  readability).
- NOTE 2: its run of 455 part E without a shot folder wrote `shots_e/` into the tree; it moved it out - the tree
  checked clean (`git status`). (The regression runner passes a shot folder under `%TEMP%`.)

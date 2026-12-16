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
  already did so before 504).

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

# Closing report - 504-git-diff-peak-memory
Backlog item: git-client-a-170-mb-diff-grows-the-peak-working-set-by-262 - Git Client: a 170 MB diff grows the peak working set by 262 MB again (455 P8 bound)
Outcome: closed

## What changed

- `src/common/salgitcred.h`: `SalGitExcerptEnd` (new) bounds the part of a run's output the command log's
  excerpt (`SalGitLogExcerpt`) and the failed-run message (`SalGitRunMessage`) read to limit + 1 MiB + 1 MiB
  (`SALGIT_EXCERPT_LINE_MAX`). Byte-identical to before whenever a line end is within reach; a longer line is
  left out whole (never cut through), the text marked cut (458's rule).
- `src/plugins/gitclient/gcprocess.cpp`: `GcConfigLogOut` returns the run's own output (no copy) unless the run
  is a configuration read.
- `src/saltests/git504_tests.inc` (+ `saltests.cpp`): the contract's rows, identity with the old rule, a long
  line left out, the message, and a debug-heap high-water memory check with the old rule as positive control.
- `specs/455-git-client-audit/probe/probe455_c.ps1`: the G3-LOCALUPSTREAM row made timing-safe (493's change).
- Cause named: 458 review 2, commit 1ffac1b9 (bisect in `fix-log.md`).

## Measurements (before / after, commands)

- `probe455_e.ps1` P8-BIGDIFFMEM: +261 MB FAIL -> +63 MB PASS.
- `probe/probe504.ps1 -Repeat 2`: one-line UNSTAGED / STAGED / UNTRACKED / COMMIT +262 MB FAIL -> +63 MB PASS;
  LINES (1.7 M lines) +86 -> +65 MB PASS; SMALL +1 MB, 238 rows, PASS. `-NoIdle` likewise.
- Negative control: the 249e9dcc plug-in in a program copy - 4 one-line rows FAIL +262 MB (`result_negative.txt`).
- Commands and files: `fix-log.md`, `quickstart.md`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED; `.\build.cmd portable` (for 458's probe): BUILD SUCCEEDED.
- saltests: 660,040 checks, 0 failed.
- Probes: probe504 0 FAIL; 455 e 0 FAIL; regression set (449 i1-i4, 451, 452, 455 a-f, 457 signin / flicker,
  458, 459, 460, 461, 462, 463, 483, 503): no row fails that passed before 504 - 451 (9 rows), 452 (5 rows) and
  457 signin Q5 fail identically with the 249e9dcc plug-in (existing Inbox items
  `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the`, `probe-457-signin-ps1-row-q5-fails-since-461-the-kept-pull`).

## Reviews (findings and what was done)

- Review 1: no code defect; MUST 1 - the probes of 452, 459, 460, 462, 463 were missing from the regression
  set (binding decision): added and run, no new FAIL. NOTE: clang-format warnings in the test file - formatted.
- Review 2: no MUST / SHOULD; its own negative control (only the excerpt reverted: +230 MB FAIL) and a 1,500-case
  property check of the redaction (no token leaks). NOTE 1: the accepted message change described precisely
  (merges with more than ~10,000 conflicts); NOTE 2: its 455e run's stray shots moved out, tree clean.

## Owed to a person (the lines added to the release checklist)

None (every row driven). The CHANGELOG entry below: `CHANGELOG.md` has no `## [Unreleased]` section.

CHANGELOG entry (for the maintainer to place):

- **Opening the diff of a huge one-line change took several hundred MB of memory in the Git Client** (feature 504).
  - **Before:** opening the diff of a very large change written on few lines (a minified or generated file, a data dump of tens of MB on one line) made the program take about 260 MB more memory for a moment while the Git Client recorded the command in its log; a larger output, or a failed Git command with a huge output, could take several times that.
  - **Now:** the command log and the error message read only the start of a command's output (about 2 MB); the diff shows its too-large notice taking about 63 MB for a moment, as it did before. Limits: a line of more than about 1 MB is left out of the command log; a failed merge or pull with more than about 10,000 conflicts shows hidden (`***`) lines in its message - the progress window still shows them.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- (2) 455c G3-LOCALUPSTREAM failed by timing on any plug-in: the row now waits for the pull before closing the
  windows (493's change) - PASS with 504's and 249e9dcc's plug-in.

## New Inbox items (slug - title)

None.

# Closing report - 461-git-progress-autoclose
Backlog item: none - the maintainer's request of 2026-12-10 (the report "after a Pull the progress
window sometimes closes by itself, sometimes stays open"), `/speckit-specify` + `/speckit-clarify`
(12 answers) + plan / tasks / implement
Outcome: done

## What changed

- Every operation of the Git window shows its progress window 0.3 s after its start (quicker ones
  show only the status bar's "✓ <operation> finished." for 4 s). The window never takes the focus.
- A success closes the window the moment it ends, unless the operation printed a message (remote,
  hook), asked a question (forms, boxes, sign-in, Git's own window, or a follow-up started by an
  answer) or the new option *Close the progress window when an operation succeeds* (Options,
  General; on by default) is off and the run lasted 0.3 s or more. A failure or a cancel is always
  kept. The kept window says why it stays.
- *Run in Background* is gone; Cancel is the default button while running; Esc and the close box
  act only after the end.
- While an operation holds a repository (running, or its kept result not yet closed) the
  repository's views are covered by a veil (light in Light, dimmed in Dark, readable in High
  Contrast) and take no input, its commands are refused, and its diff windows are veiled too; the
  tab strip, other repositories, Options and the rest of the program stay usable. A tab whose result
  waits is marked with the Info icon.
- An operation started while the background fetch runs no longer reports "busy": the fetch is
  cancelled and the operation runs after it.
- The old option *Show a progress window for long operations* is replaced (its value is not
  carried over - its meaning is gone).

## Measurements (before / after, commands)

- Before: `research/investigation-2026-12-10.md`, `research/measure-2026-12-10/` - the same clean
  pull ended kept or closed depending on the pointer and the timing (451's 1.5 s / hover /
  "interacted" rule); a run under 1.5 s never showed a window.
- After: `probe/probe461.ps1` on the hidden desktop (`tools/run_on_hidden_desktop.ps1`), registry
  restored identical after every run: `result_2026-12-10_final.txt` (session A complete: R1, R2,
  R4-R10, R12 a/b, R13, R14, 451 PUSH-FAIL, EXIT) and `result_2026-12-10_final_bc2.txt` (sessions
  B and C: R3, R7 with the option off, R12 c, R11) - all PASS; NOT DRIVEN: a real pointer resting
  over the window, real keys / Shift+F10, the look of the tab's icon.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `build.cmd` and `build.cmd full`: BUILD SUCCEEDED (no new warnings).
- `saltests`: 657,571 -> 657,597 checks, 0 failed.
- `translate.slt --verify`: 306 files byte-exact.
- Regression probes on the 461 build and, as the control, on a build of the base 9f7586b8 (table
  in `fix-log.md`): 449 I1 / I4, 452, 459, 460 - 0 FAIL on both; 449 I2 - the same 3 FAIL on both
  (not 461; Inbox); 449 I3 - 0 FAIL on both after adapting the probe to the kept window and
  the lock; 451 - the 6 rows that describe 451's replaced behaviour fail by design, the others pass.

## Reviews (findings and what was done)

One independent refute-first review (`fix-log.md` *Review 1*): MUST-1 (Shift+F10 / a dialog's
loop reached a locked diff window's context menu) and MUST-2 (a follow-up started by a question
did not keep its window) fixed with probe rows R14 / R13; SHOULD-3 (a possible veil flash at a
new operation) fixed; a handled failure now acknowledged through `AckRun`; `GcRunJob` reports a
worker that could not start again. Kept as limits: Commit + Push closes a kept commit result when
the push starts (451 S13); a cancelled background fetch can leave a `*.lock`.

## Owed to a person (the lines added to the release checklist)

In `manual-checks-owed-before-the-next-release`:

- Git Client progress window with the real mouse (461): pointer over the window, a click, the
  output expanded, a move - a clean pull still closes at once; with the option off it stays.
- Git Client repository lock (461): real clicks, wheel, right clicks, Shift+F10 / the menu key and
  typing in the locked views and an open diff window do nothing; the tab strip, other tabs, Options
  work; the veil's look in Light / Dark / High Contrast at 100 % and 150 %.
- The two 451 lines (another application in front; Narrator) now name 461 too.

CHANGELOG: entry under `## [Unreleased]` ("the progress window of an operation behaves the same way
every time, and the repository waits while it runs").

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- (sev 4) An auto-close inside a modal loop of the thread (the window's own move / menu, any box)
  would have destroyed the window inside that loop (rule 143): hidden and destroyed later
  (`PwDestroyLater`).
- (sev 3) The veil followed `IsIconic`: restored from the taskbar the views showed unveiled for a
  timer tick; the veil now stays while the window is minimised.

## New Inbox items (slug - title)

- git-client-probe-449-i2-staging-one-line-and-discarding-hunk - Git Client probe 449 I2: staging
  one line and discarding hunk 2 in the diff window fail since 455/458 (probe or product?)

## Incident

The first regression run did not clear the Git Client's saved tabs before the probes 449 I1-I4 /
451 (which do not do it themselves): 449 I3's LFS-TRACK ran `git lfs track *.bin` in one of the
maintainer's real repositories (untracked `.gitattributes`, four LFS hooks, `[lfs]` in
`.git/config`, `.git/lfs`). No commit, pull, push, rebase or fetch happened there; everything was
reverted with the maintainer's consent and the run's results discarded. The re-run script removes
`OpenTabs` before each probe and refuses to run otherwise.

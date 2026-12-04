# 451 - fix log: the Git Client's progress window

Running log of the implementation (Debug x64, git 2.51.1.windows.1, git-lfs 3.7.1, hidden desktop).

## Before

- 449 showed a long operation only in the band at the bottom of the Git window ("Fetch..." and an
  indeterminate bar): no phases, no counts, no steps, no time; Cancel only for some network runs;
  Esc in the Git window cancelled; a pull was one `git pull` (cancelling it could stop a merge).
  The progress window, the strip of runs, the taskbar state and the two-step pull did not exist
  in the code (`gcprogress.*` and `salgitprogress.h` are new), so "before" is the absence of every
  behaviour the probe checks; the negative control is the probe's own OPTION-OFF row (the window
  switched off: the probe sees no window and still sees the strip).

## Implementation notes

- **Runs and steps.** Every operation is a `CGcOpRun` of `CGcRunStep`s (`gcprogress.h`); 449's
  `RunOp` / `RunOpSeq` had no callers left and were removed. Step classes decide the cancel
  (`CGcOpRun::Attach`: never for a write step). `GcRunJob` was rewritten: a cancel between steps,
  a network failure or a cancel runs only the `Restores` steps (stash pop), a write failure stops.
- **Esc** never cancels any more (it hides the window / closes a free error); Cancel is a button.
- **Screen readers**: UI Automation notifications (`UiaRaiseNotificationEvent`, loaded
  dynamically) instead of a live region on a static: Win32 statics raise no reliable
  LiveRegionChanged.
- **Pull** (Q2): see contracts/git-steps.md §6 and research/pull-two-step.md - the first draft
  (plain `git rebase`, merge flags of my own reading) was replaced by the exact replay of pull's
  children after the research agent measured about 200 pulls; probe rows PULL-MERGE-EXACT and
  PULL-REBASE-EXACT prove the same result as `git pull` in a copy.
- **Fluent icon generator**: `gen_fluent_git.py` wrote `gcicons.h` without its BOM (encoding
  guard); now `utf-8-sig`. New icon `Success` (checkmark_circle, greenduo) + dark variant.
- `SalGitUrlHost` (the host for "Contacting %s...") never returns a user name or password.

## Findings on the way

| # | Sev | Finding | Fix / test |
|---|---|---|---|
| F1 | 5 | **A restored tab of the last session took the place of the tab the user opened** (449): `GcAddRepoTab` always activated the new tab and the restores end in any order after the requested one, so the first probe run's commands went to a restored repository - the maintainer's own working tree (see *Incident*). | `GcAddRepoTab`: a restored tab becomes active only in an empty window. Probe row RESTORE (a restored fixture tab, the panel's stays active). |
| F2 | 5 | **Every Git Client icon had red and blue swapped** (449): the tree's nanosvg (Open Salamander's patch) returns premultiplied B,G,R,A; `GcRasterizeIcon` read it as straight R,G,B,A, swapped again and premultiplied twice (blue toolbar icons orange, the red error icon indigo, darker edges). Measured: `#0F6CBD` painted as `#BD6C0F`. | `salsvgpixels.h` `SalSvgPixelsToDib`; saltests `TestSvgPixels451` rasterizes with the tree's own nanosvg; probe rows FETCH-CANCEL-ICON (blue), PUSH-FAIL-ICON (red) check painted pixels. |
| F3 | 4 | `SalGitPullModeFromConfig` said Rebase for `pull.rebase=true` + `pull.ff=only`; Git only fast-forwards (research §5.5). | `pull.ff=only` wins; saltests in git449_tests.inc. |
| F4 | 4 | The ended window kept the running height: `WM_GETMINMAXINFO` pinned min = max = the current height, so `Layout`'s own `SetWindowPos` could not shrink it (an empty band under the buttons). | `WantH`; screenshots `pw_*` of both themes. |
| F5 | 4 | A failure / a success with a message did not open the output (FR-021, US2-3) while the note said "It is shown below". | `Update` expands at the end; probe COMMIT-HOOK and PUSH-FAIL read the output without a click. |
| F6 | 3 | A routine `core.autocrlf` warning ("LF will be replaced by CRLF") counted as a message: a quick Stage kept a success band. | `IsMessage`; saltests `TestGitMessages451`; probe QUICK. |
| F7 | 3 | A fetch's sub-line said `origin/main → main` (as if `main` moved). | Subject = the remote; probe FETCH-WINDOW (`work · origin`). |
| F8 | 3 | A one-step pull said "Merging..." while Git was still contacting the remote. | Contacting phase until the first output; probe PULL-ONE-STEP. |
| F9 | 2 | A step ended by Cancel read "skipped". | New state `stopped` (`IDS_PW_SW_STOPPED`); probe PULL-CANCEL-RESTORE. |
| F10 | 2 | A long clone address wrapped the running sub-line into a cut second line. | One line + ellipsis while running (screenshot `pw_clone_counts`). |
| F11 | 2 | "Contacting ext..." for an `ext::` remote helper address. | `SalGitUrlHost` takes the host only from a helper's URL address; saltests. |

## Incident: the first probe run drove the real repository

The first run of `probe451.ps1` (result_light_first_run.txt) opened the Git window for the fixture,
but the Git Client restored the maintainer's saved tab (`D:\Projects\tandemcommander`) and - F1 -
made it active. The probe's commands then ran there: Stage All / Unstage All (the index has the same
content: nothing was staged before), several `git fetch --prune origin` (read-only, from the
project's GitHub remote), and a Push that **failed** (verified afterwards: `git ls-remote --heads
origin` has no `451-*` branch); the pull and stash rows did not reach it (no pull ran, stash list
empty). Checked afterwards: no staged change, no stash, no local config or hook, the branch and its
reflog unchanged. Since then the probe (1) sets the saved tabs to a fixture repository, (2) refuses
every repository command unless the active tab's title is a fixture repository (`Guard`), and every
run checks that the real `.git/FETCH_HEAD` did not change; the 449 probes ran with the saved tab
removed and restored afterwards.

## Probe 451 (`probe/probe451.ps1`, hidden desktop)

Final runs, both themes: `result_after_light.txt`, `result_after_dark.txt` - **0 FAIL**; registry
identical before / after; the real repository's FETCH_HEAD unchanged. Rows: RESTORE, QUICK,
FETCH-WINDOW (window after ~2.1 s with a 100 ms poll, Cancel on, strip running, taskbar
indeterminate), FETCH-CLOSES (1.6 s after the end), FETCH-CANCEL-ICON, FETCH-CANCEL (stopped in
0.1 s, "Nothing was changed", no git.exe left), PULL-STEPS, PULL-CANCEL-RESTORE (stash, download
stopped, changes back), PULL-ONE-STEP (submodule.recurse named), PULL-MERGE-EXACT,
PULL-REBASE-EXACT, COMMIT-HOOK (Cancel off with the reason, hook phase, the hook's line in the
output), PUSH-FAIL (+ICON, +CLOSE), BACKGROUND, REOPEN, ESC, OPTION-OFF, CLONE (phases with counts
and percent), TAB-HIDE, TAB-BACK, CLONE-CANCEL (folder removed), LEAKS, EXIT, BUGREPORTS.
NOT DRIVEN (person checks): FOREGROUND / flash, NARRATOR, DPI-HC, SIGN-IN.

## Regression: 449 probes I1-I4

`probe/regress_449_i1.txt` ... `_i4.txt`: 0 FAIL each (run with the saved Git Client tab removed and
restored; the real repository unchanged).

## Translations (module `gitclient`, stop-rules §2.13)

- Entries: 87 new strings (`IDS_PW_*`, `IDS_G_O_PROGRESSWND*`, phases, step titles and states)
  and 1 changed (`IDS_G_O_RECENT` `&Recent` → `Re&cent`, N6: it shared R with
  `&Refresh automatically`; key `STRINGTABLE:54:2679` set to `english_fallback` in the eight
  `.origin` files).
- Template exported with `build_langs.cmd --export-templates --module gitclient`; dry run:
  86 unique gaps, ~2,085 chars per language (8 languages); real merge `--formality prefer_more
  --budget 35400`: **18,832 DeepL characters**, 0 validation failures, 0 controls re-laid out
  (no dialog changed: no layout drift).
- Read back in all eight languages: no informal register in de / fr / nl / es, `%s` / `%d`
  unchanged everywhere. **141 pins** (`translations/ui-overrides.json`, `gitclient`,
  `_feature_451` notes):
  - "all remotes" and, from 449, the Remotes headings (`IDS_G_REMOTES_TITLE`, `IDS_L_TAB_REMOTES`)
    read "remote controls" / "devices" / "dispatchers" (nl, ro, sk, hu, fr);
  - "Committing..." read "Sending..." (cs, hu); the step titles keep the module's Git names
    (Commit, Push, Pull, Rebase, Checkout), never the imperative, and Hungarian puts no case
    suffix after `%s` (a branch name);
  - `%s elapsed`, `Contacting %s...` (fr had quotes), `Cancelling...` (hu "still in progress"),
    the step states in fr (agree with *étape*), `Your local changes are brought back...` (cs, fr,
    es), the option hint in cs, `%s of %s` in hu, `Git is waiting for you` in hu (formal);
  - Options > General access keys: cs / sk `Z` twice, es `R` twice and, from 449, fr / ro `R`
    twice (Refresh / Reopen tabs).
- `python -m translate.slt --verify`: round-trip byte-exact for every file (306 files);
  `build.cmd full`: BUILD SUCCEEDED.

## Negative control (T003)

The probe ran against the 449 Git Client (a worktree of `b318a9e3^` without the 451 plug-in,
built and swapped in for the run, then the 451 files restored and their hashes compared):
`result_before_light.txt`, shots in `probe/shots_before/`. **10 FAIL** as expected - RESTORE (the
restored tab took the active place, F1), QUICK, FETCH-WINDOW (no window), FETCH-CANCEL-ICON,
FETCH-CANCEL, PULL-STEPS (one `git pull`), PULL-CANCEL-RESTORE, PULL-ONE-STEP, PULL-MERGE-EXACT,
PULL-REBASE-EXACT; the probe then stopped at its own guard (`git push ... failed`). FETCH-CLOSES
passed trivially (there was no window to close) - recorded as a row that cannot fail without a
window, and the later rows read the window first. Registry identical afterwards; the real
FETCH_HEAD unchanged.

## Review round 1 (three independent refute-first reviews, 2026-12-04)

### UX / UI (screenshots of both themes)

| # | Level | Finding | Fix |
|---|---|---|---|
| U1 | MUST | The two-line note (one-step pull: the setting named) was cut to one line. | The note's height is measured over every text it can show (running: the write steps' notes). Shot `pw_pull_onestep`. |
| U2 | SHOULD | Waiting / running step glyphs looked like radio buttons. | Solid dots: running 8 DIP accent, waiting 6 DIP secondary. |
| U3 | SHOULD | The bar was the system green in light, unthemed in dark. | The bar is painted by the plug-in (track line colour, fill accent, HC system colours). |
| U4 | SHOULD | The failure reason sat on the grey sub-line. | The reason is the note with the Error icon; probe PUSH-FAIL reads it there. |
| U5 | SHOULD | A clone said "Contacting origin..." and its sub-line had no target. | "Contacting the remote..."; `address → folder` with a path ellipsis. |
| U6 | SHOULD | The ended clone's sub-line wrapped to three lines. | One line always. |
| U7 | SHOULD | A commit's message note said "The remote or a hook". | "A hook sent a message" without a network step; probe COMMIT-HOOK. |
| U8 | SHOULD | The output had no border and showed half lines. | 1 px frame; whole monospace lines. |
| U9 | SHOULD | Run in Background did not say where the run goes. | Tooltip (View > Operation Progress). |
| U10 | NIT | Two Info icons in the cancelled view. | The heading keeps the operation's icon, quiet; probe FETCH-CANCEL-ICON now checks both icons in the icon column (its first sampling box reached the heading text and had passed on a ClearType fringe). |
| U11 | NIT | The strip said "Pull... Contacting..." (two ellipses). | The name alone when a phase follows. |
| U12 | NIT | An empty line can follow the `> git ...` echo when Git starts with a newline. | Not changed: it is Git's own output, kept as Git wrote it. |

### Engine and Cancel

| # | Sev | Finding | Fix / test |
|---|---|---|---|
| E1 | 5 | Cancel stayed available while step B (a write step) of the pull was prepared; the request was accepted and then ignored - the merge ran. | `CanCancel` looks at the step about to start when none runs; the worker honours a cancel that arrived during `Prepare` before the step starts. |
| E2 | 3 | No flash at the end when the Git window was minimised or no window had been shown. | The flash is decided before the early returns of `TickRuns`. |
| E3 | 3 | After a DPI change the window kept the old width (`WM_GETMINMAXINFO` used the current width). | `WantW`. |
| E4 | 3 | A cancel during the hook check before a step cleared `Started` and the journal missed the run. | The hook check runs before the step begins; the cancel branch keeps `Started`. |
| E5 | 2 | stdout and stderr shared the "line left open by CR" state: a stdout line replaced a hook's stderr line. | Per stream; saltests `TestGitOutputBuffer451`. |
| E6 | 2 | The 100 ms timer ran as long as an unacknowledged result waited. | 1000 ms then (`RunTimerMs`). |

### Pull exactness (experiments against `git pull`, git 2.51.1)

| # | Sev | Finding | Fix / test |
|---|---|---|---|
| P1 | 6 → fixed here | A refspec typed as the branch (`main:main`, `+main`) passed the plan: the fetch moved the checked-out branch under the work tree, and the merge said "Already up to date" with a staged reverse diff. | `SalGitPullPlainBranch`: anything but a plain branch name is one `git pull`; saltests. Fixed in the feature (it is the feature's own two-step path, not a separate defect). |
| P2 | 3-4 | `pull.ff=`, `branch.<b>.rebase=`, `pull.autostash=` (empty) were read as unset; Git reads false. | `SalGitPullConfigFromList` turns an empty boolean into `false`; saltests for all three. |
| P3 | 3 | Integers (`submodule.recurse=2`) were not booleans. | `SalGitConfigBool` takes integers (with k / m / g) as Git does; saltests. |
| P4 | 2 | The fork point used `refs/heads/<b>`, pull the short name (a tag `main` resolves first). | The short name, as pull passes it. |
| P5 | 3 | The plan used the tab's last refresh: another branch checked out meanwhile, a tree dirtied before a rebase without autostash; `rev-parse FETCH_HEAD` took the first line even when it was not for merging. | Step A's `Prepare` checks `symbolic-ref HEAD` (`IDS_E_PULLBRANCHMOVED`) and, for a rebase without autostash, a clean tree with Git's own words; step B reads FETCH_HEAD's lines to merge (`SalGitFetchHeadMergeOids`, saltests) and refuses none or several as pull does. |

A bug of the fixes themselves: the first `SalGitConfigBool` integer loop advanced its index inside
`||`, so it stopped advancing after the first non-zero digit (saltests hung; found with cdb on the
running test). Rewritten as a plain loop.

After round 1: saltests 288,929 checks, 0 failed; probe 451 light and dark 0 FAIL
(`result_after_*.txt`, PUSH-FAIL now reads the reason in the note, COMMIT-HOOK the hook note);
the real FETCH_HEAD unchanged. Translations: 4 new strings (`IDS_PW_MESSAGE_HOOK`,
`IDS_PW_CONTACT_ANY`, `IDS_PW_BG_TIP`, `IDS_E_PULLBRANCHMOVED`), 2,560 DeepL characters, 26 pins
("remote" read as a computer / device; "checked out" read "unpacked" (cs) / "logged out" (sk),
also in 449's `Branch or tag to check out:`; hu formal; the tooltip names the real menu items),
`translate.slt --verify` byte-exact, `build.cmd full` OK.

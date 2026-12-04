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

## Review round 2 (three fresh refute-first reviews told the round-1 findings, 2026-12-04)

No MUST, no data loss. All round-1 fixes verified (U5 half: the clone sub-line lost its folder).

### UX / UI

| # | Level | Finding | Fix |
|---|---|---|---|
| R1 | SHOULD | The failed view had the Error icon twice (heading and note); a kept stash shared the Error icon. | The reason has no icon of its own (text in the heading's column); a kept stash is its own line with the Warning icon. |
| R2 | SHOULD | The running two-step pull kept an empty band for the fast-forward's note (78 ms in the probe). | No reserved band: a write step's note appears once the step has run 1 s, with one re-layout (`LaidNote`). Contract §9 amended (M3's "height kept for the run" no longer holds for the note). |
| R3 | SHOULD | The clone's `address → folder` sub-line lost the folder to the path ellipsis. | The sub-line is the folder (path ellipsis); the address is the output's first line. |
| R4 | SHOULD | The strip said "Clone: Clone...". | "Clone c1 · Downloading objects". |
| R5 | SHOULD | A long branch lost the push's target to the end ellipsis. | `main → origin` when the branch there has the local name; the sub-line has a tooltip with its whole text. |
| R6 | SHOULD | A path longer than a line in the note was clipped. | `DT_EDITCONTROL` when measured and drawn. |
| R7 | SHOULD | The window's status icons (Fluent duo) differed from the strip's (tinted). | Tinted with the banner colours (`GcPwDrawStatusIcon`). |
| R8 | SHOULD | "Your local changes are brought back before it stops." in the phase line; "before it stopped". | "Bringing your local changes back before stopping..."; "before the download was stopped"; "before it was stopped" (retranslated). |
| N1 | NIT | Aliased step dots. | `GcRoundRect` (GDI+). |
| N4 | NIT | The commit sub-line had no branch. | "work · main". |
| N5 | NIT | The option sat after *Recent repositories*; its hint under the box. | After *Reopen the repository tabs* (S14); the hint indented to the label. |
| N7 | NIT | FETCH-CANCEL-ICON passed with no icon at all. | The probe also measures the icon's contrast to the background. |
| N2, N3, N6 | NIT | Mixed ellipsis in phases; two kept-stash texts (window / panel); the status bar repeats the strip. | Not changed: Git's measured phases are names, the waiting ones are activities; 449's panel text stays; the status bar is 449's. |

### Engine and Cancel

| # | Sev | Finding | Fix |
|---|---|---|---|
| N1 | 3 | Each `Layout` with the output shown lost one line of it. | `WM_SIZE` stores the framed height with half a line spare. |
| N2 | 2 | The minimum height after a user resize came from the old `WantH`. | `FixedH` (the window without its output) + 80 DIP. |
| N3 | 2 | An end view shown again after 6 s (tab switch, restore) never closed: the timer was off. | A visible end view keeps the timer (fast while it counts down); a minimised window's end view too. |
| N4 | 2 | A cancel before the push process started said "The push may have reached the remote". | Only a started push counts; a step cancelled before its start is Skipped. |
| N5 | 3-4 | The window's own move / size / system-menu loops were not counted (rule 143). | `GcModalEnter` / `Leave` on `WM_ENTERSIZEMOVE` / `EXITSIZEMOVE` / `ENTERMENULOOP` / `EXITMENULOOP`, balanced at `WM_NCDESTROY`. |
| N6 | 4 | *Pull LFS Content* (`lfs pull`) was cancellable and could be killed inside its checkout (449 too). | Run as `lfs fetch` (cancellable) + `lfs checkout` (write, new title); `SalGitStepIsNetwork(sgstLfsPull)` false; saltests. |
| N7 | 2 | The title was set 10 times a second. | Only when it changes. |
| N8 | 2 | The jump to the first message used the edit's (wrapped) line numbers. | The character offset from the buffer's lines. |
| N9 | 1-2 | `CanCancel` guessed the next step as Current+1 (a failed Prepare / skipped step never became Current). | `Snap.Next`, advanced by `EndStep`. |
| N10 | 1 | More than 8 steps: one step too many folded, a blank last row; the fold said "done" for skipped steps. | `n - RowCount`; only done steps are folded. |
| N11 | 1 | *Show message* lost the run after showing it. | A local copy. |
| N12 | 1-2 | A follow-up question hid a focused window; it came back without the focus. | `Refocus`: shown again with the focus. |
| - | 1 | The hidden bar's marquee timer ran after the end. | Stopped at the end. |

### Pull exactness (experiments, git 2.51.1)

| # | Sev | Finding | Fix |
|---|---|---|---|
| F1 | 3 | `SalGitConfigBool` took `08`, `2g`, `2147483648` as true and ` 1`, `0x10` as not booleans: `submodule.recurse=" 1"` gave two steps (the submodule not updated), `pull.rebase=08` fetched where pull refuses. | Only the plain decimal form within int; anything else is "not known" → one pull; `submodule.recurse` set to anything but false → one pull; saltests. |
| F2 | 2 | Unmerged files / `MERGE_HEAD` came from the last refresh: the fetch ran, then the merge refused. | Step A's `Prepare` reads them and refuses with pull's words before fetching. |
| F3 | 2 | The upstream for the fork point came from the last refresh. | Step A's `Prepare` refuses when it changed (`IDS_E_PULLCHANGED`). |
| F4 | 1 | An external diff tool could decide the clean-tree check. | `--no-ext-diff`. |
| F5 | 1 | Both dirty: pull prints two lines. | Composed as pull does. |
| F6 | 1 | contracts/git-steps.md §6 and the research named `refs/heads/<b>` and `rev-parse FETCH_HEAD`. | Updated. |

Regression 449 I1-I4 after round 1: I2-I4 0 FAIL; I1 first 1 FAIL (HISTORY-TIME 1004 ms against
the 1000 ms limit of a Debug build, 872 ms before - a timing row), rerun 0 FAIL. The saved Git
Client tab was removed and restored around each run; the real FETCH_HEAD unchanged.

### The maintainer's report: blurred light-theme icons (2026-12-04)

The maintainer showed the installed 0.4.0 (`C:\Program Files\Tandem Commander`): orange, "hairy" toolbar
icons in the light theme, fine in the dark one. Measured on the screenshot: the icon colour #BD6C0F
(= #0F6CBD with red and blue swapped) and a grey fringe #BABABA-#C2C2C2, darker than the #F0F0F0
background - the rasterizer's premultiplied edge read as straight alpha and premultiplied again by
AlphaBlend (invisible on a dark background). This is the defect fixed in this feature
(`salsvgpixels.h`, saltests `SalSvgPixelsToDib`); the 451 build's shots have #0F6CBD with light-blue
edge blends and no fringe. The core's nanosvg users (`svg.cpp`, `tabwnd.cpp`) read the output
correctly. CHANGELOG now names the fringe too.

## Review round 3 (three fresh refute-first reviews told the round-2 findings, 2026-12-04)

No MUST, no data loss; round 2's fixes verified except where noted.

### Engine and Cancel

| # | Sev | Finding | Fix |
|---|---|---|---|
| 1 | 2 | The note of a write step reset at each step (merge, then stash pop: gone for 1 s, back) and stayed while Cancel was on again for the coming network step. | The note follows the step Cancel decides by (running, else `Next`); 1 s counted from the start of a series of write steps (`Snap.WriteSince`). |
| 2 | 2 | `lfs fetch` + `lfs checkout` print "Skipped checkout ..." per excluded file; a part-failed download checks out nothing. | Accepted as known differences, contracts/git-steps.md §1 (output only; same end state). |
| 3 | 1-2 | Refocus activated the window even when another application was in front. | Only when the foreground window is this thread's; `Refocus` used once; the always-false `IsChild` dropped. |
| 4 | 1 | MERGE_HEAD tested by `rev-parse --verify` (a branch named MERGE_HEAD refused falsely - confirmed by the pull review). | The file's existence (`--git-path`, per worktree), as pull. |
| 5 | 1 | More than 8 steps with an early failure: the fold shrank and the current step fell off. | Without a fold row the rows then start so the current step shows. |
| 6 | 1 | A comment on the wrong member. | Moved. |
| 7 | 3 | An edit's own context menu was no counted modal loop (every `GcCreateEdit` edit of the plug-in, 449 too). | `GcCreateEdit` counts it (`WM_ENTERMENULOOP` / `EXITMENULOOP` → `GcModalEnter` / `Leave`). |

### UX / UI

| # | Level | Finding | Fix |
|---|---|---|---|
| S1 | SHOULD | The sub-line and "Contacting %s..." came from HEAD's upstream: a pull / push from its dialog's other remote, a tag push, said "main → origin". | From the steps: the first step naming a remote gives the contact; a pull's subject is its remote / branch, a push's its ref and remote (`v1 → fork`); one-step pull titles name the pull's remote and branch. |
| S2 | SHOULD | "The history shows what the remote has now." - it shows the remote-tracking branch, not updated by a killed push. | "Fetch to see what the remote has now." (retranslated, pinned to the Fetch command). |
| S3 | SHOULD | "the repository's setting %s" - often a global one. | "the Git setting %s" (retranslated; "pull" pinned as the module says it). |
| S4 | SHOULD | At the end the focus stayed on Show Output; Enter opened the output. | The focus inside the window moves to Close at the end. |
| N | NIT | A partial-download / push note replaced "Your local changes are back". | Both lines. |
| N | NIT | The options hint "Failures are always shown." | "Failures still open the window." (retranslated). |
| N | NIT | A stale `shots_dark/pw_fetch_phase.png` (before round 2). | Removed (the probe writes it when it catches the counted phase). |
| N | NIT | Untinted step glyphs; stopped and skipped share a dash; the clone-cancelled path twice; the strip's clone label joined in code; the window growing at 1 s; missing probe rows (stash kept on failure, long path, clone strip). | Not changed: the step glyphs are 449's list glyphs; a new string for the clone label and stopped glyph would add strings without a measured problem; the growth is §10's accepted trade-off; the rows are person checks. |

### Pull exactness (git 2.51.1)

| # | Sev | Finding | Fix |
|---|---|---|---|
| N1 | 2 | The MERGE_HEAD refusal began with `fatal:`; Git prints `error:`. | `error:`. |
| N2 | 2 | The hints were printed with `advice.resolveConflict=false`. | Read in Prepare; hints left out when false (`GIT_ADVICE` not followed - noted). |
| N3 | 2 | An intent-to-add entry: pull says the index has changes too; porcelain `diff --cached` hid it. | The index by `diff-index --cached --quiet --ignore-submodules HEAD --`. |
| - | 1 | A rebase in progress with a stale tab: Prepare's own "the branch is no longer" instead of Git's words. | Accepted (the plan gives one pull when the tab knows the rebase). |

Refuted by the reviews: the strict `SalGitConfigBool` (31 values against `git config --type=bool`: no value Git rejects gives two steps), the upstream format (`%(upstream)` on both sides), worktrees, the clean-tree texts, the modal-loop balance, the tooltip lifetime, `Snap.Next` under the lock.

## Review round 4 (a refute-first review of round 3's fixes, 2026-12-04)

| # | Sev | Finding | Fix |
|---|---|---|---|
| F1 | 3 | Round 3's #7 did nothing: the edit opens its context menu with `TPM_NONOTIFY`, no `WM_ENTERMENULOOP` reaches it (measured on a hidden desktop, comctl32 v5 and v6). | The whole `WM_CONTEXTMENU` runs inside a `CGcModalScope` (balanced even if the edit is destroyed inside). |
| F2 | 3 | Round 3's S1 regressed: a push that names no remote (Quick Sync, Commit & Push) was shown as "origin" though Git pushes to the upstream's remote. | Such a push step names no remote; the upstream's subject and contact stay; its title names the upstream's remote. |
| F3 | 3 | The Push dialog's `refs/heads/main:refs/heads/main` was shown raw. | `src:dst` shortened: "main → origin", or "main → origin/dst" when the names differ. |
| F4 | 2 | The end's Close focus ran only when the focus was already inside (the window is hidden by HoldRun at the end); a later caption click focused Show Output or a hidden button. | On activation of an ended view, the focus goes to Close unless it is on a shown control other than Show Output. |
| F5 | 1 | An unborn HEAD in step A's `Prepare`: `diff-index HEAD` fails, so the "index" text instead of Git's "Updating an unborn branch ...". | Accepted: reachable only when the branch became unborn after the last refresh (the plan gives one pull for an unborn branch); both refuse. |
| F6 | 1 | An invalid `advice.*` value: Prepare's "the branch is no longer" instead of Git's "bad boolean config value". | Accepted: Git's own fetch and pull die on it too. |

Verified by the review: `WriteSince` and the note, the row folding, Refocus, `OutcomeRestored`'s second line, `GcGitPathFile` (relative only in the main worktree, joined with its top), the `advice.resolveConflict` texts byte for byte, the intent-to-add refusal.

## Review round 5 (a refute-first review of round 4's fixes, 2026-12-04)

| # | Sev | Finding | Fix |
|---|---|---|---|
| 1 | 4 | Round 4's F4 moved the focus to Close under a click: the first click on Show / Hide Output of an inactive ended window was lost (the button lost the focus and its capture while pressed). | The end's Close focus is owed once (`CloseFocusPending`) and given at the next activation only when no click activated the window (`GetCapture`, mouse buttons); a click keeps what was clicked. |
| 2 | 3 | A push that names nothing goes to `branch.<b>.pushRemote` / `remote.pushDefault` and the branch `push.default` gives - not always to the upstream (449's quick push and Commit & Push explanation had it too). | `%(push)` read with the refs (`SALGIT_REFS_FORMAT`'s 9th field, `CSalGitRef::Push`, `CGcTabRepo::Push`, saltests); the window's subject and contact, the step title and the rejection's explanation use it, else the upstream. |
| 3 | 2 | Step titles showed raw refspecs; Delete Tag's remote delete read "Push :refs/tags/v1 to origin". | Titles in short names; `:dst` is "Delete v1 on origin" (new `IDS_PW_ST_PUSHDELETE`, translated, ro / sk / hu pinned). |
| 4 | 1 | A detached HEAD's Push dialog subject " → origin"; a local upstream's contact. | Accepted (Git refuses the first; the second names no network). |

F1 (an edit's context menu counted through `WM_CONTEXTMENU`) verified: per-thread count on the frame thread, Shift+F10 / Apps key included, balanced if the edit goes.

## Review round 6 (a refute-first review of round 5's fixes, 2026-12-04; git 2.51.1)

| # | Sev | Finding | Fix |
|---|---|---|---|
| F1 | 5 | `%(push)` is empty with `push.default=simple` (the default) and `remote.pushDefault` / `branch.<b>.pushRemote` set - the usual fork setup - though Git pushes the same name to the fork; the code fell back to the upstream, and the rejection's *Force Push* would have pushed to the upstream's remote (its lease from that remote's branch, so it would pass). Splitting `refs/remotes/<r>/<b>` at the first `/` also misread remote names with `/` and custom fetch refspecs. | `%(push:remotename)` read as a 10th field (`CSalGitRef::PushRemote`); the pure rule `SalGitPushDest` (saltests: fork, `upstream` mode, a remote with `/`, a custom refspec, none, the repository itself) gives the remote and branch for the window, the step title and the rejection; no remote known → no rejection question and no force push. |
| F2 | 3 | A caption click never gave the end's Close focus (the move loop captures the window itself and the button reads down). | "A click" = a control of the window holds the capture. |
| F3 | 2 | Texts in unusual settings (`push.default=nothing`, `simple` with another upstream name, a local upstream) - Git refuses with its own message. | Mostly covered by F1's fields; the rest accepted. |
| F4 | 3 | `push.default=matching`: another branch's rejection was explained as HEAD's and offered a force push of HEAD's branch, which had been pushed. | `SalGitPushRejectedIncludes` (saltests): the question only when the rejected refs include this branch; else Git's message. |

Verified by the review: the refs parse (the only reader, the 8-field tests), `%(push)` costs nothing measurable (3000 branches: 1217-1229 ms with, 1222-1224 without), no new for-each-ref failures, a click on a button of an inactive ended window works on the first click, Alt+Tab gives Close, no loop or focus theft; ref deletes run as delete operations.

## Review round 7 (a refute-first review of round 6's fixes, 2026-12-04; git 2.51.1)

The remote is right in every measured case (`%(push:remotename)` = where `git push` went, whenever it is not empty): simple / current / upstream / matching, `remote.pushDefault`, `branch.<b>.pushRemote`, a remote with `/`, no upstream, a local upstream, a detached HEAD.

| # | Sev | Finding | Fix |
|---|---|---|---|
| R7-1 | 4 | `remote.origin.push=refs/heads/*:refs/heads/me/*` with a narrow fetch refspec: `%(push)` empty, Git rejected `main -> me/main`; the question named `origin/main` and *Force Push* overwrote the remote's `main` (its lease from `origin/main` passed). | The rejected branch comes from Git's own `! [rejected] src -> dst` line (`SalGitPushRejectedIncludes(out, branch, &dst)`, saltests); the question, the protected-branch check and the force push use it; a destination that is no branch gives Git's message only. |
| R7-2 | 3 | `push.default=upstream` with a mirror fetch refspec: Git rejected `trk -> other`; *Force Push* created a stray `trk` on the remote. | The same. |

### The 449 regression's timing row

I1's `HISTORY-TIME` (rows of History after the key, Debug build, limit 1000 ms; 449's own runs 938 / 956 ms) failed three times as the first run after a build (1004, 1227, 1008 ms); repeats on the same build: 845, 854, 863, 850 ms (`regress_449_i1.txt` keeps the first run). A cold-cache first run, not a slowdown of 451.

## Review round 8 (a refute-first review of round 7's fix, 2026-12-04; git 2.51.1)

| # | Sev | Finding | Fix |
|---|---|---|---|
| F1 | 5 | Git's status line shortens the destination (`refs/remotes/`, `refs/tags/` stripped): with `remote.origin.push=refs/heads/*:refs/remotes/laptop/*` the line read `main -> laptop/main`, and *Force Push* (empty lease) created a new `refs/heads/laptop/main` on the remote. | Fail closed: the question and its force push only when Git's line names exactly the branch derived here (`SalGitPushDest`) and its remote-tracking ref exists for the lease; anything else shows Git's own message. Round 7's use of the line's destination dropped. |
| F2 | 3 | A remote hook's `remote:  ! [rejected] main -> evil` echo was taken as Git's line. | Only a line that starts with ` ! [rejected]` counts (saltests). |
| F3 | 3 | Round 7's setups: the force push's lease could never pass (no tracking ref of the destination), the question said "no commits lost". | Covered by F1: no tracking ref, no force push offered. |

Verified: the normal `main -> main` case unchanged; hint-only forms and a `HEAD -> main` source fail closed; no branch name holds ` -> ` or ` (`.

### Final runs (the build after round 8)

Probe 451: Light 0 FAIL, Dark 0 FAIL (26 PASS each). 449 I1-I4: 0 FAIL (I1 `HISTORY-TIME` 838 / 877 ms).
One earlier I2 run on the round-7 build read the unstaged list mid-refresh (1 row of 6, 9 FAIL);
its rerun and the final run listed all 6 rows - a timing flake of the probe, no code of 451 on that path.
The saved tabs (`OpenTabs`) restored after every run; the real repository's `FETCH_HEAD` unchanged.

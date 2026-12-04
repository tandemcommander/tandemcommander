# Closing report - 451-git-operation-progress
Backlog item: - (started by the maintainer's `/speckit-specify`, no backlog item)
Outcome: closed

## What changed

- `src/plugins/gitclient/gcprogress.h` / `gcprogress.cpp` (new): the run model `CGcOpRun` (the
  worker reports under a lock, the UI reads a snapshot every 100 ms), the modeless progress window
  `CGcProgressWnd` (steps, Git's measured phase and percent, elapsed time, output, Cancel, Run in
  Background, Copy, Go to That Window, Close), the strip at the bottom of the Git window, taskbar
  progress and flash, UI Automation announcements, step titles from the steps' arguments.
- `src/plugins/gitclient/gcops.cpp`: `GcRunJob` runs a job's steps with a `Prepare` hook, never
  cancels a write step, runs *Restores* steps (stash pop) after a cancel, records what a cancel
  left (push may have landed, refs moved, changes restored, nothing changed).
- `src/plugins/gitclient/gccommands.cpp`: every long operation is a job of steps; the exact
  two-step pull (`GcRunPull`: fetch, then the merge / rebase / fast-forward Git's pull would run,
  re-checked before the fetch, decided after it from FETCH_HEAD); *Pull LFS Content* = `lfs fetch`
  + `lfs checkout`.
- `src/common/salgitprogress.h` (new, header-only) + `src/saltests/git451_tests.inc`: Git's
  progress lines, the output buffer, step kinds, run states, the pull plan and its strict config
  reading. `src/common/salsvgpixels.h` (new): the rasterizer's premultiplied B, G, R, A pixels to a
  DIB - fixes the Git Client's swapped red / blue and blurred icon edges (449's defect).
- `src/plugins/gitclient/gcwidgets.cpp`: an edit's context menu counts as a modal loop (rule 143).
- `src/plugins/gitclient/gcdialogs.cpp`: *Options > General* - *Show the progress window* (on) and
  its hint; the clone runs as a job with its window.
- Strings (`gitclient.rh2`, `lang/lang.rc2`), 8 languages merged and read back, pins in
  `translations/ui-overrides.json` (`gitclient._feature_451`).
- `CHANGELOG.md` (*Unreleased*). `PRIVACY.md` unchanged - no new network communication, nothing
  new stored (one registry value of the plug-in's existing key, the option).

Maintainer decisions followed: Q1 A (no time estimate), Q2 A (pull = a cancellable fetch + a
merge / rebase that is not cancelled), Q3 A (a commit with its hooks is not cancelled); clarify:
an unreproducible pull runs as one non-cancellable pull with the reason, the window belongs to its
tab and a failure marks an inactive tab, the error view takes no focus, the taskbar shows the
progress.

## Measurements (before / after, commands)

`tools\run_on_hidden_desktop.ps1 ... probe\probe451.ps1 -Theme light|dark` (slow transport
`probe/slow_transport.py`, private repositories, the saved Git Client tabs set by the probe):

| | Before (build of `main`) | After |
|---|---|---|
| probe 451, Light | 10 FAIL (no window, no Cancel, icon colours) - `result_before_light.txt` | 0 FAIL: 26 PASS, the NOT DRIVEN rows owed to a person - `result_after_light.txt` |
| probe 451, Dark | - | 0 FAIL: 26 PASS - `result_after_dark.txt` |
| 449 probes I1-I4 | green | I1-I4 0 FAIL on the final build (`regress_449_i*.txt`); I1's Debug timing row and I2's list read were each flaky once in a first run (fix-log) |

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` - TOTAL: 0 finding(s)
- `build.cmd` - BUILD SUCCEEDED; `build.cmd full` - 198 language modules
- `saltests` - 288,958 checks, 0 failed (449: 288,707)
- `python -m translate.slt --verify` - 306 files, round-trip byte-exact
- probes: see above; NOT DRIVEN rows (foreground / flash, Narrator, 150 % / High Contrast,
  sign-in prompt, the Esc key itself) are person checks

## Reviews (findings and what was done)

Plan review (UX/UI proposal, binding amendments in contracts/progress-window.md §7). Round 1
(UX/UI U1-U12, engine E1-E6, pull P1-P5): all 23 fixed. Round 2 (the same three, refute-first,
told round 1): no MUST; R1-R8, N1-N12, F1-F6 fixed, three UX NITs declined with reasons. Round 3:
no MUST; 7 engine, 4 SHOULD + 2 NIT UX, 3 pull findings fixed, the rest declined with reasons.
Rounds 4-8, each a refute-first review of the previous round's fixes: round 4 found that round
3's subject fix regressed push subjects and that the edit-menu count was ineffective (F1-F4
fixed); round 5 the focus click and Git's push destination (`%(push)`); round 6 an empty
`%(push)` in the fork setup (sev 5: the rejection's *Force Push* would have gone to the upstream's
remote - `%(push:remotename)`, `SalGitPushDest`), the caption click and `push.default=matching`;
round 7 push mappings (the force push to another branch); round 8 Git's shortened status line and a
hook's echo - the question and force push now come only for exactly the derived branch with its
tracking ref, else Git's message. Every round verified that nothing can be lost. Details:
`fix-log.md`.

## Owed to a person (the lines added to the release checklist)

`manual-checks-owed-before-the-next-release`, lines (feature 451): the progress window never
rises above another application and flashes the taskbar at the end; Narrator announces the steps
and the end; 150 % / mixed DPI and High Contrast; a real HTTPS sign-in prompt (Go to That
Window); Esc in the window; the new Git Client strings in the 8 languages (glossary).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- severity 5: a push that names nothing was explained, and after a rejection force-pushed, as if it
  went to the upstream; with `remote.pushDefault` / `pushRemote` (a fork) Git pushes elsewhere
  (449's quick push and Commit & Push) - fixed (`SalGitPushDest`, `SalGitPushRejectedIncludes`,
  saltests).
- severity 4: every Git Client icon had red and blue swapped and a dark fringe (449) - fixed,
  saltests; the maintainer saw the fringe as blurred icons in the installed 0.4.0.
- severity 4: *Pull LFS Content* could be cancelled inside its checkout (449) - split.
- severity 3: an edit's own context menu was not counted as a modal loop (449, every edit) -
  counted in `GcCreateEdit`.
- severity 2: `pull.rebase=true` + `pull.ff=only` was shown as a rebase (449) - fixed.
- severity 2: a reopened tab could take the place of the repository just opened (449) - fixed.
- severity 1: probe tooling (`reg import` stderr, a timing row of I1 in a Debug build).

Incident: an early probe run opened the maintainer's saved Git Client tab (this repository) and
ran read-only fetches and one push that failed; nothing was changed or lost (FETCH_HEAD checked
after every later run). Every later probe neutralises the saved tabs.

## New Inbox items (slug - title)

None.

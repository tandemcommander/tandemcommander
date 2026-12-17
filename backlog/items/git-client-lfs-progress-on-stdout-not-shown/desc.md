---
title: Git Client: a Git LFS download shows "Connecting to the remote" instead of its progress
type: bug
status: in-progress
severity: 4
area: other-plugins
source: manual
who: agent
created: 2026-12-16
updated: 2026-12-17
verified: 2026-12-17 6e655f1c
effort: M
feature: 510
related: []
depends-on: []
reason: -
---

# Git Client: a Git LFS download shows "Connecting to the remote" instead of its progress

## Problem

While the Git Client downloads a large amount of Git LFS content, its
progress window says *Connecting to the remote repository...* / *Connecting
to <remote>...* (Czech: *Navazování spojení se vzdáleným repozitářem...*)
for the whole download, with an activity bar instead of a percentage. The
download itself works, and the window's *Details* (the output) shows Git
LFS's progress lines correctly - so the headline contradicts what the user
sees below it. Reported by the maintainer on 2026-12-16. The later
`git lfs checkout` step shows only *Working...* the same way.

## Evidence

Measured on 2026-12-16 with Git 2.51.1 and Git LFS 3.7.1 (a local bare
repository with six 20 MB LFS files, `GIT_LFS_FORCE_PROGRESS=1` as the
plug-in sets it, stdout and stderr redirected to separate files):

- `git lfs fetch` -> **stdout** 243 bytes:
  `Downloading LFS objects:   0% (0/1), 0 B | 0 B/s<32 spaces>\r...Downloading LFS objects: 100% (6/6), 0 B | 0 B/s<spaces>\r`;
  stderr only `Fetching reference refs/heads/main\n`.
- `git lfs pull` -> the same meter on stdout, stderr empty.
- `git lfs checkout` -> stdout
  `Checking out LFS objects:   0% (0/1), ...\rChecking out LFS objects: 100% (6/6), 120 MB | 0 B/s, done.\n`;
  stderr empty.
- `git clone` and `git fetch` + `git merge` that smudge LFS files through
  the filter process printed no LFS meter at all (stderr has Git's own
  lines only) - the routes above are where the meter appears.

By reading at `b49a5b71`:

- `src/plugins/gitclient/gcprogress.cpp:71` `CGcOpRun::Output`: a piece
  becomes the run's progress line (`Snap.Line`) only `if (err)` (`:80`-`:85`,
  `SalGitProgressForStatus`); stdout pieces never do.
- `src/plugins/gitclient/gcprocess.cpp:1298`: stdout pieces are split at
  `\r` / `\n` and passed as `run.OnOutput(line, cr, false)` - so the LFS
  meter reaches the output (*Details*) but not the status.
- `gcprogress.cpp:480`-`:482` `GcPwPhase`: without a progress line a
  network step shows `IDS_PW_CONTACT` / `IDS_PW_CONTACT_ANY` - the text the
  maintainer saw; a write step falls to `IDS_PW_PH_WORKING` (`:502`).
- The routes: `gccommands.cpp:3413` *Fetch LFS Content* (`lfs fetch`,
  network), `:3427`-`:3428` *Pull LFS Content* (`lfs fetch` network +
  `lfs checkout` write), `:3436` *Checkout LFS Files* (`lfs checkout`);
  `GIT_LFS_FORCE_PROGRESS=1` set in `GcJobStepRun`, `gcops.cpp:523`.
- The phase table already names `Downloading LFS objects` /
  `Uploading LFS objects` (`src/common/salgitprogress.h:83`-`:84`,
  `IDS_PW_PH_LFSDOWN` "Downloading Git LFS files"); `Checking out LFS
  objects` is not in it (it would show as printed, untranslated).
- Feature 451 designed it from strings, not streams:
  `specs/451-git-operation-progress/research/pull-two-step.md:236`-`:237`
  records the meter's text, not that it goes to stdout;
  `src/saltests/git451_tests.inc:29` tests the classifier on a string.
- The strict status check accepts the meter's form, units `B`/`MB`/`GB`
  included (`SalGitLineIsGitProgress`, `src/common/salgitparse.h:1282`) -
  only the stream decides.

## Expected

During *Fetch LFS Content*, *Pull LFS Content* and *Checkout LFS Files*
(and any other step that prints Git LFS's meter) the progress window, its
strip and the taskbar show the LFS phase (*Downloading Git LFS files*,
*Checking out Git LFS files*), its percentage on the bar and the counts,
amount and rate in the detail line - the same as for Git's own phases. No
connecting text while the meter runs. A stdout line that is not in Git's
exact progress form never becomes the status (the 458 round 16 rule stays).
Tested: `saltests` for the new phase name; a GUI probe on the hidden
desktop with a local LFS remote (file URL, as measured above) reads the
window's phase during a slowed download (the negative control on
`b49a5b71` shows the connecting text).

## Approach

- In `CGcOpRun::Output` classify stdout pieces too, through the same
  `SalGitProgressForStatus` (Git's exact form only), at least for steps
  whose command is `git lfs ...`; check that no other command's stdout can
  then pass as progress in a way that matters (the strict form holds no free
  text, so it cannot carry a secret - 458 round 16).
- Add `Checking out LFS objects` to `SalGitPhaseOf` with a new phase and a
  string (`IDS_PW_PH_LFSCHECKOUT`, translated; the two-stage `.slt`
  refresh in the same run).
- Check the progress bar's per-step logic (`r.Bar.Feed`) with an LFS phase
  arriving on the stdout side.
- To slow the download in the probe: a large file and a throttled transfer
  (e.g. a custom standalone transfer agent, or a local HTTP LFS server);
  measure first which is reliable on the hidden desktop.

## Notes

Severity 4: the operation works and *Details* shows the truth, but the
window's headline and bar mislead for the whole of a long download (the
progress window's own purpose, feature 451/503). Which operation the
maintainer ran is not known; the measured routes are the plug-in's LFS
commands - the run checks whether a pull's or a checkout's smudge can print
the meter too (it did not here). The maintainer asked for position 4 of the
backlog on 2026-12-16 (an *Inbox* has no positions: placed in *Next*).

## Log

- 2026-12-16 — created (source manual)
- 2026-12-16 — moved to Next position 4
- 2026-12-17 — verified at 6e655f1c: still present at 6e655f1c: lfs fetch/checkout and git push (LFS pre-push) print the meter on stdout; CGcOpRun::Output takes progress only from stderr
- 2026-12-17 — run started, feature 510

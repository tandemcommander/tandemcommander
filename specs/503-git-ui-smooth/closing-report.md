# Closing report - 503-git-ui-smooth

Backlog item: git-client-ui-is-not-smooth-the-progress-window-flickers-and - Git Client UI is not smooth: the progress window flickers and the window flashes
Outcome: closed

## What changed

- Progress window: off-screen painting of every static, the bar and the background; a static's
  text change no longer paints at once; the bar's range set once, its position only on change;
  Layout invalidates only what moved; the note line reserved while a write step exists.
- Pace (`src/common/salgitprogress.h`): phase texts at least 0.8 s, numbers at most 4 changes a
  second, urgent states at once; window, strip and taskbar show the same paced values; the bar
  counts per activity of a step and never goes back within it (`CSalGitBarPace`).
- Quick operations: a window shown less than 1 s after a clean success stays "finished" until it
  has been shown 1 s (the lock ends as 461 decided); the veil fades in / out, is held 1 s and lets
  the mouse through after the unlock; the toolbar and commit bar take their locked look from the
  veil; the strip appears at 0.3 s, is held 1 s after a success and lies over the views of the
  locked active tab instead of moving them.
- Banner: with AutoRefresh on no "Press F5" banner; the view is read again when the Git window or
  a progress window is activated (unchanged with AutoRefresh off and after "Stop reading").
- Probe seams (`TcGit.Seam503`, `TcGit.TbLocked`, `TcGit.Stale`, `TcGit.PwPaint`, `TcGit.PwScreen`).

## Measurements (before / after, commands)

Probe `specs/503-git-ui-smooth/probe/probe503.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`, commands in `fix-log.md`):

- HEAD bf4aca21: 3 / 18 PASS (`result_head_before.txt`); seam build: 3 x 3 / 8
  (`result_before_seam_{1,2,3}.txt`) - window 599 - 878 ms, veil one alpha step, views moved
  343 -> 325 px, back jump 98, phases 62 ms, 7 changes a second, 38 paints a second all straight
  to the screen, banner 394 - 518 ms.
- After: 3 x 8 / 8 (`result_after_{1,2,3}.txt`), after review 1 8 / 8, after review 2 8 / 8, SHOT
  3 / 3 twice - window 1,071 - 1,101 ms, veil 1,177 - 1,304 ms with ramps, views [343] constant,
  back jumps 0, inner phases >= 0.8 s, 2.5 - 2.6 changes a second, 25 - 26 paints a second
  (0.4 - 0.5 straight to the screen: push buttons), no banner with AutoRefresh, kept without.
- Independent confirmation (maintainer's decision): each of the three reviewers ran probe503
  itself - 8 / 8 PASS each, inside the after ranges.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED.
- saltests: 659,877 checks, 0 failed (`TestGit503`; was 659,787).
- Negative control of the rules (`probe/neg_rules.py`): 7 mutations, all caught.
- Regressions: probe 461 65 PASS / 0 FAIL / 4 NOT DRIVEN (as 461's own), three times; 457 flicker
  probe unchanged (no repaint loop after a failed pull).

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD held failure strip kept stale buttons - fixed; SHOULD linger shot
  showed the running state - probe fixed (waits, checks pixels); NOTE lingering window's buttons
  looked available - fixed; NOTE spec wording on the held strip - reworded; other NOTEs recorded.
- Review 2: no MUST. SHOULD fixed phase bands gave a branch switch 92 - 96 % (and wrong LFS /
  multi-pack values) - fixed (bar per activity, FR-004 amended, +24 checks, +2 mutations); NOTE
  veil re-placing ate clicks - fixed; NOTE toolbar look held with the veil - recorded (FR-010).
- Review 3: no MUST / SHOULD; NOTE 1 (severity 2) and NOTE 3 (severity 1) to the Inbox, NOTE 2
  (severity 1) recorded.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: a Pull on a real screen in
  Light / Dark / HC (no flicker, window ~1 s "finished", veil fade, strip over the list, no banner
  flash).
- The CHANGELOG entry below: `CHANGELOG.md` has no `## [Unreleased]` section (0.6.0 is the top
  section), so the run did not create one.

  ```text
  - **The Git Client's progress window flickered and the window flashed during an operation** (feature 503).
    - **Before:** while a Pull or Push ran, the progress window's texts and bar flickered, the bar jumped back
      between Git's phases and the texts changed too fast to read; a quick Pull flashed the window and a grey
      veil for half a second, greyed the toolbar before the veil appeared and moved the lists up and down; with
      automatic refresh on, a "Press F5" banner flashed when you came back to the window.
    - **Now:** the window draws without flicker, the bar only moves forward within an activity, phase texts
      stay readable; a quick operation shows its window about a second, ending "finished", the veil fades in
      and out, the strip at the bottom lies over the list without moving it; with automatic refresh the view
      simply updates when you return. Limits: with Git LFS or a rebase the bar starts again once for the next
      activity.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- (1) The Git window's 461 props were left on the destroyed window - removed in WM_DESTROY.
- (3) "Stop reading" relied on the stale banner, which the AutoRefresh rule would hide - `StaleAsk`
  keeps it.
- Review fixes above (severity 1 - 4).

## New Inbox items (slug - title)

- git-client-progress-bar-jumps-back-to-0-when-an-lfs-filter - Git Client progress bar jumps back to 0 % when an LFS filter or a rebase follows in the same step
- git-client-progress-window-shows-its-first-phase-text-only - Git Client progress window shows its first phase text only about 0.5 s

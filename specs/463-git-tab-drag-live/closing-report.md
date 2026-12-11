# Closing report - 463-git-tab-drag-live
Backlog item: git-client-tab-drag-live-animation - Git Client: a dragged tab moves live and animated, as the panel tab strip
Outcome: closed

## What changed

The Git Client's tab strip (`CGcTabs`, `src/plugins/gitclient/gcwidgets.cpp/.h`) now drags a
repository tab the way the panel tab strip does (404 / 413). The dragged tab is lifted and painted
under the pointer on top of the others. It is clamped to the strip and never goes past the New Tab
page. The neighbours slide out of its way. On release, and on Esc or another cancel, every tab
glides into place in 150 ms with an ease-out (the same curve as the panel strip). A press ends a
glide at once. With Windows *Animation effects* off the tabs are placed at once.

How it is built:

- Glides are keyed by the tab's id (`CGcTabItem::Id`, set in `CGcFrame::UpdateTabs`). They start
  from where each tab was drawn before the layout.
- The slot rule generalises the panel's rule to tabs of different widths (`SalGitDragSlotAt` in
  `src/common/salgitpage.h`, with saltests in `src/saltests/git463_tests.inc`).
- A probe seam `GC_TABS_DRAWNRECT` reports where a tab is drawn, and a Debug environment switch
  `TC463_GIT_NOANIM` turns the animation off for the probe.

No UI strings changed, so no translation refresh was needed.

## Measurements (before / after, commands)

- Before (HEAD a56a09e6): `specs/463-git-tab-drag-live/probe/probe463.ps1` on the hidden desktop
  gave 11 FAIL (`probe/result_before.txt`):
  - the dragged tab's ink moved 0 px (FOLLOW);
  - the neighbour samples were `0 0 0` (SLIDE);
  - there was no glide on drop or cancel.
- After: 25 PASS / 0 FAIL / 1 NOT DRIVEN (`probe/result_after.txt`):
  - the dragged tab follows the pointer (shift 40 px);
  - bravo slides `113 56 23 6 1 0`;
  - alpha glides `240 ... 228` after the drop;
  - delta glides back `335 ... 460` after Esc.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `build.cmd` (Debug x64): BUILD SUCCEEDED. clang-format reports 0 violations in the changed files.
- `saltests`: 657,676 checks, 0 failed. Negative control: a mutated slot rule and ease gave 10
  failures.
- probe463: 25 PASS / 0 FAIL / 1 NOT DRIVEN (MOUSE-REAL). The registry was restored identical in
  every run.
- probe462 (regression): 25 PASS / 0 FAIL / 1 NOT DRIVEN (`probe/result_462_after.txt`).

## Reviews (findings and what was done)

- **Review 1:** no MUST.
  - SHOULD (fixed): a cancelled tab was painted under its neighbour while it glided back. Probe row
    CANCEL-ON-TOP: FAIL 557 per mille before, PASS after.
  - SHOULD (fixed; the defect dates from 462): the drag identified its tab by index and title, so
    with two repositories of the same name the wrong tab could move. Probe row SAME-TITLE: FAIL
    before, PASS after.
  - NOTE (fixed): a right press now cancels a drag, as in the panel strip.
- **Review 2:** no MUST.
  - SHOULD (fixed): a key move during a glide was animated. Probe row KEYMOVE-IN-GLIDE: FAIL before,
    PASS after (control row KEYMOVE-IDLE).
  - Two NOTEs, severity 1, recorded in `fix-log.md` and not changed:
    - an Esc race between the timer and the Esc command, which the panel strip shares;
    - a resize during a drag is clamped only at the next mouse move.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: one check (feature 463). It covers:
  - a real mouse drag that is smooth and feels the same as the panel strip;
  - Esc or a right click cancels and the tab glides back on top;
  - Light, Dark and High Contrast, and 150 % DPI;
  - with Windows *Animation effects* off the tabs are placed at once.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1 (severity 2): a middle or right click during a left drag acted on the strip under the captured
  mouse. Now a right press cancels the drag, and a middle or right release during a press or drag
  does nothing (parity with the panel strip).
- Review 1 SHOULD-2 (severity 2, from 462): the drag identified its tab by id instead of by title.

## New Inbox items (slug - title)

- none

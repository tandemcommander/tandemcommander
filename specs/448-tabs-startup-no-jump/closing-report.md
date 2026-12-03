# Closing report - 448-tabs-startup-no-jump

Request: the maintainer's report in this session (not a backlog item) - with panel tabs on, the window
jumps at start-up because the tab strips appear late.
Outcome: closed

## What changed

- `src/mainwnd2.cpp` (`CMainWindow::LoadConfig`): with tabs on, both panels create their tab strips right
  before the window is first shown; the final `SetTabsEnabled` still captures the active tab from the
  real start-up path and now only repaints.
- `src/paneltabs.cpp`, `src/fileswnd.h`: `CFilesWindow::CreateTabStripBeforeShow(startPath)` - the active
  tab takes the start-up path for its first title, then `ToggleTabStrip` lays the panel out while hidden.
- `src/common/saltabs.*`: `SalTabTakeStartLocation` (pure; replaces the location only when the whole path
  fits - never cut); `src/saltests/saltests.cpp`: 13 checks.

## Measurements (before / after, commands)

Probe `probe/startup448_probe.ps1` on the hidden desktop (command in `quickstart.md`); WinEvent order
of the program's windows.

| Run | Build | Result |
|---|---|---|
| `result_before.txt` | `4f5d1d24` (preserved `build/pre448`) | 14 PASS, 19 not PASS - every tabs-on start: strips created after the main window (#203/#214 after #195), strip / directory line / list tops move by 30 px |
| `result_after_run1.txt` | change, before the review fixes | 30 PASS, 3 not PASS - D, E, F failed only on the bottom-anchored status line (probe criterion corrected) |
| `result_after.txt` | final | 33 PASS, 0 not PASS - strips created before the show (#167/#177 before #217), no top moves; tabs off never create a strip |

## Checks

- Debug x64 build: succeeded.
- `saltests`: 288,226 checks, 0 failed (288,213 before). Mutation (`>` for `>=`, a path one byte too
  long accepted): `saltests` aborts (exit 3) - the checks catch it.
- `python tools/check_encoding.py --strict`: TOTAL 0.
- `bin/backlog.sh check`: TOTAL 0.
- Registry restored identical (hash) after every probe run.

## Reviews

- Review 1 (refute-first agent, code only): no defect; severity 2 - the active tab's first title could
  show a remembered archive / plug-in location, then the disk folder (fixed: the active tab takes the
  start-up path whenever it fits); severity 1 - 196 KB test buffer on the stack (fixed: `static`).
- Review 2 (refute-first agent, after the fixes): no defect; what is saved cannot change
  (`SavePanelConfig` captures the active tab first). Two severity 1-2 notes kept (fix-log).

## Owed to a person (the lines added to the release checklist)

One line in `manual-checks-owed-before-the-next-release`: start-up with tabs on, Release build on the
real desktop, at 100 % and another display scaling, restored and maximized - nothing moves; with tabs
off the panels start under their directory lines.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The review-1 findings above (severity 2 and 1).
- No other start-up jump was found: with tabs off nothing moves after the show; maximized and minimized
  starts change only widths and the bottom-anchored status line.

## New Inbox items

None.

## CHANGELOG entry (the tree has no `## [Unreleased]` section - for the maintainer to add)

- **The window jumped at every start when panel tabs were on** (feature 448).
  - **Before:** the panels appeared first without their tab strips; a moment later the strips appeared and
    everything in the panels moved down by their height.
  - **Now:** the window appears with the tab strips already in place and nothing moves. The active tab
    shows the folder the panel opens from the first moment.
  - **Limitation:** when a start-up folder is given on the command line, or the remembered folder no longer
    exists, the active tab's title changes once to the folder actually opened (its place and size do not
    change).

## Person step

Add the CHANGELOG entry above under the next release's section (`/tandem-release` or by hand).

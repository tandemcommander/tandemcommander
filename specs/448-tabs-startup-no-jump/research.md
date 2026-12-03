# Research - 448 tabs-startup-no-jump

## R1 - Is the jump reachable, and what causes it? (measured before any change)

**Measured** on the Debug x64 build of `4f5d1d24` (preserved as `build/pre448/Debug_x64`), probe
`probe/startup448_probe.ps1` on the hidden desktop, result `probe/result_before.txt`.

The probe hooks the window events of the started program (out-of-context WinEvent hook: create, show,
hide, location change). Windows queues these events in the order the program causes them, so the
order is exact and independent of timing.

Before the change, a start with tabs on (3 + 2 saved tabs, saved paths, restored window):

- the main window is shown at event #195;
- the two tab strips are created and shown at #204-#209 and #215-#220, that is **after** the main window;
- at the same moment each panel's directory line moves from top 0 to top 30 and the file list from
  top 23 to top 52 (the strip's height at 100 % scaling is 30 px).

Between the show and the strips, `CMainWindow::LoadConfig` paints the window (`UpdateWindow`), changes
both panels to their start-up paths and paints both panels (`UpdateWindow(LeftPanel/RightPanel)`), so the
user sees the panels without strips first, and then everything in them jumps down by 30 px.

With tabs off nothing moves after the show (no strip at any moment).

**Cause** (code, confirmed by the order above): `LoadConfig` turns the strips on
(`SetTabsEnabled(Configuration.PanelTabs)`) as its last step, after `SetWindowPlacement` showed the
window and after the start-up paths were set. Its comment gives the reason: the active tab is captured
(`CaptureActiveTab`) from the path the panel really shows. Creating the strip window
(`ToggleTabStrip`) re-lays out the panel (`WM_SIZE`: strip at top, directory line and list box below it)
and the main window (`LayoutWindows`).

The start without any configuration (`LoadConfig` returns FALSE, `WinMainBody` inserts the bars) turns
the strips on **before** `ShowWindow` - no jump there.

## R2 - Fix: create the strips before the first show, capture the active tab where it is captured now

**Decision**: split "turning the strips on at start-up" in two:

1. In `LoadConfig`, just before the window is shown (`SetWindowPlacement`), when `Configuration.PanelTabs`
   is on, create each panel's strip window (`ToggleTabStrip`: created, panel re-laid out, strip shown,
   main window laid out) - the window is still hidden, so the layout change is invisible. The saved tabs
   are already loaded (`LoadPanelConfig` ran before).
2. Keep the existing `SetTabsEnabled(Configuration.PanelTabs)` at the end of `LoadConfig`: it captures the
   active tab from the panel's real start-up path; the strip already exists, so it only repaints
   (`UpdateTabStrip`) - no layout change.

The active tab's title in the first visible state comes from its saved record. When the panel has no
saved tab list (one tab; the `Tabs` subkey is absent - a configuration from before 078, or tabs that were
off), the first tab's record is empty until the capture; so before creating the strip the empty
location of the active tab is seeded from the panel's saved start-up path (the same text
`LoadPanelConfig` gives `ChangeDir`), only when it fits whole into the tab's location buffer (a path is
never cut, CLAUDE.md). The pure decision goes to `src/common/saltabs.*` with `saltests` checks. (Review 1 widened it: the active
tab takes the start-up path whenever it fits, also over a remembered archive / plug-in location, which
the start-up does not restore - `SalTabTakeStartLocation`.)
A command-line path or a rescue path then replaces the title in place at the capture - allowed (FR-003).

**Rationale**: smallest change in the one place that causes the jump; the capture keeps its exact
moment and meaning (078's design, its leave rules and the 404 icon resolution untouched); the code path
is the same for the installed and the portable edition and for every theme, style and icon set.

**Alternatives considered**:

- *Keep the window hidden until the panels have their paths* (move `SetWindowPlacement` after the
  `ChangeDir` calls): changes the visible start of every user (a slow path would keep the window
  invisible; the 078 comment about drawing the directory line right after the panel content would no
  longer hold) - rejected, larger behaviour change.
- *Lock window updates (`LockWindowUpdate`) between show and strips*: the window would still be drawn
  without strips first on the screen (the show itself paints), and a lock across directory listing
  freezes the whole desktop's painting for that window - rejected.
- *Reserve the strip's height without the strip window*: a gap that changes into a strip is still a
  visible change, and every layout site (`WM_SIZE`, `WM_ERASEBKGND`, `LayoutWindows`, popup anchors)
  would need a second notion of "strip height" - rejected.

## R3 - Things the early strip touches (checked by reading)

- `ToggleTabStrip` calls `MainWindow->LayoutWindows()`; `MainWindow` is set before `Create`, the bars are
  inserted earlier in `LoadConfig` - safe on a hidden window (the later `SetWindowPlacement` lays out
  again).
- Painting the strip before the capture: `ResolveTabIconKind` for the active tab looks at the panel's
  type only for archives / plug-in file systems (`fromPanel`); before the start-up `ChangeDir` the panel is
  a disk panel, so the icon is resolved from the text (no file-system access). When the panel then
  changes its path, the path-change hook in `fileswn1.cpp` sets the active tab's `IconKind` to unknown and
  calls `UpdateTabStrip`, so the icon is resolved again from the real panel - an archive or plug-in path
  gets its icon at the capture as today.
- `SetTabsEnabled(TRUE)` with an existing strip: `CaptureActiveTab` + `UpdateTabStrip` (repaint only).
- Run-time toggling (`TogglePanelTabs`, `RefreshAfterConfiguration`) and the start without configuration
  are not changed.
- Where `LoadConfig` returns FALSE after reading the root (no saved window placement), it does not show
  the window; the strips created early are then simply there when `WinMainBody` shows it.

## R4 - How the result is checked

- `probe/startup448_probe.ps1` (hidden desktop, registry backed up and restored with a hash check):
  cases A (reported start, 10 repetitions + saved tabs identical), B (command-line paths), C (one tab each),
  D (saved maximized), E (started maximized from a shortcut), F (started minimized, then restored),
  G (Dark), H (rounded style), I (saved path missing), J (tabs off, 10 repetitions), K (tabs toggled at run
  time), L (no configuration). The before run is the negative control: A, B, C, D, E, F, G, H, I must fail
  there, J and L pass.
- `saltests` for the seeding rule; `tools/check_encoding.py --strict`; Debug build.
- Not drivable on the hidden desktop (owed to a person): another display scaling; the maintainer's
  visual check on the Release build (SC-006); the portable edition is the same code path (the probe
  runs the installed-layout Debug build).

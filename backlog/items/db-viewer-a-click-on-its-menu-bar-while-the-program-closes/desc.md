---
title: DB Viewer: a click on its menu bar while the program closes crashes in CMenuBar
type: bug
status: in-progress
severity: 7
area: other-plugins
source: measure:513
who: agent
created: 2026-12-17
updated: 2026-12-23
verified: 2026-12-23 af9251cb8
effort: ?
feature: 540
related: []
depends-on: []
reason: -
---

# DB Viewer: a click on its menu bar while the program closes crashes in CMenuBar

## Problem

Database Viewer's window crashed the program five times on 2026-12-17 while feature 512's plug-in
probe ran: a left click on the viewer's menu bar (the core's `CMenuBar`, in the viewer's own thread)
entered `CMenuBar::EnterMenuInternal` and `CMenuBar::DrawItem` with an item index of `-572662307`
(`0xDDDDDDDD`, the debug heap's fill of freed memory) - an access violation reading
`0xFFFFFFFFFFFFFFFF`. At the same moment the main thread was closing the program
(`WM_USER_CLOSE_MAINWND`, `CPlugins::UnloadAll`, saving the ZIP plug-in's configuration). So the menu
bar's item data was already freed (or being torn down) while the viewer's thread still handled a
click on it. Whether a user can reach it (a click on a viewer's menu bar while the program closes or
unloads plug-ins) is not known; it looks like a race between the viewer thread and the shutdown.

## Evidence

- Crash reports in `%LOCALAPPDATA%/Tandem Commander/`: `TC0.6.1X64-20261217-094921.TXT`,
  `-130854`, `-131912`, `-140826`, `-141846` (Debug build of the 512 branch). Thread with the
  exception, in Database Viewer: `Plugin Thread (dbviewer/dbviewer.spl v. 1.24)` /
  `ViewerThreadBody::message-loop` / `CMenuBar::WindowProc(0x201, 0x1, 0xC0008)` /
  `CMenuBar::EnterMenuInternal(0, 0, 1)` / `CMenuBar::DrawItem(-572662307)`; main thread:
  `CMainWindow::WindowProc(0x8193, 0x0, 0x0)` / `WM_USER_CLOSE_MAINWND::1` / `::2` /
  `CPlugins::UnloadAll()` / `CPluginData::Unload` (zip) / `CPluginData::Save`.
- The probe: `specs/512-dark-program-wide/probe/dark512_plugins.ps1`, the core-style menu bars
  (PictView, DB Viewer, Renamer) opened by a posted `WM_LBUTTONDOWN` (0x0201) on the menu bar;
  command line `-t T512 ... tc512probe_pl`.
- `CMenuBar::DrawItem(int index)` in `src/menubar.cpp` (at `735511eb`).
- Found by feature 513 while reading the crash reports of the day (the other 32 were 513's own
  defect, fixed there).

## Expected

- Reproduce first (the 512 probe's DB Viewer menu rows, or a probe that clicks the viewer's menu bar
  and closes the main window at the same time) and find which object the menu bar reads after it is
  freed: the viewer's menu, the bar's item array, or the core's shared state during
  `CPlugins::UnloadAll`.
- Then the viewer's menu bar never reads freed data: a click while the program closes is ignored or
  the viewer is closed first - never a crash.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Notes

- Not verified whether a user can reach it with a real mouse (the probe posts the click; the close of
  the main window was the probe's end of a theme run). Severity 7 = a crash in an unusual scenario;
  lower it if it turns out unreachable.

## Log

- 2026-12-17 — created (source measure:513)
- 2026-12-23 — moved to Next position 3
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at af9251cb8: reproduced at af9251cb8: the viewer closed with its menu open crashes every time; PictView, Renamer and Find too (the shared CMenuBar)
- 2026-12-23 — run started, feature 540

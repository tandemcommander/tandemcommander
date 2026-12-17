---
title: File Comparator settings: the Colors page blocks a repaint in Dark
type: bug
status: in-progress
severity: 6
area: other-plugins
source: measure:511
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: 2026-12-17 b3ce291a
effort: M
feature: 513
related: []
depends-on: []
reason: -
---

# File Comparator settings: the Colors page blocks a repaint in Dark

## Problem

In the Dark theme, a synchronous repaint of File Comparator's settings sheet on its *Colors*
page (and on the page after it) does not return: `RedrawWindow(..., RDW_UPDATENOW |
RDW_ALLCHILDREN)` or `PrintWindow` issued by a probe from another process waited more than 15 s,
while the program still answered messages. Afterwards the program no longer served the probe:
the next command, Change Directory (862), opened no window. In the Default theme every page
repaints and is captured at once. It is not known yet whether a user sees anything: a paint that
never finishes, a busy loop, or nothing at all. The severity assumes the worst case, a settings page
that stops painting.

## Evidence

- It is not caused by feature 511. The old build (HEAD0 `c144d697`, before 511) does the same:
  `specs/511-dark-pictview-menus/probe/result_before2.txt`, rows
  `PV-SHEET-filecomp1` / `PV-SHEET-filecomp2` NOT DRIVEN, Dark only.
- The new build, same rows: `specs/511-dark-pictview-menus/probe/result_after5.txt` and
  `result_after7.txt`.
- Default captures all three pages: `result_sheetstry_rows.txt` (DEFAULT rows).
- How the probe reaches it:
  1. Plugins Manager (core command 815).
  2. Select File Comparator.
  3. Configure (2606).
  4. `PSM_SETCURSEL` 1.
  5. `RedrawWindow` of the sheet from the probe's thread, with a 15 s timeout
     (`Run-PluginSheets` in `specs/511-dark-pictview-menus/probe/pvdark511_probe.ps1`).
- The page is `CPropPageColors` (`src/plugins/filecomp/dialogs2.cpp`). It holds two
  `CPreviewWindow` previews (their own `WM_PAINT`, palette handling with `WM_QUERYNEWPALETTE` /
  `WM_PALETTECHANGED`) and the colour buttons. Its Dark-only paths:
  - `PaintDarkStaticEdge` (feature 427, `controls.cpp`);
  - the core's Dark subclasses of the sheet (`ThemeSubclassPropSheetFrame`, the tab strip of
    feature 511).

## Expected

- On a real desktop in Dark, the Colors page paints at once and stays responsive. First check
  whether the defect is visible to a user at all; if it is not, close the item as a probe artefact
  with the measurement.
- If it is real, find the message that never completes, for example with a native probe that
  sends `WM_PAINT` / `WM_PRINTCLIENT` to each child of the page, or by watching CPU and
  `GetUpdateRect` of each child. Then fix it, so that a synchronous repaint of the page returns
  in Dark as it does in Default.

## Log

- 2026-12-17 — created (source measure:511)
- 2026-12-17 — moved to Next position 2
- 2026-12-17 — related to the program-wide Dark item; runs right after it (maintainer 2026-12-17)
- 2026-12-17 — related item dark-theme-code-view-md-view-chrome-and-program-wide-review done in feature 512
- 2026-12-17 — verified at b3ce291a: still present at b3ce291a: a crash, not a hang - Dark page creation, early WM_NOTIFY falls into UpdateColors(-1), AV in ItemChanged (cdb stack)
- 2026-12-17 — run started, feature 513

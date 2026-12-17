---
title: Dark theme: Code View and MD View chrome, black submenu arrows, program-wide review
type: bug
status: in-progress
severity: 4
area: other-plugins
source: manual
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: 2026-12-17 a3e853aa
effort: L
feature: 512
related: [file-comparator-settings-the-colors-page-blocks-a-repaint-in, dark-theme-group-box-frames-are-nearly-invisible, dark-theme-pictview-zoom-dialog-combo-box-shows-a-white, dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do]
depends-on: []
reason: -
---

# Dark theme: Code View and MD View chrome, black submenu arrows, program-wide review

## Problem

The Dark theme still has defects across the program. The maintainer reported on 2026-12-17
(screenshots in `attachments/`):

1. **A bright line under the main menu bar of Code View and MD View** (*File / Edit / View /
   Help*) - the same defect feature 511 fixed in PictView.
2. **Submenu arrows are black / nearly invisible** in their menus (the triangles at the right of
   *Colour scheme*, *Encoding*, ...) on the dark menu background.
3. **The Dark look is not coherent across the program**, for example:
   - checked checkboxes are bright blue (the system accent colour) in the core's *Configuration*
     and other dialogs - they do not fit the dark concept;
   - text input boxes (edits, combo boxes) get an almost white border when focused - harsh on the
     eyes;
   - more to be found by a screenshot review of every window, dialog, menu and control state of
     the core and of the shipped plug-ins.

## Evidence

Reported by the maintainer, 2026-12-17, tree `b97edcc8` (after feature 511), Windows 11, Dark:

- `attachments/codeview_2.png` - Code View, *View* menu open: submenu arrows of *Colour scheme*
  and *Encoding* hard to see.
- `attachments/mdview_1.png` - Markdown Viewer window: the light line under the menu bar.
- Not measured in code yet. Code View and Git Client draw their own dark menus
  (`src/plugins/codeview/darkmenu.cpp`, `src/plugins/gitclient/gcdarkmenu.cpp`, noted in
  `specs/511-dark-pictview-menus/fix-log.md`); MD View's menu bar and chrome are its own window.
- Feature 511 (`specs/511-dark-pictview-menus/`, closing report) fixed the core's shared popup
  menu (disabled items, arrows, icons - `src/common/themes_menu.h`), PictView's rebar line, edges
  and background, the plug-in property sheets' frame and tab strip, etched separators, disabled
  radio labels and the hot key field; its probe `pvdark511_probe.ps1` captures menus and sheets
  across the program and is the natural starting point for the screenshot material.
- Read the `specs/FEATURE-HISTORY.md` entries of 511, 427, 418, 416, 044 / 049 first.

## Expected

In Dark the whole program looks consistent and comfortable: no light lines in any window's
chrome (Code View, MD View and every other plug-in window with a menu bar or rebar); submenu
arrows, check marks and disabled items readable in every menu, the core's and the plug-ins' own;
controls (checkboxes, radio buttons, edits, combo boxes, focus frames, group boxes) in one
coherent dark palette, one rule per control kind. The Default theme and the Classic icon set are
unchanged. Before / after screenshots taken by probes on the hidden desktop show each point;
the UI checkers of the maintainer's method confirm them.

## Decisions

- The run first analyses the problem and designs the SYSTEM it will follow, before any fix, and writes it down (fix-log). It is built on independent agents with separate roles: (a) agents that prepare the material - screenshots of every window, dialog, menu and control state of the core and the shipped plug-ins in Dark (Default as control); (b) independent UI reviewer agents that judge the screenshots for how the colours fit the dark concept and must describe and NAME each defect clearly (where, what, measured colour, why it is wrong); (c) one coordinating agent that consolidates the reviewers' findings and guards stability and consistency across the whole program (one palette, one rule per control kind); (d) further agents implement the fixes; (e) UI checker agents then review the result in several iterations - each gets the original screenshots, the original assessment report, the new screenshots and a new report on how each finding was addressed, and must verify it is done right or return it for another iteration - the maintainer wants a systematic, independently checked result (2026-12-17)
- Scope is program-wide, not only Code View and MD View: the Dark theme has problems across the program. The maintainer's examples: the white line under the main menu in Code View and MD View; black, invisible submenu arrows; bright blue checked checkboxes in the Configuration dialog; the nearly white focus border of text input boxes - the Dark look must be consistent everywhere (2026-12-17)
- The related Dark Inbox items from feature 511 are covered by the program-wide analysis: group box frames nearly invisible (dark-theme-group-box-frames-are-nearly-invisible), PictView Zoom combo box white focus frame (dark-theme-pictview-zoom-dialog-combo-box-shows-a-white), the dark sheet tab strip's DPI insets (dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do). The reviewers include them, the fix handles them where they fall under the program-wide rules, and the closing report says per item whether it is fixed - the maintainer will revise those items afterwards (2026-12-17)
- The File Comparator Colors-page repaint item (file-comparator-settings-the-colors-page-blocks-a-repaint-in) is related: the analysis takes it into account, and it runs right after this item (Next #2) - the maintainer (2026-12-17)
- Everything is tested in detail with before / after screenshots of the application, in several verification iterations until the UI checkers pass - the maintainer wants the result verified visually, not only by code (2026-12-17)

## Notes

Severity 4: readability and look across the program; no function lost. Follows feature 511
(PictView Dark, closed 2026-12-17). Related items from 511's run, to be covered by the
program-wide analysis (see *Decisions*): File Comparator's *Colors* page repaint in Dark (runs
right after this item, Next #2), group box frames nearly invisible, PictView Zoom combo box white
focus frame, the dark sheet tab strip's DPI insets. The maintainer asked on 2026-12-17 to put
this item at position 1 of *Next* right after 511 and to run it at once.

## Log

- 2026-12-17 — created (source manual)
- 2026-12-17 — added to Decisions
- 2026-12-17 — attached codeview_2.png (19.4 KB)
- 2026-12-17 — attached mdview_1.png (230.5 KB)
- 2026-12-17 — moved to Next position 1
- 2026-12-17 — verified at a3e853aa: present at a3e853aa: codeview/mdview darkmenu.cpp draw no submenu arrow and paint no menu-bar line; checkboxes keep DarkMode_Explorer accent; code same as the maintainer screenshots (b97edcc8)
- 2026-12-17 — run started, feature 512

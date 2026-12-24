---
title: Help buttons and commands lead nowhere: the program ships no manual
type: improvement
status: in-progress
severity: 4
area: panels-ui
source: manual
who: agent
created: 2026-12-23
updated: 2026-12-24
verified: 2026-12-24 13c1d0fb1
effort: L
feature: 548
related: [plug-in-property-sheets-show-cancel-and-help-in-the-system]
depends-on: []
reason: -
---

# Help buttons and commands lead nowhere: the program ships no manual

## Problem

Many dialogs of the program (Rename on F2, Copy on F5, Change Directory and many more) and of the plug-ins show a *Help* button. The product ships no
manual, so every such button is useless: it ends in an error or does nothing. The same holds for the other ways to the manual (F1 and Shift+F1, toolbar
buttons, menu items, links).

## Evidence

- No help file is in the Release tree or in `setup/tandemcommander.iss`; feature 019 already took the Help commands out of the menus and the default toolbar.
- Push buttons with `IDHELP` at c72f1da87: 50 lines in `src/lang/lang.rc`, 57 in 14 plug-ins (ftp 26, zip 7, pictview 5, dbviewer 4, checkver 3, undelete 3,
  7zip 2, one each in automation, checksum, demoplug, filecomp, nethood, regedt, renamer). Other forms are not in this count.
- Property sheets ask for the button by `PSH_HASHELP` / `PSP_HASHELP` (e.g. `src/dialogs4.cpp`, `src/plugins/filecomp/dialogs4.cpp`, `src/plugins/ftp/dialogs1.cpp`).
- Other ways to the manual: `OpenHtmlHelp` / `HtmlHelp`, `WM_HELP`, `CM_HELP*`, the help mode of the menu bar (`src/menu2.cpp`, `src/menubar.cpp`), the
  buttons `TBBE_HELP_CONTENTS` / `TBBE_HELP_CONTEXT` still offered for the toolbar (`src/toolbar4.cpp`).
- The earlier decision item `help-contents-fails-no-manual-shipped` (specs/080 REMAINING-WORK): *Help > Contents* ends in a *Help Error* box.
- Counted in the code; what each button does today is not measured on the running program.

## Expected

- The whole code of the program is gone through, the core and all plug-ins, and every place that opens the manual is listed once in the feature's folder: buttons in
  dialogs and message boxes, property sheets, menus, toolbars (also what can be added to them), links, F1 and Shift+F1.
- None of these buttons and commands is shown any more, and F1 / Shift+F1 end in no error box. The remaining buttons of a dialog are placed evenly again,
  with no gap; tab order, default button, Esc, access keys, both themes, scaling and every shipped language stay right.
- What does not open the manual stays: *About*, the check for a new version, and any help a dialog shows by itself from texts of the program.
- The plug-in interface stays append-only: an older plug-in that asks for help keeps loading and working.
- A check that runs with the build refuses a new Help button or a new call that opens the manual, so that they do not come back.
- The dialogs are compared before and after by their content (only the Help button is gone), in the core and in every shipped plug-in.

## Decisions

- Buttons and other places that lead to the manual are not shown any more, in the whole program with its plug-ins; the agents go through all the code to find them - the program has no manual, so they are useless and do not work (2026-12-23)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-23)

## Log

- 2026-12-23 — created (source manual)
- 2026-12-23 — added to Decisions
- 2026-12-23 — moved to Next position 4
- 2026-12-24 — related item change-directory-hides-the-plug-in-option-where-it-does done in feature 547
- 2026-12-24 — verified at 13c1d0fb1: probe on the build of 13c1d0fb1: 36 rows fail; every Help button opens the box Help Error, commands 2210-2213 too
- 2026-12-24 — run started, feature 548

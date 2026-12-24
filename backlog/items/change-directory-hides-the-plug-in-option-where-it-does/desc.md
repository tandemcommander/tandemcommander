---
title: Change Directory: hide "Send path directly to plugin" where it does nothing
type: improvement
status: in-progress
severity: 2
area: panels-ui
source: manual
who: agent
created: 2026-12-23
updated: 2026-12-24
verified: 2026-12-24 0523049f5
effort: S
feature: 547
related: []
depends-on: []
reason: -
---

# Change Directory: hide "Send path directly to plugin" where it does nothing

## Problem

The dialog *Change Directory* (Shift+F7) always shows the check box *Send path directly to plugin*, but on a disk and in an archive it is
always disabled. A user who does not open a plug-in's file system never sees it enabled and cannot tell what it is for or when it would work.

## Evidence

- `src/fileswn3.cpp`, `CFilesWindow::ChangeDir`: the dialog gets a pointer for the option only when the active panel `Is(ptPluginFS)`, otherwise `NULL`.
- `src/dialogs3.cpp`, `CChangeDirDlg::DialogProc`, `WM_INITDIALOG`: with `NULL` the check box `IDC_SENDDIRECTTOPLG` is disabled, not hidden.
- `src/lang/lang.rc`, `IDD_CHANGEDIR`: the check box has a row of its own between the path field and the buttons.
- Read in the code at c72f1da87; reported by the maintainer from the program (always disabled). Not measured: that it is enabled in a plug-in's panel.

## Expected

- On a disk and in an archive the check box is not shown, and its row leaves no empty gap: the buttons move up and the dialog is lower.
- In a panel with a plug-in's file system (FTP, SFTP, registry, portable devices, Undelete, Folders) it is shown and works as today. This is measured on the
  running program first; if it is disabled there too, that is a defect and is fixed here.
- The tab order, the access keys, both themes and every shipped language stay right, at 100 % and at a higher scaling; the text of the check box is not cut.

## Decisions

- The check box is hidden where it does nothing and appears only for a plug-in's file system, instead of being disabled - the maintainer always saw it disabled (2026-12-23)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-23)

## Log

- 2026-12-23 — created (source manual)
- 2026-12-23 — added to Decisions
- 2026-12-23 — moved to Next position 3
- 2026-12-24 — verified at 0523049f5: probe on the hidden desktop, build of 0523049f5: the box is visible and disabled on a disk and in an archive, enabled and working in Registry Editor and Folders panels, 9 languages, both themes
- 2026-12-24 — run started, feature 547

---
title: Open Git Client forms and File Comparator colours keep the old look
type: bug
status: new
severity: 3
area: git-client
source: review:552
who: agent
created: 2026-12-26
updated: 2026-12-26
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Open Git Client forms and File Comparator colours keep the old look

## Problem

When the theme is switched while a form of the Git Client is open (Clone, for example), its title bar follows but its content keeps the look of the old theme and is partly unreadable: from Default to Dark the check box labels are black on dark and the buttons white; from Dark to Default the labels are white on light grey and the fields stay dark. The *Colors* page of the File Comparator options, open during a switch, keeps the previews and colour buttons of the old theme. Closing and opening the window again helps.

## Evidence

Measured by the second review of feature 552 at 11f60046c (`specs/552-dark-small-window-titles/fix-log.md`, *Review*, round 2, S1 and S3). The content of the Git form looks the same in 0.7.0, so it is no regression.

- `src/plugins/gitclient/gcform.cpp`, `CGcForm::DlgProc` does not answer the registered message `TandemCommanderThemeSwitched`; the Find dialog of the Code Viewer (`src/plugins/codeview/viewer.cpp`, `FindDlgProc`) shows the few lines needed.
- `src/plugins/filecomp/dialogs2.cpp`, `CPropPageColors`: `UpdateColors` runs on WM_SYSCOLORCHANGE only.
- To reproduce: Ctrl+Shift+G, Clone, then switch the theme in the main window.

## Expected

Both windows look after a switch, in both directions, like windows opened in that theme; no typed text or chosen colour is lost. The probe compares the pictures of "switched to" and "opened in", not only the title bar.

## Log

- 2026-12-26 — created (source review:552)

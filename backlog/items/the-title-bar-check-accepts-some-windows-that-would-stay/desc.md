---
title: The title bar check accepts some windows that would stay light
type: improvement
status: new
severity: 2
area: tooling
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

# The title bar check accepts some windows that would stay light

## Problem

`tools/check_dark_titles.py` (feature 552) refuses a new window whose title bar would stay light in Dark, but a few ways to write such a window pass. None of them is in the tree today; a future one would not be noticed by the build.

## Evidence

Second review of feature 552 at 11f60046c (`specs/552-dark-small-window-titles/fix-log.md`, *Review*, round 2, S2 and N1-N3), tried on copies of the sources:

- a dialog procedure that themes only in the branch of the switch message is accepted; removing the call of WM_INITDIALOG from Find and Go to of the Code Viewer and Find of the Markdown Viewer gives no finding;
- the theming helpers (`ZIPThemeDlgMsg` in `src/plugins/zip/dialogs.cpp`, the one of `src/plugins/sftp/dialogs.cpp`) are trusted by name, an empty body is not found;
- `WS_POPUP | style` and `cond ? WS_CHILD : WS_OVERLAPPEDWINDOW` count as "no title bar"; a theme call after `ShowWindow` is accepted; a core class derived straight from `CDialog` of winlib is not seen;
- `tools/test_check_dark_titles.py` is not run by `build.cmd`;
- the probe `titles552.ps1` judges the title flag only, not the content of a dialog after a switch.

## Expected

Each of these cases gives a finding, with a test for each; the tree stays at TOTAL 0; the test of the check runs in the build or with the other tool tests.

## Log

- 2026-12-26 — created (source review:552)

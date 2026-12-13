---
title: DBViewer CSV options: an Other separator refused after part of the settings was written
type: bug
status: open
severity: 3
area: other-plugins
source: review:465
who: agent
created: 2026-12-12
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# DBViewer CSV options: an Other separator refused after part of the settings was written

## Problem

The CSV options dialog refuses a too-long *Other* separator in `Transfer`, after the separator choice (`ValueSeparator`) and the text qualifier were already written to the live configuration. Feature 465 added the refusal (a separator of more than one code-page byte - under the UTF-8 code page any non-ASCII letter, e.g. `§`); before, the first byte of the letter was kept. After OK is refused and the dialog cancelled, *Other* stays selected with the old separator character, also in the default CSV settings (*Set as default* runs the same transfer).

## Evidence

At 3f1879b4: `src/plugins/dbviewer/dialogs.cpp:245` `CCSVOptionsDialog::MyTransfer` - the refusal (`SalGetWindowTextCp(sepEdit, buff, 2, &whole)`, `IDS_TEXTTOOLONG`, `ti.ErrorOn(IDE_CSV_OTHER)`) comes after `ValueSeparator` and `TextQualifier` are set; called on the real configuration from `:308` (`CfgCSV`, from `dbviewer.cpp:1577`) and `:335` (*Set as default*, `DefaultCfgCSV`). winliblt `CDialog::TransferData` traces "should be detected in Validate()". Independent review 3 of feature 465 (`specs/465-window-text-reads/fix-log.md`, *Review*). Reproduction (UTF-8 code page): CSV options > *Other* = `§` > OK (refused) > Cancel > Cancel; open CSV options again - *Other* is selected with the old character.

## Expected

The separator is refused in a `Validate` (`SalWindowTextFitsCp(sepEdit, 2)` when *Other* is checked) and before *Set as default* calls `MyTransfer`, so nothing is written; Cancel leaves the settings as they were.

## Log

- 2026-12-12 — created (source review:465)
- 2026-12-13 — moved to Next

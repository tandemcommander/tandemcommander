---
title: FTP parsing rules: the error is selected at a byte position, shifted by non-ASCII letters
type: bug
status: open
severity: 2
area: ftp
source: review:465
who: agent
created: 2026-12-12
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [mask-syntax-error-selects-the-wrong-characters-in-a-non]
depends-on: []
reason: -
---

# FTP parsing rules: the error is selected at a byte position, shifted by non-ASCII letters

## Problem

When the parsing rules of a server type do not compile (FTP configuration > Server Types > Edit, *Test* or OK), the rules edit selects the error at a UTF-8 byte offset, but `EM_SETSEL` counts UTF-16 units: letters before the error that take several bytes (month names in the rules, for example) shift the selection to the right. Feature 465 made the *Test* button read the rules as UTF-8 (as the dialog's `Transfer` already did), so under ACP 1250 the *Test* selection, exact before, is now shifted like the OK one.

## Evidence

At 3f1879b4: `src/plugins/ftp/dialogs3.cpp:708` (`Validate`, older) and `:1655` (*Test*, since 465) - `SendDlgItemMessage(HWindow, IDE_PARSINGRULES, EM_SETSEL, (WPARAM)errorPos, ...)` with `errorPos` from `CompileParsingRules` on UTF-8 text; also `:672` (`IDE_AUTODETECTCOND`, not checked). Independent review 3 of feature 465 (`specs/465-window-text-reads/fix-log.md`, *Review*). The core's info line got the same conversion in 465 (`src/dialogs5.cpp` `CCfgPageAppearance::Validate`, probe row `info-sel`).

## Expected

The selection lands on the error: the byte position is converted to UTF-16 units (`MultiByteToWideChar(CP_UTF8, 0, rules, errorPos, NULL, 0)`) before `EM_SETSEL`, at every site.

## Notes

The same class as the parked `mask-syntax-error-selects-the-wrong-characters-in-a-non` (core masks); could be done together.

## Log

- 2026-12-12 — created (source review:465)
- 2026-12-13 — moved to Next

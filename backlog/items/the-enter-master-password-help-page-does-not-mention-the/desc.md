---
title: The Enter Master Password help page does not mention the weak-password warning
type: improvement
status: open
severity: 2
area: help-docs
source: review:467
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

# The Enter Master Password help page does not mention the weak-password warning

## Problem

Feature 467 added a warning to the Enter Master Password dialog: once per run, when an entered
Master Password contains a letter the system code page cannot keep, the program says the password is
weaker than it looks and points to Configuration > Security. The manual page of that dialog says
nothing about it; only the page of the Change Master Password dialog mentions it.

## Evidence

Review 2 of feature 467 (NOTE 1, `specs/467-master-password-letters/fix-log.md`, section *Review*):
`help/src/hh/salamand/dlgboxes_masterpwd_enter.htm` has no word about the warning;
`help/src/hh/salamand/dlgboxes_masterpwd_change.htm` (paragraph under *Enter new password*) does.
The warning: `CEnterMasterPassword::Validate` in `src/pwdmngr.cpp` (`IDS_MASTERPASSWORD_WEAKOLD`).

## Expected

The Enter Master Password page says, in one or two sentences, that the program warns once when the
entered password has a letter the system code page cannot keep, and that choosing a new password in
Configuration > Security removes the weakness.

## Notes

Other notes of the same review, accepted in feature 467 and recorded here so they are not lost
(no separate items, all severity 1-2):
- the "once per run" part of the warning is not probed (every probe row opens the dialog once);
- typing `Heslo-ā1` for a stored `Heslo-a1` is accepted (best fit, as before 467) and then warns
  that a letter cannot be kept - the advice is right, the wording slightly off;
- the Change and Remove dialogs do not warn when the old weak password is typed as the current one
  (the user is changing or removing it anyway);
- when the FTP plug-in asks for the Master Password while the program closes, the warning comes at
  exit, so its advice cannot be followed in that session; it is shown again in the next run.

## Log

- 2026-12-12 — created (source review:467)
- 2026-12-13 — moved to Next

---
title: Dead sign-in dialog and strings left after the old network reconnect code was removed
type: tech-debt
status: new
severity: 1
area: translations
source: review:519
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Dead sign-in dialog and strings left after the old network reconnect code was removed

## Problem

Feature 519 removed the old network reconnect code (`RestoreNetworkConnection`, whose own sign-in
dialog served only Windows XP / Vista and mapped drives, both unreachable on Windows 11). What only it
used is left behind: the password dialog class, its dialog resource and two UI strings that every
language file still carries and translators still see. Nothing is broken; it is dead code and dead
text.

## Evidence

- `src/dialogs.h` `class CEnterPasswdDialog`, `src/dialogs3.cpp` its methods - no caller in the tree
  since 519 (Grep `CEnterPasswdDialog`).
- `src/lang/texts.rc2` `IDS_RECONNET_TITLE` "Connect to %s", `IDS_RECONNET_TEXT` "Incorrect password
  or unknown username for: %s" - no user since 519; the dialog's template in `src/lang/lang.rc`.
- Noted by review 2 of feature 519 (NOTE).

## Expected

The class, its dialog template and the two strings are removed, with the two-stage `.slt` refresh of
the translations in the same change (CLAUDE.md, 084 / 517); the build of all enabled languages
succeeds.

## Log

- 2026-12-21 — created (source review:519)

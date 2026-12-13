---
title: First start shows a blocking language dialog for unsupported UI languages
type: bug
status: in-progress
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: 2026-12-13 2e6ac3b6
effort: S
feature: 472
related: []
depends-on: []
reason: -
---

# First start shows a blocking language dialog for unsupported UI languages

## Problem

A user whose Windows UI language has no shipped language module (Polish, Italian, Swedish, Japanese, Russian, Ukrainian and others) gets a modal language selector before the main window; Cancel exits the program. On mandatory or non-persistent VDI profiles this happens at every logon, and an administrator cannot preset the language because it is read before `config.reg` is imported.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §10.

`src/salamdr1.cpp:4265-4293` (early read), `:4299-4353` (selector, Cancel exits at :4339-4340), `src/dialogs2.cpp:1011-1057`; `config.reg` import at `:4493`.

## Expected

Without a match the program starts in English silently (the language stays changeable in the menu); a machine default language (policy or HKLM preference) is read before the user's locale; a probe with an unsupported locale through a seam.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next position 2
- 2026-12-13 — verified at 2e6ac3b6: reproduced at 2e6ac3b6: portable Debug copy without czech.slg on cs-CZ - fresh start shows the language selector, Exit ends the program (hidden-desktop probe)
- 2026-12-13 — run started, feature 472

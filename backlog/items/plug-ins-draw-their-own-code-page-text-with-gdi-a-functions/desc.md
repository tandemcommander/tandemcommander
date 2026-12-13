---
title: Plug-ins draw their own code-page text with GDI A functions after the UTF-8 setting is switched
type: bug
status: open
severity: 2
area: other-plugins
source: measure:464
who: agent
created: 2026-12-11
updated: 2026-12-13
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# Plug-ins draw their own code-page text with GDI A functions after the UTF-8 setting is switched

## Problem

GDI's code-page functions (`DrawTextA`, `TextOutA`, `ExtTextOutA`, `GetTextExtentPoint32A`) decode the bytes with a code page of their own, not with the process ANSI code page that produced them: in a program started after Windows' UTF-8 setting was switched but before Windows was restarted they decode with 1252, so Czech letters outside 1252 show wrong (`Poíkazy` for `Příkazy`). Feature 464 moved the core's drawing to wide functions; plug-ins that draw their own code-page text with the A functions still show wrong letters in that state (only until the restart Windows asks for).

## Evidence

Feature 464 (`specs/464-shell-menu-utf8-labels/fix-log.md`, *Implementation*, list *Not changed*; classification `evidence/gdi-sites.md`): explicit `...A` drawing calls in plug-ins - DBViewer, File Comparator and others found by `grep -rnE "(DrawText|TextOut|ExtTextOut|GetTextExtentPoint32)A?\(" src/plugins`. The core's CodeView / MDView dark menus were fixed in 464.

## Expected

Plug-ins' own UI text is drawn with the wide GDI functions (decoded with CP_ACP, or kept UTF-16), so the switched-not-restarted state shows the same letters as before the switch. Low priority: the state ends with the restart Windows requests.

## Log

- 2026-12-11 — created (source measure:464)
- 2026-12-11 — related item polozky-v-kontextove-nabidce-jsou-orezane done in feature 464
- 2026-12-13 — moved to Next

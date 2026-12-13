---
title: Under a code page that cannot write the UI language, LoadStr texts lose their letters
type: bug
status: open
severity: 3
area: encoding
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

# Under a code page that cannot write the UI language, LoadStr texts lose their letters

## Problem

`LoadStr` returns the language module's text in the process ANSI code page (`LoadStringA`). When that code page cannot write the language - the Czech module on a Windows with ANSI code page 1252, for example - Windows replaces the letters by best fit: `Změnit` shows as `Zmenit`, `Přejít` as `Prejit`. Texts stay readable but lose their diacritics wherever a `LoadStr` text reaches the screen (status lines, messages assembled with `sprintf`, list texts, ...).

## Evidence

Measured in feature 464 in Windows Sandbox with ACP 1252 after a restart (`specs/464-shell-menu-utf8-labels/probe/sbx464.ps1`, state L), both 0.5.0 and the 464 build: the main-menu popups showed `Zmenit jednotku`, `Prejit`, `Seradit podle`. Feature 464 moved the menus to `LoadStrU8` (the menu-template loader in `src/menu2.cpp` and every `mii.String = LoadStr(` of the core), so menus are whole now; the remaining `LoadStr` sinks are not. Dialog templates are not affected (their resources are UTF-16).

## Expected

A Czech (or any) language module shows its letters on a Windows whose ANSI code page cannot write them: the UTF-8 sinks take `LoadStrU8`, the wide ones `LoadStrW` (CLAUDE.md *Text and names*), sink by sink. A probe in the sandbox's 1252 state compares the main window, the dialogs and the messages against the 1250 state.

## Log

- 2026-12-11 — created (source measure:464)
- 2026-12-11 — related item polozky-v-kontextove-nabidce-jsou-orezane done in feature 464
- 2026-12-13 — moved to Next

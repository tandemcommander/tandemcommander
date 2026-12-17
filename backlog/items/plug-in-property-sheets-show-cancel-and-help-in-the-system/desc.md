---
title: Plug-in property sheets show Cancel and Help in the system language
type: bug
status: new
severity: 1
area: translations
source: review:511
who: agent
created: 2026-12-17
updated: 2026-12-18
verified: 2026-12-18 38734c3b
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Plug-in property sheets show Cancel and Help in the system language

## Problem

The Cancel and Help buttons of plug-in property sheets such as the PictView configuration are labelled in the language of Windows, not in the language chosen in the program.

## Evidence

`specs/511-dark-pictview-menus/probe/captures_after/dlg_settings0_DARK.png` (feature 511, at
`7661b3d2`): the PictView Configuration sheet (winliblt `CPropertyDialog`, a comctl property sheet)
shows "OK", "Zrušit", "Nápověda" on a Czech Windows while the program runs in English - comctl32
labels the standard sheet buttons from its own resources in the system UI language. Reported by a
verification agent of 511 (pre-existing, outside its scope).

## Expected

The sheet buttons follow the program language.

## Log

- 2026-12-17 — created (source review:511)
- 2026-12-18 — verified at 38734c3b: still true at 38734c3b: 512 / 513 changed neither winliblt nor src/plugins/shared; the comctl sheet labels its standard buttons from its own resources

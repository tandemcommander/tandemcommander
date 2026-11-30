---
title: Portable devices file operations
type: bug
status: in-progress
severity: 5
area: panels-ui
source: github#36
who: agent
created: 2026-11-30
updated: 2026-11-30
verified: 2026-11-30 2e06e1a5
effort: -
feature: 433
related: []
depends-on: []
reason: -
---

# Portable devices file operations

## Problem

> A ještě drobnost - u Portable devices - když připojím Android telefon (S25) a povolim přenost souboru, tak nejde žádná operace - ani kopírovat, mazat - ani jedním směrem. Když dam kopírovat z W11 složky, tak se zobrazi:

## Evidence

GitHub issue #36: https://github.com/tandemcommander/tandemcommander/issues/36 - original text in `issue.md`.

## Expected

(to be written)

## Log

- 2026-11-30 — created (source github#36)
- 2026-11-30 — moved to Next position 1
- 2026-11-30 — verified at 2e06e1a5: still present: CWpdFS::SUPPORTED_SERVICES = 0 (wpdfs.h) - no copy/move/delete/mkdir service; the core leaves the F5 target empty and refuses
- 2026-11-30 — run started, feature 433

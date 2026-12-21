---
title: Regression suite: Ctrl+C in the tree view and an end-to-end control of the needless exact-path check
type: tech-debt
status: new
severity: 2
area: tooling
source: review:523
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Regression suite: Ctrl+C in the tree view and an end-to-end control of the needless exact-path check

## Problem

Two checks of feature 523 rest on unit tests and reading only. The tree view's Ctrl+C of an item below a folder `twin.` (fixed in review 3 of 523: the relative name is checked component by component) is not driven by the regression suite, which selects only in the flat panel. And the suite's new `NEEDLESS` check (a clipboard path given as `\\?\` without need, which Explorer cannot parse) was never shown to fail on a build that over-flags.

## Evidence

- Review 4 of feature 523, NOTE 2 and NOTE 3 (specs/523-regression-suite/fix-log.md, section Review, round 4).
- `ClipboardSelectionNeedsExactPaths` in src/shellsup.cpp calls `SalRelPathWin32Alters` (src/common/salexactpath.h); saltests `TestExactPath523` checks the function, not the call site in the tree view (feature 454).
- tools/regression/suite.ps1, the browse rows: `INEXACT` and `NEEDLESS` checks; the reviewer checked the rule offline on made-up clipboard lists (`\\?\C:\T\p\COM0` -> NEEDLESS).

## Expected

A suite row opens a panel in the tree view on a folder with `twin.\x.txt` beside `twin\x.txt`, expands `twin.`, selects `x.txt`, copies it to the clipboard and checks that the path names `twin.` (exact form). A negative control (a build that flags `COM0`, e.g. 523's round-2 commit fa869eca6) makes `browse_p` fail with `NEEDLESS`, recorded in the suite's README or a probe summary.

## Log

- 2026-12-22 — created (source review:523)

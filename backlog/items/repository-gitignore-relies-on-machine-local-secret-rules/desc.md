---
title: Repository .gitignore relies on machine-local rules for secret files
type: tech-debt
status: open
severity: 2
area: tooling
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Repository .gitignore relies on machine-local rules for secret files

## Problem

`.gitignore` has no patterns for `.env*`, `*.pfx`, `*.pem`, `*.key`, `.claude/settings.local.json` or
`.claude/worktrees/`; today they are ignored only by the maintainer's global ignore and
`.git/info/exclude`, so another clone or worktree would offer them for commit.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-048 (part 3)

Verified at 1c165131: `.gitignore:1-50`; `git check-ignore -v`.

## Expected

The patterns are in the committed `.gitignore`.

## Notes

Hygiene.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

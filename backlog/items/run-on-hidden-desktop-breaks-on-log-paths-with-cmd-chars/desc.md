---
title: run_on_hidden_desktop.ps1 breaks on log paths with cmd metacharacters
type: tech-debt
status: open
severity: 1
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

# run_on_hidden_desktop.ps1 breaks on log paths with cmd metacharacters

## Problem

The log path is concatenated into a `cmd /c` command line with a redirection, so a path with `"`,
`&` or `%` breaks it; the help example on line 29 holds a literal CR, NUL and tabs where
backslashes were meant (trap 123).

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-048 (part 2)

Read at 1c165131: `tools/run_on_hidden_desktop.ps1:29`, `:76`. Not an injection: the same caller
supplies the command line by design; `CreateDesktopW` with a default descriptor creates the desktop
in the user's own window station.

## Expected

Standard output and errors through STARTUPINFO handles or a validated path; the example fixed.

## Notes

Tidiness.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

---
title: Retire never-built legacy utilities, dead vendored trees and stray root files
type: tech-debt
status: open
severity: 1
area: build-release
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: [shell-extension-runtime-self-registration]
depends-on: []
reason: -
---

# Retire never-built legacy utilities, dead vendored trees and stray root files

## Problem

salopen, sfx7zip and `setup/remove` are in `salamand.sln` but build only in "Utils (Release)",
which no script runs; they carry the stack and global overflows and the `/GS-` the analyses report.
`src/common/dep/fmt` has no user; `probe.obj` (feature 004) and `True` (2026-12-10) are tracked in
the repository root by mistake. The core still offers "use salopen.exe" (`UseSalOpen`) for a file
that never ships.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-015, TC-SEC-024 (remove and sfx7zip), TC-SEC-061, TC-SEC-022 (salopen,
sfx7zip, selfextr); [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-20 (salopen)

Verified at 1c165131: `src/vcxproj/salamand.sln` (Release|x64 without Build.0 for these projects);
`salopen.cpp:198-202`, `:757`; `src/shellsup.cpp:2878-2891`; `src/dialogs4.cpp:923`;
`git ls-files probe.obj True`. `selfextr` is not in the solution at all. The automation plug-in is
`off` and needs nothing while it stays off. tserver and translator stay (the Debug trace and the
language build).

## Expected

The projects and dead trees are removed (the user-visible `UseSalOpen` option with them, strings
via the translation refresh); scanners no longer see the dead code.

## Notes

Severity 1: nothing of it is shipped. Check the scan exclusions in `architecture/12-project-reference.md` when removing.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

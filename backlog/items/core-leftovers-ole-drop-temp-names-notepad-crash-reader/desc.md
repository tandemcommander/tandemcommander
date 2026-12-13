---
title: Core leftovers: OLE drop formats, temp names, notepad switch, crash reader
type: tech-debt
status: open
severity: 2
area: privacy-security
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

# Core leftovers: OLE drop formats, temp names, notepad switch, crash reader

## Problem

Several small defects with no privilege gain: `IsFakeDataObject` reads an int and a string from a
dropped HGLOBAL without `GlobalSize` or a terminator check; `MyRTCErrorFunc` allocates bytes for
ints (Debug only); the legacy `-run_notepad` switch starts a bare `notepad.exe` (program folder and
current directory first) with inherited handles; `SalGetTempFileName` falls back to System32 and
lets its counter grow past 4 hex digits; the crash report's `GetModuleVersion` reads up to 12 bytes
past a short version resource.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-14; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-054 (points 1, 2, 3 and 5)

Verified at 1c165131 by reading: `src/salshlib.cpp:126-205` `IsFakeDataObject` (callers
`src/shellib.cpp:763`, `:1175`); `src/salamdr1.cpp:3527`; `src/salamdr1.cpp:3619-3638`, `:4011`;
`src/salamdr3.cpp:262-266`, `:296`; `src/bugreprt.cpp:117-140`. Point 4 of TC-SEC-054 (CR/LF in
`SalBatchValueRefused`): no reachable source found - add it only if a value source that can carry
CR/LF is found.

## Expected

The drop formats are checked against `GlobalSize` and refused (never cut) when not terminated;
`_alloca(numErrors * sizeof(int))`; `-run_notepad` removed (no installer passes it) or using the full
System32 path without inherited handles; a missing TEMP refused instead of System32 and the counter
kept inside its 4 digits; `GetModuleVersion` checks the resource size against the header and
`VS_FIXEDFILEINFO`.

## Notes

Severity 2: each one is same-session and same-IL (UIPI blocks drag-and-drop from a lower level),
Debug-only, legacy-switch-only or crash-path-only.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

---
title: Remove the program's runtime self-registration of the Explorer shell extension
type: tech-debt
status: open
severity: 3
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Remove the program's runtime self-registration of the Explorer shell extension

## Problem

At every start the program registers `utils/salext*.dll` as an Explorer copy hook (HKCR or the user's Classes key, plus HKLM Approved) when the file exists, and nothing unregisters it. The DLL is not shipped, so it is dormant, but managed environments do not accept runtime COM registration from a user process.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §3, §10.

`src/salamdr1.cpp:4668-4699`; `src/shexreg.c:451-593`; not built in Release|x64 (`src/vcxproj/salamand.sln:871-878`).

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-012 (point 3), TC-SEC-022, TC-SEC-037

Verified at 1c165131 (2026-12-13): `SECRegisterToRegistry` (`src/shexreg.c:474-480`) reads the DLL
path from `HKCR\CLSID\...\InProcServer32` (merged with `HKCU\Software\Classes`) and loads it with
`LoadLibrary` through `CheckVersionOfDLL` - another reason to compile it out. While the extension is
absent, the copy-hook IPC objects and the paste listener should not exist either (the IPC item
`session-ipc-objects-trust-any-writer-process-list-copy-hook`). The salext projects are built with
`/GS-` (`shellext_base.props:20`) but only in "Utils (Release)" - not shipped.

## Expected

The runtime registration is compiled out of normal builds (or removed); if the extension ever ships, the installers register and unregister it per machine.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-012, TC-SEC-022, TC-SEC-037)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-15 — related item session-ipc-objects-trust-any-writer-process-list-copy-hook done in feature 495

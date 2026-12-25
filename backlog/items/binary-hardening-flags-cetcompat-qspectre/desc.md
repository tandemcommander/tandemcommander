---
title: Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG
type: tech-debt
status: rejected
severity: 4
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into dll-search-order-hardening to save runs - one run does the work of all its parts; maintainer 2026-12-25
---

# Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG

## Problem

None of the 27 code binaries is marked `/CETCOMPAT`, `/Qspectre` is not used, and `fcremote.exe` has neither Control Flow Guard nor buffer security checks. BinSkim and similar scanners report each.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 6.

dumpbin of the 0.6.0 Release tree (read-only check during the analysis); `src/Directory.Build.targets:64-78`; `fcremote_base.props:13,21`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-20; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-022, TC-SEC-044

Measured 2026-12-13 with dumpbin on the local 0.6.0 Release tree (built 2026-12-12):
1. `utils/sqlite.dll` ships with `/GS-` (`sqlite_base.props:18`) - turn it on, or retire the DLL
   (see `update-vendored-zlib-sqlite-libssh2`).
2. CETCOMPAT is 0 on all 27 own binaries (the Microsoft runtime DLLs have it). `fcremote.exe` has no
   load config at all (no CRT, `fcremote_base.props:13,21,29`), so `/GS` and CFG there need the CRT
   or `/guard:cf` with a load config.
3. The 9 `plugins/7zip/lang/*.slg` lack DYNAMIC_BASE (the other `.slg` have it; resource-only,
   `NoEntryPoint`), so the planned check should cover `.slg` too.
4. Optional: `/ZH:SHA_256`; decide on `/sdl` for the core and the parser plug-ins (tcgitaskpass
   already has it plus `/DEPENDENTLOADFLAG:0x800`). The central place is
   `src/Directory.Build.targets:71-78` (167).
Utils-only projects (salopen, salext, sfx7zip, remove) are not shipped; exclude them from the check
(their removal is `retire-never-built-legacy-utilities-and-dead-vendored-trees`).

## Expected

Release builds link with `/CETCOMPAT` and compile with `/Qspectre`; `fcremote.exe` has `/GS` and CFG; a build check (dumpbin or BinSkim) fails when a shipped binary lacks ASLR, high-entropy ASLR, NX, CFG or CET.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-20, TC-SEC-022, TC-SEC-044)
- 2026-12-13 — moved to Next
- 2026-12-25 — moved to Rejected: merged into dll-search-order-hardening to save runs - one run does the work of all its parts; maintainer 2026-12-25

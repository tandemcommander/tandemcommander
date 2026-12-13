---
title: Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG
type: tech-debt
status: new
severity: 4
area: enterprise
source: manual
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

# Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG

## Problem

None of the 27 code binaries is marked `/CETCOMPAT`, `/Qspectre` is not used, and `fcremote.exe` has neither Control Flow Guard nor buffer security checks. BinSkim and similar scanners report each.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 6.

dumpbin of the 0.6.0 Release tree (read-only check during the analysis); `src/Directory.Build.targets:64-78`; `fcremote_base.props:13,21`.

## Expected

Release builds link with `/CETCOMPAT` and compile with `/Qspectre`; `fcremote.exe` has `/GS` and CFG; a build check (dumpbin or BinSkim) fails when a shipped binary lacks ASLR, high-entropy ASLR, NX, CFG or CET.

## Log

- 2026-12-13 — created (source manual)

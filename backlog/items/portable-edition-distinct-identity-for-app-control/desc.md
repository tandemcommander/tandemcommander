---
title: Portable edition: a distinct identity so App Control rules can tell it apart
type: improvement
status: open
severity: 3
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [portable-session-folder-in-a-shared-temp-can-be-pre-created]
depends-on: []
reason: -
---

# Portable edition: a distinct identity so App Control rules can tell it apart

## Problem

The portable `tandemcommander.exe` has the same signer, `ProductName` and `OriginalFilename` as the installed one (only `FileDescription` differs), so AppLocker and WDAC publisher rules cannot allow the installed edition while blocking the portable one; only path rules can.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §3.

`src/versinfo.rh2:34-38`; `src/plugins/shared/versinfo.rc2:59`.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-052 (second half)

Also reported by the 2026-12-13 analysis (the second half of TC-SEC-052, `ProductName` /
`OriginalFilename`); its first half (the shared-TEMP session folder) is the related item.

## Expected

The portable build carries a distinct `ProductName` or `OriginalFilename`; the admin guide shows the publisher rule that allows the installed edition only.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-052)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next

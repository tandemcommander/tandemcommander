---
title: Release artifacts check unpacks ZIP paths unchecked, accepts any signer
type: tech-debt
status: open
severity: 2
area: build-release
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

# Release artifacts check unpacks ZIP paths unchecked, accepts any signer

## Problem

`release.py artifacts` writes ZIP members to the temporary folder joined with the member name after
only a prefix check, so a `..` member would land outside it; it also accepts any "Valid"
Authenticode signature instead of the `codesign.cfg` thumbprint (`publish.ps1` and
`build_setup.cmd` do compare it).

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-060 (part 1)

Read at 1c165131: `tools/release/release.py:1378-1386`, `:1319-1321`, `:1396-1399`
(`artifact_findings`, `signature_statuses`).

## Expected

Members with `..`, absolute or drive paths are refused as a finding; the signer thumbprint is compared with `codesign.cfg`.

## Notes

Severity 2: the input is the maintainer's own build output.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

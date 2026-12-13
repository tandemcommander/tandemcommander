---
title: Portable edition: a distinct identity so App Control rules can tell it apart
type: improvement
status: new
severity: 3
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

# Portable edition: a distinct identity so App Control rules can tell it apart

## Problem

The portable `tandemcommander.exe` has the same signer, `ProductName` and `OriginalFilename` as the installed one (only `FileDescription` differs), so AppLocker and WDAC publisher rules cannot allow the installed edition while blocking the portable one; only path rules can.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §3.

`src/versinfo.rh2:34-38`; `src/plugins/shared/versinfo.rc2:59`.

## Expected

The portable build carries a distinct `ProductName` or `OriginalFilename`; the admin guide shows the publisher rule that allows the installed edition only.

## Log

- 2026-12-13 — created (source manual)

---
title: Shared hosts: priority boost on RDS and one error box per failed settings save
type: improvement
status: open
severity: 2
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

# Shared hosts: priority boost on RDS and one error box per failed settings save

## Problem

On multi-session hosts the main thread runs at above-normal priority and competes ahead of other users; when HKCU writes are denied every failed value shows its own message box at save or exit.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §10.

`src/salamdr1.cpp:4097`; `src/regwork.cpp:65,232`.

## Expected

No priority boost when `SM_REMOTESESSION` is set or the OS is multi-session; one error box per save naming the first failure.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next

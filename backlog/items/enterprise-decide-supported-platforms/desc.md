---
title: Enterprise: support Windows Server and Windows 10 LTSC for RDS/VDI hosts?
type: decision
status: open
severity: 5
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [decide-windows-version-floor]
depends-on: []
reason: -
---

# Enterprise: support Windows Server and Windows 10 LTSC for RDS/VDI hosts?

## Problem

Constitution IV says the program targets Windows 11 and newer. Corporate RDS/VDI hosts commonly run Windows Server 2019/2022 (Windows 10 based) and Windows 10 Enterprise LTSC is widespread, so the platform statement may disqualify the product for typical enterprise hosts.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §11.

Constitution `.specify/memory/constitution.md` IV and Technical Constraints; winget declares MinimumOSVersion 10.0.19041 while the `.iss` has no `MinVersion`.

## Expected

A recorded platform statement for the enterprise channel and, if it widens the target, a constitution IV amendment and test hosts.

## Question

Which Windows editions does the enterprise channel support?

## Options

- **A - Windows 11 and Windows Server 2025 only** (both Windows 11 based); state it in the admin guide.
- **B - also Windows Server 2022 and Windows 10 LTSC 2021**, best effort, no new code paths; needs test hosts.
- **C - also Server 2019 / LTSC 2019.**

## Recommendation

A now with B evaluated after the policy foundation ships; decide together with `decide-windows-version-floor`.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer

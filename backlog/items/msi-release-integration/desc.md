---
title: MSI release integration: release records, artifacts check, PRIVACY and README
type: tech-debt
status: open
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
depends-on: [msi-installer-build]
reason: -
---

# MSI release integration: release records, artifacts check, PRIVACY and README

## Problem

A new release artefact changes the release procedure, the artefact check, the public privacy claim (its scope names the program, its installer and the portable ZIP) and the operator documentation.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.2, §11.

`backlog/RELEASE.md:66-83,116-141`; `tools/release/release.py:70,797-803,1061-1064`; `PRIVACY.md:21,643`; `README.md:36-55`.

## Expected

`release.py artifacts` checks the MSI (and the policy-templates ZIP); `RELEASE.md` steps list them; `PRIVACY.md` names the MSI and what it writes; README has the `msiexec` lines; CHANGELOG entry under `unreleased`; winget unchanged unless decided.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next

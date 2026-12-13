---
title: Enterprise: test infrastructure for elevated, GPO, Intune and msiexec checks
type: decision
status: open
severity: 4
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [winget-per-user-scope-entry]
depends-on: []
reason: -
---

# Enterprise: test infrastructure for elevated, GPO, Intune and msiexec checks

## Problem

Hidden-desktop probes cannot elevate and a standard user cannot write `Software\Policies` (measured in 445), so real HKLM policies, `gpupdate`, Intune import, `msiexec` per-machine installs and multi-session behaviour need another environment and a person.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.4, §14.

`tools/run_on_hidden_desktop.ps1:8-9`; `specs/445-env-vars-wide/contracts/probe-seams.md:7`; the Windows Sandbox method of `winget-per-user-scope-entry`.

## Expected

A recorded decision: which environments (VM, Windows Sandbox, an Intune test tenant, a test domain, an RDS host) and who runs the elevated rows.

## Question

Where are the enterprise scenarios tested, and by whom?

## Options

- **A - Windows Sandbox for msiexec/policy rows, driven by scripts the agent writes; the maintainer runs them.**
- **B - A plus a Hyper-V VM with a test domain and an RDS role.**
- **C - B plus an Intune developer tenant.**

## Recommendation

A for phase A/B, B before the first enterprise release, C when the ADMX import is documented.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer

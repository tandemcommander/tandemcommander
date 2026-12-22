---
title: MSI installer: per-machine WiX package built by build.cmd
type: feature
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-22
verified: -
effort: L
feature: -
related: []
depends-on: [enterprise-decide-msi-toolchain, enterprise-decide-msi-scope-and-inno-coexistence]
reason: -
---

# MSI installer: per-machine WiX package built by build.cmd

## Problem

Organisations that deploy software through GPO Software Installation, Intune LOB or Configuration Manager product-code detection expect an MSI; only the Inno EXE and the portable ZIP exist.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.2.

Payload `setup/tandemcommander.iss:74-89`; release asset names `tools/release/release.py:159-164`.

## Expected

`build.cmd msi` (and `dist`) builds a signed per-machine x64 MSI from the signed Release tree: permanent UpgradeCode, ProductCode per build, major upgrade with `AllowSameVersionUpgrades`, downgrades refused, one file per component, no HKCU writes, non-advertised Start-menu shortcut, optional desktop shortcut property, the two leftover files removed, licence texts included (`check_licence_files.py`), Secure and remembered public properties, ICE validation on, an OS launch condition; a payload-hash and table-export check replaces byte reproducibility.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 534: the default and the rules for a policy and an MSI install are in specs/534-managed-update-defaults/contracts/managed-updates.md; decided in UpdiDecideNotifyOnly (src/updinstall.cpp)

---
title: MSI and Inno side by side: guards both ways, updater and Restart Manager
type: feature
status: open
severity: 6
area: enterprise
source: manual
who: both
created: 2026-12-13
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: [msi-installer-build]
reason: -
---

# MSI and Inno side by side: guards both ways, updater and Restart Manager

## Problem

Without guards an Inno setup run over an MSI install (by a user or by the in-app updater, which identifies installs only by the Inno `_is1` key) gives two ARP identities and an MSI database that no longer describes the files; the MSI must also close the running program under `msiexec /qn`.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.3.

`src/updinstall.cpp:35-36,318-323`; `src/common/salupdinstall.h:437-457`; 080/118 close protocol; `MSIRESTARTMANAGERCONTROL` docs.

## Expected

The MSI refuses or migrates an Inno per-machine install per the decision; the Inno installer refuses when the MSI UpgradeCode is installed, also silently; the updater treats an MSI install as managed (notify only, never runs the EXE over it) and its notice says the organisation manages updates; Restart Manager close and the 3010 path are probed; the elevated and SYSTEM-context rows are person steps.

## Notes

The person's part: elevated installs and SYSTEM context (Intune/SCCM) in the chosen test environment.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 534: the default and the rules for a policy and an MSI install are in specs/534-managed-update-defaults/contracts/managed-updates.md; decided in UpdiDecideNotifyOnly (src/updinstall.cpp)

---
title: Updates: notify only for standard users of machine installs and on RDS hosts
type: improvement
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Updates: notify only for standard users of machine installs and on RDS hosts

## Problem

On a per-machine install the default update level downloads the installer and offers *Install Now* to a standard user, which ends in a UAC credential prompt they cannot satisfy; on a multi-session host every session downloads its own copy and the instance checks see only the own session.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8.

`src/updinstall.cpp:280-333` (eligibility, no admin or multi-session check), :367-371 (download folder), :651-673 and 1873-1916 (session-local checks); mutex `Local\` `src/updcheck.cpp:32`.

## Expected

Without any policy: a per-machine install used by a non-administrator, or any install on a multi-session OS, behaves as notify-only (no download, no *Install Now*); MSI installs never self-update; a probe covers both conditions through a seam.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 534 did what this item expects (notify only for both conditions, probe notify534_probe.ps1); its run or the maintainer closes it
- 2026-12-23 — dependency enterprise-decide-update-defaults-and-support-window done in feature 534

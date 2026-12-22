---
title: Managed installs: notify-only updates, no MSI self-update, no silent downgrade
type: improvement
status: in-progress
severity: 4
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-22
verified: 2026-12-22 9ea4856fd
effort: M
feature: 534
related: []
depends-on: []
reason: -
---

# Managed installs: notify-only updates, no MSI self-update, no silent downgrade

## Problem

The default update level downloads the installer and offers *Install Now*, also to standard users of a
per-machine install, who cannot pass the UAC prompt, and to every session of a multi-session (RDS) host.
The installer also lets an older version replace a newer one silently.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8.

Levels and default: `src/common/salupdinstall.h:45-57`; eligibility `src/updinstall.cpp:280-333`; release cadence about every two weeks (17 tags 2026-08-05..2026-12-12).

## Expected

- A per-machine install used by a non-administrator, and any install on a multi-session host, defaults
  to notify only: the program says that a new version exists and offers no download or *Install Now*.
- An MSI install never updates itself (when the program is installed from an MSI; if there is no MSI
  yet, the rule is written where the MSI work will find it).
- The installer refuses a silent downgrade; an older version is installed only after an uninstall.
- An administrator's policy still overrides the default; per-user installs behave as today.
- `architecture/13-enterprise-readiness.md` and the admin documentation state the defaults.

## Decisions

- Option A: notify only for per-machine installs used by a non-administrator and on multi-session hosts; MSI installs never update themselves; the latest MINOR version is supported and the previous MINOR gets serious security fixes for 30 days; a downgrade only by uninstall and install (2026-12-21)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Question

What do managed installs do about updates by default, and which versions get security fixes?

## Options

- **A - notify only** for per-machine installs used by a non-administrator and on multi-session hosts; MSI installs never self-update; latest MINOR supported, the previous MINOR gets serious security fixes for 30 days; downgrades allowed only by uninstall + install.
- **B - keep `sulOffer` everywhere**, rely on the policy only.
- **C - an LTS/ESR line** with backports (not sustainable for one maintainer at the current cadence).

## Recommendation

A.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer
- 2026-12-21 — maintainer decision 2026-12-21: option A - notify only for per-machine installs used by a non-administrator and on multi-session hosts; MSI installs never update themselves; the latest MINOR version is supported and the previous MINOR gets serious security fixes for 30 days; a downgrade only by uninstall and install
- 2026-12-21 — set type=improvement, who=agent
- 2026-12-21 — decision converted to work
- 2026-12-21 — rewritten for option A
- 2026-12-21 — rewritten for option A
- 2026-12-21 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-22 — related item security-policy-and-private-vulnerability-reporting done in feature 533
- 2026-12-22 — verified at 9ea4856fd: a probe installer 0.9.0 silently replaced 0.10.0 (exit 0); UpdInstall_IsEligible has no administrator or multi-session check
- 2026-12-22 — run started, feature 534

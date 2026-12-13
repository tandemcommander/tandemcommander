---
title: Enterprise: self-update defaults for managed installs and the support window
type: decision
status: open
severity: 6
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Enterprise: self-update defaults for managed installs and the support window

## Problem

The default update level downloads the installer and offers *Install Now*, also to standard users of a per-machine install (a UAC prompt they cannot pass) and to every session of an RDS host. There is also no stated support window for older versions.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8.

Levels and default: `src/common/salupdinstall.h:45-57`; eligibility `src/updinstall.cpp:280-333`; release cadence about every two weeks (17 tags 2026-08-05..2026-12-12).

## Expected

A recorded decision on: the default level for per-machine installs used by a non-administrator and on multi-session hosts; whether MSI installs ever self-update; the supported-versions window for `SECURITY.md`; whether the installer refuses a silent downgrade.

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

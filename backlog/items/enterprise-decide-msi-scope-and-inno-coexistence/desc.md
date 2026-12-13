---
title: Enterprise: MSI scope and how it coexists with an Inno installation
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
related: []
depends-on: []
reason: -
---

# Enterprise: MSI scope and how it coexists with an Inno installation

## Problem

The MSI's install scope and its relation to an existing Inno installation fix permanent identities (the UpgradeCode) and decide whether the in-app updater, winget and users' own setup runs can break an MSI-managed machine.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.2, §4.3.

Inno AppId and `_is1` entry: `setup/tandemcommander.iss:10`, used by `src/updinstall.cpp:35-36,318`. 447 measured that the opposite mode switch installs a second copy.

## Expected

A recorded decision on: per-machine only or dual-purpose; refuse or migrate an Inno per-machine install; the reverse guard in Inno; whether MSI installs ever self-update; winget MSI entry now or later.

## Question

What scope does the MSI have, and what happens when Inno and MSI meet on one machine?

## Options

- **A - per machine only; refuse an Inno install** (LaunchCondition), Inno refuses an MSI install, MSI installs never self-update, winget stays Inno.
- **B - per machine only; migrate** (a custom action uninstalls the Inno copy silently before `InstallFiles`; must wait for the `_is1` key, the uninstaller relaunches from `%TEMP%`), rest as A.
- **C - dual-purpose MSI** (`ALLUSERS=2`, `MSIINSTALLPERUSER`): behaviour depends on account and context, HKLM detection breaks, weak in Intune LOB.

## Recommendation

A first (no custom action, simplest to test); B later if administrators ask for it.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer

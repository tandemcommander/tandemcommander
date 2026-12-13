---
title: Inno installer: display name, minimum Windows version, SYSTEM-context restart
type: improvement
status: open
severity: 3
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [winget-manifest-fixes-from-072-audit]
depends-on: []
reason: -
---

# Inno installer: display name, minimum Windows version, SYSTEM-context restart

## Problem

The uninstall entry is named "Tandem Commander <version>" while winget says "Tandem Commander", the script has no `MinVersion` although winget declares 10.0.19041, and a SYSTEM-context silent install may try to restart the program into a user session.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §3.

`setup/tandemcommander.iss:13` (`AppVerName` commented out), no `MinVersion`; `CloseApplications`/`RestartApplications` defaults; `specs/072-*/REMAINING-WORK.md:107-116`.

## Expected

`UninstallDisplayName` and `MinVersion` set consistently with winget; `/NORESTARTAPPLICATIONS` measured and documented for SYSTEM-context deployments.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next

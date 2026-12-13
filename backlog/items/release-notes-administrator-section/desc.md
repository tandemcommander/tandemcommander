---
title: Release notes: a For administrators section checked by release.py
type: tech-debt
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
related: []
depends-on: []
reason: -
---

# Release notes: a For administrators section checked by release.py

## Problem

Release notes are written for end users; administrators need, per release, what changed in policies and ADMX, installer switches and exit codes, network endpoints, configuration migration, the plug-in interface, the minimum OS and known issues.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8.

`release_notes/release_notes_v0.6.0.md`; `tools/release/release.py`.

## Expected

The release-notes template has the section; `release.py check` refuses notes without it; `/tandem-release` fills it.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next

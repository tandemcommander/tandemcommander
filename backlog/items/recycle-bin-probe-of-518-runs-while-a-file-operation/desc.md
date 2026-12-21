---
title: Recycle Bin probe of 518 runs while a file operation surrogate already runs
type: tech-debt
status: new
severity: 1
area: tooling
source: review:518
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Recycle Bin probe of 518 runs while a file operation surrogate already runs

## Problem

The probe `specs/518-path-length-recycle-bin/probe/rb518_probe.ps1` relies on the system's
file-operation surrogate (`dllhost.exe` of `CLSID_FileOperation`) starting on the probe's hidden
desktop - measured in review 8 of feature 518 when no surrogate ran. If one already runs in the session
on the Default desktop (for example started by another program's Recycle Bin operation), COM might reuse
it and the probe's system boxes ("file in use") would appear on the maintainer's real screen. Not
measured.

## Evidence

- Review 10 of feature 518, NOTE-2 (`specs/518-path-length-recycle-bin/fix-log.md`, section Review 10),
  commit 32b353efe; the surrogate's desktop measurement: fix-log section Review 8 (`probe/oop_desktop.cpp`).
- By reading; not reproduced.

## Expected

- Measured first: does a surrogate already running on Default serve a caller on another desktop?
- If it can: the probe refuses to start (a clear line, no row run) while a `dllhost.exe` with the
  `CLSID_FileOperation` AppID runs in the session.

## Notes

Severity 1 (probe safety, not product behaviour). From review 10 of feature 518.

## Log

- 2026-12-21 — created (source review:518)

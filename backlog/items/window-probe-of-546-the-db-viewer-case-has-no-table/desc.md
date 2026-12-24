---
title: Window probe of 546: the DB Viewer case has no table to open
type: tech-debt
status: new
severity: 2
area: tooling
source: review:546
who: agent
created: 2026-12-24
updated: 2026-12-24
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Window probe of 546: the DB Viewer case has no table to open

## Problem

The window probe of feature 546 opens a folder `db` with a dBase table for its DB Viewer case, but the script that makes its test data does not create that folder. Who prepares the data by the quickstart gets the row NOT DRIVEN. The table used in the feature was made by hand.

## Evidence

At 84b65defb: `specs/546-loadstr-ui-letters/probe/ui546_probe.ps1` line 532 (`DBVIEWER`, folder `db`); the data command of `specs/546-loadstr-ui-letters/probe/mkfix546.py` (lines 39-95) has no `db`. Review 2 of feature 546; with a table made by hand the case passes on the new build and fails on the old one.

## Expected

The data command writes a small `.dbf` into `db`, and the DB Viewer case is driven on a fresh machine.

## Log

- 2026-12-24 — created (source review:546)

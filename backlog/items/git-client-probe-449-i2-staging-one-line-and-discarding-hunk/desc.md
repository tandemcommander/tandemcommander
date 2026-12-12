---
title: Git Client probe 449 I2: staging one line and discarding hunk 2 in the diff window fail since 455/458 (probe or product?)
type: bug
status: in-progress
severity: 6
area: git-client
source: measure:461
who: agent
created: 2026-12-10
updated: 2026-12-12
verified: 2026-12-12 37a59df4
effort: M
feature: 466
related: []
depends-on: []
reason: -
---

# Git Client probe 449 I2: staging one line and discarding hunk 2 in the diff window fail since 455/458 (probe or product?)

## Problem

The 449 I2 probe rows LINE-PLUS, LINE-MINUS and DISCARD-HUNK fail on the build of 9f7586b8 (before 461) and on the 461 build alike (3 FAIL each); 451's regression ran I2 with 0 FAIL, the diff window changed afterwards in 455 and 458. LINE-PLUS: one row selected, the index holds another content than 'git add -p' would; LINE-MINUS: no row selected; DISCARD-HUNK: the probe finds no second hunk header by clicking rows and the program discards 1 line (the selection) - the file then differs from 'git checkout -p'. Unknown whether the probe's row map is stale or the diff window stages / discards other lines than the ones selected (the second would put wrong content in the index or discard the wrong change; a snapshot is kept for Undo).

## Evidence

specs/461-git-progress-autoclose/probe/regress_449_i2_base.txt and regress_449_i2.txt (2026-12-10, hidden desktop, OpenTabs cleared); specs/449-git-client-plugin/probe/probe_i2.ps1 rows LINE-PLUS / LINE-MINUS / DISCARD-HUNK

## Expected

Decide by a person's click in the diff window (select 'line 40 changed', Stage Lines) whether the product stages exactly the selected line; then fix the product or update probe_i2's row map so I2 passes again.

## Log

- 2026-12-10 — created (source measure:461)
- 2026-12-12 — moved to Next position 3
- 2026-12-12 — verified at 37a59df4: probe side at 37a59df4: I2 0 FAIL with default options; DiffContext=2 in the shared key reproduces LINE-PLUS/MINUS of 461 byte for byte; row map code unchanged since 449
- 2026-12-12 — run started, feature 466

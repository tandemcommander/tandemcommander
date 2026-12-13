---
title: Git Client drops an internal-looking echo line before the echo redaction
type: bug
status: open
severity: 1
area: git-client
source: review:458
who: agent
created: 2026-12-08
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client drops an internal-looking echo line before the echo redaction

## Problem

If the shell echo marker line looks like an internal askpass line (it names tcgitaskpass.exe and cannot run), it is dropped before the echo redaction, so the earlier lines of the command are not hidden.

## Evidence

salgitcred.h:103 and :122, gcprogress.cpp:74 run SalGitDropInternalLines before SalGitRedactCommandEchoes; review round 17 NOTE 3.

## Expected

The echo redaction runs before internal lines are dropped (or a dropped line still counts as a marker).

## Notes

- **Measured (feature 458 review round 17, at d5cc9426):** `export T=S3CRET` followed by `cannot run tcgitaskpass.exe ...: line 2: x: command not found` puts S3CRET in the message.
- **Why severity 1:** it needs the last line of a command that the user configured to name the plug-in's askpass program and to match an internal-line shape.
- **Origin:** older than round 17.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next

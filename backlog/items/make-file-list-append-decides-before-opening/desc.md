---
title: Make File List: a file another program makes in the last moment can still be deleted
type: bug
status: new
severity: 2
area: panels-ui
source: review:525
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Make File List: a file another program makes in the last moment can still be deleted

## Problem

Files > Make File List with *Append* asks whether the file exists before it opens it. When the question fails or another
program makes the file in between, and the list then cannot be written, the file is deleted although the command did not
make it.

## Evidence

`src/mainwnd4.cpp` ~304 at 4db9f381d (`keepFile` from `SalGetFileAttributes`, then `SalCreateFile` with `OPEN_ALWAYS`). Read,
not reproduced: review round 3 of feature 525 (`specs/525-fixed-path-buffers/fix-log.md`, *Review*).

## Expected

What the open itself says decides (`ERROR_ALREADY_EXISTS` after `OPEN_ALWAYS`); only a file the command made is removed.
The rows APPEND-FAIL and APPEND-PART of `pb525_probe.ps1` still pass.

## Log

- 2026-12-22 — created (source review:525)

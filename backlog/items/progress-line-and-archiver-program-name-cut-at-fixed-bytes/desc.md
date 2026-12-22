---
title: Operation progress line and archiver program name cut at fixed byte buffers
type: bug
status: new
severity: 1
area: long-paths
source: review:524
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

# Operation progress line and archiver program name cut at fixed byte buffers

## Problem

Two display-only texts are still cut at fixed byte buffers: the delayed source / target lines of the
operation progress window (`lstrcpyn` at 2 x MAX_PATH bytes, possibly inside a character) and the
archiver program name taken from a command line for error and diagnostic texts (`PackGetProgramName`,
`PACK_PROGRAM_PATH_BYTES`). Nothing the program acts on is cut; a long path is shown shortened.

## Evidence

- `src/dialogs6.cpp` `lstrcpyn(DelayedSource, text, 2 * MAX_PATH)`, `lstrcpyn(DelayedTarget, ...)`.
- `src/pack3.cpp` `PackGetProgramName(cmdLine, program, PACK_PROGRAM_PATH_BYTES)`.
- `specs/524-byte-limits-kept/fix-log.md`, *Review*, round 1 second opinion (NOTEs).

## Expected

Both are shortened at a whole character (`SalU8TrimIncompleteTail` or a heap copy) and marked as
shortened where shown, per the standing rule "if text must be shortened, cut at a whole character".

## Log

- 2026-12-22 — created (source review:524)

---
title: Multimedia Viewer plug-in: a file path over 259 bytes overflows a stack buffer
type: bug
status: parked
severity: 7
area: other-plugins
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: S
feature: -
related: [unrar-plug-in-a-member-name-over-259-bytes-overflows-a-stack]
depends-on: []
reason: the plug-in is off in plugins.cfg and not shipped; fix before it is switched on; maintainer 2026-12-20
---

# Multimedia Viewer plug-in: a file path over 259 bytes overflows a stack buffer

## Problem

The viewer thread copies the path of the opened file into a 260-byte buffer on the stack without a length check. A longer path overwrites the stack; the program can crash.

## Evidence

By reading at f48b4167: `src/plugins/mmviewer/mmviewer.cpp`, `ViewerThreadBody`, around line 644: `char name[MAX_PATH]; strcpy(name, data->Name);`. Not driven. The plug-in is off in `plugins.cfg`, so it is neither built nor shipped.

## Expected

A path of any length the program supports opens in the viewer, or is refused with a message; nothing is written past a buffer.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Parked: the plug-in is off in plugins.cfg and not shipped; fix before it is switched on; maintainer 2026-12-20

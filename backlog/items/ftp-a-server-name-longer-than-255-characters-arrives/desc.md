---
title: FTP: a server name longer than 255 characters arrives numbered without a name clash
type: bug
status: new
severity: 2
area: ftp
source: review:529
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

# FTP: a server name longer than 255 characters arrives numbered without a name clash

## Problem

A file on an FTP server whose name has more than 255 UTF-16 units but only characters Windows
accepts (for example 300 Latin letters + `.txt`) is downloaded with the automatic rename of
"If Cannot Create File" as `<about 247 letters> (2).txt`: a number is added although no file of
that name exists. Before feature 529 the core's `SalMakeValidFileNameComponent` cut such a name
(extension included) in the first round; 529's `SalMakeValidNameNoCutU8` never cuts, so the
first round leaves the name too long and the numbering branch shortens it and adds " (2)". The new
result keeps the extension, so it is arguably better, but the " (2)" suggests a clash that did not
happen.

## Evidence

- Review 2 of feature 529 (`specs/529-ftp-local-long-paths/fix-log.md`, section *Review 2*, NOTE 2):
  `src/plugins/ftp/operats5.cpp` `DoCreateFile`, the automatic rename's first round (~1678) and the
  numbering branch; `tooLongName` is FALSE there.
- Not driven by a probe; read from the code.

## Expected

A name that is too long but otherwise valid is shortened at a whole character to the room (keeping
the extension) without a number; a number is added only when the shortened name is taken.

## Log

- 2026-12-22 — created (source review:529)

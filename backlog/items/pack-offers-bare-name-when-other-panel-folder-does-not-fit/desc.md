---
title: Pack offers a bare archive name when the other panel folder does not fit
type: bug
status: new
severity: 2
area: archives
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

# Pack offers a bare archive name when the other panel folder does not fit

## Problem

Files > Pack proposes the archive name in the other panel's folder. When that folder plus the name
does not fit the packer's limit, the dialog offers only the bare name (`name.zip`), which resolves
against the source panel's folder: the archive is made beside the packed files, not where the user
expected. The dialog shows the name, so the user can see it; the behaviour is the same before feature
524 (with a MAX_PATH limit).

## Evidence

- `src/fileswn7.cpp` `CFilesWindow::Pack`: `if (l + 2 + ll < nameLimit)` - else the bare name stays.
- `specs/524-byte-limits-kept/fix-log.md`, *Review*, round 4 NOTE 4.

## Expected

When the other panel's folder plus the name does not fit, the dialog proposes no target silently in
another folder: it shows the full name (and Validate refuses it with "too long"), or the user is told why
the proposed archive is in the source folder.

## Log

- 2026-12-22 — created (source review:524)

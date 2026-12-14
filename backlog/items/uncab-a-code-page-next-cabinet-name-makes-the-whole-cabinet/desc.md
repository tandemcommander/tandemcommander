---
title: UnCAB: a code-page next-cabinet name makes the whole cabinet path decoded in the code page
type: bug
status: open
severity: 2
area: other-plugins
source: review:479
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# UnCAB: a code-page next-cabinet name makes the whole cabinet path decoded in the code page

## Problem

When FDI opens the next cabinet of a set itself (a file continued into the next volume), it joins the
cabinet folder (the plug-in's own UTF-8 path) with the next-cabinet name taken verbatim from the header (the
system code page). UnCAB's open callback first reads the joined path as UTF-8; when that fails (the name
holds code-page bytes), it converts the **whole** path through the system code page - including the
UTF-8 folder. On a double-byte code page (Japanese 932, ...) a UTF-8 folder name whose last byte is a DBCS
lead byte (0x81-0x9F, 0xE0-0xFC) swallows the following `\`, so the next volume is looked for under a
merged name in the parent folder; elsewhere a non-ASCII folder simply becomes another name and the next
volume is "not found". Read only; it needs a planted file with the right set identity to read anything.

## Evidence

- Review 2 of feature 479 (`specs/479-uncab-dotdot-name/fix-log.md`, *Review*), NOTE-5; not measured.
- `src/plugins/uncab/uncab.cpp` `CabPathToWExtAlloc` (at 01e0b3bf, lines 285-298): `SplU8ToWExtAlloc(path)`,
  else `MultiByteToWideChar(CP_ACP, 0, path, ...)` of the whole path.
- Feature 479 checks the next-cabinet name itself (plain name in both readings, `CabNextNamesAccepted`), so
  the name cannot add a path; the defect is only the folder's misreading.

## Expected

Only the next-cabinet component (after the folder FDI was given, `psz3`) is decoded in the code page; the
folder part stays UTF-8. A probe on a non-ASCII folder with a code-page next-cabinet name finds the next
volume.

## Notes

Severity 2: read only, a non-default code page and a crafted set needed; older than 479 (feature 104's
fallback). The probe of feature 479 (`specs/479-uncab-dotdot-name/probe/`) has a set writer to start from.

## Log

- 2026-12-14 — created (source review:479)
- 2026-12-14 — related item uncab-a-member-named-with-dotdot-is-extracted-outside-target done in feature 479
- 2026-12-14 — moved to Next

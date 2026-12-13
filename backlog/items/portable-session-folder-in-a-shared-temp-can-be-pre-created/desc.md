---
title: Portable session folder in a shared TEMP can be pre-created by another user
type: bug
status: open
severity: 4
area: enterprise
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [portable-edition-distinct-identity-for-app-control]
depends-on: []
reason: -
---

# Portable session folder in a shared TEMP can be pre-created by another user

## Problem

The portable copy's session folder `%TEMP%\TandemCommander-portable-<scope>` has no user SID in its
name, is created with the parent's ACL and is reused whoever owns it; a held `session.dat` makes the
copy join it through `RegLoadAppKey`. On a host where users share one %TEMP%, another user can make
the copy read a hive they prepared - which includes plug-in DLL paths.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-052 (first half; the second half is the related item)

Verified at 1c165131 by reading: `src/portstore.cpp:815-817` (name), `:836`
`CreateDirectoryW(..., NULL)`, `:838-848` (join on a sharing violation), `:772` `LoadHive`;
`src/common/salportable.h:37` `SalPortableSessionDirName`; the scope from the folder's file ID
(`src/common/salportscope.h:49-109`).

## Expected

The name carries a hash of the user's SID; the folder is created with a user + SYSTEM descriptor
(as in 473); an existing folder or hive not owned by the user is refused, never joined.

## Notes

Severity 4: needs a non-default shared %TEMP% and a predictable portable folder; the default
per-user TEMP is not reachable by other users. Measure whether `RegLoadAppKey` from a second user
joins a hive another user loaded at that path.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

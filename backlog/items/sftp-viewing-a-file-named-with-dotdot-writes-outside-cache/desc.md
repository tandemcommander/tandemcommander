---
title: SFTP: viewing a file whose name climbs with .. writes outside the disk cache
type: bug
status: in-progress
severity: 8
area: sftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 2f09921a
effort: S
feature: 477
related: []
depends-on: []
reason: -
---

# SFTP: viewing a file whose name climbs with .. writes outside the disk cache

## Problem

SFTP F3 passes the remote name, unsanitized, to the core's disk cache, which joins it to
`%TEMP%\SALnnnn.tmp\` with no component check. A name with `..` components and backslashes (legal
on a Linux server, so a plain OpenSSH server suffices) makes `CreateFileW(CREATE_ALWAYS)` write the
server's content anywhere the user can write - for example into the Startup folder - or truncate and
overwrite an existing file; when the cache later releases the entry it deletes that path.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-007

Verified at 1c165131 by reading:
- `src/plugins/sftp/session.cpp:1418` `ListDir` drops only `.` and `..`; `listing.cpp:103`
  `FillFileData` (`SanitizeUTF8` only); `fs.cpp:1210` `ViewFile` passes the raw name as the name in
  the cache.
- `src/zip.cpp:5922` `AllocFileNameInCache` -> `src/cache.cpp:1165` `CDiskCache::GetName` ->
  `cache.cpp:556-568` `CCacheDirData::GetName` (`strcpy` of the name);
  `src/common/salcachename.h:30` checks the length only; `fs.cpp:1224` `CreateFileW(CREATE_ALWAYS)`.
- Safe routes for comparison: SFTP download (`operats.cpp:72` `SanitizeLocalName`), FTP view
  (`ftp/fs5.cpp:394`), Registry Editor (`regedt/fs3.cpp:486`). Undelete also passes a raw name
  (`undelete/fs2.cpp:1585`).

## Expected

SFTP `ViewFile` passes a sanitized one-component name (reuse `SanitizeLocalName`); in addition the
core refuses, in `CCacheDirData::GetName` / `AllocFileNameInCache`, a name in the cache that
contains a separator or `:` or is `.` / `..` (a defence for every plug-in). A pure rule in
`src/common` with saltests; a probe with a test SFTP server serving such a name.

## Notes

Severity 8: a write outside the target folder from an untrusted server, shipped, default. The user
must press F3 on an oddly named item (visible in the panel). Needs an end-to-end probe; also check
whether Undelete can produce such a name from a crafted volume.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 2f09921a: reproduced at 2f09921a: probe sftp477 (paramiko server), F3 on x\..\..\tc477\victim.txt overwrote and later deleted a file outside the cache
- 2026-12-14 — run started, feature 477

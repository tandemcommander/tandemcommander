---
title: Update vendored zlib, SQLite and libssh2 to current releases
type: tech-debt
status: in-progress
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-22
verified: 2026-12-22 d26a94365
effort: M
feature: 532
related: [update-the-7-zip-engine-from-26-03-to-26-06]
depends-on: []
reason: -
---

# Update vendored zlib, SQLite and libssh2 to current releases

## Problem

Vulnerability scanners match vendored versions: zlib 1.2.11 (CVE-2018-25032 in deflate), SQLite 3.28.0 from 2019 (dozens of CVEs by version, although only used to read the Google Drive database) and libssh2 "1.11.1_DEV" (a development snapshot no tool can match to a release) will each be flagged in a corporate review.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 1.

`src/common/dep/zlib/zlib.h:40`; `src/common/dep/sqlite/sqlite3.c:1165`, shipped as `utils/sqlite.dll`, used by `src/shiconov.cpp:58-93`; `src/common/dep/libssh2/include/libssh2.h:51`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-03, SEC-18; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-021

Verified at 1c165131 (2026-12-13):
- libssh2 1.11.1 (a312b433) is affected by CVE-2026-66032 / GHSA-83r8-6c29-8gwr (a double free in
  `sftp_open`, `sftp.c:1281/1311`), fixed upstream by 5e47761 after 1.11.1. The update must contain
  that commit, or keep it as a local patch; the urgent part is its own item
  (`sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032`) and lands first.
- zlib 1.2.11 (`zlib.h:40`) is compiled only into `tandemcommander.exe`; users: FTP MODE Z
  (`datacon1.cpp`, `datacon2.cpp`), UnISO DMG / ISZ blocks (`BlockedFile.cpp:69-81`) and pnglite.
  libssh2 is built without zlib; ZIP, TAR and the core's `salinflt.cpp` use their own Info-ZIP
  inflate. CVE-2018-25032 needs Z_FIXED in practice (every caller uses the default strategy, and
  deflate only sees local data); CVE-2022-37434 has no `inflateGetHeader` caller; minizip is not
  compiled. What remains is a version scanners flag.
- SQLite 3.28.0 (`sqlite3.c:1165`) is built with default options (no FTS, RTREE, JSON or session,
  `sqlite_base.props:16`) and with `/GS-` (`:18`). It reads only
  `%LOCALAPPDATA%\Google\Drive\...\sync_config.db` of Google Backup and Sync (discontinued) when the
  drive list is built, with a fixed query (`shiconov.cpp:110-200`); a crafted database reaches
  CVE-2019-16168, and schema views make SQL-level CVEs reachable - to a same-user attacker only.
- A choice for the maintainer: update SQLite, or drop `sqlite.dll` and the database read and keep
  the default-path fallback (`shiconov.cpp:205-215`), which also removes a `/GS-` binary.

## Expected

zlib 1.3.1 (or current), a current SQLite and a tagged libssh2 release are vendored; `doc/third_party.txt` and `architecture/04-dependencies.md` name the versions; ZIP, SFTP and the Google Drive overlay probes pass.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Notes

2026-12-20: confirmed by the fork comparison at f48b4167: zlib 1.2.11 and SQLite 3.28.0 are shipped.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — related item vendored-bzip2-heap-overflow-cve-2019-12900 done in feature 471
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-18, TC-SEC-021)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-14 — related item sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032 done in feature 476
- 2026-12-14 — related item pictview-exif-library-is-libexif-0-6-20-without-later-fixes done in feature 485
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-22 — verified at d26a94365: at d26a94365: zlib 1.2.11, SQLite 3.28.0 and libssh2 1.11.1_DEV are compiled in; upstream has zlib 1.4, SQLite 3.55.0, libssh2 1.11.1
- 2026-12-22 — run started, feature 532

---
title: Update vendored zlib, SQLite and libssh2 to current releases
type: tech-debt
status: new
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Update vendored zlib, SQLite and libssh2 to current releases

## Problem

Vulnerability scanners match vendored versions: zlib 1.2.11 (CVE-2018-25032 in deflate), SQLite 3.28.0 from 2019 (dozens of CVEs by version, although only used to read the Google Drive database) and libssh2 "1.11.1_DEV" (a development snapshot no tool can match to a release) will each be flagged in a corporate review.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 1.

`src/common/dep/zlib/zlib.h:40`; `src/common/dep/sqlite/sqlite3.c:1165`, shipped as `utils/sqlite.dll`, used by `src/shiconov.cpp:58-93`; `src/common/dep/libssh2/include/libssh2.h:51`.

## Expected

zlib 1.3.1 (or current), a current SQLite and a tagged libssh2 release are vendored; `doc/third_party.txt` and `architecture/04-dependencies.md` name the versions; ZIP, SFTP and the Google Drive overlay probes pass.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — related item vendored-bzip2-heap-overflow-cve-2019-12900 done in feature 471

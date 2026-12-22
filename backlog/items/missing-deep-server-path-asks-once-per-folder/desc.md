---
title: SFTP, FTP: a missing path thousands of folders deep is shortened by one request a folder
type: bug
status: new
severity: 3
area: sftp
source: review:528
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: [sftp-link-length-of-the-reply-is-not-checked]
depends-on: []
reason: -
---

# SFTP, FTP: a missing path thousands of folders deep is shortened by one request a folder

## Problem

When a folder on an SFTP or FTP server no longer exists, the program looks for the nearest folder that does by removing one folder from the path and asking the server again. Since 528 a path may have 32,000 characters, so a typed or remembered path of thousands of missing folders sends thousands of requests, one after another, and cannot be cancelled. On a slow connection the panel waits for minutes.

## Evidence

By reading at e1561ea86 (review of 528, not measured):
- `src/plugins/sftp/fs.cpp` `CPluginFSInterface::ChangePathInt`: the loops with `strrchr(abs, '/')` remove one folder per failed request.
- `src/plugins/ftp/fs1.cpp`, `fs2.cpp`: `FTPCutDirectory` after every refused path.

## Expected

The nearest existing folder of a missing path is found with few requests (for example by halving the number of folders), or the search can be cancelled with ESC; a path missing only in its last folder still costs one more request, as now.

## Log

- 2026-12-22 — created (source review:528)

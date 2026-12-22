---
title: FTP: a server reply without an end grows the receive buffer without a limit
type: bug
status: open
severity: 3
area: ftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-22
verified: -
effort: S
feature: -
related: [ftp-reply-cut-and-logs-caret-bytes]
depends-on: []
reason: -
---

# FTP: a server reply without an end grows the receive buffer without a limit

## Problem

The control connection's and the workers' receive buffers grow by `realloc` while a reply is
incomplete, and `FTPReadFTPReply` re-scans the whole pending text on every receive; the 1000-byte
limit only covers malformed syntax. A server that sends an endless `220-` multi-line reply or a line
without CRLF makes the client consume memory and CPU (quadratically).

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-10

Verified at 1c165131 by reading: `src/plugins/ftp/ctrlcon2.cpp:883-900` (growth, int sizes),
`ftputils.cpp:1476` `FTPReadFTPReply` (the 1000 cap only in the syntax-error branch),
`operats3.cpp` near `:1711` (the worker copy).

## Expected

An explicit cap on one line and on one whole reply (for example 64 KiB / 1 MiB); exceeding it
closes the connection with an error in the log; the scan resumes where it stopped.

## Notes

Denial of service only. Whether the reply timeout restarts on each received chunk needs measuring.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-22 — feature 528: the control connection gives up a reply of 16 MB without an end; check at HEAD what is left (lower cap, quadratic scan, workers)

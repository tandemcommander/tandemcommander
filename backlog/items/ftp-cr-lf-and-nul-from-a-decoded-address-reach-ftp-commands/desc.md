---
title: FTP: CR, LF and NUL from a decoded address reach FTP commands and proxy CONNECT
type: bug
status: open
severity: 4
area: ftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [ftp-escaped-path-does-not-fit-decision]
depends-on: []
reason: -
---

# FTP: CR, LF and NUL from a decoded address reach FTP commands and proxy CONNECT

## Problem

`%XX` sequences in an ftp:// address are decoded, `%0D`, `%0A` and `%00` included, and the decoded
path, name, user or host is formatted into control-channel commands (CWD, DELE, RNFR, SITE CHMOD
...), proxy login scripts and the HTTP CONNECT request without a check for control characters.
Opening a crafted address runs extra commands in the user's own session or injects headers into the
proxy request; `%00` truncates silently.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-010

Verified at 1c165131 by reading: `src/plugins/ftp/ftputils.cpp:1274`
`FTPConvertHexEscapeSequences`; `fs1.cpp:733` `ConvertPathToInternal` (unconditional; called from
the core `fileswn1.cpp:145`, `fileswn2.cpp:3325`, `fileswn3.cpp:2121`, `fileswn8.cpp:1100/1149`);
`dialogs1.cpp:1807` (the `ConvertHexEscSeq` option, default on, `ftp3.cpp:579`); `ctrlcon2.cpp`
`PrepareFTPCommand` (no CR/LF check before CRLF is appended); `ftp2.cpp` `PrepareNextScriptCmd`;
`sockets.cpp:1300` `HTTP11SendRequest`. Over-claimed by the analysis: a server cannot inject by
itself (listings are split on lines, local names cannot hold such characters).

## Expected

Decoding refuses an address whose decoded form contains a character below 0x20, with a message;
`PrepareFTPCommand`, the proxy script and CONNECT fail closed on CR, LF or NUL in any parameter. A
pure rule in `src/common` with saltests.

## Notes

Severity 4: needs the user to open a crafted address; the commands run in the user's own session.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

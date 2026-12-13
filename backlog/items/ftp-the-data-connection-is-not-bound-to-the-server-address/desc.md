---
title: FTP: the data connection is not bound to the server's address
type: improvement
status: open
severity: 4
area: ftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: [ftp-real-server-checks-090-116-121]
depends-on: []
reason: -
---

# FTP: the data connection is not bound to the server's address

## Problem

In passive mode the client connects to whatever IP and port the 227 reply names, so a server can
point the client at internal hosts and ports (and on upload send the user's file there). In active
mode (the default) the listener bound to all interfaces accepts the first incoming connection
without comparing its address with the server's. The 227 parser also accumulates digits in a signed
int with no limit.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-08, SEC-09; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-030

Verified at 1c165131 by reading: `src/plugins/ftp/ftputils.cpp:1667-1740`
`FTPGetIPAndPortFromReply`; uses at `ctrlcon4.cpp:399-410`, `ctrlcon2.cpp:998`, `ctrlcon5.cpp:136`,
`operats7.cpp:260`, `operatsb.cpp:1407` -> `datacon1.cpp:66` `SetPassive` / `:111-130`
`PassiveConnect`; `sockets.cpp:602` (bind `INADDR_ANY`), `sockets.cpp:2309-2320` (`FD_ACCEPT`, the
peer address unused); `ftp3.cpp:515` (active mode is the default). No EPSV and no `getpeername` in
the plug-in. The silent fallback from PASV to PORT (`ctrlcon4.cpp:405-410`) is benign.

## Expected

PASV connects to the control connection's peer address (the reply's IP ignored, as curl and
FileZilla do; an option for the rare server behind broken NAT), port validated; PORT mode accepts
only a peer equal to the control peer (or the proxy when one is used) and keeps listening otherwise;
digit runs are bounded. Direct, SOCKS and HTTP-proxy cases checked; a pure rule in `src/common` with
saltests.

## Notes

Severity 4: no concrete data theft shown; an internal port probe or redirection by a hostile
server, and a race for an off-path attacker in active mode. FTP is plaintext anyway. Re-run the
proxy rows of the related real-server item after this lands.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next

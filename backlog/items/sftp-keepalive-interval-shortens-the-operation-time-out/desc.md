---
title: SFTP: the keepalive interval shortens the operation time-out
type: bug
status: new
severity: 3
area: sftp
source: review:538
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: the keepalive interval shortens the operation time-out

## Problem

With keepalive on (the default is every 60 seconds), a server that needs longer than the keepalive interval to answer one request is reported as timed out, even when the configured operation time-out is longer. The connection is then treated as lost although the server is only slow.

## Evidence

Measured in review 4 of feature 538 with a randomized server that stays silent longer than the interval: the call ends with -9 in libssh2 1.11.1 and in the tree of 538 alike. In src/common/dep/libssh2/src/session.c, function _libssh2_wait_socket, the wait is cut to the time of the next keepalive, and when the socket stays quiet for that long the function returns LIBSSH2_ERROR_TIMEOUT instead of sending the keepalive and waiting on.

## Expected

Only the operation time-out ends a wait. When the next keepalive is due first, it is sent and the wait goes on. A row for it in src/plugins/sftp/test/run_hostile_packets.cmd.

## Log

- 2026-12-23 — created (source review:538)

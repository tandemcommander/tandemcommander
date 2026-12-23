# Implementation Plan: SFTP keeps the operation time-out with keepalive on

**Branch**: `541-sftp-keepalive-timeout` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The wait of the bundled libssh2 (`_libssh2_wait_socket`) takes the smaller of the time to the next keepalive message
and the time left of the operation time-out. Only the second one ends the wait; for the first one the message is sent
and the wait goes on. The time-out is checked on every pass, counted from the last moved channel data, so a slow
transfer is not cut. Maintainer decisions followed: the item is done whole, never split (binding); the other one is
about the procedure.

## Technical Context

**Language/Version**: C (libssh2 1.11.1 with local patches, MSVC v143); Python 3 for the test server
**Primary Dependencies**: none new
**Testing**: `run_hostile_packets.cmd` (new rows), `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd`, `build.cmd`, GUI probe 133
**Target Platform**: Windows 11 x64
**Constraints**: public headers of the library, plug-in interface, settings and texts unchanged; no rule of today may end
a moving operation more often

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - vendored source only |
| II Backward compatibility | PASS - settings and defaults unchanged |
| III Incremental modernization | PASS - one local patch |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - no new text |

Re-checked after the design: PASS.

## Structure

- `src/common/dep/libssh2/src/session.c` - the wait
- `src/common/dep/libssh2/src/transport.c`, `libssh2_priv.h` - when channel data last moved; the direction of a blocked send
- `src/common/dep/libssh2/src/packet.c`, `sftp.c` - the library's own limit of 60 s
- `src/common/dep/libssh2/readme.txt` - the record of the patch
- `src/plugins/sftp/test/` - the rows

No data model and no contract: nothing is stored and no interface changes.

## Complexity Tracking

None.

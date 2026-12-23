# Implementation Plan: The SFTP plug-in is safe against a hostile server

**Branch**: `538-sftp-libssh2-fixes` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The fixes libssh2 made after 1.11.1 in code the plug-in reaches are taken over one by one as recorded local patches
of the vendored copy; the others are recorded with the reason. A hostile SSH server written for the test and a
client whose every allocation ends at an inaccessible page prove them, before and after. Maintainer decisions
followed: the item is done whole, never split (binding); the other one is about the procedure.

## Technical Context

**Language/Version**: C (libssh2, MSVC v143); Python 3 for the hostile server
**Primary Dependencies**: libssh2 1.11.1 vendored, Windows CNG backend, no zlib; the test needs the `cryptography` package
**Testing**: `run_hostile_packets.cmd` (new), `run_hostile_open.cmd`, `run_keyauth.cmd`, `sftp_smoke`, `build_and_run.cmd`, `build.cmd`
**Target Platform**: Windows 11 x64
**Constraints**: public headers of the library, plug-in interface, stored data and texts unchanged; the order of the
offered algorithms unchanged; the plug-in relies on `LIBSSH2_ERROR_BUFFER_TOO_SMALL` of the listing

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - vendored source only, nothing downloaded by the build |
| II Backward compatibility | PASS - correct servers get the same messages; a group below 2048 bits is refused (the request already names 2048) |
| III Incremental modernization | PASS - single patches, no switch to the development version |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - no new text |

Re-checked after the design: PASS.

## Structure

- `src/common/dep/libssh2/src/*.c` - the patches, each marked `Tandem Commander local patch (feature 538)`
- `src/common/dep/libssh2/readme.txt` - what was taken over (upstream commit, advisory) and what not, with reasons
- `src/plugins/sftp/test/` - `hostile_packets.c`, `hostile_packets_server.py`, `run_hostile_packets.cmd`
- `specs/538-sftp-libssh2-fixes/research.md` - the verdict on every later commit that touches a compiled file

## Complexity Tracking

None.

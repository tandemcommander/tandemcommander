# Implementation Plan: SFTP connects to a server that offers only ETM MACs

**Branch**: `564-sftp-etm-macs` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

The plug-in's own list of algorithms gets the two SHA-2 ETM MACs, after the two it has. The bundled library already implements them; feature 538 brought in the
corrections that make them safe. The library learns to say which kind of algorithm a failed negotiation lacks, to refuse a packet whose MAC it could not compute, and
to report a renewal of the keys that failed at once. The regression suite learns ETM. Maintainer decisions of the item: none recorded.

## Technical Context

**Language/Version**: C++20 (plug-in), C (libssh2, test client), Python 3 with `cryptography` (test server), PowerShell 5.1 (GUI probe)
**Primary Dependencies**: libssh2 1.11.1 vendored with local patches, Windows CNG backend, no zlib
**Testing**: `run_hostile_packets.cmd`, `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd`; real OpenSSH in Docker; GUI probe with the portable edition; `build.cmd`; `saltests`
**Target Platform**: Windows 11 x64
**Constraints**: public headers of the library, plug-in interface, stored data, texts of the program and the order of today's algorithms unchanged; `PRIVACY.md` names no MAC and stays
**Scale/Scope**: one list, three small patches of the library, the tests

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - nothing new is downloaded or needed by the build |
| II Backward compatibility | PASS - the client's order decides, the new names are last |
| III Incremental modernization | PASS - single patches, no other version of the library |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - the existing message box with a more precise reason |

Re-checked after the design: PASS.

## Structure

- `src/plugins/sftp/sshalgs.h` (new) - the lists and the function that sets them; used by `session.cpp` and by the test client
- `src/plugins/sftp/session.cpp`, `vcxproj/sftp.vcxproj` (the project has no filters file)
- `src/common/dep/libssh2/src/kex.c`, `misc.c` - the reason of a failed negotiation
- `src/common/dep/libssh2/src/transport.c` - a MAC that could not be computed
- `src/common/dep/libssh2/src/packet.c` - a failed renewal is reported
- `src/common/dep/libssh2/readme.txt` - the patches
- `src/plugins/sftp/test/hostile_packets.c`, `hostile_packets_server.py`, `run_hostile_packets.cmd`
- `specs/564-sftp-etm-macs/probe/` - `openssh564.py` (real OpenSSH), `sftp564_probe.ps1` (the plug-in in the program)

See [research.md](research.md) for the decisions. No data model and no contract: nothing is stored and no interface changes.

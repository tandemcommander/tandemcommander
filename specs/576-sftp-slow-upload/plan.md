# Implementation Plan: SFTP - a healthy slow upload is not given up, and the last narrow gaps of 575

**Branch**: `576-sftp-slow-upload` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/576-sftp-slow-upload/spec.md` (backlog item `sftp-healthy-slow-upload-given-up-and-last-gaps-of-575`)

## Summary

Six points that 575 has left. Points 1 and 2 change how the link decides that a wait brings nothing (`sshlink`); points 3-6 add one comparison each in the
operations (`operats.cpp`). The item has no decisions of the maintainer. The design, and what the two consultants changed in it, is in [research.md](research.md).

## Technical Context

**Language/Version**: C++20 (MSVC v143); Python 3 and PowerShell for tests
**Primary Dependencies**: libssh 0.12.2 (vendored, **not changed**), Windows `SIO_TCP_INFO` (Windows 10 1703 and later; the program needs Windows 11)
**Storage**: no change
**Testing**: `hostile_packets_server.py` (the link with a server that misbehaves), a probe of the program with a server in memory (`probe/`), the probes of 573, 574, 575
**Target Platform**: Windows 11, x64
**Project Type**: plug-in of a desktop program
**Performance Goals**: the speed cases of 574 within 10 %
**Constraints**: no new text for the user, no change of the plug-in interface, of the library, of what goes over the network
**Scale/Scope**: two sources of the plug-in, its test suite, one probe

## Constitution Check

| Principle | How it is kept |
|---|---|
| I Build reproducibility | the library is not touched, no new dependency |
| II Backward compatibility | nothing stored or exported changes |
| III Incremental modernization | functions are changed where they are |
| IV Windows commitment | a system call of Windows 11; without its answer the rule of 575 stays |
| V Plug-in architecture | only the plug-in |
| VI UI consistency | existing texts and boxes |

No violation. The same after the design.

## Project Structure

```text
specs/576-sftp-slow-upload/     spec, plan, research, quickstart, tasks, fix-log, probe/
src/plugins/sftp/sshlink.cpp/.h points 1 and 2
src/plugins/sftp/operats.cpp    points 3-6
src/plugins/sftp/test/          rows of the hostile suite
```

No `contracts/` and no `data-model.md`: nothing outside the plug-in relies on what changes, and no stored data changes.

## Risks

- **A server that brings nothing holds the program longer.** Each way to count has a limit of its own (research 1-3), and every row `crumbs-*` must still end.
- **The speed of uploads**: answers are looked at before each part. Measured with the cases of 574.
- **A move leaves files that it removed before**: only when the disk says that it is another file; "not told" is no difference.

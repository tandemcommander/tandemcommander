# Implementation Plan: SFTP - a sleep of the computer does not end a transfer whose connection works

**Branch**: `577-sftp-sleep-of-computer` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/577-sftp-sleep-of-computer/spec.md` (backlog item `sftp-sleep-of-the-computer-ends-a-transfer`)

## Summary

Two small changes. The link moves its deadline by the time in which nobody looked at the line; two places of the operations compare the identity of the local file.
The item has no decisions of the maintainer. Reasons and alternatives: [research.md](research.md).

## Technical Context

**Language/Version**: C++20 (MSVC v143); Python 3 and PowerShell for tests
**Primary Dependencies**: libssh 0.12.2 (vendored, **not changed**); `src/common/salsamefile.h` (used, not changed)
**Storage**: no change
**Testing**: `hostile_packets_server.py` (the link with a client that is stopped), `probe/sftp577_probe.ps1` (the exchanges, in the program), the probes of 575 and 576
**Target Platform**: Windows 11, x64
**Project Type**: plug-in of a desktop program
**Performance Goals**: nothing in the way of the data changes
**Constraints**: no new text, no change of the plug-in interface, of the library, of what goes over the network
**Scale/Scope**: two sources of the plug-in, its test suite, one probe

## Constitution Check

| Principle | How it is kept |
|---|---|
| I Build reproducibility | no new dependency |
| II Backward compatibility | nothing stored or exported changes |
| III Incremental modernization | functions are changed where they are |
| IV Windows commitment | only the calls used already |
| V Plug-in architecture | only the plug-in |
| VI UI consistency | existing texts and boxes |

No violation. The same after the design.

## Project Structure

```text
specs/577-sftp-sleep-of-computer/   spec, plan, research, quickstart, tasks, fix-log, probe/
src/plugins/sftp/sshlink.cpp        point 1
src/plugins/sftp/operats.cpp        point 2
src/plugins/sftp/test/              rows of the hostile suite
```

No `contracts/` and no `data-model.md`: nothing outside the plug-in relies on what changes, and no stored data changes.

# Implementation Plan: SFTP - "yes to all" for existing files, and no automatic sleep during a transfer

**Branch**: `578-sftp-yes-to-all-no-sleep` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/578-sftp-yes-to-all-no-sleep/spec.md` (backlog item `sftp-yes-to-all-and-no-automatic-sleep-during-a-transfer`)

## Summary

The question about an existing file becomes a window of the plug-in with five buttons, shown through `CSFTPTransfer::Ask`; the worker of a transfer asks Windows to stay awake and takes it back while a question waits and at the end.
It follows both decisions of the maintainer: the "yes to all" button, and no automatic sleep during a transfer. Reasons and alternatives: [research.md](research.md).

## Technical Context

**Language/Version**: C++20 (MSVC v143); Python 3 and PowerShell for tests
**Primary Dependencies**: none new (`SetThreadExecutionState` of kernel32)
**Storage**: no change
**Testing**: harness of the plug-in (the rule of the answers), `probe/sftp578_probe.ps1` in the program, the probes of 575 to 577
**Target Platform**: Windows 11, x64
**Project Type**: plug-in of a desktop program
**Constraints**: no change of the plug-in interface, of stored data; over the network only one more question about a link that an upload writes through
**Scale/Scope**: the plug-in `sftp`, its texts in eleven languages

## Constitution Check

| Principle | How it is kept |
|---|---|
| I Build reproducibility | no new dependency |
| II Backward compatibility | nothing stored or exported changes |
| III Incremental modernization | functions are changed where they are |
| IV Windows commitment | one documented call of Windows |
| V Plug-in architecture | only the plug-in |
| VI UI consistency | look and words of the program's own question |

No violation. The same after the design.

## Project Structure

```text
specs/578-sftp-yes-to-all-no-sleep/      spec, plan, research, quickstart, tasks, fix-log, probe/
src/plugins/sftp/sftputils.h             the rule: what an answer holds for
src/plugins/sftp/dialogs.cpp, lang/      the window and its texts
src/plugins/sftp/operats.cpp             both places that ask
src/plugins/sftp/transfer.cpp            the request to stay awake
translations/, tools/translate/          texts and their places
```

No `contracts/` and no `data-model.md`: nothing outside the plug-in relies on what changes, and no stored data changes.

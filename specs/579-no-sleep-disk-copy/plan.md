# Implementation Plan: Copying on disks - no automatic sleep of the computer while an operation works

**Branch**: `579-no-sleep-disk-copy` | **Date**: 2027-01-02 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/579-no-sleep-disk-copy/spec.md` (backlog item `no-automatic-sleep-during-copying-on-disks`)

## Summary

The progress dialog holds one request to Windows while its worker works, and takes it back while it is paused, waits in the queue, a window over it waits for the user, after *Cancel* and at the end. The worker stays as it is.
It follows the maintainer's decision: no automatic sleep also during the ordinary copying on disks. Reasons and alternatives: [research.md](research.md).

## Technical Context

**Language/Version**: C++20 (MSVC v143)
**Primary Dependencies**: none new (`PowerCreateRequest` of kernel32)
**Storage**: no change
**Testing**: `saltests` (the rule, the request), `probe/awake579_probe.ps1` in the program
**Target Platform**: Windows 11, x64
**Project Type**: desktop program
**Performance Goals**: a few calls for an operation, a question and a pause, none for a file
**Constraints**: no change of the plug-in interface, stored data, texts or network
**Scale/Scope**: one class of the core, one new header

## Constitution Check

| Principle | How it is kept |
|---|---|
| I Build reproducibility | no new dependency |
| II Backward compatibility | nothing stored or exported changes |
| III Incremental modernization | the dialog is changed where it is |
| IV Windows commitment | documented calls of Windows |
| V Plug-in architecture | not touched |
| VI UI consistency | nothing visible changes |

No violation. The same after the design.

## Project Structure

```text
src/common/salkeepawake.h            the rule and the request
src/dialogs.h, src/dialogs.cpp       CProgressDialog: where the state changes
src/saltests/awake579_tests.inc      checks of the rule and the request
specs/579-no-sleep-disk-copy/probe/  the probe
```

No `contracts/` and no `data-model.md`: nothing outside the dialog relies on what changes, and no stored data changes.

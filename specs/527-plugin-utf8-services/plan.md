# Implementation Plan: Plug-in services get UTF-8 or wide variants beside the code-page ones

**Branch**: `527-plugin-utf8-services` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/527-plugin-utf8-services/spec.md`

## Summary

New services are appended to the plug-in interface (version 112), the old ones stay as they are, all plug-ins of the
tree move to the new ones, and the build refuses a call of a replaced service. The contract
([contracts/plugin-api-112.md](contracts/plugin-api-112.md)) is reviewed independently before any code.

Maintainer decisions followed: option B (append, move all plug-ins, old services unchanged); lengths as Windows counts
them (the new folder picker and module list take the caller's space, up to the longest Windows path); one feature, not split.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI; `src/plugins/shared` (SDK)
**Storage**: plug-in configuration (names of conversion tables), read in every earlier spelling
**Testing**: `saltests`, probe plug-ins built for 111 and 112, GUI probes on the hidden desktop
**Target Platform**: Windows 11 x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: no visible change; texts of the FTP windows are refreshed several times a second
**Constraints**: append-only interface; old answers identical; nothing cut; no new UI string
**Scale/Scope**: about 15 services, 12 shipped plug-ins, 6 off or sample ones

## Constitution Check

- I Build reproducibility: a new check in Python (already required) - PASS
- II Backward compatibility: append-only, proved with a plug-in built before the change - PASS
- III Incremental modernization: the old services remain; one plug-in per commit - PASS
- IV Windows: WinAPI only - PASS
- V Plug-in architecture: contract and `architecture/06` first - PASS
- VI UI consistency: no dialog or string changes - PASS

Re-check after the design: unchanged, PASS.

## Project Structure

```text
src/common/salconvname.h             new: names of conversion tables (pure, saltests)
src/plugins/shared/spl_gen.h         new services at the end; encodings of the old ones
src/plugins/shared/spl_gui.h ...     encodings; new progress-bar text service if the inventory confirms it
src/plugins/shared/spl_vers.h        112
src/plugins.h, zip.cpp, codetbl.*, salamdr4/5/6.cpp, plugins2.cpp, gui.cpp    the program's side
src/plugins/<plug-in>/               the callers
tools/check_plugin_services.py, build.cmd
architecture/06-plugin-architecture.md
specs/527-plugin-utf8-services/probe/
```

## Complexity Tracking

None.

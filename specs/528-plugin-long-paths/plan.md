# Implementation Plan: Plug-in file systems and archives work with paths longer than 259 bytes

**Branch**: `528-plugin-long-paths` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/528-plugin-long-paths/spec.md`

## Summary

A plug-in states the size of the paths it takes (interface 113); methods that name the size of their space are added beside
the old ones; the program's wrappers choose the method, and the program keeps plug-in paths in heap buffers. The archive
listing and the enumeration of selected items get a limit per plug-in. The contract
([contracts/plugin-api-113.md](contracts/plugin-api-113.md)) is reviewed independently before any code.

Maintainer decisions followed: functions are only added and older plug-ins load; lengths are counted as Windows counts them;
Windows is supported to its own limit; one feature, not split.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI; `src/plugins/shared` (SDK)
**Storage**: registry (panel paths, tabs, history, hot paths)
**Testing**: `saltests`; GUI probes on the hidden desktop; plug-ins built for 112 in the new program
**Target Platform**: Windows 11 x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: listing an archive of 100,000 members not measurably slower
**Constraints**: append-only interface; nothing cut; no stack overflow from a hostile archive; no new UI string
**Scale/Scope**: about 40 places in the program, 6 file system and 5 archive plug-ins

## Constitution Check

- I Build reproducibility: no new dependency - PASS
- II Backward compatibility: append-only, version and declaration gate, proved with 112 plug-ins - PASS
- III Incremental modernization: one commit per part (interface, program, each plug-in) - PASS
- IV Windows: WinAPI only - PASS
- V Plug-in architecture: contract first, `architecture/06` updated - PASS
- VI UI consistency: no dialog or string changes - PASS

Re-check after the design: unchanged, PASS.

## Project Structure

```text
src/common/salfspathfits.h, sallistingname.h      pure rules, saltests
src/plugins/shared/spl_fs.h, spl_arc.h, spl_com.h, spl_gen.h, spl_vers.h
src/plugins.h, plugins1.cpp                       wrappers and the limits of a plug-in
src/zip.h, zip.cpp                                listing
src/fileswn*.cpp, fileswnd.h, mainwnd*.cpp, stswnd.cpp, shellsup.cpp, salshlib.*, paneltabs.cpp, editwnd.cpp, salamdr3/5.cpp
src/plugins/{zip,7zip,tar,uncab,uniso}            archives
src/plugins/{sftp,ftp,regedt,portables,undelete,folders,demoplug}    file systems
tools/path_buffers.tsv, architecture/06-plugin-architecture.md
specs/528-plugin-long-paths/probe/
```

## Complexity Tracking

None.

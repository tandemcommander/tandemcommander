# Implementation Plan: Plug-in encoding defects fixed and the strict plug-in scan in the build

**Branch**: `522-plugin-encoding-strict` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/522-plugin-encoding-strict/spec.md`

## Summary

Fix the encoding defects of the shipped plug-ins that the plug-in scan reports (the four merged items
plus TAR's identical probe), mark the Git Client askpass sites as false positives with their reason,
and turn the report into a build gate: `check_encoding.py --plugins --strict` fails on an unannotated
finding in a file that a shipped plug-in's project compiles; `build.cmd` runs it after the core's
scan.

Maintainer decisions followed: the item is implemented as one feature, never split (binding). The
"ten attempts / ten reviews" decision is a procedure decision (not followed as a decision; the same
limits apply through the maintainer's batch instruction).

## Technical Context

**Language/Version**: C++20 (MSVC v143), Python 3 (checks)
**Primary Dependencies**: plug-in shared header `splunicode.h` (WTF-8 helpers `SplIsWtf8`,
`SplWToU8`, `SplU8ToW`; features 089, 381); `tools/check_cp_calls.py` (feature 521: which sources the
shipped plug-ins' projects compile)
**Storage**: N/A
**Testing**: `saltests` (header-only rules), hidden-desktop probe `probe/enc522_probe.ps1`, the check's
own self-test and a negative control
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + build tooling
**Performance Goals**: the new build step adds at most a few seconds (it reads `.cpp` files and
project files)
**Constraints**: names never cut; no plug-in interface change; no new UI string
**Scale/Scope**: 5 plug-in source sites (DB Viewer, Renamer, UnISO x3 functions, TAR), 1 helper
(askpass markers), 2 tools files, `build.cmd`

## Constitution Check

- I Build reproducibility: the gate is a deterministic Python check, run on every build like the
  core's; no new dependency. PASS
- II Backward compatibility: names that were read correctly before are byte-identical (strict UTF-8
  is a subset of WTF-8; the code-page fallback is unchanged for everything else). PASS
- III Incremental modernization: small local changes, shared helpers reused. PASS
- IV Windows commitment: WinAPI only. PASS
- V Plugin architecture preservation: no change of `spl_*.h` or the interface version; the new
  helper is header-only in plug-in code. PASS
- VI UI consistency: no new strings or dialogs. PASS

## Project Structure

### Documentation (this feature)

```text
specs/522-plugin-encoding-strict/
├── plan.md, research.md, quickstart.md, contracts/strict-plugin-scan.md
├── fix-log.md, tasks.md
└── probe/  enc522_probe.ps1, img522.py, mkimg522.sh, result_*.txt
```

### Source Code (repository root)

```text
src/plugins/shared/splnameread.h      NEW header-only: SplStoredNameIsU8 (ASCII or WTF-8 -> keep the bytes)
src/plugins/tar/tardll.cpp            ConvertNameToU8 uses it
src/plugins/uniso/uniso.cpp           EnsureU8Name uses it
src/plugins/uniso/hfs.cpp             GetRootName / ListRecord: SplWToU8 (WTF-8, lossless)
src/plugins/uniso/udfiso.cpp          the HFS+ label buffer holds a whole name; refused (no label) when
                                      the folder part would exceed the listing's limit - never cut
src/plugins/dbviewer/fieldlen.h       NEW header-only: DbvSizeTextToW (code-page words + UTF-8 number -> UTF-16)
src/plugins/dbviewer/dialogs.cpp      the length column through ListView_SetItemTextW
src/plugins/renamer/preview.cpp       SplU8ToW first, code-page fallback kept
src/plugins/gitclient/askpass/tcgitaskpass.cpp   encoding-check markers with the reason
tools/check_encoding.py               --plugins --strict: shipped-file set from check_cp_calls
build.cmd                             runs it after the core's scan
src/saltests/saltests.cpp             checks of splnameread.h, fieldlen.h, the HFS+ conversion
```

**Structure Decision**: existing layout; two new header-only rules so that `saltests` can check them
without the plug-ins (feature 381's pattern).

## Phase 0 / Phase 1

See [research.md](research.md) (decisions), [contracts/strict-plugin-scan.md](contracts/strict-plugin-scan.md)
(the check's behaviour), [quickstart.md](quickstart.md) (how to validate). No data model (no stored
data changes).

## Complexity Tracking

None.

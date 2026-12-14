# Implementation Plan: A .gz stored name and tar / cpio member names never leave the target folder

**Branch**: `478-gz-stored-name-escape` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/478-gz-stored-name-escape/spec.md`

## Summary

The TAR plug-in joins two kinds of archive-chosen names to the target folder: the gzip header's
stored original name (a .gz holding plain data) and tar / cpio member names. Measured at 89cbd960:
a stored `..\..\esc478.txt` lands two levels above the target (Unpack and F5); member names keep
`:` (NTFS streams), trailing dots and device names. Two sites, one shared rule:

1. **Stored gzip name** (`src/plugins/tar/fileio.cpp` `CDecompressFile::SetOldName`, the single
   point the stored name enters; its one caller `gzip/gunzip.cpp`): after the name is decoded to
   UTF-8, keep only its last component (after the last `\` or `/`) and clean it by
   `SalArcCleanItemName` (feature 327's one-name rule); a last component that is empty, `.` or
   `..` drops the stored name, so `GetOldName` builds the archive's own name as for a .gz without
   one. The gunzip loop's `:`-only replacement ("FIXME") goes - the rule covers it.
2. **Member and link names** (`src/plugins/tar/untar.cpp` `ReadArchiveHeader`, right after
   `SalTarNormalizeNameU8` for the member name and for the normalized link name): every component
   is cleaned by the same one-name rule, separators (and the trailing folder mark) kept.

New pure functions in `src/common/salarcname.h` (header-only - the tar plug-in compiles no `.cpp`
of `src/common`): `SalArcCleanPathComponentsU8` (per-component cleaning of a normalized `\` path)
and `SalArcStoredFileNameU8` (last component + clean, or "no usable name"). `saltests` checks both,
including a property sweep (no forbidden character, no component ending in a dot or space, no
device component, separators preserved, idempotent, safe names unchanged byte for byte).

Maintainer decisions followed: none (the item has no `## Decisions`). The open decision
`a-gz-file-whose-stored-name-is-too-long-for-windows-refuse` is not touched (the over-255 refusal
of feature 260 stays).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`)
**Primary Dependencies**: none new
**Storage**: n/a
**Testing**: `saltests` (pure rules); hidden-desktop GUI probe `probe/name478_probe.ps1` with
fixtures from `probe/mkname478.py`; regression probes of 306, 308, 309, 396
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-ins (the TAR plug-in, `tar.spl`)
**Performance Goals**: one linear pass per name (names already pass two)
**Constraints**: plug-in ABI unchanged; no UI string; safe names unchanged byte for byte
**Scale/Scope**: 1 header + 3 plug-in sources + saltests

## Constitution Check

- I Build reproducibility: no new dependency - PASS.
- II Backward compatibility: archives with safe names list and extract exactly as before; only
  names Windows cannot hold safely change (they failed, wrote streams or escaped before) - PASS.
- III Incremental modernization: one shared rule reused (087 / 327), no rewrite - PASS.
- IV Windows commitment: the rule is Windows' own naming rule - PASS.
- V Plug-in architecture: plug-in interface untouched; the rule is header-only for plug-ins - PASS.
- VI UI consistency: no new text or dialog - PASS.

Re-checked after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/478-gz-stored-name-escape/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/name-rules.md
├── fix-log.md, closing-report.md
└── probe/ (name478_probe.ps1, mkname478.py, result_*.txt)
```

### Source Code (repository root)

```text
src/common/salarcname.h          # + SalArcCleanPathComponentsU8, SalArcStoredFileNameU8
src/plugins/tar/fileio.cpp       # SetOldName: last component + clean, or the archive's name
src/plugins/tar/gzip/gunzip.cpp  # the ':'-only replacement removed (the rule covers it)
src/plugins/tar/untar.cpp        # member and link names cleaned after normalization
src/saltests/saltests.cpp        # TestArcNames478
```

**Structure Decision**: the existing layout; no new file except the feature's docs and probe.

## Complexity Tracking

None.

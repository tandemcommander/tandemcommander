# Implementation Plan: SFTP view never writes outside the disk cache

**Branch**: `477-sftp-view-cache-escape` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/477-sftp-view-cache-escape/spec.md`

## Summary

F3 on an SFTP file whose server-chosen name holds `\` and `..` writes the server's content outside
`%TEMP%\SALnnnn.tmp\` (measured: overwrite, then deletion at the cache's release). Two layers, as
the item's *Expected* asks:

1. **SFTP** (`src/plugins/sftp/fs.cpp` `ViewFile`): the name in the cache is the remote name
   cleaned by the download rule `SanitizeLocalName` (`operats.cpp`, made callable from `fs.cpp`
   through `operats.h`); the remote path, the cache key and the messages keep the real name.
2. **Core** (`src/cache.cpp` `CDiskCache::GetName` and `CCacheDirData::GetName`): a name in the
   cache that is not one component is refused - new pure rule `SalCacheTmpNameIsOneComponentU8`
   in `src/common/salcachename.h` with `saltests` checks; new internal error code
   `DCGNE_INVALIDNAME`; every caller already treats a NULL answer with `exists == TRUE` as a fatal
   error (no copy, nothing to free).

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`)
**Primary Dependencies**: none new (WinAPI; the SFTP plug-in's libssh2 is untouched)
**Storage**: disk cache in `%TEMP%\SALnnnn.tmp\` (unchanged layout)
**Testing**: `saltests` (pure rule), hidden-desktop GUI probe `probe/sftp477_probe.ps1` with the
paramiko server `probe/dotsftp.py`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-ins
**Performance Goals**: n/a (one linear scan of a name per cache request)
**Constraints**: plug-in ABI unchanged (append-only rule: nothing appended either); no UI string
**Scale/Scope**: 4 source files + 1 header + saltests

## Constitution Check

- I Build reproducibility: no new dependency, vendored tree unchanged - PASS.
- II Backward compatibility: plug-in interface unchanged; the plug-in contract already says the
  name in the cache is "the last part of the original's name" - a name with a path broke that
  contract; one-component names behave as before (FR-006) - PASS.
- III Incremental modernization: a local fix at the cache's one entry point - PASS.
- IV Windows commitment - PASS. V Plugin architecture preservation - PASS (no ABI change).
- VI UI consistency: no new text; the existing failure box is reused - PASS.

Post-design re-check: unchanged - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/477-sftp-view-cache-escape/
├── plan.md, research.md, quickstart.md, data-model.md
├── contracts/cache-name.md
├── fix-log.md
├── probe/ (sftp477_probe.ps1, dotsftp.py, result_*.txt)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salcachename.h       # + SalCacheTmpNameIsOneComponentU8 (pure)
src/cache.h                     # + DCGNE_INVALIDNAME
src/cache.cpp                   # CDiskCache::GetName / CCacheDirData::GetName refuse
src/saltests/saltests.cpp       # + TestCacheTmpName477
src/plugins/sftp/operats.cpp    # SanitizeLocalName no longer static
src/plugins/sftp/operats.h      # its declaration
src/plugins/sftp/fs.cpp         # ViewFile passes the cleaned name
```

**Structure Decision**: existing layout; the rule lives with the cache's other pure rule
(`salcachename.h`, feature 260).

## Complexity Tracking

None.

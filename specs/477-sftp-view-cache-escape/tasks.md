# Tasks: SFTP view never writes outside the disk cache

**Input**: specs/477-sftp-view-cache-escape/ (plan.md, spec.md, research.md, data-model.md, contracts/cache-name.md, quickstart.md)
**Tests**: requested by the item (*Expected*: saltests + a probe with a test SFTP server).

## Phase 1: Setup

- [X] T001 Record the measurement before the fix (probe `before`, commands, results) in specs/477-sftp-view-cache-escape/fix-log.md

## Phase 2: Foundational

- [X] T002 Add the pure rule `SalCacheTmpNameIsOneComponentU8` (contracts/cache-name.md) to src/common/salcachename.h
- [X] T003 Add `TestCacheTmpName477` (every row of the contract's table, also UTF-8 and WTF-8 names) to src/saltests/saltests.cpp and call it from the test list

## Phase 3: User Story 1 - SFTP F3 stays in the cache (P1)

**Independent test**: probe rows ESC, VICTIM, DEEP PASS, CTL PASS.

- [X] T004 [US1] Make `SanitizeLocalName` non-static in src/plugins/sftp/operats.cpp and declare it in src/plugins/sftp/operats.h
- [X] T005 [US1] In src/plugins/sftp/fs.cpp `ViewFile`, pass the cleaned name (`SanitizeLocalName` into a 512-byte buffer, as downloads; a name that does not fit → `ShowTooLongPath`) to `AllocFileNameInCache`; the remote path, cache key and messages keep `file.Name`

## Phase 4: User Story 2 - the cache refuses a name with a path (P2)

**Independent test**: saltests checks of T003; code reading of every `DiskCache.GetName` caller.

- [X] T006 [US2] Add `DCGNE_INVALIDNAME` to src/cache.h
- [X] T007 [US2] Refuse a non-one-component `tmpName` in `CDiskCache::GetName` (before `ContainTmpName`, after the lookup of a known key) and in `CCacheDirData::GetName` in src/cache.cpp
- [X] T008 [US2] Enumerate every `DiskCache.GetName` caller (zip.cpp, fileswn5.cpp, fileswn6.cpp, mainwnd4.cpp) and record in fix-log.md how each handles the new code

## Phase 5: Polish

- [X] T009 Encoding guard `python tools/check_encoding.py --strict` → TOTAL: 0
- [X] T010 `.\build.cmd` → BUILD SUCCEEDED; saltests → 0 failed; negative control (rule returning TRUE) makes the new checks fail
- [X] T011 Probe `after` → all rows PASS; result in specs/477-sftp-view-cache-escape/probe/result_after.txt; negative control (SFTP cleaning removed, core rule kept) shows the core refusal (`Unable to put file to temporary directory.` box, nothing in tc477)
- [X] T012 fix-log.md: after-measurements, findings, Undelete note

## Dependencies

T002 → T003, T007; T004 → T005; T006 → T007; T005 + T007 → T010 → T011.
Parallel: T002/T004/T006 (different files).

## Implementation strategy

MVP = US1 (T004-T005); US2 adds the defence for every plug-in. Both in one build.

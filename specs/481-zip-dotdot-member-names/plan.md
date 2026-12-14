# Implementation Plan: ZIP - a member name never leads outside the target folder

**Branch**: `481-zip-dotdot-member-names` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/481-zip-dotdot-member-names/spec.md`

## Summary

The ZIP plug-in turns a stored member name into the name it shows and uses in one routine,
`CZipCommon::ProcessName` (`src/plugins/zip/common.cpp`). That routine keeps `..`, `.`, trailing dots
and device names, so unpacking joins `../../x` to the target folder and the core resolves the climb
(measured at 1a968776: 3 files written two levels above the target).

The fix moves the routine's text rule (after the code-page / UTF-8 conversion, which stays where it
is) into a pure header-only function `SalZipCleanMemberName` (`src/common/salzipname.h`): the old pass
(leading separators removed, forbidden characters and leading / trailing spaces -> `_`, separators
collapsed, the trailing separator = folder mark) followed by feature 087's `SalArcCleanItemPath`.
`ProcessName` calls it, so every consumer - listing, F3, whole-archive unpack, panel unpack, test,
delete, add / update - sees the cleaned name the panel shows. The output buffers of `ProcessName`
grow to `ZIP_NAME_BUFFER_SIZE` (3 x 64 KiB: room for the cleaned name, which can be longer than the
stored one, plus the function's scratch) so the cleaning never cuts a name.

At the join in `CZipUnpack::ExtractSingleFile` (the security boundary) the member path is checked
again with `SalZipMemberPathIsSafe` (= `SalArcCleanItemPath` leaves it unchanged); a path that is not
safe is refused with the plug-in's existing "Incorrect data format." error (Skip / Skip all / Cancel)
and nothing is written. Identity is untouched: panel items carry the member's central-directory index,
so two members of one cleaned name stay apart for delete and extract; add / update keeps feature 110's
question-per-member rule.

Maintainer decisions followed: none (the item has none). Autonomous choices are in the spec's
*Clarifications* (clean in the one routine; collisions as 087 / 110; refuse at the join; listing time
within 10%).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; `src/common/salarcname.h` (087), `src/common/salzipname.h` (110)
**Storage**: N/A (archives are read; rewritten only by the existing delete / add code)
**Testing**: `saltests` (new `zipname481_tests.inc`: the rule, a copy of the old pass as reference,
hostile corpus, idempotence, folder mark, buffer bound, random parity for safe names); hidden-desktop
probe `zip481_probe.ps1` (6 rows) before / after; a timing harness for SC-006; a one-off mutant build
(cleaning removed from `ProcessName`) to show the join check refuses
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in DLL (`zip.spl`)
**Performance Goals**: archive opening at most 10% slower for 100,000 members (SC-006)
**Constraints**: the ZIP plug-in cannot compile a shared `.cpp` (header-only rules); no plug-in ABI
change; no UI string change (reuse `IDS_ERRFORMAT`); never cut a name
**Scale/Scope**: one routine, seven buffer allocations, one join check; ~6 source files of the plug-in,
one shared header, one test file

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Status |
|---|---|
| I Build reproducibility | PASS - no new dependency, vendored code untouched, MSBuild only |
| II Backward compatibility | PASS - safe names byte for byte as before (FR-007, saltests parity); archives are never rewritten by listing; only unsafe names change, which is the fix |
| III Incremental modernization | PASS - one routine moved into a tested pure header; no rewrite |
| IV Windows commitment | PASS - the rule is Windows' file-name rule (device names, trailing dots) |
| V Plugin architecture preservation | PASS - internal to the ZIP plug-in; `spl_*.h` and `LAST_VERSION_OF_SALAMANDER` unchanged |
| VI UI consistency | PASS - names shown and created as by the 7-Zip and UnISO plug-ins (087); existing error box reused |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/481-zip-dotdot-member-names/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/zip-member-names.md
├── probe/ (mkdotdot481.py, zip481_probe.ps1, timing481.cpp, results)
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salzipname.h          + SalZipCleanMemberName, SalZipMemberPathIsSafe, SALZIP_CLEAN_NAME_SIZE
src/plugins/zip/typecons.h       + ZIP_NAME_BUFFER_SIZE
src/plugins/zip/common.cpp       ProcessName calls SalZipCleanMemberName; MatchFiles buffer
src/plugins/zip/common.h         ProcessName's contract comment
src/plugins/zip/list.cpp         listing buffer
src/plugins/zip/extract.cpp      FindFile / MatchFilesToMask buffers; join check in ExtractSingleFile
src/plugins/zip/del.cpp          buffer
src/plugins/zip/add.cpp          buffer
src/saltests/zipname481_tests.inc + included from saltests.cpp
```

**Structure Decision**: the rule lives beside feature 110's ZIP name rules (`salzipname.h`, already
included by the plug-in and saltests) and reuses 087's `SalArcCleanItemPath`; no new file in the
plug-in.

## Complexity Tracking

No constitution violation.

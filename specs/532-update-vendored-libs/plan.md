# Implementation Plan: Current releases of the bundled zlib, SQLite and libssh2

**Branch**: `532-update-vendored-libs` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

Replace the vendored sources with the released files of zlib 1.4 and SQLite 3.55.0, stamp libssh2 with the
1.11.1 release's own version header (its code already is that release plus the recorded local patches), and
make every document and version resource name what is compiled. Maintainer decisions followed: the item is
done whole, never split.

## Technical Context

**Language/Version**: C (libraries), C++20, MSVC v143, MSBuild
**Primary Dependencies**: the three libraries themselves; no new one
**Testing**: `saltests`, `src/plugins/sftp/test/*`, GUI probes on the hidden desktop
**Target Platform**: Windows 11 x64
**Constraints**: plug-in interface unchanged (`spl_zlib.h`, 113); build options unchanged; zero warnings new to the build

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - sources stay in the tree; origin, checksum and update steps in each `readme.txt` |
| II Backward compatibility | PASS - `CSalZLIB` and its return codes unchanged; `sqlite.dll` exports the same functions |
| III Incremental modernization | PASS - library files only, no restructuring |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface 113 unchanged |
| VI UI consistency | n/a - no UI change |

Re-checked after the design: PASS.

## Structure

- `src/common/dep/zlib/` - 21 files replaced from the 1.4 tarball, `LICENSE` and `readme.txt` added
- `src/common/dep/sqlite/sqlite3.c`, `src/plugins/shared/sqlite/sqlite3.h` - 3.55.0; `readme.txt` rewritten
- `src/vcxproj/sqlite/sqlite.rc` - the version resource
- `src/common/dep/libssh2/include/*.h` - the release tarball's headers; `readme.txt`
- `tools/check_vendored_versions.py` + its test - the documents and the sources must agree (run by `build.cmd`)
- `doc/third_party.txt`, `architecture/04`, `12`, `13`, `PRIVACY.md`, `CHANGELOG.md`
- `src/saltests/` - zlib checks; `specs/532-*/probe/` - Google Drive probe

## Complexity Tracking

None.

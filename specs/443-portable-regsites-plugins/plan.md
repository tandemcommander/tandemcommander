# Implementation Plan: The portable registry-site check also scans the plug-ins

**Branch**: `443-portable-regsites-plugins` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/443-portable-regsites-plugins/spec.md`

## Summary

`tools/check_portable_regsites.py` (feature 428) gets a wider scan list - every `.c/.cpp/.h`
under `src/plugins` (recursive) and `src/common/*.h` - and counts `RegOpenCurrentUser` as a site
besides the `HKEY_CURRENT_USER` token. Every current plug-in site gets a `// portable: <reason>`
marker on its line (12 sites in 5 files). A `--root <dir>` option lets a new unit test
(`tools/test_check_portable_regsites.py`) run the check on fixture trees; the test is the
negative control against the check of f257310a. On the way: the Registry Editor plug-in's
`OpenActiveFolder` writes `LastKey` only through a key it really created.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: Python 3 (the check, its test); C++20 MSVC v143 (markers, one fix in regedt)
**Primary Dependencies**: none (standard library only)
**Storage**: N/A
**Testing**: `python -m unittest tools/test_check_portable_regsites.py`; `build.cmd` (runs the check)
**Target Platform**: Windows 11 build machine
**Project Type**: build tooling + plug-in sources
**Performance Goals**: the check on the full tree within 2 s (SC-005)
**Constraints**: same marker rule and output format as 428; `--help` unchanged in spirit
**Scale/Scope**: ~1,500 plug-in source files scanned; 12 sites marked; 1 small code fix

## Constitution Check

- I. Build Reproducibility: the check stays deterministic (sorted walk); no new dependency. PASS
- II. Backward Compatibility: no behaviour change of the program or plug-ins (comments only, plus
  a failure path that no longer writes through an invalid handle). PASS
- III. Incremental Modernization: small, testable step. PASS
- IV. Windows Platform Commitment: unaffected. PASS
- V. Plugin Architecture Preservation: no ABI or interface change. PASS
- VI. UI Consistency: no UI change, no strings. PASS

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/443-portable-regsites-plugins/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/check-cli.md
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
tools/check_portable_regsites.py          # wider scan, RegOpenCurrentUser, --root
tools/test_check_portable_regsites.py     # new unit test (fixture trees in a temp folder)
src/plugins/mdview/viewer.cpp             # marker
src/plugins/pictview/render2.cpp          # marker (user's request)
src/plugins/regedt/fs.cpp                 # marker
src/plugins/regedt/fs5.cpp                # markers; OpenActiveFolder fix
src/plugins/zip/iosfxset.cpp              # marker
build.cmd                                 # comment of the check's step names plug-ins
```

**Structure Decision**: the check stays one script; the test sits next to it in `tools/`.

## Complexity Tracking

None.

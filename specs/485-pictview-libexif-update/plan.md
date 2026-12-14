# Implementation Plan: PictView's Exif library brought up to date (libexif 0.6.26)

**Branch**: `485-pictview-libexif-update` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/485-pictview-libexif-update/spec.md`

## Summary

EXIF.DLL (PictView's Exif reader, `src/plugins/pictview/exif`) compiles libexif 0.6.20 plus a few
2010-2011 commits; three 2012 CVEs reproduce at HEAD under an ASan harness and a mutation run over
real photos crashes within ~1,000 mutants. The vendored `libexif/` folder is replaced by upstream
libexif **0.6.26** (tag `v0.6.26`, commit `b2edc5a8adf4d1b79ce9413a9c9d8f3ab871c082`) and the local
patches are re-applied where still needed; EXIF.DLL's own code (`exif.c`, `libjpeg/`,
`Translation.cpp`, `exif.def`) keeps its exports and ordinals.

**Maintainer decisions followed**: none - the item has no `## Decisions` section.
**The run's own choices** (spec *Clarifications*): option (a) of the item (update the library, keep
the window as it is - conservative); version 0.6.26 instead of 0.6.25 (three later CVEs fixed);
the upstream Apple maker note module (switched off upstream) not vendored; each old local change
re-applied only where the new code needs it, all listed; stored highlight numbers keep their
meaning (compared on the real set).

## Technical Context

**Language/Version**: C (libexif, EXIF.DLL), C++20 for the plug-in; MSVC v143
**Primary Dependencies**: libexif 0.6.26 (vendored, LGPL-2.0-or-later), nothing new
**Storage**: N/A (the Exif highlights of the plug-in configuration keep their numbers)
**Testing**: own ASan harness (`probe/exif_asan_harness.c`, crafted inputs
`probe/make_cve_inputs.py`, mutation run over `ianare/exif-samples`), old/new listing comparison
(`probe/compare_listings.py`), the GUI probes of 132 (`thumb132_probe.ps1`) and 267
(`pv267_probe.ps1`), a new GUI probe opening crafted photos' Exif window (`probe/pv485_probe.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in DLL
**Performance Goals**: no change measurable (the window lists < 300 entries)
**Constraints**: exports and ordinals @1-@8 unchanged; texts keep the translation hook; no network
**Scale/Scope**: ~60 vendored files replaced, `exif.vcxproj` (+filters) file list, `exif.h` /
`exif.def` version, `doc/third_party.txt`, a `VENDORED.md` record

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | the library stays vendored in the tree, no package manager; the record names the upstream commit |
| II Backward compatibility | EXIF.DLL's eight exports, names, ordinals and signatures unchanged; an older pictview.spl loads the new DLL |
| III Incremental modernization | one library replaced; EXIF.DLL's own code untouched except the version number |
| IV Windows commitment | MSVC build only |
| V Plugin architecture | no plug-in API change (`spl_*.h`, `LAST_VERSION_OF_SALAMANDER` untouched) |
| VI UI consistency | the Exif window unchanged; no resource or string change |

Gate: PASS (pre- and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/485-pictview-libexif-update/
├── plan.md, research.md, data-model.md, quickstart.md, contracts/exif-dll-exports.md
├── fix-log.md, closing-report.md
├── tasks.md
└── probe/   exif_asan_harness.c, build_harness.ps1, make_cve_inputs.py, compare_listings.py,
             pv485_probe.ps1, result_*.txt
```

### Source Code

```text
src/plugins/pictview/exif/
├── libexif/            replaced by upstream 0.6.26 (+ local patches, VENDORED.md)
├── exif.h, exif.def    EXIF_DLL_VERSION 8 -> 9
├── exif.c, Translation.cpp, libjpeg/   unchanged unless the new headers need it
src/plugins/pictview/vcxproj/exif/exif.vcxproj (+ .filters)   new file list (exif-gps-ifd.c, ...)
doc/third_party.txt     libexif: version 0.6.26, copyright line
```

**Structure Decision**: the existing EXIF.DLL project; the library folder keeps its path.

## Complexity Tracking

None.

# Implementation Plan: ISO plug-in keeps a multi-session image whose earlier session holds an HFS+ / UDF part when session folders are off

**Branch**: `509-uniso-flat-earlier-hfs` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/509-uniso-flat-earlier-hfs/spec.md`

## Summary

With "Show Session As Directory" off, `CISOImage::ListTracks` (`src/plugins/uniso/isoimage.cpp`, the
`else` branch) lists only the last data track and marks every other track of a multi-session image
`SAL_ISO_TRACK_NOT_TRIED` - which never marks the listing incomplete for a data track. An earlier track
with an HFS+ / UDF / APFS / Xbox part is in no listing, and a whole unpack with "Delete archive after
unpacking" deletes the image (measured at e983772a: `iso505_probe` R-FLAT). The fix:

1. A pure rule in `src/common/salisotrack.h` (FR-004): a track's file system parts as a mask
   (`SAL_ISO_PARTS_NONE` raw / audio / unknown, `SAL_ISO_PARTS_ISO9660`, `SAL_ISO_PARTS_OTHER` UDF / HFS+ /
   APFS / Xbox), and `SalIsoFlatTrackOutcome(sessions, parts)`: the outcome of a track the flat listing
   does not list - `SAL_ISO_TRACK_LEFT_OUT` for any part outside ISO 9660 (or a mask with unknown bits),
   `SAL_ISO_TRACK_NOT_TRIED` for ISO 9660 only in an image of more than one session, and for no part
   (raw / audio / unknown, decided by `SalIsoTrackMarksListing` from the kind as today); in an image of one
   session every track with a file system part is left out (334 review 2, unchanged).
2. A static mapping `FlatParts(ETrackFSType)` in `isoimage.cpp` (as 505's `IsoReaderKind`): every enum
   value named, `default` -> `SAL_ISO_PARTS_OTHER` (fails closed, FR-003).
3. The flat branch's loop uses `SalIsoFlatTrackOutcome(Session.Count, FlatParts(FSType))` instead of
   `Session.Count <= 1 && FSType != fsData`.

Mapping of the old expression (unchanged cases): one session - fsData -> NOT_TRIED (old: NOT_TRIED),
any other -> LEFT_OUT (old: LEFT_OUT; audio / unknown give NONE -> NOT_TRIED, but their kind marks the
listing in both outcomes, so the mark is the same); several sessions - fsData / audio / unknown /
fsISO9660 -> NOT_TRIED (old: NOT_TRIED). Changed: several sessions, a type with a UDF / HFS+ / APFS / Xbox
part -> LEFT_OUT (old: NOT_TRIED).

Maintainer decisions followed: none (the item has none). Answers of the run: mark, never list (Clarifications).

No UI string, no plug-in API change, no stored data, no network, no `PRIVACY.md` claim.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new (plug-in `uniso`, header `src/common/salisotrack.h`)
**Storage**: N/A
**Testing**: `saltests` (new `TestIsoFlatTrack_509`), hidden-desktop probe `specs/509-uniso-flat-earlier-hfs/probe/iso509_probe.ps1`
(built on `iso505_probe.ps1`, its seeds and `img505.py`), regression probes `regress505.ps1` with main's plug-in
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: N/A (one switch per track at listing)
**Constraints**: the listing shown, boxes and messages unchanged; plug-in ABI untouched
**Scale/Scope**: one function branch, one header rule

## Constitution Check

- I Build reproducibility: no new dependency, header-only rule - PASS.
- II Backward compatibility: no setting, data or ABI change; behaviour changes only in the data-losing case - PASS.
- III Incremental modernization: a minimal change at the site - PASS.
- IV Windows commitment: N/A - PASS.
- V Plugin architecture preservation: the plug-in's own code only - PASS.
- VI UI consistency: no UI change - PASS.

Re-check after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/509-uniso-flat-earlier-hfs/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── fix-log.md, closing-report.md
└── probe/ (iso509_probe.ps1, results, regression results)
```

### Source Code (repository root)

```text
src/common/salisotrack.h          # SAL_ISO_PARTS_*, SalIsoFlatTrackOutcome
src/plugins/uniso/isoimage.cpp     # FlatParts, CISOImage::ListTracks flat branch
src/saltests/saltests.cpp          # TestIsoFlatTrack_509
```

**Structure Decision**: existing files only.

## Complexity Tracking

None.

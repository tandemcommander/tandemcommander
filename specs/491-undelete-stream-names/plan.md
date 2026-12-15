# Implementation Plan: Undelete never writes a crafted NTFS stream outside the cache or the restore target

**Branch**: `491-undelete-stream-names` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/491-undelete-stream-names/spec.md`

## Summary

`CPluginFSInterface::CopyFile` (`src/plugins/undelete/fs2.cpp`) writes every data stream of a deleted
file by appending `':' + DSName` to the target (the disk-cache name on F3, `<target>\<name>` on a
restore). `DSName` is the attribute's name read from the image, unchecked; Win32 path normalization
turns `<name>:\..\..\x` into a file two folders up.

Approach: one pure rule `SalUndeleteStreamNameUsableU8` in the header-only
`src/common/salundeletedisk.h` (feature 489's rule header of the plug-in): empty, `\`, `/`, `:` are
refused (first defined as feature 477's one-name rule, which also refuses names only of dots and spaces;
review 1 measured that such names stay streams of the file - every write opens the extended-length form -
and the rule now accepts them). `CopyFile` decides every named stream while it collects the streams, before
anything is written: a refused stream is reported with the core's `DialogError`
(`BUTTONS_SKIPCANCEL`, the file name `<source>:<stream>`, new text `IDS_BADSTREAMNAME`) - *Skip*
leaves it out, *Skip all* sets `SkipAllBadStreamNames` for the operation, *Cancel* ends the copy
(nothing of that file is written yet). The kept streams are copied as before (the file times are set
on the last kept stream). When no stream is left, nothing is written: on F3 `CopyFile` returns FALSE
(no viewer, the cache entry released as for a failed copy), on a restore TRUE (the operation goes on).
The encrypted route's EFS raw-data enumeration (`library/stream.h`) leaves out the same names; the
_DEBUG-only `TestUndeleteOnExistingFile` skips them.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; the core's plug-in services `DialogError`, `SafeFileCreate`
**Storage**: N/A
**Testing**: `saltests` (`TestUndeleteStreamName491`: the rule over a corpus, equal to the 477 rule);
hidden-desktop GUI probe `probe/undel491_probe.ps1` (fixtures `make_images491.py` on feature 489's NTFS
image writer) - before 19 / 13 FAIL
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`undelete.spl`)
**Performance Goals**: no measurable change (one scan of each stream name)
**Constraints**: valid streams copied byte for byte as before; no plug-in ABI or configuration change;
one new UI string (`IDS_BADSTREAMNAME` = 106, a free slot in the string bundle of 96..111) - two-stage
`.slt` refresh of the module `undelete`
**Scale/Scope**: `src/common/salundeletedisk.h`, `src/plugins/undelete/fs2.cpp`, `fs1.cpp` or
`undelete.h` (the skip-all flag), `library/stream.h`, `undelete.rh2`, `lang/lang.rc2`, saltests

## Constitution Check

- Build reproducibility: no new dependency, no build change - PASS
- Backward compatibility: well-named streams restored as before (probe ok rows, CONTENT rows) - PASS
- Incremental modernization: a minimal change in the existing copy routine; the rule shared with 477 - PASS
- Windows commitment: Win32 path rules are the reason of the rule - PASS
- Plugin architecture preservation: no change to `spl_*.h` or `LAST_VERSION_OF_SALAMANDER` - PASS
- UI consistency: the box is the core's standard Skip / Skip all / Cancel error box Undelete already
  uses for a target path it cannot write - PASS

## Project Structure

### Documentation (this feature)

```text
specs/491-undelete-stream-names/
├── plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/stream-name.md      # the rule and where the plug-in applies it
└── probe/
    ├── make_images491.py         # NTFS images with crafted stream names (on 489's writer)
    └── undel491_probe.ps1        # GUI probe on the hidden desktop
```

### Source Code (repository root)

```text
src/common/salundeletedisk.h            # SalUndeleteStreamNameUsableU8
src/plugins/undelete/fs2.cpp            # CopyFile: decide streams before writing; TestUndeleteOnExistingFile
src/plugins/undelete/undelete.h, fs*.cpp # SkipAllBadStreamNames, reset with SkipAllLongPaths and on F3
src/plugins/undelete/library/stream.h   # EFS raw import leaves refused names out
src/plugins/undelete/undelete.rh2       # IDS_BADSTREAMNAME 106
src/plugins/undelete/lang/lang.rc2      # its English text
src/saltests/undel491_tests.inc, saltests.cpp
translations/*/undelete.slt (.origin)   # the refresh
```

**Structure Decision**: the rule joins the plug-in's existing rule header so the plug-in and saltests
share it; the core is not touched.

## Complexity Tracking

None.

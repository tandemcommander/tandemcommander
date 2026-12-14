# Implementation Plan: The ISO plug-in's DMG reader refuses crafted ADC blocks, property lists and block tables

**Branch**: `475-uniso-dmg-adc-bounds` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/475-uniso-dmg-adc-bounds/spec.md`

## Summary

The DMG reader of the ISO plug-in (`src/plugins/uniso/dmg.cpp`) decodes ADC blocks, reads the property
list and builds the block table from values of the file without bounds. A new header-only
`src/common/saldmg.h` holds the pure rules - the bounded ADC decoder `SalAdcDecode`, the property-list
range `SalDmgPlistRange`, the `mish` record length `SalDmgMishBlockCount` and the block check
`SalDmgBlockValid` - and `dmg.cpp` / `BlockedFile.cpp` use them: a refused ADC block shows a new
message `IDS_ERR_BF_ADC` and is not cached, a refused property list or block table shows the existing
`IDS_ERR_DMG_PLIST`. `saltests` covers each rule; probe `dmg475_probe.ps1` covers 17 images.

The item has no maintainer decisions; the plan follows the run's own clarifications of the spec.

## Technical Context

**Language/Version**: C++20 (MSVC v143), x64
**Primary Dependencies**: none new (zlib / bzip2 through the core's `SalZLIB` / `SalBZIP2`, unchanged)
**Storage**: N/A
**Testing**: `saltests` (pure rules), hidden-desktop GUI probe (`tools/run_on_hidden_desktop.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`uniso.spl`)
**Performance Goals**: decoding speed as before (one bounds check per token; `memcpy` for non-overlapping copies kept)
**Constraints**: plug-in ABI unchanged; header-only for the plug-in (`src/common` is on uniso's include path - `salisotrack.h` precedent)
**Scale/Scope**: 2 source files of the plug-in, 1 new header, 1 string, saltests, 1 probe

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency, header-only rule; PASS |
| II Backward compatibility | valid images open as before (probe V-rows); no configuration or ABI change; PASS |
| III Incremental modernization | the upstream reader stays, only bounds added; PASS |
| IV Windows commitment | PASS |
| V Plugin architecture | no change to `spl_*.h`, `LAST_VERSION_OF_SALAMANDER` unchanged; PASS |
| VI UI consistency | the new message follows the ZLIB / BZIP2 messages' wording; translated by the run (§2.13); PASS |

No public claim (`PRIVACY.md`) is touched: nothing stored, no network.

## Project Structure

### Documentation (this feature)

```text
specs/475-uniso-dmg-adc-bounds/
├── plan.md, research.md, data-model.md, quickstart.md, contracts/saldmg.md
├── fix-log.md, closing-report.md (at closing)
└── probe/ (img475.py, dmg475_probe.ps1, big475.txt, results)
```

### Source Code

```text
src/common/saldmg.h                    new: the pure rules
src/plugins/uniso/dmg.cpp              CDMGFile ctor (plist, table), CADCBlock ctor (decoder), UnBase64
src/plugins/uniso/BlockedFile.cpp      LoadBlock: ADC block checked with IsOK like ZLIB / BZIP2
src/plugins/uniso/uniso.rh2            IDS_ERR_BF_ADC 1081
src/plugins/uniso/lang/lang.rc2        its English text
src/saltests/saltests.cpp              TestDmgAdc475
translations/*/uniso.slt               the refresh of §2.13
```

**Structure Decision**: the existing plug-in layout; the rules in `src/common` per the standing rule.

## Complexity Tracking

None.

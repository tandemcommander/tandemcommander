# Implementation Plan: ZIP - a crafted Shrink member stays inside the decoder's tables

**Branch**: `480-zip-unshrink-bounds` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/480-zip-unshrink-bounds/spec.md`

## Summary

The ZIP plug-in's Unshrink (method 1) decoder - Info-ZIP 5.20 `unshrink.c` 1.21 - trusts the stream: the
code size grows without a cap, the chain walk has no stack bound (a loop writes below the stack area and past
the 64 KiB work block), and the free-code search runs past the parent table when the dictionary is full
(measured: 256 KiB written below the window then an access violation; a hang; a write 4 KiB before the
window; a code read 32 KiB before it). The decoder moves into a header-only `src/common/salunshrink.h`
(`SalUnshrink`), written with `int` codes and Info-ZIP 6.0's checks - code size <= 13, code < 8192, chain
bounded by the stack, no chain through a free node, no new code when the dictionary is full - while keeping
5.20's valid-stream behaviour (partial clear over 257..8191, unknown escapes ignored, KwKwK for any free code,
the end-of-stream handling). The plug-in's `Unshrink` becomes a thin adapter over the plug-in's input and
output managers, and `UnShrinkFile` reports a refused stream through the existing data-error path (Skip /
Cancel). saltests (`unshrink480_tests.inc`) check every refusal, guard zones, a reference encoder's valid
streams against the new decoder and an instrumented copy of the old one, and a 10,000-stream random campaign.
A probe builds ZIP archives (valid and crafted method-1 members), cross-checks the valid ones with 7-Zip
(`7z t`) and drives the program on the hidden desktop. A short mutation pass over Explode / Reduce /
Deflate64 runs in a guarded harness.

Maintainer decisions followed: none recorded for the item.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; 7-Zip 7z.exe (installed) as an independent test oracle only
**Storage**: N/A
**Testing**: saltests (`src/saltests`), harnesses under `specs/480-zip-unshrink-bounds/probe/`, a hidden-desktop
GUI probe (`tools/run_on_hidden_desktop.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (ZIP, `zip.spl`)
**Performance Goals**: constant extra work per code (FR-010)
**Constraints**: header-only shared rule (ZIP cannot compile `src/common/*.cpp`); plug-in ABI untouched; no new
UI string
**Scale/Scope**: one decoder (about 300 lines), its one caller

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; the header is in the tree; tests in saltests |
| II Backward compatibility | valid streams decode byte-identically (old decoder, 7-Zip, round trip); only crafted streams change from memory corruption / garbage to a data error |
| III Incremental modernization | one decoder replaced behind the same function and caller |
| IV Windows commitment | unchanged |
| V Plugin architecture preservation | `spl_*.h` and `LAST_VERSION_OF_SALAMANDER` untouched; change inside `zip.spl` |
| VI UI consistency | the existing data-error message; no new string, no translation refresh |

Gate: PASS (re-checked after design: PASS).

## Project Structure

### Documentation (this feature)

```text
specs/480-zip-unshrink-bounds/
├── plan.md, research.md, data-model.md, quickstart.md, fix-log.md
├── contracts/salunshrink.md
├── probe/before/            # the HEAD measurement harness (verbatim old decoder)
├── probe/mkshrink480.cpp    # writes the probe's ZIP archives (valid + crafted method-1 members)
├── probe/zip480_probe.ps1   # hidden-desktop GUI probe
├── probe/mutate480/         # the mutation pass harness over explode / unreduce / inflate64
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salunshrink.h            # NEW: SalUnshrink, the bounded decoder (header-only)
src/plugins/zip/unshrink.cpp        # adapter: input/output managers -> SalUnshrink; 3 = bad data
src/plugins/zip/extract.cpp         # UnShrinkFile: case 3 -> IDS_ERRCOMPDATA via ProcessError
src/saltests/unshrink480_encoder.inc  # NEW: reference Shrink encoder (tests and the probe generator)
src/saltests/unshrink480_tests.inc  # NEW: TestUnshrink480
src/saltests/saltests.cpp           # include + call
```

**Structure Decision**: the project's pattern for pure decoder rules (475 `saldmg.h`, 471): a header in
`src/common/` included by the plug-in and saltests.

## Complexity Tracking

None.

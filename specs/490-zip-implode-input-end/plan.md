# Implementation Plan: ZIP decoders stop at the end of a member's compressed data

**Branch**: `490-zip-implode-input-end` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/490-zip-implode-input-end/spec.md`

## Summary

The ZIP plug-in's input refill routines (`Refill` in `extract.cpp`, `VerifyRefill` in `extract.cpp`,
`InflateBufferRefill` in `common.cpp`) report the end of the data or an input error but leave
`NextByte` / `BytesLeft` where they were; `NextByte()` then decrements `BytesLeft` (0 wraps) and reads on
behind the 16 KiB buffer. Explode ignores `IDS_EOF`, so it reads until the declared size is produced.

Approach: one plug-in function `InputAtEnd(decompress, error)` (`inflate.cpp`, declared in `inflate.h`)
sets the error and points the input at a small read-only zero block (`INPUT_END_PAD` = 4 bytes). Every
refill routine calls it on every path that does not hand out new data. Explode's `NEEDBITS` returns 4 for
any input error, and for `IDS_EOF` once the decoder has used the whole zero block (at most 3 look-ahead
bytes - a valid stream needs at most 2). Inflate, Unreduce and Unshrink keep stopping at the first error.
`ExplodeFile` already maps 4 + `IDS_EOF` to the *Error in compressed data* box.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; the ZIP plug-in's Info-ZIP-derived decoders
**Storage**: N/A
**Testing**: the feature 480 AddressSanitizer harness (copied to `probe/mutate490/`, its refill calling the
plug-in's `InputAtEnd`), a valid-Implode corpus from a test encoder confirmed by 7-Zip, a hidden-desktop
GUI probe `zip490_probe.ps1` (built on `zip480_probe.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`zip.spl`)
**Performance Goals**: no measurable change (one extra compare in Explode's `NEEDBITS` only when an error is set)
**Constraints**: valid members byte-identical; no plug-in ABI, UI string or configuration change
**Scale/Scope**: `src/plugins/zip/` - `inflate.h`, `inflate.cpp`, `explode.cpp`, `extract.cpp`, `common.cpp`

## Constitution Check

- Build reproducibility: no new dependency, no build change - PASS
- Backward compatibility: valid members of every method extract as before (FR-004/FR-005, probe VALID rows) - PASS
- Incremental modernization: minimal change inside the legacy decoders - PASS
- Windows commitment, UI consistency: the existing message is reused - PASS
- Plugin architecture preservation: no change to `spl_*.h` or `LAST_VERSION_OF_SALAMANDER` - PASS

## Project Structure

### Documentation (this feature)

```text
specs/490-zip-implode-input-end/
├── plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/input-end.md       # the plug-in-internal end-of-input contract of the decoders
└── probe/
    ├── mutate490/               # ASan harness (from 480) + runner + valid-Implode corpus
    ├── mkimplode490.py          # test Implode encoder (fixtures), confirmed by 7z t
    └── zip490_probe.ps1         # GUI probe on the hidden desktop
```

### Source Code (repository root)

```text
src/plugins/zip/
├── inflate.h      # INPUT_END_PAD, InputAtEnd() declaration
├── inflate.cpp    # InputAtEnd(), the zero block
├── explode.cpp    # NEEDBITS: stop at IDS_EOF once the zero block is used up
├── extract.cpp    # Refill(), VerifyRefill() call InputAtEnd on every non-data path
└── common.cpp     # InflateBufferRefill() calls InputAtEnd
```

**Structure Decision**: the change stays inside the ZIP plug-in; the rule operates on the plug-in's own
`CInputManager` and is tested by compiling the real decoders verbatim (research R3).

## Complexity Tracking

None.

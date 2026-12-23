# Research: PictView refuses image sizes it cannot hold

## R1 Where a wrapped size can reach something

Measured by `probe/bufharness.cpp` at b8b08e795 (numbers in `fix-log.md`).

| Place | Before | Guarded by |
|---|---|---|
| `DecodeFrame`, `DecodeSourceToDib` | `w * 4 * h` | `CreateDIBSection` refuses above 2^31 bytes, so it is never wrong in practice |
| `TryReducedDecode` | `w * bpp`, `stride * h`, `malloc(size)` | only the decoder's own check |
| `LoadThumbnail` limit | `Height * Width`, `limit * 1024 * 1024` | nothing; the decode then fails |
| Image Information | `BytesPerLine * Height`, printed with `%d` | nothing; a wrong number is shown |
| `OpenFromCallbacks` | `cap * 2`: 0 after 2 GB, `realloc(buf, 0)` frees, then `free` again | all callers give the size, so the doubling is not reached |

## R2 The rule

- **Decision**: `SalImageBufferSize(w, h, bpp, &stride, &size)` in `src/common/salimagebuf.h`: rows aligned to 4
  bytes, computed in 64 bits, refused when zero or when the stride or the size exceeds 32 bits.
- **Rationale**: WIC takes `UINT` sizes; a size that fits is passed unchanged. The engine keeps refusing above 2 GB
  through `CreateDIBSection`; that limit is not copied, it belongs to Windows.
- **Alternatives**: decoding in strips (would open larger pictures: a feature, not this fix); `UIntMult` of
  `intsafe.h` (several calls per place, not testable as one rule).

## R3 Exact products

- **Decision**: `SalImageBytes(w, h, bpp)` and `SalImageOverMegapixels(w, h, limit)`. 2^32 x 2^32 x 4 does not fit 64
  bits either, so the first stops at the largest number instead of wrapping.

## R4 The number in Image Information

- **Decision**: the text `{!}%d byte{|1|s}` and its translations stay; the plug-in puts the 64-bit number in the
  place of `%d` itself. The size is computed from the width (the engine's rows are always 32-bit), because
  `BytesPerLine` is a 32-bit field that wraps for a width of 2^30.
- **Alternatives**: `%I64u` in the resource: a change of a text in every language for no visible gain.

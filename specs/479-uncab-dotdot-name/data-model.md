# Data model - 479

- **Stored member name** (cabinet bytes, code page or UTF-8 by `_A_NAME_IS_UTF`) -> `CabNameToU8` -> decoded
  UTF-8 (<= `U8_MAX_CAB_NAME`) -> `SalArcCleanItemPath` -> **safe member name** (<= `U8_MAX_CAB_ITEM`), a
  relative path of clean components separated by `\`. Only the safe name leaves `Notify`.
- **Next-cabinet name / next-disk name** (header strings, code page): accepted when the next-cabinet name is
  empty (no next volume), or both names pass `CabNextNameAccepted(stored, decoded)`; else the cabinet is
  refused (`IDS_UNSAFENEXTCAB`, callback result -1).

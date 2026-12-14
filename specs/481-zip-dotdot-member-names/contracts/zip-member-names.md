# Contract: ZIP member names made safe (481)

Module: `src/common/salzipname.h` (header-only, pure, no globals; included by the ZIP plug-in and
`saltests`). Builds on `src/common/salarcname.h` N1 (`SalArcCleanItemPath`, feature 087,
`specs/087-7zip-2603-rar/contracts/item-names.md`). Text is UTF-8; bytes >= 0x80 are copied unchanged.

## Z1 - `SALZIP_CLEAN_NAME_SIZE(len)` = `3 * ((size_t)(len) + 1)`

The output buffer size `SalZipCleanMemberName` needs for a converted name of `len` bytes.

## Z2 - `int SalZipCleanMemberName(const char* src, size_t srcLen, char* out, size_t outSize, bool* dirMark)`

`src` = the converted member name (`srcLen` bytes, not necessarily NUL-terminated; a NUL ends it).

1. **The old pass** (ProcessName before 481, unchanged): leading `/` `\` removed; leading spaces of each
   component -> `_`; control characters and `* ? < > | " :` -> `_`; runs of separators -> one `\`;
   trailing spaces of each component -> `_`; a final separator is removed and `*dirMark` = true (else
   false).
2. **087's rule**: the result of step 1 through `SalArcCleanItemPath` - empty, `.` and `..` components
   dropped (never climbed), drive / UNC / device prefixes removed, forbidden characters and trailing
   dots / spaces -> `_`, a device name (`CON`, `PRN`, `AUX`, `NUL`, `CONIN$`, `CONOUT$`, `COM0-9`,
   `LPT0-9`, superscript digits, also with an extension) prefixed with `_`, an empty result `_`.
3. Returns the length of `out` (NUL-terminated, never 0). `outSize < SALZIP_CLEAN_NAME_SIZE(srcLen)` or
   NULL arguments -> -1, `out` empty when it has room, `*dirMark` false.

Properties (saltests):
- **Safe**: `SalArcCleanItemPath(out) == out` (no component climbs, addresses a stream or a device).
- **Unchanged for safe names**: when the old pass's output has no `.` / `..` component, no component
  ending with a dot and no device-name component (and is not empty), `out` equals the old pass's output
  byte for byte.
- **Never cut**: every byte of every kept component appears in `out`.
- **Idempotent**: cleaning `out` again gives `out`.

## Z3 - `bool SalZipMemberPathIsSafe(const char* rel)`

True when `rel` is non-empty and `SalArcCleanItemPath(rel)` returns it unchanged. Out of memory -> false
(fail closed).

## Z4 - where it is applied

| Site | What |
|---|---|
| `zip/common.cpp` `CZipCommon::ProcessName` | after the UTF-8 conversion: `SalZipCleanMemberName`; `dirMark` -> `ExternAttr |= FILE_ATTRIBUTE_DIRECTORY` |
| every `ProcessName` output buffer (list, extract x2, common, del, add) | `ZIP_NAME_BUFFER_SIZE` = `3 * MAX_HEADER_SIZE` bytes |
| `zip/extract.cpp` `CZipUnpack::ExtractSingleFile` | before the join: `SalZipMemberPathIsSafe(member path below the panel folder)`, else `IDS_ERRFORMAT` with Skip / Skip all / Cancel, nothing written |

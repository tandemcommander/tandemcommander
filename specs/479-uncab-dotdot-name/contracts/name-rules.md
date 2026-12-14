# Contract - UnCAB name rules (feature 479)

Header-only, `src/plugins/uncab/cabname.h`, checked by `saltests` (`TestCabNames479`).

## C1 `bool CabNextNameIsPlain(const char* name)`

True when `name` is a single plain file name: non-NULL, non-empty, no `\`, `/` or `:` byte, and not made
only of `.` and ` ` (which name the folder itself or its parent once Windows strips trailing dots and
spaces). Bytes >= 0x80 are not examined (a multi-byte character holds none of these ASCII bytes in UTF-8).

## C2 `bool CabNextNameAccepted(const char* stored, const char* decoded)`

True when `CabNextNameIsPlain(decoded)` and, if `stored` is valid WTF-8 (`SplIsWtf8`), also
`CabNextNameIsPlain(stored)`. `stored` = the header's bytes as FDI keeps them, `decoded` = their UTF-8 form
(`CabNameToU8(..., 0, ...)`).

## C3 Use in the plug-in

- `fdintCABINET_INFO` (every one): when `psz1` (next cabinet) is not empty, both `psz1` and `psz2` (next disk)
  must be accepted, else `Error(IDS_UNSAFENEXTCAB)` (after `SetLastError(0)`) and `-1`. A name that cannot
  be decoded is refused the same way.
- `fdintNEXT_CABINET` (`fdie == FDIERROR_NONE`): the same check of `psz1` / `psz2` before anything is opened.
- `fdintCOPY_FILE`, `fdintPARTIAL_FILE`: the decoded member name is passed through `SalArcCleanItemPath`
  (feature 087, `src/common/salarcname.h`) into a `U8_MAX_CAB_ITEM` buffer; only that name is used further.
  `SalArcCleanItemPath` fails only for a too small buffer, which the bound excludes; a failure is refused as
  a too long name (never cut).

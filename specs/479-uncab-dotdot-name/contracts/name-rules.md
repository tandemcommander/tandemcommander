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

## C3 `bool CabNextNamesAccepted(cabStored, cabDecoded, diskStored, diskDecoded)` and its use (review 1)

- The pair rule (`cabname.h`, saltests): an empty or NULL next-cabinet name = the set ends - accepted, the
  disk name unused. Otherwise the next-cabinet name must pass C2, and the next-disk name must be empty /
  NULL or pass C2. A decoded form of NULL (the name could not be decoded) fails C2.
- `uncab.cpp` `CabNextNamesSafe(psz1, psz2)` decodes both names (`CabNameToU8(..., 0, ...)`) and calls it at
  every `fdintCABINET_INFO` and at `fdintNEXT_CABINET` (`fdie == FDIERROR_NONE`) before anything is opened;
  a refusal is `SetLastError(ERROR_SUCCESS)`, `Error(IDS_UNSAFENEXTCAB)` and `-1`.
- `fdintCOPY_FILE`, `fdintPARTIAL_FILE`: the decoded member name is passed through `SalArcCleanItemPath`
  (feature 087, `src/common/salarcname.h`) into a `U8_MAX_CAB_ITEM` buffer (`CabMemberNameToU8`); only that
  name is used further. `SalArcCleanItemPath` fails only for a too small buffer, which the bound excludes;
  such a failure would return -1 like a name that cannot be decoded (never cut).

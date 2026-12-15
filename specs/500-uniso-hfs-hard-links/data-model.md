# Data model - feature 500

All offsets are in a catalog file record (`HFSPlusCatalogFile`, 248 bytes, big-endian, the record type
first), as `SalHfsFileContentKind` (339) reads it.

| Field | Bytes | Use |
|---|---|---|
| `permissions.special` (`iNodeNum`) | 44-47 | the link number n |
| `flags` | 2-3 | `kHFSHasLinkChainMask` 0x20 required for a directory link |
| `userInfo.fdType` | 48-51 | `hlnk` file link, `fdrp` directory link |
| `userInfo.fdCreator` | 52-55 | `hfs+` file link, `MACS` directory link |
| `dataFork.logicalSize` | 88-95 | must be 0 for a link |
| `resourceFork.logicalSize` | 168-175 | must be 0 for a file link (a directory link holds its alias record) |

## Rules (src/common/salhfscatalog.h)

- `SalHfsFileLinkKind(rec, avail, &n)` -> `SAL_HFSLINK_NONE` / `SAL_HFSLINK_FILE` / `SAL_HFSLINK_DIR`;
  a record shorter than 248 bytes is NONE.
- `SalHfsINodeName(nameBE, units, &n)` -> true for exactly `iNode` + 1..10 decimal digits, no leading
  zero (except `iNode0`), value <= 0xFFFFFFFF.
- `SalHfsIsPrivateDataFolder(rec, avail)` -> the folder record "<4 x U+0000>HFS+ Private Data" with parent
  2 (feature 332's test, now shared with `SalHfsCatalogRecordClass`).
- `CSalHfsINodeIndex`: `Add(n, recordIndex)`, `Seal()`, `Find(n)` -> the lowest record index added for n,
  or -1.

## Listing states of a file record

| Record | Listed as | Listing |
|---|---|---|
| ordinary file | itself | as before |
| file link, iNode found (an intact file record, not itself a link) | its name, the iNode's size / date / read-only, extracts the iNode | complete |
| file link, no iNode | not listed | incomplete |
| directory link | not listed | incomplete |
| inside the metadata folder | not listed | as before (unchanged by this record) |

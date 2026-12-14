# Research - feature 489

## R1 Where to refuse a bad boot sector

- Decision: in `CVolume::Open`, next to the existing "test volume integrity" checks, with the existing `IDS_ERRORVOLUMETYPE` box.
- Rationale: every later structure (MFT record size, FAT array, cluster heap) derives from these values; refusing at open keeps every parser on sane geometry.
- Alternatives: per parser at snapshot time - repeats the check in three places and leaves `BytesPerCluster` overflows possible earlier.

## R2 Damaged MFT records

- Decision: validate the whole attribute chain after the fixup and before touching `MFT[]` (`SalNtfsRecordAttributesOk`); a damaged record is skipped (`ErrorsFound`), record 0 refuses the volume.
- Rationale: the parser mutates the record array while walking; a pre-check keeps it all-or-nothing. A chain without an end marker that reaches the record's end ends as before (existing behaviour).
- Alternatives: stop the walk at the bad attribute and keep the part parsed - leaves half-built records whose streams may still be inconsistent.

## R3 Minimum attribute sizes

- Decision: resident header 24, non-resident 64 bytes (what the parser reads), not the item's "at least 16": 16 bytes guarantee progress, but the parser reads resident `AttrLength`/`AttrOffset` at 16..21 and non-resident fields up to 63.
- Rationale: the item's number is a floor; the actual reads decide.

## R4 Cycles in cluster chains

- Decision: Brent's cycle detection over the chain (`SalClusterChainLength`): the number of distinct clusters before the first repeat, a terminator or an invalid entry, capped.
- Rationale: clarification - each cluster once; O(1) memory (a visited bitmap of a FAT32 volume is up to 32 MB per walk).
- Alternatives: cap only - lists a self-looping directory thousands of times.

## R5 FAT array size

- Decision: allocate `FatEntries + 2` (zeroed) and stop the loader's writes at the array end; the geometry check guarantees `FatEntries >= CountOfClusters + 2`.
- Rationale: the FAT12 loader writes 2 entries per 3 bytes rounded up per chunk: a FAT of 2 / 5 / 8 sectors wrote one entry past the old `size + 1` array (heap check measured on the 360 KB layout).

## R6 LZNT1

- Decision: move the decompressor into the header (`SalLznt1DecompressChunk`, `SalLznt1DecompressUnit`) with input and output bounds; a chunk yields at most 4096 bytes (the LZNT1 rule, which also keeps the displacement shift in range).
- Rationale: the unit loop read headers and chunks past the read data and copied a stored 4096-byte chunk past the unit buffer.

## R7 Limits not named by the item

- NTFS sector 256..4096 (power of two), record 256 B..64 KB, compression unit <= 4; FAT sector 128..4096 (power of two); exFAT sector 2^9..2^12, cluster <= 32 MB, directory <= 256 MB; tree depth 200 (NTFS `Mark` limit). All are the specifications' limits or existing plug-in limits.

# Data model - 484

## ISZ header (48 bytes, packed, little-endian; `isz.h` ISZHeader)

| Field | Type | Rule (salisz.h) |
|---|---|---|
| magic | u32 | `IsZ!` (checked before, unchanged) |
| sect_size | u16 | > 0, divides block_size |
| total_sectors | u32 | image = total_sectors x sect_size > 0, inside the last chunk |
| has_password | i8 | 0 (unchanged check) |
| nblocks | u32 | 1 .. 2^26 |
| block_size | u32 | 1 .. 64 MiB |
| ptr_len | u8 | 1 .. 4 |
| ptr_offs | u32 | != 0 (unchanged); ptr_offs + nblocks x ptr_len <= file size |
| seg_offs | u32 | 0 (unchanged check) |
| data_offs | u32 | unchecked (a chunk past the end fails when read) |

## Chunk pointer (ptr_len bytes, XOR-ed with ~'IsZ!')

- stored size = low bytes little-endian + (last byte & 0x3F) << ((ptr_len - 1) x 8)
- type = last byte & 0xC0: 0x00 zero, 0x40 stored, 0x80 zlib, 0xC0 bzip2
- zlib / bzip2: stored size <= 128 MiB

## Result (SalIszGeometry)

- tableBytes = nblocks x ptr_len; imageSize = total_sectors x sect_size;
  lastBlockSize = imageSize - (nblocks - 1) x block_size.

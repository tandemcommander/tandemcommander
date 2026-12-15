# Data model - 502-nrg-cuex-index-records

## CUEX index record (8 bytes, in the image)

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | mode / control | not used by the reader |
| 1 | 1 | track number | BCD; 0x00 lead-in, 0xAA lead-out - never tracks |
| 2 | 1 | index number | BCD; only 0x01 makes a track |
| 3 | 1 | zero | not used |
| 4 | 4 | sector | big-endian, signed LBA; stored as the track's `ExtentOffset` bits (as before) |

## SalNrgCuexTrack (decoded, in memory)

- `Number` (byte as stored), `Sector` (32-bit value as stored, big-endian decoded).
- At most `SAL_NRG_CUEX_MAX_TRACKS` (99) a chunk.

## Decode result

| Result | Meaning | Reader |
|---|---|---|
| records | the chunk is in Nero's layout; `count` tracks (1..99) | adds `count` audio tracks (if the image-wide bound allows) |
| not records | no track's index 1 record | the old 16-byte reading (`SalNrgCuexEntryCount`) |
| too many | more than 99 tracks | no track; listing marked incomplete |

## Track (CISOImage::Track, unchanged)

`ExtentOffset` = decoded sector; the DAOX chunk fills type / mode / sector size / byte bounds by track
number (`GetTrack(number - 1)`), SINF the session's track count.

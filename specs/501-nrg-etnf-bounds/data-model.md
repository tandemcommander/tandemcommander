# Data model: NRG ETNF chunk bounds

## ETNF entry (20 bytes, big-endian; unchanged decoding)

| Offset | Size | Field | Track |
|---|---|---|---|
| 0x00 | 4 | start (bytes in the image) | `Start` |
| 0x04 | 4 | length (bytes) | `End = Start + length` |
| 0x0B | 1 | Nero mode | `FSType`, `Mode` (`SetTrackTypeMode`), `SectorSize` (`SalNrgEtnSectorSize(mode, false)`) |
| 0x0C | 4 | first disc sector | `ExtentOffset` |

## Rules (`src/common/salnrgcdtext.h`)

| Rule | True when |
|---|---|
| `SalNrgChunkFits(pos, size, fileSize)` (331) | the chunk lies within the file |
| `SalNrgEtnChunkPlausible(size, v2)` (new) | `SalNrgEtnEntryCount(size, v2) <= 99` |
| `SalNrgEtn2ChunkPlausible(size)` (365) | `SalNrgEtnChunkPlausible(size, true)` |
| `SalNrgEtnTotalPlausible(tracks, entries)` (new) | `tracks + entries <= 4,950 + 99`, without overflow |

A chunk failing any rule gives no track; the reader continues at the chunk's declared end.

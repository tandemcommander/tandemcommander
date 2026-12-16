# Data model - 505-uniso-hfs-listed-track

## CISOImage::CFilePos (plug-in private, per listed file)

| Field | Meaning |
|---|---|
| `Extent` | the reader's number: ISO 9660 disc sector / HFS+ catalog record index / UDF ICB location + listing offset / Xbox volume sector (unchanged) |
| `Type` | `FS_TYPE_ISO9660`, `FS_TYPE_UDF`, `FS_TYPE_HFS`, `FS_TYPE_NONE` (Xbox) (unchanged) |
| `ListedTrack` (new) | the track index the file was listed from; -1 = unknown (refused for a non-ISO 9660 file) |

## Rule `SalIsoReadTrack(trackCount, discAddress, extent, listedTrack, extentOffsetOf)`

| Input | Result |
|---|---|
| `trackCount <= 0` | -1 |
| `discAddress` (ISO 9660) | `SalIsoTrackOfExtent(trackCount, extent, ...)` |
| not `discAddress` | `listedTrack` |
| the chosen track `< 0`, `>= trackCount` or `> 255` | -1 (refuse) |

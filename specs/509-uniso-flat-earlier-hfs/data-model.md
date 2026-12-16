# Data model - 509

## Track file system parts (`salisotrack.h`)

| Constant | Value | Meaning |
|---|---|---|
| `SAL_ISO_PARTS_NONE` | 0 | no file system part: raw data (`fsData`), audio, unknown |
| `SAL_ISO_PARTS_ISO9660` | 1 | an ISO 9660 part |
| `SAL_ISO_PARTS_OTHER` | 2 | a UDF, HFS+, APFS or Xbox part |

A hybrid is the OR of its parts (`fsISO9660_HFS` = 3, `fsUDF` = 2).

## `SalIsoFlatTrackOutcome(int sessions, int parts) -> outcome`

The outcome (`SAL_ISO_TRACK_*`) of a track the flat listing (session folders off, or one session) does not
list:

| parts | sessions <= 1 | sessions > 1 |
|---|---|---|
| NONE (0) | NOT_TRIED | NOT_TRIED |
| ISO9660 (1) | LEFT_OUT | NOT_TRIED |
| anything else (2, 3, unknown bits, negative) | LEFT_OUT | LEFT_OUT |

`MarkTrack` then applies `SalIsoTrackMarksListing(kind, rawLost, outcome)` as before: LEFT_OUT marks a
data track; NOT_TRIED marks it only when its content is lost; audio / unknown kinds always mark.

## Mapping `FlatParts(ETrackFSType)` (`isoimage.cpp`)

| FSType | parts |
|---|---|
| fsUnknown, fsAudio, fsData | NONE |
| fsISO9660 | ISO9660 |
| fsUDF, fsXbox, fsHFS, fsAPFS | OTHER |
| fsUDF_ISO9660, fsISO9660_HFS, fsUDF_HFS (CUDFISO), fsUDF_ISO9660_HFS, fsISO9660_APFS, fsUDF_APFS, fsUDF_ISO9660_APFS | ISO9660 \| OTHER (fsUDF_HFS / fsUDF_APFS: OTHER only) |
| any other value | OTHER (fails closed) |

# Research - 505-uniso-hfs-listed-track

## R1 - What `CFilePos::Extent` holds per reader

- Decision: only ISO 9660 records (`iso9660.cpp` `AddFileDir`, `dr.LocationOfExtent`) hold a disc
  address; HFS+ (`hfs.cpp` `ListRecord`) the catalog leaf record index; UDF (`udf.cpp` `AddFileDir`) the
  ICB's partition-relative location + the listing reader's `ExtentOffset` (its `UnpackFile` subtracts its
  own `ExtentOffset`); Xbox (`xdvdfs.cpp`) the volume-relative start sector. `CRawFS` lists nothing.
- Rationale: read at HEAD 0ff74b6a; feature 336's history entry says the same ("HFS+ / UDF Extent is not a
  disc address").
- Alternatives: make every reader store a disc address - not possible for HFS+ (the record index is how
  `CHFS::UnpackFile` finds the forks).

## R2 - Which track reads an ISO 9660 file

- Decision: unchanged - the track its first sector lies in. A later session's ISO 9660 directory names
  files written by earlier sessions (multi-session discs); the sector layout of the track the sectors lie
  in must be used. Features 336 / 366 / 367 / 368 (Form 2, multi-extent) rely on the same rule.
- Alternatives: the listing track for ISO 9660 too - would read an earlier session's file with the last
  track's layout (regression for multi-session ISO 9660).

## R3 - Where the listing track comes from

- Decision: `CISOImage::OpenedTrack` while `CISOImage::ListDirectory` runs (it calls
  `Tracks[OpenedTrack]->FileSystem->ListDirectory`); every reader's `CFilePos` creation records it via a
  new `GetOpenedTrack()`. A hybrid track's readers (`CUDFISO` -> ISO / UDF / HFS) list while the hybrid's
  track is open, so their files carry it.
- The panel listing and an extraction use separate `CISOImage` objects on the same file; track detection
  is deterministic, so the index names the same track (spec Assumption).
- Default -1 (unknown) fails closed (FR-003).

## R4 - Regression probes of the area (maintainer decision)

Probes that unpack through `CISOImage::UnpackFile` / `CUDFISO` and the HFS+, UDF, multi-track paths:
`322` (HFS+ B-tree), `329` (other readers refused), `330` (unreadable folder), `332` (HFS+ skipped
records), `333` (HFS+ part missing), `334` (sessions / tracks), `336` (Form 2 coverage, also
`-FoldersOff`), `339` (HFS+ fork content), `349` (HFS+ folder order), `356` (UDF rest), `366` (Form 2
files), `368` (multi-extent), `500` (HFS+ hard links). Each run before the change (main's build) where
its last recorded result is not at HEAD's tree state, and after; a row that passed before and fails after
is a regression.

## R5 - A track above 255

- Decision: refused for every kind, as feature 336's `SalIsoFileStartTrack` treats it; `UnpackFile` keeps
  the track in an `int` now (no byte wrap).
- Alternatives: allow it - inconsistent with 336's coverage rule; a CD has at most 99 tracks.

## R6 - The HFS+ folder in "Session NN" mode (finding F1)

- Decision: `CUDFISO::ListDirectory` builds `\HFS (<name>)` into `partPath`, makes it safe as the ISO /
  UDF labels are made safe (feature 327), and appends it to `path` - as the other parts and the label-less
  `\HFS` branch do.
- Rationale: the `sprintf(path, ...)` dropped the session prefix (measured R-MS / R-MS2 / R-SAME); in the
  single-session listing `path` is empty, so the result is unchanged there.

# Research - 509 ISO plug-in: earlier session HFS+ / UDF part with session folders off

## R1 Mark the listing, or list the earlier parts?

- **Decision**: mark the listing incomplete (`SAL_ISO_TRACK_LEFT_OUT` for the track).
- **Rationale**: the item's *Approach* names it first; its *Notes* say listing changes what the flat view
  shows. A marked listing only makes a whole unpack fail at its end (328's `ListingLeftOut`), so the image is
  kept; the panel, F5 / F3 of single files and every box stay as they are.
- **Alternatives**: list each earlier non-ISO part under its own folder in the flat view - changes the
  view the user chose ("only the last session"), and the HFS+ parts of two sessions with one volume name
  would merge (505's F1 trap). Rejected.

## R2 Which track types are "a part the last session cannot carry"?

- **Decision**: every type with a UDF, HFS+, APFS or Xbox part: `fsUDF`, `fsUDF_ISO9660`, `fsXbox`, `fsHFS`,
  `fsISO9660_HFS`, `fsUDF_HFS`, `fsUDF_ISO9660_HFS`, `fsAPFS`, `fsISO9660_APFS`, `fsUDF_APFS`,
  `fsUDF_ISO9660_APFS`; an enum value the mapping does not name fails closed (other). ISO 9660 only
  (`fsISO9660`) is carried (334's design). `fsData`, `fsAudio`, `fsUnknown` have no file system part: their
  present rules (`SalIsoTrackMarksListing` by kind / `RawLost`) decide.
- **Rationale**: the item's *Expected* ("anything but ISO 9660"). A hybrid's ISO 9660 part may be carried,
  its HFS+ / UDF part never is.
- **Alternatives**: leave UDF + ISO 9660 bridges unmarked (a later ISO 9660 session normally imports the
  same files) - but the UDF part can hold files the ISO part hides, and the item names UDF. Rejected (fails
  closed; only costs a kept image).

## R3 FSType known for tracks that are not opened?

- `CISOImage::Open` runs `DetectTrackFS` for every track that is not audio / unknown (`isoimage.cpp`, the loop
  after `ReadSessionInfo`), so `Tracks[t]->FSType` is final before `ListTracks`; the session-folder branch
  already switches on it before opening a track.

## R4 Probe images

From 505's seeds (`mkimg505.sh`, `img505.py`), plus `mkimg509.sh` for one new seed:
- `ms2.nrg` (505): hybrid TC505A + hybrid TC505B - earlier HFS+ part.
- `ms5.nrg` (new from 505 seeds): `hyb_w.iso` (hyb_a with its ISO 9660 descriptors wiped = HFS+ only) +
  `hyb_c.iso` from c.lba - earlier HFS+-only part.
- `msv.nrg` (new): `udf1.iso` (genisoimage -udf from sector 0, TC509V: v.txt) + `hyb_b0.iso` relocated to
  after it - earlier UDF + ISO 9660 part.
- `ms.nrg` (505): plain ISO 9660 s1 + hybrid TC505B - ISO 9660-only earlier session (control: deleted).
- `msu.nrg` (505): s1 + UDF / ISO TC505U - ISO 9660-only earlier session, last session UDF + ISO (control:
  deleted).

## R5 Regression

`specs/505-uniso-hfs-listed-track/probe/regress505.ps1 -Exe <after> -MainExe <main's build>` with
`-OutDir specs\509-uniso-flat-earlier-hfs\probe`: every probe of the area, after and with main's plug-in;
rows must be identical except the rows this feature changes (none of them uses session folders off with an
earlier non-ISO part, except 505's own R-FLAT, re-expressed in iso509_probe).

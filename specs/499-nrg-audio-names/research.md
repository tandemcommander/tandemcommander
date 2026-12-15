# Research - 499 NRG audio track names

## R1. Which character set does a CD-Text title use?

- Decision: a title that is strict UTF-8 is kept byte for byte; any other title is read as ISO 8859-1
  (each byte = the code point of the same value) and written as UTF-8.
- Rationale: ISO 8859-1 is CD-Text's default character code (code 0x00 in the size-information pack
  0x8F); ASCII (0x01) is a subset. The other readers of the ISO plug-in keep valid UTF-8 bytes as they
  are (`EnsureU8Name`: "never rewrite name bytes"); a Latin-1 text is strict UTF-8 only for unusual
  pairs (`Ã©`). The conversion needs no Windows API and does not depend on the system code page (the
  measurement showed code page 1250 turning `EF` into `ď`).
- Alternatives considered: `EnsureU8Name` (code page fallback - wrong for 8859-1 on non-1252 systems,
  and it works in a fixed buffer of `U8_MAX_NAME`, so a long title would be left unconverted);
  reading the size-information pack's character code and converting MS-JIS through code page 932 -
  rejected: MS-JIS text uses two-byte terminators the reader's split does not handle, and no sample
  image exists; recorded as a limit.
- Review 1: the bytes 0x80-0x9F are only C1 control characters in ISO 8859-1; Windows burning programs
  write windows-1252 text (`Don<92>t`). They are read as windows-1252 (the WHATWG reading of
  "ISO 8859-1"), checked against `MultiByteToWideChar(1252)` in saltests.

## R2. Where is the name made safe?

- Decision: on the whole listed name `NN <title>` after the conversion, by `SalArcCleanItemName` in a
  heap buffer of strlen + 2 bytes.
- Rationale: feature 087's one-name rule as feature 327 applies it to every other listed name; the
  conversion first (326's trap: cleaning raw bytes can change multi-byte characters - the rule keeps
  bytes >= 0x80, but the order is the safe one anyway). The `NN ` prefix starts with a digit, so the
  name is never a device name; the extra byte keeps the rule's prefix possible without cutting.
- Alternatives considered: cleaning the stored label in `readCDTX` - would change the image
  information text (viewer.cpp), which the item does not name.

## R3. How is the defect measured?

- Decision: a hidden-desktop probe opens crafted NRG images (`img499.py`, the CDTX chunk as raw
  18-byte packs) and reads the listed name from the Copy question of each focused track.
- Rationale: the panel's list is owner-drawn; the Copy question is the place the probe library reads
  a listed name. Measured at 9bf6ad47: 8 PASS / 2 FAIL.

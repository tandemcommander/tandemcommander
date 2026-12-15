# Data model - 499

- **CD-Text title** (input): 0-terminated bytes stored per track by `readCDTX` (`CAudioTrack::Label`),
  no character set applied; "" = no title.
- **UTF-8 title**: the title if strict UTF-8, else every byte b -> U+00b in UTF-8 (1 byte for
  b < 0x80, 2 bytes otherwise). Length at most 2 x the title's.
- **Listed name** (output): `"%02d %s"` of the track number and the UTF-8 title, or
  `"Audio Track %02d"` for an empty title, then `SalArcCleanItemName`; heap (`malloc`), never cut;
  NULL only when memory runs out.

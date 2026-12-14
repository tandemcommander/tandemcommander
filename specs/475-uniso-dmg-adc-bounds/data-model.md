# Data model - 475-uniso-dmg-adc-bounds

- **Footer** (`koly`, last 512 bytes): the property list's offset (+32) and "size" field (+40, 0 = up to
  the footer, else the end offset) - big-endian, as `dmg.h` `DMGFooter` reads them.
- **Property list**: bytes [offset, offset + size) of the file; valid when `SalDmgPlistRange` accepts
  (14 bytes .. 128 MiB, end <= footer position); held NUL-terminated.
- **`mish` record**: decoded base64 of a `<data>`; a 0xCC-byte header (the data offset at +24) followed
  by 40-byte block entries; `SalDmgMishBlockCount` gives the entry count (none below the header).
- **Block entry**: type, sector number, sector count, input offset (relative to the data offset),
  input length. `SalDmgBlockValid` turns it into a `BlockInfo` (output byte position and size, absolute
  input position and size) or refuses it.
- **ADC block**: input bytes [inPos, inPos + inSize) decoded by `SalAdcDecode` into exactly `outSize`
  bytes; result OK / truncated input / offset before start / overflow / short output.

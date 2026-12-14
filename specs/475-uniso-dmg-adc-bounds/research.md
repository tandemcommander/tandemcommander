# Research - 475-uniso-dmg-adc-bounds

## R1 ADC token forms (unchanged)

- Decision: keep the plug-in's token reading exactly: `b & 0x80` literal of `(b & 0x7F) + 1` bytes;
  `b & 0x40` 3-byte token, length `(b & 0x3F) + 4`, offset `(b1 << 8 | b2) + 1`; else 2-byte token,
  length `(b >> 2) + 3`, offset `((b & 3) << 8 | b1) + 1`; overlapping copies forward byte by byte
  (the upstream note: a memset reading fails on `SymArt_Demo.dmg`).
- Rationale: valid images decode as before (probe V-ADC on main and after).
- Alternatives: none - a format.

## R2 Trailing input after a complete output

- Decision: refuse - the block must use its input exactly (`SAL_ADC_OVERFLOW`: the next token would
  write past the block).
- Rationale: the item's own crafted input (ten literal runs of 128 into a 512-byte block) fills the block
  with its first four runs; ignoring the rest would accept the attack image. Main's decoder wrote past
  the block for every such stream (measured A-PAD, formerly V-ADCPAD), so no image that worked depended
  on trailing input.
- Alternatives: ignore the rest as dmg2img does - chosen first, dropped when saltests showed the item's
  input accepted.

## R3 Limits

- Decision: compressed block output <= 64 MiB (`SAL_DMG_MAX_BLOCK_OUT`), input 1..128 MiB
  (`SAL_DMG_MAX_BLOCK_IN`); sector number and count < 2^40; property list 14 bytes .. 128 MiB
  (`SAL_DMG_MAX_PLIST`), inside the file before the footer.
- Rationale: Apple's UDIF chunks are 1 MiB (2048 sectors) or less; a 128 MiB property list describes
  about 2.4 million chunks (2.4 TB); 2^40 sectors x 512 = 2^49 bytes, so start + count never overflows
  64 bits. The 32-block cache holds at most 2 GiB in the worst crafted case (noted as a limit).
- Alternatives: 16 MiB per block (risk of refusing an unusual real image); no cap (the memory box).

## R4 Where to refuse

- Decision: the property list and every block at open (`CDMGFile` ctor, `IDS_ERR_DMG_PLIST`, quiet as
  the other open errors); an ADC block at decode (`CADCBlock` ctor, `IDS_ERR_BF_ADC`), not cached
  (`LoadBlock` checks `IsOK` as for ZLIB / BZIP2).
- Rationale: the table is known at open; the token stream only at decode.

## R5 The 4 GiB ReadFile of a SIZE_MAX property list

- Decision: refused by `SalDmgPlistRange` before allocating.
- Measured: main's `ReadFile(0xFFFFFFFF)` into `malloc(0)` failed (the kernel refused the range); the
  arithmetic is fixed anyway (the item's note).

## R6 Base64 decoding

- Decision: `UnBase64` stops at the string's end inside each quadruple (never reads past the NUL
  that ends the `<data>` text).
- Rationale: main relied on the four NULs written over `</data>`; the new loop does not depend on it.

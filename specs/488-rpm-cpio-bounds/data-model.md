# Data model - 488-rpm-cpio-bounds

## RPM header (as read by `CRPM::RPMReadHeader`)
| Field | Bytes | Rule |
|---|---|---|
| magic + version + reserved | 8 | unchanged checks |
| index count | 4 (BE) | <= 0xFFFF and index + section fit the bytes left (`SalRpmHeaderSizesFit`) |
| section size | 4 (BE) | <= 0x0FFFFFFF, same fit |
| index entry x count | 16 each | tag, type, offset, count |
| data section | section size | |

## Index entry (printed by `PrintIndexEntry`)
| Type | Element size | Fits when |
|---|---|---|
| INT16 / INT32 / INT64 | 2 / 4 / 8 | offset <= size and count x elem <= size - offset |
| NULL, CHAR, INT8, BIN, unknown | 1 | same |
| STRING | - | a NUL in [offset, size) |
| STRING_ARRAY, I18NSTRING | - | count strings from offset, each NUL inside the section |

## cpio member name size
- valid: 1 .. 10000 (`SalCpioNameSizeValid`); the name's last byte must be NUL (unchanged check).

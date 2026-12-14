# Data model - 482

**DBF layout** (as `cDBF` reads it)

| Field | Source | Rule |
|---|---|---|
| header length | `DBFFILE_HDR.header_length` (U16); dBase II fixed 521 | >= fixed header + 1 (32 + 1, or 68 + 1 for Visual dBase 7) |
| record size | `record_length` (U16) | >= 1 |
| field count | `(header length - fixed - 1) / field size`, stops at the 0x0D terminator | bounded by the header length (<= 2,046) |
| field position | 1 + sum of the previous fields' lengths (U32) | position + max(length, read bytes of its type) <= record size |
| field length | `length` (U8); FoxPro `C`: + `decimal` * 256 (<= 65,535) | - |
| field type | one byte; Visual dBase `I` mapped to internal 1 | read bytes per R1 of research.md |

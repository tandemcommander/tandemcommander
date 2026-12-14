# Data model - 480-zip-unshrink-bounds

## Shrink stream (ZIP method 1)

- Codes of `codesize` bits (9 at the start, at most 13), least significant bit first.
- The first code is a literal byte value (read without escape handling).
- Code 256 is an escape; the next code is 1 (codesize + 1, refused above 13), 2 (partial clear) or another
  value (ignored).
- Any other code `c` (0..8191): `parent[c] == FREE` means KwKwK (the previous string plus its first byte);
  otherwise the string is the chain `c, parent[c], ...` down to a root (< 256), read backwards.
- After each code (except the first) a new node `(parent = previous code, value = first byte of the current
  string)` goes to the lowest free slot above the last one assigned since the last clear.

## Decoder tables (`SalUnshrinkTables`, 32 KiB, inside the plug-in's 64 KiB work block)

| Table | Entries | Content |
|---|---|---|
| `parent` | 8192 x 16 bit | 0..8191 parent code; `FREE` = 0x2000; `HAS_CHILD` = 0x4000 only inside a partial clear |
| `value` | 8192 bytes | the last byte of the node's string |
| `stack` | 8192 bytes | the string being built, backwards |

Invariants after every step: every index used is < 8192; the stack index never goes below 0; codesize <= 13.

## Results

`SAL_UNSHRINK_OK`, `SAL_UNSHRINK_INPUT_ERROR` (the reader failed), `SAL_UNSHRINK_OUTPUT_ERROR` (the writer
refused), `SAL_UNSHRINK_BAD_CODESIZE`, `SAL_UNSHRINK_BAD_CODE`, `SAL_UNSHRINK_BAD_CHAIN` (longer than the
stack), `SAL_UNSHRINK_BAD_FREE_NODE`, `SAL_UNSHRINK_BAD_FULL`. `SalUnshrinkIsBadData(r)` is true for the five
`BAD_*` values.

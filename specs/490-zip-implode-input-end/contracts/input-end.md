# Contract - the end of a ZIP member's input (plug-in internal, feature 490)

Not a plug-in interface: it binds the ZIP plug-in's refill routines and decoders to each other.

1. A refill routine (`FRefillInBuffer`) either hands out at least one byte of data (`NextByte` at it,
   `BytesLeft` > 0, `Error` unchanged) or calls `InputAtEnd(decompress, error)` with a non-zero error.
   It never returns leaving `NextByte` / `BytesLeft` as they were.
2. `InputAtEnd` points the input at `INPUT_END_PAD` read-only zero bytes; reading them is always in bounds.
3. Inflate / Deflate64, Unreduce and Unshrink stop at the first error they see (unchanged).
4. Explode stops with 4 at any error other than `IDS_EOF`, and at `IDS_EOF` when a read empties the zero
   block (at most `INPUT_END_PAD - 1` look-ahead bytes are decoded).
5. A caller maps return 4 + `IDS_EOF` to *Error in compressed data* (existing code in `ExplodeFile`,
   `InflateFile`).

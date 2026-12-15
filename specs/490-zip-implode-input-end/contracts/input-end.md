# Contract - the end of a ZIP member's input (plug-in internal, feature 490)

Not a plug-in interface: it binds the ZIP plug-in's refill routines and decoders to each other.

1. A refill routine (`FRefillInBuffer`) either hands out at least one byte of data (`NextByte` at it,
   `BytesLeft` > 0; `Refill` sets `Error` to 0 as before 490, the others leave it unchanged) or calls
   `InputAtEnd(decompress, error)` with a non-zero error. It never returns leaving `NextByte` /
   `BytesLeft` as they were.
2. `InputAtEnd` points the input at `INPUT_END_PAD` read-only zero bytes; reading them is always in bounds.
   After the end of the data every further refill points the input at them again; after a read or MAC
   error the decoders do not refill again (they stop at that error; only `get_tree` reads unchecked, and
   the trees always lie in the first chunk, so a refill during `get_tree` can only meet the end of data).
3. Inflate / Deflate64, Unreduce and Unshrink stop at the first error they see (unchanged).
4. Explode's bit reads (`NEEDBITS`) stop with 4 at any error other than `IDS_EOF`, and at `IDS_EOF` when a
   read empties the zero block: at most `INPUT_END_PAD - 1` look-ahead bytes are decoded by them. The tree
   descriptions (`get_tree`) are read byte by byte without a check: on data cut inside the trees they read
   up to 257 zero bytes per tree (always in bounds) and the member then ends with an error.
5. A caller maps return 4 + `IDS_EOF` to *Error in compressed data* (`ExplodeFile`, `InflateFile`);
   `ExplodeFile` also maps 4 without an input error (a tree description `get_tree` refused) to that box.

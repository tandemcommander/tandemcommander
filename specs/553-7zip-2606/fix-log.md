# Fix log: 553 Current 7-Zip engine (26.06)

From backlog item `update-the-7-zip-engine-from-26-03-to-26-06`. Test data: `%TEMP%\tc7z2606` (removed at the end).

## Before (main at 4002c86ba, 2026-12-26)

- `7za.dll` Debug and Release: file version 26.03. The vendored tree compared with `7z2603-src.tar.xz` file by file: 527 files, only
  `C/Threads.c` (the patch) and the line ends of `DOC/unRarLicense.txt` differ.
- `run_engine_probe.py` (087) on both engines: **0 failed**; listing 10,000 entries 0.032 s (Debug) / 0.019 s (Release).
- Read error in the middle of a RAR 1.5-4 archive with PPMd (driver option `-failat`, 95 / 1,000 / 100,000 bytes): `0x80004004`, no crash, on
  both engines; the same with LZ. Upstream's fix in `Rar3Decoder.cpp` removes undefined behaviour, not a crash we have: the engine is compiled as C++14,
  where MSVC does not enforce `throw()`.
- The reported severity 6 was too low by the item's own note (a decoder fix is in the compiled subset): 8.

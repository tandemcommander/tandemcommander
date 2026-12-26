# Research: 7-Zip 26.03 -> 26.06

## R1 - Source

**Decision**: `7z2606-src.tar.xz` of the GitHub release `26.06` (commit `d3296e39e1f1f92c7b41c0c3848e65640428d42d`, published 2026-11-07), SHA-256
`a4e374c8f864f51df48c2cfd0e1413ec3b2ea030deae852d6a655402ebb61ac4` - computed from the download, equal to the digest GitHub shows for the asset.
**Rationale**: the newest release on 2026-12-26 (7-zip.org `history.txt`, GitHub *latest*); the same form as 26.03.
**Alternatives**: patching single fixes into 26.03 - upstream names none, and the tree would match no published archive.

## R2 - What changed in the files `7za.dll` compiles

The vendored tree equals the 26.03 archive but for the `Threads.c` patch (and line ends of `DOC/unRarLicense.txt`). In the subset
no file was added or removed.

| File | Change 26.03 -> 26.06 | Meaning here |
|---|---|---|
| `Compress/Rar3Decoder.cpp`, `.h` | the byte readers handed to the C PPMd decoder catch a read error and keep its code; before, a C++ exception left a function declared `throw()` through C code | undefined behaviour on a read error in a RAR 1.5-4 archive with PPMd. Reachable: `CRetryableInFileStream::Read` returns `E_ABORT` after *Abort* (`FStreams.cpp`). Measured: no crash as built here (R3) |
| `Compress/DeflateDecoder.cpp`, `.h` | the window is created on the first use whatever `_keepHistory` says, `_remainLen` initialised | 7z with Deflate; `_keepHistory` is never set in the compiled subset |
| `Common/InBuffer.cpp` | after a read error the buffer counts as finished | no second read after an error |
| `Common/FilterCoder.cpp` | smallest buffer 64 KB instead of 4 KB | BCJ / ARM / RISCV filters |
| `Compress/CopyCoder.*`, `7zUpdate.cpp`, `Rar*Handler.cpp` | the copy loop became a class without COM | refactoring; updating a 7z copies unchanged blocks through it |
| `Common/MyVector.h` | overflow checks in one helper, sort with `size_t` | index arithmetic at very large counts |
| `7zDecode.cpp`, `7zHandler.cpp`, `7zIn.cpp`, `LimitedStreams.cpp`, `StreamBinder.cpp`, `RandGen.cpp`, `UTFConvert.cpp`, `FileFind.cpp` | annotations, a warning pragma, code used only outside Windows | none at run time |
| `C/CpuArch.h`, `Archive/DllExports2.cpp`, headers | constants, `Z7_lifetimebound` annotations | none at run time |

Not compiled here: `XzDec.c`, `MultiStream`, Lzx / Quantum / Shrink / Z / Lzh decoders and all other handlers - where the rest of the fixes lies.

**Severity**: the item's note asks to settle it - a decoder fix is in the compiled subset (RAR3 PPMd), so 8 would have been the right number.

## R3 - Is the RAR3 PPMd defect a crash here?

**Finding**: no. The driver with reads failing at offset 95, 1,000 and 100,000 of a PPMd archive ends with `0x80004004`, no crash, on the
26.03 Debug and Release engines - MSVC without `/std:c++17` or later does not enforce `throw()`. With the engine built as C++17 it would end
the process. The changelog therefore must not claim a fixed crash.

## R4 - The guard of the version

**Decision**: add 7-Zip to `tools/check_vendored_versions.py` (532), source `C/7zVersion.h`.
**Rationale**: the item exists because a document called an outdated engine current; the tool already does this for three libraries.
**Alternatives**: a separate tool - more to maintain.

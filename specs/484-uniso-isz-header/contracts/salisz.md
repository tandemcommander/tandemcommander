# Contract - src/common/salisz.h (feature 484)

Header-only; for the ISO plug-in (`uniso: isz.cpp`) and saltests. No state, no I/O.

```cpp
const unsigned long long SAL_ISZ_MAX_BLOCK = 64ull * 1024 * 1024;     // a chunk's output
const unsigned long long SAL_ISZ_MAX_CHUNKS = 1ull << 26;             // the chunk count
const unsigned long long SAL_ISZ_MAX_CHUNK_IN = 128ull * 1024 * 1024; // a compressed chunk's stored size
const unsigned SAL_ISZ_MAX_PTR_LEN = 4;
const unsigned SAL_ISZ_CHUNK_ZERO = 0x00, SAL_ISZ_CHUNK_COPY = 0x40, SAL_ISZ_CHUNK_ZLIB = 0x80, SAL_ISZ_CHUNK_BZIP2 = 0xC0;

struct SalIszGeometry { unsigned long long tableBytes, imageSize, lastBlockSize; };

bool SalIszGeometryValid(unsigned sectSize, unsigned long long totalSectors, unsigned long long nBlocks,
                         unsigned long long blockSize, unsigned ptrLen, unsigned long long ptrOffs,
                         unsigned long long fileSize, SalIszGeometry* out);
```

True only when every rule of `data-model.md` holds; `out` (may be NULL) is written only then. No arithmetic
overflows for any input (all products bounded before they are formed).

```cpp
bool SalIszChunkPointer(const unsigned char* p, unsigned ptrLen, unsigned* type, unsigned long long* storedSize);
```

Reads exactly `p[0 .. ptrLen)`; false (nothing read) when `ptrLen` is 0 or above 4.

```cpp
bool SalIszChunkValid(unsigned type, unsigned long long storedSize);
```

False for a zlib / bzip2 chunk whose stored size is above `SAL_ISZ_MAX_CHUNK_IN`; true otherwise.

The reader (`CISZFile::CISZFile`) calls `SalIszGeometryValid` before it allocates anything, refuses with
`IDS_ERR_ISZ_NO_HEADER` on false (and on a false chunk), and on every failure leaves `pBlocks` NULL.

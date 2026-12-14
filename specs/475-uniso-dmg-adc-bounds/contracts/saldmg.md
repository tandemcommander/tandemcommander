# Contract - src/common/saldmg.h (feature 475)

Header-only, no Windows types; for the ISO plug-in (`dmg.cpp`) and `saltests`.

```cpp
enum SalAdcResult { SAL_ADC_OK, SAL_ADC_TRUNCATED, SAL_ADC_BAD_OFFSET, SAL_ADC_OVERFLOW, SAL_ADC_SHORT };
SalAdcResult SalAdcDecode(const unsigned char* in, size_t inSize, unsigned char* out, size_t outSize,
                          size_t* produced);
```
Decodes tokens while output is not complete. Before each token: its bytes within the input
(`SAL_ADC_TRUNCATED`), a back reference's offset <= bytes produced (`SAL_ADC_BAD_OFFSET`), its length
<= output left (`SAL_ADC_OVERFLOW`). Input exhausted before the output is complete: `SAL_ADC_SHORT`.
Output complete with the input used up: `SAL_ADC_OK`; input left once the output is complete:
`SAL_ADC_OVERFLOW` (its next token would write past the block). Never reads `in` outside [0, inSize) nor writes
`out` outside [0, outSize). `produced` (may be NULL) = bytes written.

```cpp
bool SalDmgPlistRange(unsigned long long ofs, unsigned long long sizeField,
                      unsigned long long footerPos, unsigned long long* size);
```
`sizeField` 0: size = footerPos - ofs; else size = sizeField - ofs (the plug-in's reading). False when
ofs > footerPos, sizeField < ofs, the end is past footerPos, size < 14 (`<?xml version=`) or size >
`SAL_DMG_MAX_PLIST` (128 MiB).

```cpp
bool SalDmgMishBlockCount(long long decodedLen, size_t* count);
```
False when decodedLen < 0xCC (`SAL_DMG_MISH_HEADER`); else count = (decodedLen - 0xCC) / 40.

```cpp
struct SalDmgBlock { unsigned long long outPos, outSize, inPos, inSize; };
bool SalDmgBlockValid(unsigned type, unsigned long long partOfs, unsigned long long sectorNumber,
                      unsigned long long sectorCount, unsigned long long dataOffset,
                      unsigned long long inPos, unsigned long long inSize,
                      unsigned long long fileSize, SalDmgBlock* out);
```
False when: sectorNumber or sectorCount >= 2^40; partOfs + (sectorNumber + sectorCount) * 512 >
`SAL_DMG_MAX_IMAGE` (2^50); the type is not ZERO (0, 2), COPY (1), ADC, ZLIB, BZIP2 or COMMENT
(only when sectorCount > 0 - a count of 0 is valid and skipped by the caller); ADC / ZLIB / BZIP2:
output > 64 MiB, input 0 or > 128 MiB; COPY / ADC / ZLIB / BZIP2: dataOffset > fileSize, inPos >
fileSize, or dataOffset + inPos + inSize > fileSize; COPY also dataOffset + inPos + sectorCount * 512 >
fileSize (review 1: it is read as its output size from its input). ZERO and COMMENT take no input (`out->inPos`,
`inSize` = 0). On success `out` = output position partOfs + sectorNumber * 512, size sectorCount * 512,
absolute input dataOffset + inPos, inSize.

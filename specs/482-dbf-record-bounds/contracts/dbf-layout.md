# Contract - `src/common/saldbflayout.h` (feature 482)

Header-only, no Windows headers; included by `dbflib.cpp`, `parser.cpp` (DB Viewer plug-in) and `saltests`.

```cpp
// type bytes as DBF files store them (equal to DBF_FTYPE_* of dbflib.h; static_assert there)
const unsigned char SAL_DBF_TYPE_CHAR = 'C', ..._DATE = 'D', ..._LOGIC = 'L', ..._MEMO = 'M', ..._BIN = 'B',
    ..._GEN = 'G', ..._CUR = 'Y', ..._DTIME = 'T', ..._INT = 'I', ..._TSTAMP = '@', ..._INT_V7 = 1,
    ..._AUTOINC = '+', ..._DOUBLE = 'O';

// the bytes CParserInterfaceDBF::GetCellText reads at the field's position
unsigned long SalDbfFieldReadBytes(unsigned char type, bool foxPro, unsigned long len);

// the header length holds the fixed header and the terminator
bool SalDbfHeaderLengthValid(unsigned long headerLength, unsigned long fixedHeaderSize);

// the field count a header length allows (0 when SalDbfHeaderLengthValid fails)
unsigned long SalDbfFieldCountFromHeader(unsigned long headerLength, unsigned long fixedHeaderSize,
                                         unsigned long fieldDescriptorSize);

// pos + max(len, read bytes) <= recordSize, in 64 bits; false for recordSize 0
bool SalDbfFieldFits(unsigned long pos, unsigned long len, unsigned char type, bool foxPro,
                     unsigned long recordSize);
```

Callers:
- `cDBF::cDBF` (the viewer then falls back to its CSV reader, unchanged): record size 0 -> `DBFE_NOT_XBASE`; header length invalid -> `DBFE_NOT_XBASE`;
  after the field loop, any field failing `SalDbfFieldFits` -> `DBFE_NOT_XBASE` (all three families).
- `CParserInterfaceDBF::GetCellText`: a field failing `SalDbfFieldFits` -> empty cell.

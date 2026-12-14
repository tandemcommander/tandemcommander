# Contract - src/common/salrpmbounds.h (feature 488)

Header-only, no includes; consumers: `src/plugins/tar/rpm/rpmview.cpp`, `src/plugins/tar/untar.cpp`, `src/saltests/saltests.cpp`.

- `bool SalRpmHeaderSizesFit(unsigned __int64 indexCount, unsigned __int64 sectionSize, unsigned __int64 bytesLeft)` -
  TRUE iff indexCount <= 0xFFFF, sectionSize <= 0x0FFFFFFF and indexCount x 16 + sectionSize <= bytesLeft.
- `unsigned int SalRpmElementSize(unsigned int type)` - 2 / 4 / 8 for INT16 / INT32 / INT64, 0 for STRING /
  STRING_ARRAY / I18NSTRING, 1 for every other type.
- `bool SalRpmEntryFits(unsigned int type, unsigned int offset, unsigned int count, const unsigned char* section, unsigned int sectionSize)` -
  TRUE iff every byte the viewer reads for the entry lies in the section (table in data-model.md); never
  reads `section` at or past `sectionSize`; no 32-bit wrap.
- `unsigned __int64 SalRpmDumpBudget(unsigned int sectionSize)` - 2 x sectionSize + 65536: the section bytes
  all entries of one header may read together (reviews 1 and 2).
- `ESalRpmEntryCheck SalRpmCheckEntry(type, offset, count, section, sectionSize, unsigned __int64& budget)` -
  `srecFits` exactly when `SalRpmEntryFits` holds and the entry's bytes are within the budget (the budget is
  lowered by them); `srecOutside` only when `SalRpmEntryFits` fails (a string scan's bytes are charged);
  `srecOverBudget` (budget set to 0) otherwise. Never reads more than the budget or past the section.
- `bool SalCpioNameSizeValid(unsigned long nameSize)` - TRUE iff 1 <= nameSize <= 10000.

Not a plug-in interface: the plug-in ABI (`spl_*.h`) is unchanged.

# Contract - the dropped-path reader (feature 516)

Core-internal (not a plug-in interface). Declared in `src/common/salclip.h`.

```
#define SAL_DROPPATH_OK      0
#define SAL_DROPPATH_NONE    1  // malformed block, offset outside it, or an empty list
#define SAL_DROPPATH_TOOLONG 2  // the first path has 32,767 UTF-16 units or more
#define SAL_DROPPATH_BADTEXT 3  // narrow list: bytes invalid in the code page
#define SAL_DROPPATH_NOMEM   4

int SalDropFilesFirstPathU8(const DROPFILES* df, SIZE_T blockSize, UINT acp,
                            char** pathU8, int* count);
BOOL SalEditInsertFits(int textUnits, int selUnits, int insertUnits, int limitUnits);
```

Guarantees:

1. Never reads outside `[df, df + blockSize)`.
2. `*pathU8` is set (malloc, caller frees) only for `OK`; it is the whole first path as UTF-8 /
   WTF-8, never cut, never converted into the code page.
3. `*count` (optional) is the number of paths for `OK`, else 0.
4. Lengths are counted in UTF-16 units (a narrow name after decoding).
5. `SalEditInsertFits`: TRUE when `textUnits - selUnits + insertUnits <= limitUnits`; FALSE for a
   negative argument or `selUnits > textUnits`; computed without overflow (64-bit).

Callers: `toolbar5.cpp` (user menu bar), `editwnd.cpp` (command line), `stswnd.cpp` (directory line)
through `SalGetDropFirstPathU8(IDataObject*, char**, int*)` in `shellib.cpp`.

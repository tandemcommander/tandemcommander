# Contract - `src/common/saltopindexmem.h` (feature 494)

```cpp
template <int PathCap, int Levels> class CSalTopIndexMemW
{
public:
    CSalTopIndexMemW();                             // cleared
    void Clear();
    void Push(LPCWSTR path, int topIndex);          // remember 'topIndex' for leaving 'path' downwards
    BOOL FindAndPop(LPCWSTR path, int& topIndex);   // the top index for returning to 'path'
    int GetCount() const;                           // for tests
    LPCWSTR GetPath() const;                        // for tests
};
```

1. Nothing is ever written outside the object: `Push` measures `path` before copying; a path of
   `PathCap` characters or more (or NULL) clears the memory and is not copied - never cut.
2. For every path that fits, the decisions are those of the Registry Editor's `CTopIndexMem` before
   494: continuation test (`path` = `Path` + `\` + one component, case-insensitive by
   `CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE)`), drop of the oldest level at `Levels`,
   `FindAndPop` matching with a trailing `\` ignored and cutting the last component.
3. Header-only, needs `<windows.h>`; `PathCap >= 2`, `Levels >= 1`.
4. Users: `src/plugins/regedt` (`CTopIndexMem` = `CSalTopIndexMemW<MAX_FULL_KEYNAME, TOP_INDEX_MEM_SIZE>`).

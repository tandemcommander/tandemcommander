# Contract - the shell delete helper (internal to the core, feature 518)

Not a plug-in interface. Callers: `CFilesWindow::DeleteThroughRecycleBin`, `CFindDialog::OnDelete`,
`SalRecycleSingleItem` (worker).

## `src/common/salpathfits.h` (header-only, also for plug-ins later)

- `int SalUtf16UnitsU8(const char* text)` - UTF-16 units of WTF-8 text (4-byte sequence = 2, any other
  sequence or a stray byte = 1); `NULL` = 0.
- `BOOL SalPathFitsU8(const char* text, int target)` - TRUE when the whole text fits the target:
  - `SAL_PATHFIT_CLASSIC`: units <= 259 (a classic Win32 path, `MAX_PATH` with its terminator);
  - `SAL_PATHFIT_EXTENDED`: units + prefix <= 32,766 (prefix `\\?\` = 4; a UNC path `\\s\x` becomes
    `\\?\UNC\s\x` = +6);
  - `SAL_PATHFIT_SHELLITEM`: units <= `SAL_SHELLITEM_MAX_UNITS` (measured parse limit);
  - `SAL_PATHFIT_NAME`: one component, units <= 255.
- Never measures bytes; never cuts.

## `src/salshdelete.h`

```text
class CShellDelete
  BOOL Add(const char* pathU8)              FALSE = low memory (caller refuses the whole delete)
  void Run(HWND owner, int mode)            mode: SHDEL_RECYCLE | SHDEL_PERMANENT, flags SHDEL_SILENT,
                                            SHDEL_SYSTEMQUESTIONS (permanent only)
  int Count(int state) / item access
  BOOL UserCancelled()
```

- Recycle mode never deletes an item permanently: the sink returns
  `HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE)` from `PreDeleteItem` when
  `TSF_DELETE_RECYCLE_IF_POSSIBLE` is missing; that item becomes SetAside, the run continues after it.
- No `FOF_NOERRORUI`: the system's Retry / Cancel stays.
- Items over the shell item limit become TooLong before any operation.

## Helpers for the UI callers (`salshdelete.cpp`)

- `BOOL SalWindowsConfirmsRecycle()` - `SHGetSettings(SSF_NOCONFIRMRECYCLE)` FALSE.
- `BOOL SalAskDeleteSetAside(HWND, CShellDelete&)` - one question naming the SetAside items (up to 20,
  then "and N more"); No marks them Declined.
- `void SalReportShellDelete(HWND, CShellDelete&)` - one message naming TooLong / Failed items with the
  reason; nothing when none.

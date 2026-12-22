# Contract: plug-in interface 112 - UTF-8 and wide variants of the code-page services (feature 527)

`LAST_VERSION_OF_SALAMANDER` 111 -> **112**. Append-only: methods at the **end** of `CSalamanderGeneralAbstract`,
`CSalamanderREGEXPSearchData` (`spl_gen.h`) and `CGUIProgressBarAbstract` (`spl_gui.h`); these three are implemented
only by the program. History entry in `spl_vers.h`. No existing method, constant or structure changes.

- A plug-in built for 104-111 loads and gets the same answers from the old services, byte for byte.
- A plug-in built against 112 that may run on an older program checks the version passed at entry (>= 112)
  before calling a new method. The plug-ins of the tree require the current version at load.

## Rules of all new services

1. `U8` = the texts are UTF-8 (names: WTF-8, an unpaired surrogate survives); `W` = UTF-16.
2. The caller gives the size of its space, terminator included. A text that does not fit is **refused, never cut**:
   the space holds an empty text. Each service below says how it reports it. (`SafeGet...FileNameW` follow Windows, see there.)
3. A required space that is NULL or has a size <= 0 is a refusal. A space marked *may be NULL* is not wanted when
   it is NULL; not NULL with a size <= 0 is a refusal. A required input that is NULL (`index`, `conversion`) or an unknown `mode` gives FALSE / 0 and empty outputs.
   A text only shown that is not valid UTF-8 is shown with U+FFFD for the wrong bytes.
4. Every new service can be called where its old one can (thread, dialog parent).
5. A buffer of `SAL_SHORTTEXT_U8` (600) bytes holds every text of the services marked **S**, in every translation
   shipped with the program, and every name of a conversion table. A path: `SAL_MAX_PATH_UTF8` (`spl_base.h`) holds the
   longest one of Windows; a caller limited to `MAX_PATH` units needs `3 * MAX_PATH` bytes (never `MAX_PATH` bytes).

## New methods of CSalamanderGeneralAbstract, in this order

```cpp
#define SAL_SHORTTEXT_U8 600

// the folder picker. All texts UTF-8; 'title', 'comment' and 'initDir' may be NULL; an 'initDir' that is not
// UTF-8 is ignored. 'path' gets the picked folder: TRUE. FALSE: cancelled; or the folder (or the target of a
// folder shortcut) does not fit 'pathSize' - the user is told; or the picker could not be shown (no message).
// 'path' is then not changed. 'path' may be the same buffer as 'initDir', 'title' or 'comment'.
// any thread (COM is set up for the call when needed)
virtual BOOL WINAPI GetTargetDirectoryU8(HWND parent, const char* title, const char* comment, char* path,
                                         int pathSize, BOOL onlyNet, const char* initDir) = 0;

// GetOpenFileNameW / GetSaveFileNameW; when Windows refuses the start name, tried once more in Documents with
// 'lpstrFile' cleared (as SafeGetOpenFileName / SafeGetSaveFileName). On FALSE the content of 'lpstrFile' is
// undefined, as in Windows: CommDlgExtendedError() is 0 = cancelled, FNERR_BUFFERTOOSMALL = the name does not
// fit 'nMaxFile' (the caller tells the user). Any thread
virtual BOOL WINAPI SafeGetOpenFileNameW(LPOPENFILENAMEW lpofn) = 0;
virtual BOOL WINAPI SafeGetSaveFileNameW(LPOPENFILENAMEW lpofn) = 0;

// S. a size of a file or disk; 'mode' as PrintDiskSize. TRUE = written; FALSE = refused, or an unknown 'mode'
// any thread
virtual BOOL WINAPI PrintDiskSizeU8(char* buf, int bufSize, const CQuadWord& size, int mode) = 0;

// S. a time in seconds ("1 hr 34 min"). TRUE = written. Any thread
virtual BOOL WINAPI PrintTimeLeftU8(char* buf, int bufSize, const CQuadWord& secs) = 0;

// S. "XXX files and YYY directories"; 'mode' epfdmXXX. The length of the text in bytes, 0 = refused. Any thread
virtual int WINAPI ExpandPluralFilesDirsU8(char* buf, int bufSize, int files, int dirs, int mode,
                                           BOOL forDlgCaption) = 0;
// S. "BBB bytes in XXX files and YYY directories"; with 'useSubTexts' the marks <...> for LookForSubTexts
virtual int WINAPI ExpandPluralBytesFilesDirsU8(char* buf, int bufSize, const CQuadWord& selectedBytes, int files,
                                                int dirs, BOOL useSubTexts) = 0;

// the conversion tables, as EnumConversionTables; 'name' is UTF-8 (NULL = a separator) and, like 'table',
// valid until the program ends. The same tables at the same 'index' as EnumConversionTables.
// 'name' and 'table' may be NULL. Any thread
virtual BOOL WINAPI EnumConversionTablesU8(HWND parent, int* index, const char** name, const char** table) = 0;

// finds the table named 'conversion' (see "Names of conversion tables") and copies its 256 bytes to 'table'
// (may be NULL: only the name is wanted). 'name' (may be NULL) gets the name EnumConversionTablesU8 gives for
// it - the one to keep, compare with the list and store. FALSE = not found, or 'name' does not fit: then
// 'table' is not changed and 'name' is empty. 'name' may be the same buffer as 'conversion'. Any thread
virtual BOOL WINAPI GetConversionTableU8(HWND parent, char* table, const char* conversion, char* name,
                                         int nameSize) = 0;

// S. the name of the Windows code page of this region (convert.cfg), "" when convert.cfg has no such line, the
// program's word for "ANSI" when there is no convert.cfg. FALSE = refused. Any thread
virtual BOOL WINAPI GetWindowsCodePageU8(HWND parent, char* codePage, int codePageSize) = 0;

// S. as RecognizeFileType. 'isText' and 'codePage' may be NULL. FALSE = 'codePage' is not NULL and the name
// does not fit ('isText' is valid also then). Any thread
virtual BOOL WINAPI RecognizeFileTypeU8(HWND parent, const char* pattern, int patternLen, BOOL forceText,
                                        BOOL* isText, char* codePage, int codePageSize) = 0;

// the program and its plug-ins, as EnumInstalledModules: TRUE = 'index' moved to the next module, a text that
// does not fit is ""; FALSE = no more. 'module' = the full name. Main thread only
virtual BOOL WINAPI EnumInstalledModulesU8(int* index, char* module, int moduleSize, char* version,
                                           int versionSize) = 0;

// S. commands of the program for a menu: TRUE = the command exists, a name that does not fit is "". 'salCmd' (Enum),
// 'nameBuf', 'enabled' and 'type' may be NULL. '*enabled' is always written (TRUE for a command that is always
// available; the old GetSalamanderCommand leaves it unset then). Threads as the old pair
virtual BOOL WINAPI EnumSalamanderCommandsU8(int* index, int* salCmd, char* nameBuf, int nameBufSize, BOOL* enabled,
                                             int* type) = 0;
virtual BOOL WINAPI GetSalamanderCommandU8(int salCmd, char* nameBuf, int nameBufSize, BOOL* enabled, int* type) = 0;

// S. the text of a GFN_XXX error. Returns 'buf' (usable as an argument), "" when refused. Any thread
virtual char* WINAPI GetGFNErrorTextU8(int GFN, char* buf, int bufSize) = 0;

// S. the hot key of the plug-in's menu item 'id' as GetMenuItemHotKey; TRUE = the item exists, a text that does
// not fit is "". 'hotKey' and 'hotKeyText' may be NULL. Main thread only
virtual BOOL WINAPI GetMenuItemHotKeyU8(int id, WORD* hotKey, char* hotKeyText, int hotKeyTextSize) = 0;
```

## New methods of other objects

```cpp
// CSalamanderREGEXPSearchData: S. the error of the last Set / SetFlags as UTF-8. TRUE = 'buf' has the text;
// FALSE = no error, or refused
virtual BOOL WINAPI GetLastErrorTextU8(char* buf, int bufSize) const = 0;

// CGUIProgressBarAbstract: as SetProgress / SetProgress2, 'text' is UTF-8 (NULL = per cent). The text is copied;
// one that is not valid UTF-8 is shown with U+FFFD for the wrong bytes. Any thread, but the thread of the bar's
// window must be running (a message is sent), as SetProgress
virtual void WINAPI SetProgressU8(DWORD progress, const char* text) = 0;
virtual void WINAPI SetProgress2U8(const CQuadWord& progressCurrent, const CQuadWord& progressTotal,
                                   const char* text) = 0;
```

## Names of conversion tables

`convert\<region>\convert.cfg` stores names as bytes of the code page named by its line
`WINDOWS_CODE_PAGE_IDENTIFIER`. The new services give each name as UTF-8: bytes that are valid UTF-8 as they are,
others read through that code page (through the system's when the line is missing or Windows lacks it).

Without a readable convert.cfg there are two built-in tables; their names and the name of the code page are texts of the
program (`LoadStrU8`). The loader shortens a name to 199 bytes (the old services keep giving those); its UTF-8 form ends at a whole character. A table whose UTF-8
name cannot be made (no memory) is not loaded at all, so a NULL name is always a separator and both lists agree.
On a system whose code page is UTF-8 "the system's" means the legacy code page of its language.

In a comparison the units up to U+0020, `-` and `&` do not count (nothing else is skipped) and upper and lower case are the
same (Windows' ordinal rule). `GetConversionTableU8` tries, and takes the first step that finds a table:

1. the UTF-8 name (the first table that has it);
2. what `GetConversionTable` accepts: the bytes of convert.cfg, also when they were read through the *system* code
   page and stored as UTF-8 (settings of versions up to 0.6.1);
3. the bytes of convert.cfg converted **forward**, as the registry service of earlier versions stored them
   (`MultiByteToWideChar(cp, 0)`), for each Windows ANSI code page (874, 932, 936, 949, 950, 1250-1258) and UTF-8: settings
   made on another computer. The conversion may lose letters (measured: 5 of the 8 accented names of `centeuro` on 932,
   936 and 950, all 8 on 949 do not convert back), so it counts only when all matches are the same table.

The empty name matches nothing. `EnumConversionTables`, `GetConversionTable`, `GetWindowsCodePage` and
`RecognizeFileType` keep giving and taking the raw bytes.

## Old services and their replacements

The headers mark each old one "kept for plug-ins built for older versions" (`CopyTextToClipboard`: "for content in a code page"); `tools/check_plugin_services.py` fails the
build when a plug-in of the tree calls it.

| Old | Encoding of its texts | New |
|---|---|---|
| `GetTargetDirectory` | in: UTF-8 or code page; out: code page, best fit | `GetTargetDirectoryU8` |
| `SafeGetOpenFileName`, `SafeGetSaveFileName` | code page | `...W` |
| `PrintDiskSize` | mixed: UTF-8 numbers, code-page words | `PrintDiskSizeU8` |
| `PrintTimeLeft` | code page | `PrintTimeLeftU8` |
| `ExpandPluralFilesDirs` | code page | `ExpandPluralFilesDirsU8` |
| `ExpandPluralBytesFilesDirs` | UTF-8 (since 157), cut at 200 bytes | `ExpandPluralBytesFilesDirsU8` |
| `EnumConversionTables`, `GetConversionTable`, `GetWindowsCodePage`, `RecognizeFileType` | bytes of convert.cfg | `...U8` |
| `EnumInstalledModules` | mixed: the program's folder in the code page, a plug-in's name in UTF-8 | `EnumInstalledModulesU8` |
| `EnumSalamanderCommands`, `GetSalamanderCommand` | code page | `...U8` |
| `GetGFNErrorText` | code page | `GetGFNErrorTextU8` |
| `GetMenuItemHotKey` | code page | `GetMenuItemHotKeyU8` |
| `CSalamanderREGEXPSearchData::GetLastErrorText` | code page | `GetLastErrorTextU8` |
| `CGUIProgressBarAbstract::SetProgress`, `SetProgress2` with a text | code page | `SetProgressU8`, `SetProgress2U8` |
| `CopyTextToClipboard` with a text | code page | `CopyTextToClipboardW` (exists already; the item's table: no third form needed) |

`SetProgress` / `SetProgress2` with `NULL` for the text have no encoding; the check allows them.

`CopyTextToClipboard` stays the right service for the **content of a file in a code page** (binary data of a hex view, a cell or a
line of an 8-bit text): it puts the bytes on the clipboard unchanged, while a way through UTF-16 would lose the ones the code
page does not know (932, 936, 949, 950, UTF-8). The check allows such a call only with the mark `// code-page content: <reason>`.

## Code-page services without a new variant, and why

| Service | Reason |
|---|---|
| `LoadStr` | `LoadStrW` exists; `SplLoadStrU8` (`splloadstru8.h`) gives UTF-8 |
| `SalRegQueryValue`, `SalRegQueryValueEx` | thin wrappers of the Windows `A` calls; use `RegQueryValueExW` |
| `CSalamanderRegistryAbstract`: names of keys and values | a plug-in's own constants, ASCII; the *data* of texts is UTF-8 |
| `CSalamanderDebugAbstract::AddModuleWithPossibleMemoryLeaks` | debug builds only |
| `GetConfigParameter(SALCFG_VIEWERFONT)` | a `LOGFONTA`, as Windows defines it |
| `CheckAndCreateDirectory`, text in `errBuf` | UTF-8 except the text "path too long" (code page); given to a message box, which takes both |
| case and comparison services (`ToLowerCase`, `StrICmp`, `IsTheSamePath`, ...) | work with byte tables, not with texts to show; names are compared with `salnameorder.h` |
| captions and labels given by the plug-in: `DialogError` / `DialogQuestion` title, `CreateSafeWaitWindow` caption, `MSGBOXEX_PARAMS::CheckBoxText`, `CColumn::Name` / `Description` with `SetColumnName` and `GetColumn` (which gives them back), `GetNoItemsInPanelText`, `LoadLanguageModule`'s plug-in name | the texts are the plug-in's own; `GetColumn` gives back also the program's standard column names, in the code page, but the plug-ins of the tree read only the column's ID; outside the item's table. Recorded as a backlog item |

## Services that are UTF-8 already

`GetErrorText` (the code page only when Windows' text cannot be made UTF-8), `NumberToStr`, `PointToLocalDecimalSeparator`,
`GetCommonFSOperSourceDescr` and the services with a name or path, except those listed above; the disk-space and volume
services also take a path that is not UTF-8 as code page. The complete list with evidence:
[service-encodings.tsv](../service-encodings.tsv); the headers state it at each method.

## Program side

- Each new text is composed whole in the program's own space, then copied or refused. The old functions keep their code
  and their limits.
- The UTF-8 names of conversion tables are made once, when the tables are loaded.
- Pure rules: `src/common/salconvname.h`, checked by `saltests`.
- Before a language module is loaded, the English words of the old functions are used.
- The error of a regular expression is kept as its number, so its text is loaded as UTF-8, not converted.
- Downgrade: a version up to 0.6.1 on a system whose code page lacks the letters does not find an accented name stored by 112 (Code
  Viewer, DB Viewer, File Comparator) and uses no conversion.

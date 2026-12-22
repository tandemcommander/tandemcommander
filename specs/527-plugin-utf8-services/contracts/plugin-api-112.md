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
   the space holds an empty text. Each service below says how it reports it.
3. `buf == NULL` or a size <= 0 is a refusal; nothing is written.
4. Every new service can be called where its old one can (thread, dialog parent).
5. A buffer of `SAL_SHORTTEXT_U8` (600) bytes holds every text of the services marked **S**, in every translation
   shipped with the program, and every name of a conversion table. Paths have no such constant except
   `SAL_MAX_PATH_UTF8` (`spl_base.h`), which holds the longest path of Windows.

## New methods of CSalamanderGeneralAbstract, in this order

```cpp
#define SAL_SHORTTEXT_U8 600

// the folder picker. All texts UTF-8; 'title', 'comment' and 'initDir' may be NULL. 'path' gets the picked
// folder: TRUE. FALSE: cancelled, or the folder (or the target of a folder shortcut) does not fit 'pathSize' -
// the user is told; 'path' is then not changed. 'path' may be the same buffer as 'initDir' or 'title'.
// any thread (COM is set up for the call when needed)
virtual BOOL WINAPI GetTargetDirectoryU8(HWND parent, const char* title, const char* comment, char* path,
                                         int pathSize, BOOL onlyNet, const char* initDir) = 0;

// GetOpenFileNameW / GetSaveFileNameW that try once more without the start name when Windows
// refuses it (as SafeGetOpenFileName / SafeGetSaveFileName). Any thread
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
// valid until the program ends. Any thread
virtual BOOL WINAPI EnumConversionTablesU8(HWND parent, int* index, const char** name, const char** table) = 0;

// finds the table named 'conversion' (see "Names of conversion tables") and copies its 256 bytes to 'table'
// (may be NULL: only the name is wanted). 'name' (may be NULL) gets the name EnumConversionTablesU8 gives for
// it - the one to keep, compare with the list and store. FALSE = not found, or 'name' does not fit: then
// 'table' is not changed and 'name' is empty. 'name' may be the same buffer as 'conversion'. Any thread
virtual BOOL WINAPI GetConversionTableU8(HWND parent, char* table, const char* conversion, char* name,
                                         int nameSize) = 0;

// S. the name of the Windows code page of this region (convert.cfg), "" when it has none. FALSE = refused
virtual BOOL WINAPI GetWindowsCodePageU8(HWND parent, char* codePage, int codePageSize) = 0;

// S. as RecognizeFileType. 'isText' and 'codePage' may be NULL. FALSE = 'codePage' is not NULL and the name
// does not fit ('isText' is valid also then). Any thread
virtual BOOL WINAPI RecognizeFileTypeU8(HWND parent, const char* pattern, int patternLen, BOOL forceText,
                                        BOOL* isText, char* codePage, int codePageSize) = 0;

// the program and its plug-ins, as EnumInstalledModules: TRUE = 'index' moved to the next module, a text that
// does not fit is ""; FALSE = no more. 'module' = the full name. Main thread only
virtual BOOL WINAPI EnumInstalledModulesU8(int* index, char* module, int moduleSize, char* version,
                                           int versionSize) = 0;

// S. commands of the program for a menu, as the old pair: TRUE = the command exists, a name that does not fit is
// "". 'nameBuf' may be NULL. Any thread
virtual BOOL WINAPI EnumSalamanderCommandsU8(int* index, int* salCmd, char* nameBuf, int nameBufSize, BOOL* enabled,
                                             int* type) = 0;
virtual BOOL WINAPI GetSalamanderCommandU8(int salCmd, char* nameBuf, int nameBufSize, BOOL* enabled, int* type) = 0;

// S. the text of a GFN_XXX error. Returns 'buf' (usable as an argument), "" when refused. Any thread
virtual char* WINAPI GetGFNErrorTextU8(int GFN, char* buf, int bufSize) = 0;

// S. the hot key of the plug-in's menu item 'id' as GetMenuItemHotKey; TRUE = the item exists, a text that does
// not fit is "". Main thread only
virtual BOOL WINAPI GetMenuItemHotKeyU8(int id, WORD* hotKey, char* hotKeyText, int hotKeyTextSize) = 0;
```

## New methods of other objects

```cpp
// CSalamanderREGEXPSearchData: S. the error of the last Set / SetFlags as UTF-8. TRUE = 'buf' has the text;
// FALSE = no error, or refused
virtual BOOL WINAPI GetLastErrorTextU8(char* buf, int bufSize) const = 0;

// CGUIProgressBarAbstract: as SetProgress / SetProgress2, 'text' is UTF-8 (NULL = per cent). The text is copied;
// one that is not valid UTF-8 is shown with U+FFFD for the wrong bytes
virtual void WINAPI SetProgressU8(DWORD progress, const char* text) = 0;
virtual void WINAPI SetProgress2U8(const CQuadWord& progressCurrent, const CQuadWord& progressTotal,
                                   const char* text) = 0;
```

## Names of conversion tables

`convert\<region>\convert.cfg` stores names as bytes of the code page named by its line
`WINDOWS_CODE_PAGE_IDENTIFIER`. The new services give each name as UTF-8: bytes that are valid UTF-8 as they are,
others read through that code page (through the system's when the line is missing or Windows lacks it).

Spaces, control characters, `-` and `&` do not count in a comparison, upper and lower case are the same
(Windows' ordinal rule). `GetConversionTableU8` tries, and takes the first table that matches:

1. the UTF-8 name;
2. what `GetConversionTable` accepts: the bytes of convert.cfg, also when they were read through the *system* code
   page and stored as UTF-8 (settings of versions up to 0.6.1);
3. the same through any other Windows code page (settings made on another computer), exact conversions only;
4. the bytes with U+FFFD for each one that is not UTF-8 (settings made under *Beta: Use Unicode UTF-8*), only when
   exactly one table matches.

The empty name matches nothing. `EnumConversionTables`, `GetConversionTable`, `GetWindowsCodePage` and
`RecognizeFileType` keep giving and taking the raw bytes.

## Old services and their replacements

The headers mark each old one "kept for plug-ins built for older versions"; `tools/check_plugin_services.py` fails the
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
| `CopyTextToClipboard` | code page | `CopyTextToClipboardW` (exists already; the item's table: no third form needed) |

`SetProgress` / `SetProgress2` with `NULL` for the text have no encoding; the check allows them.

Content of files in the code page (cells of a code-page table, lines of a code-page text) goes to the clipboard through the
shared helper `SplCopyLegacyTextToClipboard` (`splunicode.h`): `CP_ACP` to UTF-16, zero bytes kept, then `CopyTextToClipboardW`.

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
| captions and labels given by the plug-in: `DialogError` / `DialogQuestion` title, `CreateSafeWaitWindow` caption, `MSGBOXEX_PARAMS::CheckBoxText`, `CColumn::Name` / `Description`, `GetNoItemsInPanelText` | they take a text, they return none, so nothing a plug-in gets is damaged; outside the item's table. Recorded as a backlog item |

## Services that are UTF-8 already

`GetErrorText`, `NumberToStr`, `PointToLocalDecimalSeparator`, `GetCommonFSOperSourceDescr` and every service with a
name or path not listed above. The complete list with evidence: [service-encodings.tsv](../service-encodings.tsv); the headers
state it at each method.

## Program side

- Each new text is composed whole in the program's own space, then copied or refused. The old functions keep their code
  and their limits.
- The UTF-8 names of conversion tables are made once, when the tables are loaded.
- Pure rules: `src/common/salconvname.h`, checked by `saltests`.
- Before a language module is loaded, the English words of the old functions are used.

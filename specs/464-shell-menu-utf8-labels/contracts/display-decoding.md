# Contract - display decoding of code-page text (feature 464)

`src/common/salunicode.h` / `.cpp` (core and every project that links `salunicode.cpp`).

## SalAcpToWDisplayCp (pure)

```cpp
int SalAcpToWDisplayCp(const char* src, int srcLen, UINT acp, UINT legacyCp, WCHAR* buf, int bufSize);
```

- `src` holds `srcLen` bytes (`-1` = up to and including the terminating NUL, which is then converted too).
- `acp != CP_UTF8` → the result of `MultiByteToWideChar(acp, 0, src, srcLen, buf, bufSize)` (also the size
  query with `buf == NULL`).
- `acp == CP_UTF8` → the input is split into maximal runs: a run of valid UTF-8 sequences (RFC 3629: no overlong
  forms, no surrogates U+D800..U+DFFF, nothing above U+10FFFF) decodes as UTF-8; a run of bytes that are not part
  of a valid sequence decodes with `MultiByteToWideChar(legacyCp, 0, run)`; when that fails, each byte of the
  run becomes U+FFFD. A NUL byte is valid UTF-8 (U+0000).
- Returns the number of UTF-16 units written (including the terminator when `srcLen == -1`), or the required size
  when `buf == NULL` / `bufSize == 0`; 0 when `src` is NULL or `bufSize` is too small (nothing partial is
  promised).
- Never reads past `srcLen` bytes, never writes past `bufSize` units.

## SalAcpToWDisplay / SalAcpToWDisplayAlloc

```cpp
int SalAcpToWDisplay(const char* src, int srcLen, WCHAR* buf, int bufSize);
WCHAR* SalAcpToWDisplayAlloc(const char* src, int srcLen = -1, int* outLen = NULL); // free()
UINT SalLegacyAnsiCodePage();
```

- `acp` = `GetACP()`, `legacyCp` = `SalLegacyAnsiCodePage()`: `LOCALE_IDEFAULTANSICODEPAGE` of
  `LOCALE_SYSTEM_DEFAULT` when it is a valid installed code page other than 65001, else 1252 (read once).
- The Alloc form always returns a terminated string (`outLen` = units without the terminator); NULL only for
  NULL input or a failed allocation.
- **Display only.** The result is drawn, measured or shown in a window and then discarded; it is never stored as
  a name or path (the same rule as `SalU8ToWDisplay`, feature 041).
  **One exception**, found by the static audit: the two intake tolerances for code-page bytes,
  `SalLegacyToU8Alloc` (plug-in metadata, registry key and value names of the Registry Editor) and
  `SalRegSetValueExW8` (string data), both decode with it, so a REGEDIT4 name and the data written with it agree.
  With an ANSI code page other than 65001 both are exactly `CP_ACP` as before. Under 65001 the bytes become the
  system locale's legacy code page instead of U+FFFD, which loses nothing.
- `SalAcpDisplayCharLen(text, len, i)` gives the grouping of bytes into characters of the decoding. The fallback
  measurement of `fileswn4.cpp` (`GetTextExtentExPointU8`, code-page names of plug-in file systems) uses it to
  measure text exactly as it is drawn.

## Where it is used

| Use | Rule |
|---|---|
| program text drawn or measured with GDI (LoadStr, column names, message text, button text, ...) | `SalAcpToWDisplay*` + the W GDI function |
| `CMenuItem` columns, menu bar items, tooltips, message box body (UTF-8 first) | strict UTF-8 first (unchanged), the fallback branch `SalAcpToWDisplay*` + W |
| `SalSetWindowTextU8` with text that is not valid UTF-8 | ACP 65001: `SalAcpToWDisplayAlloc` + `SalSetWindowTitleW`; any other ACP: `SetWindowTextA` as before |
| `SalLegacyToU8Alloc` (valid UTF-8 kept; else) | `SalAcpToWDisplay` then UTF-16 → UTF-8 (identical to the old CP_ACP decode except under 65001) |

## Wide GDI wrappers (core, `src/salacpdraw.h`)

Thin wrappers with the A function's signature, converting with `SalAcpToWDisplay` (stack buffer up to 512
units, heap above) and calling the W function: `SalDrawTextAcp`, `SalTextOutAcp`, `SalExtTextOutAcp` (no
`lpDx`), `SalGetTextExtentPoint32Acp`. `DT_MODIFYSTRING` is removed from the format silently (the A text
cannot be written back; no caller asks for it). Per-byte extents of code-page text are measured by
`GetTextExtentExPointU8` (`src/fileswn4.cpp`): it walks the characters with `SalAcpDisplayCharLen`, measures the
UTF-16 text and gives byte `i` the extent after the UTF-16 unit that ends the character containing byte `i`.

## The copy of a Windows menu (`CMenuPopup::LoadFromHandle`, `salmenutext.h`)

Every label of a Windows menu the program copies into its own menus (the shell context menus, the system menu,
and the plug-in API `SetTemplateMenu`) is read with `GetMenuItemInfoW` - whole, whatever its length - and kept as
UTF-8 (`SalMenuItemTextU8Alloc`). A label is what Windows holds as UTF-16: a menu built with the A functions
from code-page text (resources, `LoadMenu`, `AppendMenuA` of code-page text) reads back right under every code
page. A plug-in that put UTF-8 bytes into a Windows menu through the A functions got its bytes back unchanged
before 464 and now gets what Windows made of them (the bytes decoded with the code page): such a plug-in builds
its menu with the W functions (or the program's own menu API). No plug-in of the tree does that (FTP uses
`LoadMenu` resources).

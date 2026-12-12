# Contract - reading a window's text into a fixed buffer (feature 465)

Header: `src/common/salwintext.h` (header-only; the core and the plug-ins include it).

## SalWToCpBuf(UINT cp, const WCHAR* w, int wLen, char* buf, int bufSize, BOOL* whole)

- `wLen < 0`: `w` is null-terminated. `w == NULL`: the empty text.
- `bufSize <= 0` or `buf == NULL`: writes nothing, returns 0, `*whole` = (the text is empty).
- The code-page form (`WideCharToMultiByte(cp, 0, ...)`) with its terminator fits `bufSize`: written
  whole, `*whole = TRUE`.
- Otherwise: the longest prefix of whole characters (a surrogate pair is one character) whose form fits
  `bufSize - 1` bytes, then the terminator; `*whole = FALSE`.
- Always terminated when `bufSize > 0`. Returns the bytes written without the terminator.
- A conversion failure: empty text, `*whole = FALSE`.

## SalGetWindowTextCp(HWND h, char* buf, int bufSize, BOOL* whole = NULL)

The window's whole text through `GetWindowTextLengthW` / `GetWindowTextW` (heap copy, wiped before it
is freed), then `SalWToCpBuf(CP_ACP, ...)`. No memory: `buf` empty, `*whole = FALSE`. Returns the bytes
written. `SalGetDlgItemTextCp(HWND dlg, int id, ...)`: the same for a dialog item (no item: empty,
whole). `SalWindowTextFitsCp(HWND h, int bufSize)`: TRUE when the whole code-page form fits.

## Callers

- A caller that keeps user text either guarantees `whole` (its buffer holds the longest text the field
  accepts: 3 bytes per UTF-16 unit + 1 for a field limited to N units) or refuses when `whole` is FALSE.
- UTF-8 text uses the core's `SalGetWindowTextU8` / `SalWindowTextFitsU8` (or a plug-in's UTF-8 helper),
  never this code-page form.

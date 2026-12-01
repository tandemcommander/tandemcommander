# Contract - `SalViewerFindBytes` (src/common/salviewfind.h, feature 446)

```cpp
int SalViewerFindBytes(const char* u8, int u8Len, int enc, unsigned int codePage,
                       char* out, int outCap, int* outLen);
```

| Input | Result |
|---|---|
| `u8 == NULL`, `out == NULL`, `outLen == NULL`, `u8Len < 0`, `outCap <= 0` | `SVFB_BADARG`, `*outLen = 0` (when not NULL) |
| `enc != 0` (UTF-8, UTF-16 LE / BE) | the UTF-8 bytes unchanged, `SVFB_OK` |
| `enc == 0`, `codePage` is `CP_UTF8`, or `CP_ACP` on a system whose ANSI code page is 65001 | the UTF-8 bytes unchanged, `SVFB_OK` |
| `u8Len == 0` | empty, `SVFB_OK` |
| `enc == 0`: invalid UTF-8 or a WTF-8 lone surrogate | `SVFB_NOTINCODEPAGE` |
| `enc == 0`: a character without an exact mapping (no mapping, best fit only) | `SVFB_NOTINCODEPAGE` |
| `enc == 0`: the conversion would hold a NUL byte | `SVFB_NOTINCODEPAGE` |
| `enc == 0`: the bytes (+ NUL) do not fit `outCap` | `SVFB_TOOLONG`, nothing written (never cut) |
| `enc == 0`: otherwise | the bytes in `codePage`, NUL-terminated, `*outLen` without the NUL; decoding them back gives the same UTF-16 |

`SalViewerFindRegexSafe(bytes, len, codePage)`: FALSE when a double-byte character's trail byte is
regular expression syntax (`regexp.cpp` META `^$.[()|?+*` and backslash, plus a class's `]` / `-`);
TRUE for a single-byte code page, an empty or NULL text.

Caller (viewer `CM_FINDNEXT` / `CM_FINDPREV` / `CM_FINDSET`, `CViewerWindow::PrepareFindPattern`,
revised after review 1 MUST 1):

- `SVFB_OK` (and, for a regular expression, `SalViewerFindRegexSafe`) -> `SearchData.Set` /
  `RegExp.Set` with the code page bytes; for code page content whose form differs from the UTF-8
  bytes, a second pass from the same place searches the UTF-8 bytes when the first finds nothing
  (a UTF-8 file the viewer shows as code page content - detection reads only the first 10,000
  bytes - was searched so before 446);
- `SVFB_NOTINCODEPAGE` -> only the UTF-8 bytes are searched (as before 446, never a look-alike);
  not found -> `IDS_VIEWERFIND_NOTINCP` ("Cannot find '%s'. It holds characters that the code
  page this file is shown in cannot show; if the file is in UTF-8, choose UTF-8 in the Convert
  menu.") instead of `IDS_FIND_NOMATCH` / `IDS_FIND_NOREGEXPMATCH`;
- a regular expression that is not regex-safe, or any other result (`SVFB_TOOLONG` - a code page
  never needs more bytes than UTF-8 for the same characters, so only a failed allocation reaches
  it): the UTF-8 bytes, as before 446 (`TRACE_E` for the latter).

Hex mode does not use the rule (`ConvertHexToString` as before).

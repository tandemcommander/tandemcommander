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

Caller (viewer `CM_FINDNEXT` / `CM_FINDPREV` / `CM_FINDSET`, `CViewerWindow::PrepareFindPattern`):

- `SVFB_OK` -> `SearchData.Set` / `RegExp.Set` with the bytes, then the search as before;
- `SVFB_NOTINCODEPAGE` -> message `IDS_VIEWERFIND_NOTINCP` with the typed text; nothing is
  searched, the selection and the search position stay;
- any other result (`SVFB_TOOLONG` - a code page never needs more bytes than UTF-8 for the same
  characters, so only a failed allocation reaches it) -> `IDS_TOOLONGPATH`, the refusal feature
  311 gives a Find text that does not fit; nothing is searched.

Hex mode does not use the rule (`ConvertHexToString` as before).

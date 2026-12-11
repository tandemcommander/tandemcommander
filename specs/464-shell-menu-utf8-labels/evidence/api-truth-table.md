# ANSI (A) Win32 APIs under ACP 1250 vs ACP 65001 — measured truth table

Machine: Windows 11 Pro 10.0.26300, system ANSI code page 1250 (user locale cs-CZ), OEM 852.
Measured 2026-12-11.

## How it was measured

- Source: `acptest.cpp` (all tests), `strings.rc` (string table, UTF-16 in the binary),
  `build.cmd` (MSVC v143 x64: `rc`, `cl /utf-8 /std:c++20`, exe linked `/MANIFEST:NO`, plus a
  resource-only `strings.dll` linked `/DLL /NOENTRY` from the same `.res`), `run_variants.py`
  (copies `acptest_base.exe`, embeds a manifest with `mt.exe -manifest m_<v>.manifest
  -outputresource:<exe>;#1`, runs it, writes `out_<v>.txt`).
- One binary, eleven manifest variants. `GetACP()` was checked inside every run.
- Test strings: S1 `Otevřít v Terminálu` (19 u16 / 22 UTF-8 bytes), S2 `Přidat do
  oblíbených\tCtrl+D` (27/30), S3 `Žluťoučký kůň` (13/19), S4 `日本語のテキスト` (8/24),
  S5 `Smile 😀 end` (12 u16 incl. surrogate pair / 14 bytes), S6 a 320-character Czech sentence
  repeated (320/440), S7 `Otevřít` (7/9).
- Buffers were pre-filled with 0xCC, so the tables can say how far an API wrote and whether it
  wrote a terminator. "WHOLE" means the bytes decode (with CP_ACP) to the full text.
  Under ACP 1250, CJK and emoji text is already lossy (`?`) at the W->A step. That is expected
  and is not counted as a cut.
- No window was ever visible. All windows were created without `WS_VISIBLE`. The `MessageBoxA`
  test ran on a private desktop (`CreateDesktopW`, `SetThreadDesktop`) and was closed by a timer
  calling `EndDialog`.

## 0. Which `activeCodePage` values work (this build)

| Manifest `activeCodePage` | `GetACP()` in the process | Starts? |
|---|---|---|
| none (no manifest) | 1250 | yes |
| `UTF-8` / `utf-8` | **65001** (OEM CP also 65001, MaxCharSize 4) | yes |
| `UTF-8` + Common-Controls v6 dependency | 65001 | yes |
| `Legacy` | 1250 (system) | yes |
| `ja-JP` (locale name) | **932** (lead bytes 81-9F, E0-FC; OEM 932) | yes |
| `en-US` (locale name) | **1252** (OEM 437) | yes |
| `932`, `shift_jis`, `windows-1252` | 1250: ignored without error | yes |

**A locale name gives a per-process DBCS ACP, but only part of the system follows it.** Under
`ja-JP` (ACP 932), these used 932: `LoadStringA`, the menu A APIs, `MultiByteToWideChar`, and
`IsDBCSLeadByte`. These still used the system code page 1250:

- the window-text A thunks: `GetWindowTextA` returned cp1250 bytes (`F8 ED` for `ří`) and CJK as `????`;
- `CharNextA`, which stepped 1 byte over SJIS pairs;
- GDI: a `DEFAULT_CHARSET` font is realized as charset 238;
- `CharUpperA`, which turned Czech letters into `?`.

So a `ja-JP` manifest does **not** faithfully emulate a real 932 system. The UTF-8 manifest
does reach the window-text thunks.

`GetLocaleInfo(LOCALE_USER_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE)` returns **1250 under every
manifest**, including UTF-8; the W and A forms and SYSTEM_DEFAULT agree. It reports the
locale's code page, not the process ACP.

## 1. LoadStringA / LoadStringW (from the exe and from a resource-only DLL — identical)

| Case | ACP 1250 | ACP 65001 |
|---|---|---|
| `LoadStringW` (buf 10000, and ptr form with 0) | whole, returns u16 count | same |
| `LoadStringA`, buf 10000 or bytes+1 | whole, ret = bytes = chars | **whole, ret = BYTE count** (S1: 22, S4: 24, S6: 440), NUL at `buf[ret]` |
| `LoadStringA`, buf = u16 count + 1 | whole (bytes = chars) | **cut** to ≤ buf-1 bytes at a whole character (S1 → 18 B `Otevřít v Termin`; S4 → 6 B `日本`); NUL placed right after |
| `LoadStringA`, buf too small (8) | cut to 7 bytes + NUL | cut at a whole char (never mid-sequence) + NUL; ret = bytes |
| Ends inside a multi-byte sequence? | n/a | **never** |
| Under 932 (`ja-JP`) | — | uses 932: S4 → 16 B whole; Czech → `?` |

`LoadStringA` itself is correct under 65001 when the buffer is sized in bytes. Only buffers sized
by character count lose the end.

## 2. Menu text read: GetMenuItemInfoA / GetMenuStringA (items inserted with InsertMenuItemW)

| Case | ACP 1250 | ACP 65001 |
|---|---|---|
| `GetMenuItemInfoA` `dwTypeData=NULL` length query (MIIM_STRING and MIIM_TYPE) | cch = 19 (= bytes) | **cch = u16 count** (S1 19, S4 8), **not** the byte count (22, 24) |
| `GetMenuStringA(NULL,0)` | 19 | u16 count (same as W) |
| fetch, cch_in = 2048 / query+1 / bytes+1 / u16+1 | whole | **always cut: output ≤ min(cch_in-1, u16 length) BYTES**, at a whole character. S1 → 18 B `Otevřít v Termin`, S2 → 27 B `…\tCtr`, S3 → 13 B `Žluťoučký`, S4 → 6 B `日本`, S5 → 12 B `Smile 😀 e`, S6 → 320 B (232/320 chars), S7 → 6 B `Otevř` |
| cch_out after fetch | bytes copied | bytes copied (the cut length) |
| `GetMenuStringA` return | bytes | bytes of the cut text (same rule) |
| cch_in = 8 | cut, NUL | whole-character cut + NUL |
| NUL terminator | always | always (written at byte `cch_out`) |
| Ends mid-sequence? | n/a | **never** |
| MIIM_STRING vs MIIM_TYPE | identical | identical |
| Under 932 (`ja-JP`) | — | same rule with 932: S4 → 8 B `日本語の` (4 of 8 chars) |

**Any buffer size gives the same result.** Windows converts into a byte budget equal to the item's
UTF-16 length, so under 65001 (and 932) a text with any non-ASCII character can never be read
whole through the A API. This confirms and generalises the table in
`backlog/items/polozky-v-kontextove-nabidce-jsou-orezane/desc.md`.

## 3. Menu text write with A APIs (ACP bytes), read back with GetMenuItemInfoW

`InsertMenuItemA` (MIIM_STRING and MIIM_TYPE), `SetMenuItemInfoA`, `ModifyMenuA`, `AppendMenuA`:
**whole under 1250, 65001 and 932** for every string, including the 320-character one and
the emoji. Writing A text is safe; only reading back is cut. Under 1250, characters outside the
code page arrive as `?`.

## 4. Window text

What counts is whether the window is Unicode. `IsWindowUnicode` was: STATIC or EDIT created
with `CreateWindowExA` without a Common-Controls v6 manifest = **0**; with Common-Controls v6
= **1** (the v6 controls are always W); `CreateWindowExW` = 1; a top-level window of a class
registered with `RegisterClassA` = 0.

**W window** (Unicode), text set with `SetWindowTextW`:

| Call | ACP 1250 | ACP 65001 |
|---|---|---|
| `GetWindowTextLengthA`, `WM_GETTEXTLENGTH`(A) | = chars | = **exact byte count** (S1 22, S4 24, S6 440) |
| `GetWindowTextA` / `WM_GETTEXT`(A) / `GetDlgItemTextA`, buf 2048 or bytes+1 | whole | **whole**, ret = bytes |
| same, buf = u16 count + 1 (too small in bytes) | whole (exact) | **buffer filled to the last byte, NO NUL terminator**; ret = byte length of the whole text (22 for a 20-byte buffer), i.e. **ret > buffer size**. The content inside the buffer ends on a whole character, but `strlen` runs off the end of the buffer |
| same, buf 8 | cut, 7 B + NUL, ret 7 | cut at a whole character. If the cut fills the buffer exactly (S1 `Otevří` = 8 B): **no NUL**. Otherwise NUL after the last whole character (S4: 6 B + NUL). ret = bytes of the first cchMax-1 UTF-16 units (S1 9, S4 21, S3 10): **can exceed cchMax** |
| `SetWindowTextA`(ACP bytes) → `GetWindowTextW` | whole | whole |

Rule (65001, W window): the thunk converts the first `min(cchMax-1, len)` UTF-16 units. It
returns their byte length, copies as many whole characters as fit into `cchMax` bytes, and
writes the NUL only if a byte is left. **Unterminated buffer plus a return value larger than the
buffer** means a caller that trusts `ret` or `strlen` overruns its buffer.

**A window** (`IsWindowUnicode = 0`):

| Call | ACP 1250 | ACP 65001 |
|---|---|---|
| `SetWindowTextA`(bytes) → `GetWindowTextW` / `GetWindowTextA` | whole / same bytes | whole / same bytes |
| `SetWindowTextW` (W text into an A window) | whole | **stored text cut to ≤ u16 length + 1 BYTES** at a whole character (S1 → 20 B `Otevřít v Terminá`; S4 → 9 B `日本語`; S6 → 321 B). Every later read, W or A, shows the cut text |
| A reads of that stored text, buf 2048 | — | returns the stored (cut) text whole, ret = bytes, NUL placed |
| A reads, buf u16+1 or 8 | — | cut at a whole character + NUL (EDIT(A) without Common-Controls v6: may end with a **dangling lead byte**, 1-2 bytes → U+FFFD, e.g. `Otevř\xC3`, `日本\xE8\xAA`) |

Under ACP 1252 / 932 per-process (locale-name manifest), the window-text A thunks still produced
**cp1250** bytes (S1 = `4F 74 65 76 F8 ED …`) and CJK as `????`.

## 5. GDI text with A functions — decoded by the FONT'S REALIZED CHARSET, never by the process ACP

Fonts: `MS Shell Dlg 2` and `Segoe UI`, `lfCharSet` = EASTEUROPE (238), ANSI (0), DEFAULT (1),
SHIFTJIS (128); plus `NONCLIENTMETRICS.lfMenuFont` (lfCharSet = 1 = DEFAULT). Each A form was
compared with `GetTextExtentPoint32W` and with `ExtTextOutW` / `DrawTextW` pixels in a 32-bpp
memory DC. "=MOJIBAKE" means the pixels are identical to `ExtTextOutW` of the UTF-8 bytes
decoded with the realized charset's code page.

| Font lfCharSet | `GetTextCharset` / `GetTextCharsetInfo` (realized) | ACP 1250 | ACP 65001 (manifest) |
|---|---|---|---|
| EASTEUROPE_CHARSET (238) | 238 (cp1250) | cp1250 bytes = W | **UTF-8 bytes → cp1250 mojibake** (`NĂˇzev`, `Ĺ˝luĹĄouÄŤkĂ˝ kĹŻĹ`) in ExtTextOutA, TextOutA, DrawTextA, GetTextExtentPoint32A; cp1250 bytes still = W |
| DEFAULT_CHARSET (1) | **238** (cp1250), under every manifest (1250, 65001, 932, 1252) | = W | **UTF-8 bytes → cp1250 mojibake** (identical pixels) |
| ANSI_CHARSET (0) | 0 (cp1252) | cp1252 bytes = W, cp1250 bytes wrong (`ř` missing in 1252) | UTF-8 → cp1252 mojibake (`NÃ¡zev`) |
| SHIFTJIS_CHARSET (128) | 128 (cp932) | cp932 bytes = W | UTF-8 → cp932 mojibake (`Nﾃ｡zev`); cp932 bytes = W |
| NCM lfMenuFont (DEFAULT) | 238 | = W | mojibake |

Widths (Segoe UI 16 px, DEFAULT_CHARSET): `Název` W = 43, A with UTF-8 bytes = 51 (= width of
the mojibake). S1: W 134, A(UTF-8) 168, `DrawTextA` with DT_CALCRECT 166 (W 132). Under 65001
**no font charset makes the GDI A functions decode UTF-8.** `GetTextExtentPoint32A`,
`ExtTextOutA`, `TextOutA` and `DrawTextA` must be given wide text, or the text must be converted
with the font's charset code page (which cannot represent CJK or emoji).
Not measurable here: the system-wide "Beta: UTF-8" option, where the system locale's charset
mapping might differ. With a per-process manifest the realized charset stays 238.

This explains the reported header symptom: TextOutA with UTF-8 bytes on an EASTEUROPE_CHARSET
font prints `NĂˇzev` for `Název` under the UTF-8 manifest. The control (cp1250 bytes under
ACP 1250) draws correctly.

## 6. MultiByteToWideChar / WideCharToMultiByte with CP_ACP

| Case | ACP 1250 | ACP 65001 |
|---|---|---|
| W→A→W round-trip | Czech lossless; CJK and emoji → `?` (`lpUsedDefaultChar` = TRUE) | **all lossless** |
| `lpUsedDefaultChar != NULL` with CP_ACP | accepted | **accepted** (ret OK, GLE 0, used = 0). The CP_UTF8 restriction does not apply to CP_ACP=65001 |
| `MB_PRECOMPOSED`, `WC_NO_BEST_FIT_CHARS`, `WC_COMPOSITECHECK` with CP_ACP | accepted | **accepted** (no ERROR_INVALID_FLAGS) |
| invalid bytes, flags 0 (`C5`, `80`, `ED A0 80`, `C0 AF`, `F0 9F 98`, `81`) | every byte maps to a char (0x81 → U+0081) | each bad sequence → **U+FFFD** (`ED A0 80` → 2×FFFD, `F0 9F 98` → 1×FFFD) |
| same with `MB_ERR_INVALID_CHARS` | succeeds (no invalid bytes in 1250) | **fails, GLE 1113** (ERROR_NO_UNICODE_TRANSLATION) |
| lone surrogate W→A, flags 0 | `?` | `EF BF BD` (U+FFFD) |
| lone surrogate, `WC_ERR_INVALID_CHARS` | fails GLE 1004 (invalid flags) | fails GLE 1113 |
| best fit `āć倀` | `61 E6 3F` (best-fit ā→a) | exact UTF-8 |
| W→A too small (-1, buf 4/5/6) | ret 0, GLE 122, buffer **filled** with partial output | ret 0, GLE 122, partial output **stops at a whole character** (buf 5 → 4 bytes) |
| Under 932 | — | `MB_ERR_INVALID_CHARS` fails (1113) only for a dangling lead byte (`81`, `F0 9F 98`) |

## 7. CharNextA / CharPrevA / IsDBCSLeadByte

| Case | ACP 1250 | ACP 65001 | ACP 932 (`ja-JP` manifest) |
|---|---|---|---|
| `CharNextA` over UTF-8 / DBCS text | 1 byte per step (SBCS) | **1 byte per step**: walks into the middle of UTF-8 sequences | **1 byte per step even over SJIS pairs** (follows the system 1250) |
| `CharPrevA` | 1 byte | **1 byte** | 1 byte |
| `CharNextExA(CP_UTF8, …)` | +1 (not supported) | +1 | +1 |
| `IsDBCSLeadByte` (81, 82, 9F, C5, E0, E6, F0) | all 0 | **all 0**: UTF-8 has no "lead bytes" in this API | 81/82/9F/E0/E6/F0 = 1 (follows the process ACP) |
| `GetCPInfo(CP_ACP).MaxCharSize` | 1 | 4 (LeadByte ranges empty) | 2 |

Code that walks text with `CharNextA`/`CharPrevA`/`IsDBCSLeadByte` cuts UTF-8 in the middle of a
character.

## 8. lstrcmpiA / CompareStringA / CharUpperA (ACP-encoded Czech text)

| Case | ACP 1250 | ACP 65001 |
|---|---|---|
| `lstrcmpiA("žluťoučký kůň","ŽLUŤOUČKÝ KŮŇ")` | 0 (= W) | **0 (= W)** |
| `lstrcmpA` / `lstrcmpiA` ordering (`čaj`<`dům`, `chata`>`hrad`) | = W | = W |
| `CompareStringA(LOCALE_USER_DEFAULT, NORM_IGNORECASE, ž… vs Ž…)` | 2 (equal, = W) | **3 (greater), W says 2** |
| `CompareStringA(…, NORM_IGNORECASE, "ěščřžýáíé" vs "ĚŠČŘŽÝÁÍÉ")` | 2 | **1 (less), W says 2** |
| `CompareStringA(…, 0, …)` on Czech | = W | **differs from W** (3 vs 1) |
| `CharUpperA` / `CharUpperBuffA` / `CharLowerA` on a buffer | correct | **correct on UTF-8 multi-byte text** (`žluťoučký kůň` → `ŽLUŤOUČKÝ KŮŇ`, emoji untouched) |
| `CharUpperA` single-char form (first byte) | 0x9E → 0x8E | 0xC5 → 0xC5 (no-op) |
| `IsCharAlphaA(first byte of ž)` | 1 | 0 |
| Under 932 | — | Czech letters are already `?` at W→A; CharUpperA works on `?` |

`CompareStringA` evidently decodes its input with the **locale's** ANSI code page (1250 for
cs-CZ), not CP_ACP. Under 65001 it therefore compares cp1250 mojibake. `lstrcmpiA` was correct
on these pairs.

## 9. MessageBoxA (private desktop, auto-closed)

Caption S1 and text `S2 | S4 | S5` were passed as ACP bytes. They were read back from the dialog
with `GetWindowTextW` / `GetDlgItemTextW(0xFFFF)`. Under 65001: **whole**, including CJK and
emoji. Under 1250: the CJK and emoji arrive as `?`, as expected. The call returned IDOK
after the timer closed it.

## Output files

`out_none.txt`, `out_utf8.txt`, `out_utf8_cc6.txt`, `out_cc6.txt`, `out_legacy.txt`,
`out_jaJP.txt`, `out_enUS.txt`, `out_n932.txt`, `out_shift_jis.txt`, `out_windows-1252.txt`,
`out_utf8_lower.txt`. Each holds every row with the hex bytes.

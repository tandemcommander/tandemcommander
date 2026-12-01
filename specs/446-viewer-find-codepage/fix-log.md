# Fix log - 446-viewer-find-codepage

Backlog item `viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in` (leftover of 398).
No maintainer decisions in the item.

## Measurement before (main 0aca1c89)

- `.\build.cmd` -> BUILD SUCCEEDED.
- `powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc_before_legacy.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\398-viewer-find-seed\probe\seed398_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Only legacy,u8-word"`
  (ACP 1250):
  - `u8-word` (UTF-8 `café`): pre-filled `café`, nothing asked, found - control;
  - `legacy` (ACP file `café au lait`): pre-filled `café au lait`, the search answered
    `[#32770 'Find'] Cannot find the string 'café au lait'.` - **the defect is present**.
- Reachable: F3 / Alt+F3 on a code-page text file in the internal viewer, Find (Ctrl+F / F7), OK; or
  F3 Find Next with a remembered text.

## Reading at HEAD

- `CodeCharacters` (`src/viewer2.cpp`) converts the loaded bytes by the Coding menu's table; legacy
  content is drawn by `MyTextOut` (ANSI) with the `UserCharset` font - the shown code page is the
  ANSI code page (398's seed decodes by `CP_ACP` too).
- `InitFindDialog` (`src/viewer.h`) gave `FindDialog.Text` (UTF-8 from the wide field,
  `HistoryComboBox` -> `SalGetWindowTextU8`) to `SearchData.Set` / `RegExp.Set`; `CM_FINDNEXT`
  (`src/viewer3.cpp`) compared those with `Buffer`.
- Consumers of `SearchData` / `RegExp` in the viewer: only `CM_FINDNEXT` (grep `src/viewer*.cpp`).
  `InitFindDialog` callers: `viewer3.cpp` `CM_FINDSET` path, `viewer2.cpp` `OpenViewer` (shared find
  state of 432, before the file's encoding is known).
- `LowerCase[]` = `CharLowerA` per byte (ANSI code page) - right for the converted bytes.
- The invalid-regexp message formats `RegExp.GetPattern()` into a UTF-8 template (127) - after the
  conversion that pattern is code-page bytes, so the message must show `FindDialog.Text`.

## Design

- `src/common/salviewfind.h` `SalViewerFindBytes` (contract `contracts/viewer-find-bytes.md`).
- `CViewerWindow::PrepareFindPattern` prepares `SearchData` / `RegExp` at every search by the
  current `ContentEncoding`; a text the code page cannot hold -> `IDS_VIEWERFIND_NOTINCP` (12358).

## Analyze (accepted MEDIUM findings)

- C1: backward search / Whole words not separate probe rows - the same prepared bytes feed every
  direction and the whole-word check (unchanged code).
- C2: switching the encoding between searches is not a probe row - the bytes are prepared at every
  search from the current `ContentEncoding` by construction.

## Implementation

- `src/common/salviewfind.h` (new): `SalViewerFindBytes` - code page content: UTF-8 -> UTF-16
  (strict, `MB_ERR_INVALID_CHARS`) -> the code page with `WC_NO_BEST_FIT_CHARS` and the default-char
  flag, accepted only when decoding back gives the same UTF-16 and holds no NUL byte; written whole
  or refused (`SVFB_TOOLONG`); UTF-8 / UTF-16 content and a 65001 ANSI code page: the UTF-8 bytes.
- `src/viewer.h`: `InitFindDialog` only copies the state; `PrepareFindPattern` declared.
- `src/viewer3.cpp`: `CViewerWindow::PrepareFindPattern` (hex mode as before; otherwise the rule with
  `ContentEncoding`, `CP_ACP` -> `RegExp.Set` / `SearchData.Set`; `SVFB_NOTINCODEPAGE` ->
  `IDS_VIEWERFIND_NOTINCP`, any other failure -> `IDS_TOOLONGPATH`); called in `CM_FINDNEXT` /
  `CM_FINDPREV` / `CM_FINDSET` right before the search (after the dialog); a refusal returns before
  the wait window, the selection and `FindOffset` stay. The invalid-regexp message shows
  `FindDialog.Text` (the typed pattern) instead of `RegExp.GetPattern()` (now code-page bytes).
- `src/texts.rh2` / `src/lang/texts.rc2`: `IDS_VIEWERFIND_NOTINCP` 12358 (free slot of the bundle
  12352-12367 with `IDS_FIND_NOMATCH`): "Cannot search for '%s': it holds characters that the code
  page this file is shown in cannot show."

## Unit rule (saltests)

- `TestViewerFindBytes446` (`src/saltests/saltests.cpp`): conversions (1250 `café`, Czech letters,
  upper case, a regexp class, 1251, 932 two CJK letters), refusals (zhe in 1250, e-grave in 1250 but
  accepted in 1252, a-macron best fit in 1250, c-caron best fit in 1252, an emoji, a WTF-8 lone
  surrogate, a non-UTF-8 byte, a NUL), pass-through (UTF-8 / UTF-16 content, CP_UTF8, CP_ACP vs
  GetACP), never cut (one byte short -> refused, empty), bad arguments; property (6): every byte of
  1250 / 1251 / 1252 / 1253 / 1257 decoded as 398's seed decodes the selection comes back as the
  same byte (> 1000 bytes checked); (7) every BMP character in 1250: accepted exactly when the code
  page holds it without best fit.
- First run: 1 failure - my test expected `è` in 1250 (0xE8 there is `č`): the rule was right, the
  test fixed (and `è` checked as refused in 1250, accepted in 1252).
- `saltests: 288163 checks, 0 failed`.
- **Negative control**: the header without `WC_NO_BEST_FIT_CHARS` and without the round trip ->
  `saltests: 288163 checks, 8 failed` (zhe, e-grave, a-macron, c-caron, emoji, regexp alternation,
  properties 7a/7b). Restored -> 0 failed.

## Probe

`specs/446-viewer-find-codepage/probe/find446_probe.ps1` (10 rows, RUN + END each):

- `result_after.txt`: **PASS 20, FAIL 0** - seed / typed / upper / whole / regexp found in the 1250
  file; notcp-plain, notcp-regexp, bestfit answered "Cannot search for '...': it holds characters
  that the code page this file is shown in cannot show."; u8-word and hex unchanged; registry
  restored and identical.
- `result_negcontrol.txt` (the viewer made to search the UTF-8 bytes again - `PrepareFindPattern`
  given encoding 1 - i.e. the behaviour before 446): **PASS 12, FAIL 8** - every code-page row
  "Cannot find the string ..." / "Cannot find a match for the regular expression ..."; u8-word and
  hex PASS. Control reverted, rebuilt.
- A run on the installed 0.4.0 as the "before" was not usable: the probe had no start folder for
  the right panel (098's `Start-Tc` needs `$StartDir`) - every row "Alt+F3 opened no window", same
  on the new build until the probe was fixed; the in-tree control above replaces it.
- Probe traps met: PowerShell variable names ignore case - the row settings `$R` were overwritten by
  `$r = Serve-Box` (all "found" rows judged as "refused"); renamed `$Cfg`. A Bash here-document
  turned `\a` of a path into a BEL (rule 123) - fixed with the editor.
- Regressions: 398 `seed398_probe.ps1` -> `regress_398.txt` PASS 14 / FAIL 0 (its `legacy` row now
  "asked after OK: nothing" - found; before: "Cannot find the string 'café au lait'."); 397
  `hex397_probe.ps1` -> `regress_397.txt` PASS 8 / FAIL 0.

## Translations (stop-rules §2.13)

- Step 0: one new id, `IDS_VIEWERFIND_NOTINCP` (12358, `STRINGTABLE:93:12358`); no changed ids.
- `.\build.cmd` -> BUILD SUCCEEDED; `src\vcxproj\build_langs.cmd --export-templates --module salamand`
  -> 1/1, the template holds 12358.
- Dry run: 1 unique gap per language (8), ~97 characters each.
- Real merge `--budget 3552`: DeepL characters sent 912, validation failures 0.
- Read back (all 8): formal register, one `%s`, quotes as the module uses them. French pinned
  (`translations/ui-overrides.json`, `salamand/french/IDS_VIEWERFIND_NOTINCP`, note `_feature_446`):
  DeepL wrote "ce nom" (this name) for the search text -> "ce texte"; "page de codes" -> "page de
  code" as the module's 10811 says. Merge again: 0 gaps, 0 characters.
- `python -m translate.slt --verify` -> round-trip byte-exact for every file (298 files).
- Layout drift: none (each `.slt` + 1 line, each `.origin` + 1 line).
- `.\build.cmd full` -> BUILD SUCCEEDED.

## Checks

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` / `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests -> 288,163 checks, 0 failed.
- probes: find446 20 / 0, 398 14 / 0, 397 8 / 0.

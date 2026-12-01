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

## Review

### Review 1 (refute-first, general-purpose agent)

Re-measured the defect on the installed 0.4.0 (ACP 1250: typed `café` in a 1250 file -> "Cannot
find the string 'café'"); branch build current, saltests 288,163 / 0; the item has no decisions.

- **MUST 1 - regression**: `ContentEncoding` is `VCE_LEGACY` for a UTF-8 file without a BOM whose
  first 10,000 bytes (`RECOGNIZE_FILE_TYPE_BUFFER_LEN`, `ViewerDetectEncoding`) are ASCII (also a
  forced Hex default or a NUL in the sample); before 446 its UTF-8 `café` / `ж` was found, after
  446 converted to 1250 and missed / refused. Reviewer's rows (a copy of the probe under %TEMP%):
  `u8late` and `u8late-zhe` found on 0.4.0, "Cannot find" / the refusal on the branch.
  **Fixed**: `PrepareFindPattern(u8Form, &cpRefused, &u8Pass)` - code page content: the code page
  form first, then (`goto FIND_PASS`, `FindOffset` back to `passStart`) the UTF-8 bytes from the
  same place when the forms differ and the first pass found nothing (no ESC, no error, no
  empty-match / bad-regexp message); a text the code page cannot hold is searched only as UTF-8
  (as before 446, never a look-alike) and, not found, answered by `IDS_VIEWERFIND_NOTINCP`
  reworded: "Cannot find '%s'. It holds characters that the code page this file is shown in cannot
  show; if the file is in UTF-8, choose UTF-8 in the Convert menu." (the menu is "&Convert",
  `IDS_VIEWERCODINGMENU`). Spec clarifications / FR-003 / FR-004 / SC-002 / User Story 2 revised
  (constitution II decides: autonomous run, rule). Probe rows `u8late`, `u8late-zhe` added (12,400
  ASCII bytes, then the word; Find again pre-fills the selection as the viewer draws it -
  `cafĂ©`, `Đ¶`).
- **NOTE 1 - double-byte code pages and regular expressions** (not a regression): `regexp.cpp`
  parses bytes; a converted trail byte 5C / 5B / 5D ... is syntax. **Fixed** (severity <= 5):
  `SalViewerFindRegexSafe` (META `^$.[()|?+*` + backslash + `]` `-`) - such a pattern keeps its
  UTF-8 bytes; saltests: U+30BD (83 5C), U+30AF U+30FC (81 5B), 81 5D, 81 7C unsafe; 93 FA 96 7B
  (`{` is no syntax there) and ASCII syntax safe.
- **NOTE 2** - the message had no `MSGBOXEX_SILENT`: **fixed** - it is now the not-found message box
  itself (same flags as "Cannot find").
- **NOTE 3** - unreachable `SVFB_TOOLONG` showed `IDS_TOOLONGPATH`: **fixed** - any other result
  falls back to the UTF-8 bytes (`TRACE_E`), no message.
- **NOTE 4** - the shown code page is `CP_ACP` (a custom font with another charset would draw
  another script): same assumption as 398, recorded in the spec's Assumptions; no change.

After the fixes:

- saltests `288173 checks, 0 failed` (10 new checks of the regex guard).
- `find446_probe.ps1` -> `result_after.txt` **PASS 24, FAIL 0** (12 rows; the three not-holdable rows
  answer the reworded message, `u8late` / `u8late-zhe` found).
- Negative control of the second pass (`&& FALSE` on its condition, rebuilt, reverted) ->
  `result_negcontrol_pass2.txt` (rows typed, u8late, u8late-zhe): PASS 5, FAIL 1 - `u8late`
  "Cannot find the string 'café'."; `u8late-zhe` still found (the not-holdable text goes straight
  to the UTF-8 bytes - that path is the first pass).
- `result_negcontrol.txt` stays the first round's control (the viewer searching only the UTF-8
  bytes, i.e. before 446: 8 code page rows FAIL); it predates the `u8late` rows and the rewording.
- Regressions: 398 14 / 0, 397 8 / 0.
- Translations: the English of 12358 changed - its `.origin` key `STRINGTABLE:93:12358` set to
  `english_fallback` in all 8 languages, the old French pin removed; dry run 1 gap each (~150
  characters), merge `--budget 4400`: DeepL 1,336 characters, 0 validation failures. Read back:
  de "Die Datei enthält", fr "Ce fichier contient" and hu "a „%s” fájl" made the file (or a file
  named by the text) hold the characters; ro left the menu name English ("Convert"); fr "page de
  codes". Pinned de / fr / hu / ro (`_feature_446` note): the text holds them, fr "page de code"
  (10811), ro "Converteste" (12043). cs / nl / sk / es read right (their Convert menu names match
  12043). Merge again: 0 gaps; `slt --verify` byte-exact; layout drift none.
- `.\build.cmd full` -> BUILD SUCCEEDED; encoding guard TOTAL: 0.

### Review 2 (refute-first, general-purpose agent)

No MUST. The reviewer re-measured 0.4.0 (seed / typed / regexp "Cannot find") and the branch (12
rows PASS), drove its own F3 / Shift+F3 sequences in a 1250 file and a late-UTF-8 file (correct),
a backward second pass (found), and a negative control in a scratch worktree (without
`FindOffset = passStart` the rows u8late / F3 / backward FAIL). saltests 288,173 / 0, guard 0.

- **SHOULD 1 - mixed content** (severity <= 5, fixed here): the second pass ran only when the code
  page form found nothing after the position, so in a file holding UTF-8 `café` before a 1250
  `café`, Find selected the 1250 one and F3 then said "Cannot find" - the UTF-8 hit 0.4.0 found
  first was never reached going forward. **Fixed**: the second pass also runs after a first-pass
  hit, from the same place up to that hit (`passLimit`: plain forward stops at
  `FindOffset >= limit`, backward at `FindOffset <= limit`; regexp forward `lineBegin < limit`,
  backward `lineEnd > limit`), and the nearer hit in the search direction wins (forward the smaller
  start, backward the larger); otherwise the first pass's selection, `FindOffset` and `found` are
  restored (also after ESC or a message of the second pass - the first hit stands). Probe row
  `mixed`: Find -> the UTF-8 hit (`cafĂ©`), F3 -> the 1250 hit, F3 -> "Cannot find the string",
  Shift+F3 -> the 1250 hit, Shift+F3 -> the UTF-8 hit: PASS. **Negative control** (the second pass
  again only when the first found nothing, rebuilt, reverted): `result_negcontrol_nearer.txt` -
  `mixed` FAIL (Find selected the 1250 hit, F3 "Cannot find"), typed / u8late PASS.
- **SHOULD 2 - double-byte code page, Match case off** (severity <= 5, fixed here): the search lowers
  every byte with `LowerCase[]` (`moore.h`, `regexp.cpp`), trail bytes too, so in Shift-JIS U+30A2
  (83 41) matched U+30C2 (83 61). **Fixed**: `SalViewerFindDbcsHitOk` checks a plain hit of the code
  page form character by character (a double-byte character exactly, a single-byte one through
  `LowerCase[]`); a hit made only by a lowered trail byte is skipped and the search goes on (the
  whole-words mechanism); a regular expression whose code page form has a trail byte that is an
  ASCII letter keeps its UTF-8 pattern when Match case is off (`SalViewerFindRegexSafe(...,
  caseInsensitive)`). A no-op for single-byte code pages. saltests: 932 U+30A2 / U+30C2 both ways,
  ASCII around a double-byte letter still folds, 1250 folds; regex guard with and without the case
  flag. NOT DRIVEN in the GUI (this machine's ANSI code page is 1250) - a line of the release
  checklist.
- **NOTE 1** - 434's comment sat above the 446 test in saltests: **fixed** (moved back above
  `TestWpdFailedListing434`).
- **NOTE 2** - a "not found" in code page content holding non-ASCII text now scans the file twice
  (both forms): accepted, inherent to keeping the UTF-8 hits of review 1; a hit of the first pass
  limits the second to the range before it.

After the fixes: saltests `288186 checks, 0 failed`; `.\build.cmd full` BUILD SUCCEEDED; guard
TOTAL: 0; `find446_probe.ps1` -> `result_after.txt` **PASS 26, FAIL 0** (13 rows); regressions 398
14 / 0, 397 8 / 0. No UI text changed in this round.

### Review 3 (refute-first, general-purpose agent)

No MUST. Re-measured 0.4.0 ("Cannot find the string 'café'") vs the branch (found); its own rows
`mixed-rev` (code page hit first, then UTF-8), `mixed-re` (regexp), `u8late-whole` passed; saltests
288,186 / 0, guard 0; decisions: none in the item; callers unchanged.

- **SHOULD 1 - a code page letter won as the nearer second-pass hit** (caused by review 2's change;
  0.4.0 selected the same wrong letter): a class of the UTF-8 pattern holds single bytes (`[čć]` =
  C4 8D 87; 8D is `Ť`, lowered `ť` in 1250; `[ăâ]` holds C3 = `Ă`). **Fixed** (severity <= 5):
  the second pass takes only a hit whose bytes are UTF-8 (`SalViewerFindU8HitOk`,
  `MB_ERR_INVALID_CHARS`); otherwise it searches on (regexp forward `start = found + 1`, backward
  `length = found + foundLen - 1`, plain the whole-words mechanism). This also fixes the
  reviewer's NOTE 3 (a plain case-insensitive UTF-8 `č` C4 8D lowered to E4 9D = `äť`). Probe rows
  `cz-class`, `ro-class` (Case on), `pair`: PASS (`č`, `ă`, `č`). **Negative control** (the check
  off, rebuilt, reverted): `result_negcontrol_u8hit.txt` - the three rows FAIL (`ť`, `Ă`, `äť`
  selected), u8late / mixed PASS. saltests: valid / invalid hits (8D alone, C4 alone, E4 9D, the
  code page form).
- **SHOULD 2 - ESC during the second pass after a first-pass hit**: the hit was restored and
  `escPressed` cleared, so the buffered ESC was not discarded - ESC is `CM_EXIT` in
  `IDA_VIEWERACCELS` and would close the viewer. **Fixed**: `escInPass2` - the queued keys are
  discarded without the "terminated" message and the first hit stands. NOT DRIVEN (no real
  keyboard for `GetAsyncKeyState` on the hidden desktop; the reviewer did not drive it either) -
  a line of the release checklist.
- **NOTE 1** - regular expression ranges follow the code page's byte order (`caf[é-ž]` is E9-9E in
  1250: "Invalid [] range", 0.4.0 said "Cannot find a match"): recorded in the spec's edge cases;
  no change (the engine is byte-wise).
- **NOTE 2** - a message of the second pass (empty match / low memory) followed by the restored
  first hit: cosmetic, could not be made to happen (the UTF-8 form is valid whenever the code page
  form is); recorded.
- **NOTE 3** - fixed with SHOULD 1.

After the fixes: saltests `288193 checks, 0 failed`; `.\build.cmd full` BUILD SUCCEEDED; guard
TOTAL: 0; `find446_probe.ps1` -> `result_after.txt` **PASS 32, FAIL 0** (16 rows); regressions 398
14 / 0, 397 8 / 0. No UI text changed in this round.

### Review 4 (refute-first, general-purpose agent)

No MUST. Verified review 3's retry paths (regexp forward `start = found + 1` bounded by the line,
backward `length` strictly decreasing, plain forward / backward windows; no infinite loop - its rows
`cz-back`, `pair-back` PASS), the combined condition's precedence, the goto targets, `passLimit` in
all four loops, `passStart`, the nearer-hit comparison both ways, `GetPattern()` = the original
pattern; callers unchanged; saltests 288,193 / 0, guard 0.

- **SHOULD 1 - review 3's UTF-8 hit check dropped regexp hits of a UTF-8 file shown as code page
  content**: the engine works on bytes, so a match can end (or start) inside a character - `ž.` in
  `x žár y` matches C5 BE C3, `[čć]` in `x čaj y` matches C4 alone; 0.4.0 found both, the branch
  said "Cannot find a match" (its rows `u8late-dot`, `u8late-class`). **Fixed** (severity <= 5):
  `SalViewerFindU8HitOkIn(lo, hi, hit, len)` checks the hit widened to whole UTF-8 characters of
  its line (back over up to 3 continuation bytes to the lead byte, forward over up to 3
  continuation bytes); the regexp loops use it with the line as `[lo, hi)`. Review 3's code page
  letters stay rejected (9D after ASCII, C3 before a space, E4 9D before a space). The plain loops
  keep the bare check (a plain hit equals the UTF-8 pattern, whole characters; what it rejects are
  case-folded false matches). saltests: the reviewer's two hits accepted (also widening back from 8D
  to C4), review 3's three rejected, a lead byte cut by the line's end rejected. **Negative
  control** (the helper without the widening, rebuilt, reverted): `saltests: 288201 checks, 3
  failed` (the three accepting checks). After: `saltests: 288201 checks, 0 failed`.
- **NOTE 1** - the release checklist lines (Esc in the second pass; double-byte code page with
  Match case off) are added at closing (step 8.3).
- **NOTE 2** - an instance of the installed 0.4.0 (`C:\Program Files\Tandem Commander`) was started
  from Explorer at 22:38:53, during or right after the reviewer's 0.4.0 probe run (the probe
  reported the registry restored and identical). It is the maintainer's: from then on an instance
  of 0.4.0 was running (another one at the next check), so **no GUI probe was run after this
  point** - the probes refuse to run beside another instance and must not touch the maintainer's
  session. Probe rows `u8late-dot`, `u8late-class` are added to `find446_probe.ps1` (the script
  parses in PowerShell 7 and 5) but NOT DRIVEN - a line of the release checklist: run the probe
  (all 18 rows) when no instance is open. A note for the maintainer: if that instance read the
  probe's temporary settings, it writes them back when it exits - the closing report says so.

After the fixes: saltests `288201 checks, 0 failed`; `.\build.cmd full` BUILD SUCCEEDED; guard
TOTAL: 0. The last full probe run (`result_after.txt`, 32 / 0, 16 rows) predates this round; the
change only widens the UTF-8 check of the regexp loops' second pass (the 16 rows' expectations do
not depend on it except cz-class / ro-class, which the saltests cover byte for byte).

### Review 5 (refute-first, general-purpose agent; no GUI - the maintainer's instance was open)

No MUST. Checked the byte logic with a stand-alone program against `salviewfind.h` (review 4's hits
accepted, also inside a 4-byte character; a run of more than 3 continuation bytes, a continuation
byte at the line's first byte, an overlong C1 81, a surrogate ED A0 80 rejected; the early `return
true` unreachable; the retry paths unchanged; the plain loops' bare check right; the line range is
what `RegExp.SetLine` got). saltests 288,201 / 0; the probe script parses.

- **SHOULD 1 - review 4's widening let review 3's defect back** when the byte beside a code page
  letter is a UTF-8 lead byte (C2-DF are upper-case accented letters in 1250): `VÝŠE úroků` +
  `[úÚ]` (Case off) -> DD 8A accepted; `„síť“` + `[ýÝ]` -> ED 9D 93; `PĂŞI ă` + `[ăâ]` (Case on)
  -> C3 AA; `MŮŽE ď` + `[ďĎ]` -> D9 8E - each would win as the nearer hit (0.4.0 selected the same
  wrong letters; a regression against review 3's fix only). **Fixed** (severity <= 5):
  `SalViewerFindU8LineOk` - the widening only in a line that is UTF-8 as a whole; otherwise the hit
  itself must be UTF-8. First attempt also left a character cut by the line's start / end out of
  the line test (for blocks of long lines): saltests then failed `PĂŞI ă` and `MŮŽE ď` - a code
  page letter at a real line end (E3, EF) looked like a cut lead byte; the trimming was dropped (the
  line is tested whole). saltests: the four examples rejected, the line test on UTF-8 / 1250 lines,
  a block cut inside a character (a hit of whole characters still accepted). **Negative control**
  (the line check off, rebuilt, reverted): `saltests: 288213 checks, 4 failed` (the four
  examples). After: `saltests: 288213 checks, 0 failed`.
- **NOTE 1 - lines over 10,000 bytes** (`FIND_LINE_LEN`) are searched in blocks that may cut a
  character; there a regexp hit inside the cut character is not found (0.4.0 found it). Accepted
  as rare; recorded in `salviewfind.h`.
- **NOTE 2** - a whole UTF-8 hit followed by a stray continuation byte is rejected: impossible in a
  real UTF-8 file. No change.
- **NOTE 3** - plain search with Match case off: `č` (C4 8D, lowered E4 9D) also matches raw C4 9D
  (`ĝ` in UTF-8) - the same in 0.4.0 (LowerCase[] folds bytes). Recorded, no change.

After the fixes: saltests `288213 checks, 0 failed`; `.\build.cmd full` BUILD SUCCEEDED; guard
TOTAL: 0. No GUI probe (the maintainer's instance of 0.4.0 still open).

### Review 6 (refute-first, general-purpose agent; no GUI - the maintainer's instance was open)

**No MUST, no SHOULD.** The reviewer judged the remaining limits of the second pass acceptable and
recommended no further code round. Checked by reading (both passes, `passLimit`, nearer hit, the
retry of a rejected candidate, the regexp line range, the error and Esc paths), saltests 288,213 /
0, and a Python model of `SalViewerFindU8LineOk` / `SalViewerFindU8HitOkIn` with a byte regexp
second pass (negative control in the model: without the line check review 5's four examples are
accepted). 15 natural lines (cs, sk, pl, Czech quotes in 1250; fr, de in 1252; ru, uk in 1251) -
none is UTF-8 as a whole, so real code page text gets the strict hit check. A code-page letter can
win only when the file holds the term's own UTF-8 bytes (what 0.4.0 found) or in a contrived 1250
line that is valid UTF-8 as a whole (`ÚŽ ĎŽ`). Plain search drops no true hit; a regexp in a UTF-8
line drops none.

- **NOTE 1** - the recorded limit was too narrow: a 10,000-byte block of a longer line cut inside a
  character at either end is not UTF-8 as a whole, so every partial-character regexp hit in that
  block is not taken (not only one inside the cut character). **Done**: the wording of
  `salviewfind.h` and the spec's FR-004 corrected (comment / documentation only, no code change).
- **NOTE 2** - cost: in a line that is not UTF-8, each rejected regexp candidate re-validates the
  line (up to 10,000 bytes). Accepted (correctness unaffected, normal lines short; only a long-line
  UTF-8 file with a dense non-ASCII class and no first-pass hit).
- Design consequence (no change): in a UTF-8 file shown as 1250 the first pass can hit a code page
  letter that is part of a UTF-8 character (`ž` 9E = the last byte of `„` E2 80 9E, shown `â€ž`) -
  a real `ž` on screen, matching the spec; the next F3 finds the following one.

## Person checks owed (release checklist, step 8.3)

- Esc during the second pass (review 3, SHOULD 2) - no real keyboard on the hidden desktop.
- A double-byte ANSI code page with Match case off (review 2, SHOULD 2) - this machine is 1250.

(The probe rows `u8late-dot`, `u8late-class` of review 4 were driven at the end, once the
maintainer's instance had closed - see below.)

## Final checks (after review 6)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests -> `saltests: 288213 checks, 0 failed`.
- `find446_probe.ps1` -> `result_after.txt` **PASS 36, FAIL 0** (18 rows, all driven; ACP 1250).
- Regressions: 398 `regress_398.txt` 14 / 0, 397 `regress_397.txt` 8 / 0.
- Registry: every probe restored the key identical. Between review 4's probe (its hash before
  33887CDB...) and the final run (EF5C7E9A...) the key changed while the maintainer's instance of
  0.4.0 was open (22:38 - about 22:58) - normal use writes the configuration on exit; review 4 noted
  that the instance started during its probe run, so it may have read the probe's temporary
  settings. Named in the closing report for the maintainer.

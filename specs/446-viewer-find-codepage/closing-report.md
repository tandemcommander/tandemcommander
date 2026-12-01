# Closing report - 446-viewer-find-codepage
Backlog item: viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in - Viewer Find does not find non-ASCII text in a file shown in a code page
Outcome: closed

## What changed

- The internal viewer's Find (plain and regular expression, F3 / Shift+F3) converts the search text,
  at each search, into the ANSI code page the viewer shows code-page content in (after the Convert
  menu's table): `SalViewerFindBytes` in the new header-only `src/common/salviewfind.h` (strict UTF-8
  decode, `WC_NO_BEST_FIT_CHARS`, round trip checked, written whole or refused). A word the viewer
  shows is found - also with Match case off, Whole words and in a regexp class.
- For code-page content the UTF-8 bytes stay a second pass from the same place up to the code-page
  hit; the nearer hit wins. A UTF-8 file without a BOM whose first 10,000 bytes are ASCII is shown
  as code-page content and keeps being searched as UTF-8 (nothing 0.4.0 found there is lost, except
  a regexp hit of part of a character in a 10,000-byte block of a longer line).
- A second-pass hit must be UTF-8 (`SalViewerFindU8HitOk`), a regexp hit widened to whole
  characters when its line is UTF-8 as a whole (`SalViewerFindU8LineOk`, `SalViewerFindU8HitOkIn`) -
  a code-page letter that is one byte of a UTF-8 class or of a case-folded UTF-8 pair never wins.
- A text the code page cannot hold (no mapping, best-fit only, a lone surrogate) is never searched
  as a look-alike: only its UTF-8 bytes; not found, the new message `IDS_VIEWERFIND_NOTINCP` (12358):
  "Cannot find '%s'. It holds characters that the code page this file is shown in cannot show; if
  the file is in UTF-8, choose UTF-8 in the Convert menu."
- Double-byte ANSI code pages: a regexp whose converted trail byte is syntax (or, with Match case
  off, a letter) keeps its UTF-8 pattern (`SalViewerFindRegexSafe`); a plain case-insensitive hit is
  checked character by character (`SalViewerFindDbcsHitOk`).
- Esc during the second pass keeps the first hit and discards the queued key (Esc is `CM_EXIT`).
- The invalid-regexp message shows the typed pattern (not the code-page bytes).
- Hex mode, UTF-8 content and a 65001 ANSI code page: unchanged bytes.
- `InitFindDialog` only copies the find state; `CViewerWindow::PrepareFindPattern` prepares
  `SearchData` / `RegExp` at every search by the current `ContentEncoding`.

## Measurements (before / after, commands)

- Before (main 0aca1c89, ACP 1250): `tools\run_on_hidden_desktop.ps1` with
  `specs\398-viewer-find-seed\probe\seed398_probe.ps1 -Only legacy,u8-word` - row `legacy`
  (1250 file `café au lait`, Select All, Find, OK): "Cannot find the string 'café au lait'.".
- Control: `find446_probe.ps1` on the build made to search only the UTF-8 bytes (the behaviour
  before 446): 12 / 8 - every code-page row "Cannot find" (`result_negcontrol.txt`).
- After: `find446_probe.ps1` -> `result_after.txt` **36 / 0** (18 rows: seed, typed, upper, whole,
  regexp found; notcp-plain, notcp-regexp, bestfit -> the new message; u8-word, u8late, u8late-zhe,
  u8late-dot, u8late-class found; hex unchanged; mixed - Find, F3, F3, Shift+F3, Shift+F3 in the
  right order; cz-class, ro-class, pair - the real letter, not a byte of a UTF-8 form).
- 398's `legacy` row now "asked after OK: nothing" (found).
- Reviewers re-measured the before on the installed 0.4.0 (typed `café` in a 1250 file: "Cannot
  find the string 'café'").

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd full` -> BUILD SUCCEEDED.
- saltests -> `saltests: 288213 checks, 0 failed` (`TestViewerFindBytes446`: conversions,
  refusals, pass-through, never cut, the regex / DBCS / UTF-8 hit guards, every byte of five code
  pages round-tripping through 398's seed, every BMP character of 1250). Negative controls: no
  best-fit / round-trip check 8 failed; no widening 3 failed; no line check 4 failed.
- Probes: find446 36 / 0; controls of the second pass (5 / 1), the nearer hit (5 / 1), the UTF-8
  hit check (7 / 3); regressions 398 14 / 0, 397 8 / 0; every run restored the registry identical.
- Translations: one new string, 8 languages (DeepL 912 + 1,336 characters, 0 validation
  failures); de / fr / hu / ro pinned in `translations/ui-overrides.json` (`_feature_446`);
  `slt --verify` byte-exact; no layout drift.

## Reviews (findings and what was done)

1. MUST 1: a UTF-8 file shown as code-page content lost its finds - fixed (second UTF-8 pass,
   message reworded); NOTE 1 DBCS regex syntax guard, NOTE 2 silent box, NOTE 3 no path message
   - fixed; NOTE 4 (ANSI code page) accepted.
2. No MUST. SHOULD 1 the nearer hit of both passes - fixed; SHOULD 2 DBCS Match case off - fixed;
   NOTE 1 saltests comment - fixed; NOTE 2 double scan - accepted.
3. No MUST. SHOULD 1 a code-page letter won as a second-pass hit - fixed (UTF-8 hits only);
   SHOULD 2 Esc in the second pass - fixed; NOTEs recorded / fixed.
4. No MUST. SHOULD 1 regexp hits ending inside a UTF-8 character dropped - fixed (widening).
5. No MUST. SHOULD 1 the widening let a code-page letter back - fixed (only in a UTF-8 line);
   NOTEs recorded.
6. No MUST, no SHOULD; NOTE 1 the long-line limit's wording - corrected; NOTE 2 cost - accepted.

## Owed to a person (the lines added to the release checklist)

Two lines in `manual-checks-owed-before-the-next-release`:
- Esc during a long search in the viewer does not close it and keeps / stops the search
  (no real keyboard on the hidden desktop).
- Find on a Japanese ANSI code page (932): `ア` with Match case off does not select `ヂ`; `ー` in
  a regular expression is searched.

The CHANGELOG has no `[Unreleased]` section, so its entry is below for the maintainer to add:

```text
- **The internal viewer finds accented words in a file shown in a code page** (feature 446).
  - **Before:** in a text file that is not UTF-8 (for example Windows-1250 or Windows-1252), Find said "Cannot find the string" for every word with a letter outside ASCII - `café`, `žluťoučký` - also when the word was taken from the selection; only hex mode found it.
  - **Now:** Find (plain, Match case off, Whole words, regular expressions) looks for the text in the code page the viewer shows the file in, so a word you see is found. A UTF-8 file the viewer shows as a code page (its first 10,000 bytes are plain ASCII) is still searched as UTF-8; when both forms occur, the nearer one is found first. A text with a letter the code page cannot show (Cyrillic in a Central European file) is never searched as a look-alike; when it is not found, the message says why and suggests UTF-8 in the Convert menu.
  - **Limitation:** the code page is the system's ANSI code page; in a regular expression a range like `[é-ž]` follows the code page's byte order.
```

A note for the maintainer: an instance of the installed 0.4.0 was started from Explorer at 22:38:53,
during or right after review 4's probe run (which writes the product's registry key temporarily
and restores it - it reported the key restored and identical). If that instance read the probe's
temporary settings, it wrote them back when it closed; the key's hash before the final probe run
differed from the earlier runs. Check the settings if anything looks unusual.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The invalid-regular-expression message would have shown code-page bytes as UTF-8 - it shows the
  typed pattern (severity 2).
- Review findings of severity <= 5 listed above (reviews 1-6), each with a saltests check or a probe
  row and a negative control.

## New Inbox items (slug - title)

None.

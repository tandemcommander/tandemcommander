# Fix log - 530-viewer-utf16-text

Backlog item `internal-viewer-shows-utf-16-text-as-garbage` (effort L, severity 5). Started at `c76f6405b`.

## Before (HEAD c76f6405b)

- `probe/utf530_probe.ps1` (hidden desktop, Debug): PASS 11, FAIL 13 - `probe/result_before.txt`.
- `probe/speed530.ps1` (Release): `probe/speed_before.txt`.

## What was done

1. **One set of rules** (`src/common/saltextenc.h`, `saltextsearch.h`, `salregexu.h`, `saltextlayout.h`,
   contract `contracts/text-rules.md`), unit tests `src/saltests/textenc530_tests.inc`
   (`saltests.exe --text530` runs only them, seconds instead of minutes). The new expression engine is compared
   with the old byte engine on 60,000 random expressions.
2. **Viewer**: `src/viewer4.cpp` is the path of UTF-8 and UTF-16 content; code page content keeps its code.
   Paint, wrap, mouse, selection and find ask the same layout rule.

## Findings fixed on the way (severity 5 or less)

- UTF-8 content was wrapped by bytes, not by cells; the keyboard selection moved by one byte and could stop inside
  a letter (the V-u8-sel and P-m rows).
- UTF-8: "ignore case" worked for ASCII letters only; a regular expression took a letter for 2-4 characters.
- Copying a selection over 4 GB allocated `(DWORD)` of its size: a too small block (`GetSelectedText`).
- A selection beginning at the mark put U+FEFF into the Find field: such a text is never found.
- Drag & drop from the viewer gave the raw bytes of UTF-8 content as code page text.
- A short code page file ending with a letter outside ASCII is no longer taken for UTF-8 with a cut last letter
  (the shared detection knows that the whole file was read) - the separate item
  `viewer-shows-a-short-code-page-file-ending-in-a-non-ascii` describes the same defect; it was not touched.

## Measurements on the way

- Viewer rows after step 2: every `V-*` and `P-*` row PASS; the `P-a*` pictures (ASCII text in UTF-16) are equal
  to the code page path pixel for pixel, wrapped and not, after End, Page Up, Select All, and scrolled right.

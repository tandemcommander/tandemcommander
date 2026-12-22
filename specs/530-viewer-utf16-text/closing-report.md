# Closing report - 530-viewer-utf16-text

Backlog item: internal-viewer-shows-utf-16-text-as-garbage - Viewer, Find Files and DB Viewer: UTF-16 text and letters outside the code page
Outcome: closed

## What changed

- **Internal viewer**: UTF-16 LE / BE is recognised (with a mark, or without one by its content) or chosen in *Convert*; text in
  UTF-8 and UTF-16 is shown, wrapped, searched (also by expressions), selected, copied and dragged by whole characters. Code page
  content and hex mode keep their code.
- **Find Files**: the typed text is found in UTF-8, UTF-16 LE / BE and code page files; letter case is ignored for all languages;
  hex mode compares bytes as before.
- **DB Viewer**: Find compares Unicode cells as they are; code page databases as before; the search history keeps all letters.
- **Manual**: pages of the viewer (convert, clipboard, copy to, find) and of Find Files.
- No change of the plug-in interface, the language files, `PRIVACY.md` or `README.md`.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **The internal viewer showed UTF-16 text as garbage, and Find Files and the Database Viewer missed text in other languages**
  (feature 530): the viewer now shows UTF-16 files (little and big endian) as text, by itself or by *Convert*, and finds, selects,
  copies and wraps whole letters in them and in UTF-8 files. Find Files finds a text in UTF-8, UTF-16 and code page files and
  ignores letter case in all languages, not only in English. The Database Viewer finds any letters in Unicode tables. A search by a
  regular expression in a file over 40 MB with a very long line no longer runs for ever. Limits: a letter written with a separate
  accent is not found as the single letter in the viewer and Find Files; a regular expression is not compared with UTF-16 text inside
  a binary file.

## Measurements

- Before (the first rows of the probe): `probe/result_before.txt` 11 PASS, 13 FAIL; after: `probe/result_after.txt` 130 PASS, 0 FAIL.
- ASCII text in UTF-16 is drawn pixel for pixel like the same text in the code page (`P-a*`).
- Opening 477 MB: code page 526 ms, UTF-16 516 ms.
- Find Files over ASCII files, Release: +5 % at most; texts outside ASCII in large files more than twice as fast. Table in `fix-log.md`.

## Checks

Encoding guard `TOTAL: 0`; `build.cmd` succeeded; `saltests` 769,099 checks, 0 failed; probe 130 / 0, after the review's fixes the rows
`V-*` 46 / 0, `F-*` and `D-*` 66 / 0 (`P-*`, `B-*` and the speed not repeated, their code did not change); regressions 311: 26 / 0, 397: 8 / 0,
398: 14 / 0 (one expectation corrected), 446: 36 / 0. The outside helpers gave no review (`agy` over its quota, `codex` no usable answer).

## Reviews

1. 2 MUST, 5 NOTE: single-byte text in a UTF-16 file and empty Unicode cells were no longer found - both fixed, with unit checks and probe rows.
2. 0 MUST; 5 findings of severity 1 to 3, added to Inbox.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: clipboard, *Auto-Copy Selection*, drag & drop and mouse selection of UTF-16 text.
For the triage: the shared detection also repairs `viewer-shows-a-short-code-page-file-ending-in-a-non-ascii`; that item was not touched.

## Findings fixed on the way

See `fix-log.md`: selection and wrap by bytes in UTF-8, copy over 4 GB, the mark in the Find field, drag & drop of raw UTF-8 bytes, the endless
search of a long line, the garbled history of the DB Viewer, `?` found for letters outside the code page.

## New Inbox items

- viewer-dragged-unicode-text-carries-old-memory - Viewer: a text dragged out of a UTF-8 or UTF-16 file carries old memory behind its end
- viewer-slow-scroll-up-in-a-giant-wrapped-utf-8-line - Viewer: scrolling up in one giant wrapped line of UTF-8 text is about ten times slower than before 530
- viewer-small-leftovers-of-review-530 - Viewer: three small leftovers of the second review of 530

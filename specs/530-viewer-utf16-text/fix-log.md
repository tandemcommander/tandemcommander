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
3. **Find Files**: `src/common/saltextgrep.h` (`CSalTextGrep`) replaces the byte search of `find.cpp`; hex mode compares
   bytes as before. Every form is searched only where it can be: UTF-16 forms in UTF-16 files and in blocks with zero
   bytes, a text outside ASCII only in blocks with a byte over 0x7F.
4. **DB Viewer**: the searched text and its history are UTF-8; Unicode cells are compared as they are, code page
   databases go through the program's search services with the text converted exactly.

## More findings fixed on the way (severity 5 or less)

- Find Files, regular expression: a file of more than 40 MB with a line of more than 10,000 characters was searched for
  ever (the offset of the next view did not move). Row `F-long`: before NOT FINISHED in 15 s, after found; unit checks.
- DB Viewer: the history of searched texts came back garbled after a restart (row `D-hist`, before FAIL, after PASS).
- DB Viewer: a letter outside the code page was searched as `?` and "found" every cell with a question mark.

## Limits left

- A regular expression is not compared with UTF-16 text inside a binary file (zero bytes at both parities).
- A UTF-8 / UTF-16 text is not normalised: `e` + a separate accent is not found as `é` in the viewer and Find Files
  (as before); the DB Viewer still finds it in its cells.
- The viewer still offers hex mode for a line of more than 10,000 characters (bytes in UTF-8), as before.

## After

| Check | Result |
|---|---|
| `probe/utf530_probe.ps1` | `probe/result_after.txt`: 130 PASS, 0 FAIL |
| `saltests.exe` (Debug) | 768,473 checks, 0 failed |
| `python tools/check_encoding.py --strict` | TOTAL: 0 |
| `build.cmd` | BUILD SUCCEEDED |
| probes 446 / 397 / 311 | 36/0, 8/0, 26/0 - as before |
| probe 398 | 13/1, then 14/0: row `u8-tail` expected the wrong U+FFFD of the old detection (a whole code page file "caf" + E9); now `é`. The row's expectation was corrected |

Speed (Release, min / median ms, 3 runs, the same evening one after another; ASCII files):

| | before | after |
|---|---|---|
| small ascii | 815 / 817 | 830 / 833 (+2 %) |
| small ascii case | 801 / 807 | 816 / 817 (+2 %) |
| small ascii whole | 798 / 817 | 833 / 846 (+4 %) |
| small e-acute | 815 / 829 | 783 / 844 |
| small cyrillic | 844 / 845 | 769 / 770 |
| small regexp | 1055 / 1069 | 1068 / 1082 (+1 %) |
| large ascii | 386 / 387 | 394 / 405 (+2 to 5 %) |
| large ascii case | 355 / 358 | 357 / 359 |
| large ascii whole | 390 / 390 | 391 / 405 |
| large e-acute | 436 / 436 | 201 / 202 |
| large cyrillic | 468 / 470 | 201 / 202 |
| large regexp | 1175 / 1196 | 1224 / 1244 (+4 %) |

The first version was over the limit (small files +6 to 8 %, large regexp +24 %): the detection read every sample byte by
byte and every line was tested twice; now an ASCII sample is recognised 32 bytes at a time and the scan for the line end
collects the high bits.

Opening 477 MB: code page 526 ms, UTF-16 516 ms, UTF-16 with lines of 9,000 characters 520 ms (rows `B-*`).

## Owed to a person

- Copy with Ctrl+C / Auto-Copy and drag & drop of UTF-16 text to another program (the clipboard and a real mouse are
  not driven on the hidden desktop).

## Review

### Round 1 (independent agent, 2026-12-22): 2 MUST, 0 SHOULD, 5 NOTE

| Finding | Done |
|---|---|
| M1 (6) Find Files: a UTF-16 file that goes on in single bytes (PowerShell `>` then cmd `>>`; `FF FE` before ASCII) was no longer found by its ASCII text | fixed in `saltextgrep.h`: the bytes are searched too, one byte beside a zero byte does not count (without it `s` as a whole word is found in every UTF-16 file, as before 530). Unit checks `mixed`, probe row `F-mixed`: before 530 3/2, now 5/0 |
| M2 (5) DB Viewer: an expression did not match an empty cell of a Unicode table | fixed in `FindInCellW`; rows `D-empty-u8`, `D-empty-acp`: 3 / 3 each, as before 530 |
| N1 (3) UTF-8 content whose later part is in the code page: that part is not searched in the code page | limit, as before 530 (only UTF-8 bytes were searched) |
| N2 (2) a file with the UTF-16 mark and an ASCII body is shown as UTF-16 | the mark decides (spec); *Convert* shows it as before |
| N3 (2) viewer, expression in UTF-8 / UTF-16 content: a zero byte ended a line only with that option on | fixed: `EOL_NULL` is on during the search, as in the code page path |
| N4 (1) a file opened in hex mode keeps the code page when switched to text | as before for UTF-8 |
| N5 (2) files with zero bytes: two more passes | needed by FR-010; ASCII files are not affected |

After the fixes: `--text530` 105,876 checks, probe groups `F-*`, `D-*` 66 PASS / 0 FAIL.

### Round 2 (another independent agent, 2026-12-22): 0 MUST, 1 SHOULD, 4 NOTE - all of severity 1 to 3

It compiled the real `viewer4.cpp` against a mock window (2 million random files, 97 million checks, 0 failures; the control with
a wrong tab size failed at once) and drove files that shrink, grow and change their encoding. By the maintainer's rule for a round
with only such findings nothing more is fixed; they are in Inbox:

- S1 (3) `viewer-dragged-unicode-text-carries-old-memory`; N1 (3) `viewer-slow-scroll-up-in-a-giant-wrapped-utf-8-line`;
  N2-N4 (2, 1, 1) `viewer-small-leftovers-of-review-530`.

Checks at the end (after round 1's fixes): `saltests` 769,099 checks, 0 failed; `build.cmd` succeeded; guards 0 findings; probe
rows `V-*` 46 / 0, `F-*` and `D-*` 66 / 0. The `P-*` and `B-*` rows and the speed were not run again: no code of theirs changed.

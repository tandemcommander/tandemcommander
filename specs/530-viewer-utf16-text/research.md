# Research: 530

- **D1 One detection rule, header-only.** Decision: `SalTextDetect(sample, whole file?)`. A UTF-32 LE mark (FF FE 00 00)
  is not UTF-16. UTF-8: strict; a sequence cut by the sample's end is allowed only when the file goes on (this also
  repairs a short code-page file ending in a letter outside ASCII, which was taken for UTF-8). UTF-16 without a mark
  needs all of: even file size, at least 8 units, no zero unit, no control character but TAB LF FF CR, no half pair,
  no noncharacter or unassigned unit, at least 4 ASCII units and 10 % of all, and at least four times as many ASCII units
  as in the swapped order (Chinese U+4E00 is an ASCII letter there). Alternative `IsTextUnicode` rejected: statistical, known false positives.
- **D2 Bytes stay the coordinate.** Offsets in the viewer stay file bytes (scroll bar, selection, Go to Offset, hex
  view, large files). Alternative: convert the file - breaks "opens at once".
- **D3 A separate wide path.** The legacy loops count a byte as a cell in dozens of places. A branch at function level
  leaves code-page behaviour provably unchanged. The wide path also repairs UTF-8: today lines wrap by bytes, a
  character is cut at a wrap or at the left edge, Shift+arrows stop inside characters, double-click uses byte tables.
- **D4 Cells.** 2 for East Asian wide and emoji, 0 for combining marks, format characters and U+FEFF, else 1; text is
  drawn with explicit advances, so highlight, mouse and glyphs agree in any font.
- **D5 Search by encoded pattern.** Case variants per character = all characters with the same invariant capital
  letter (ASCII letters pair only with each other). A Horspool table over sets of bytes gives the speed of today's
  search for equal-length variants; the longest run of such characters is the anchor, the rest is compared around it.
- **D6 ASCII texts stay on `CSearchData`** in every file that is not UTF-16: same speed, same results.
- **D7 Files that are not certain** (Find Files): the UTF-8 and the code page form, and UTF-16 LE + BE when the sample
  holds a zero byte (plain text); for an expression UTF-16 is used when zero bytes stand at only one parity.
- **D8 A new regular-expression engine.** The present one is bytes, global state and recursion per repetition. Rewritten
  on code points with an AST (reversal for backward search is then a flag of the emitter). The byte engine stays for
  code-page content in the viewer, for ASCII expressions on ASCII lines / code-page files in Find Files and for
  code-page databases. Alternatives: `std::wregex` (other syntax, recursion) and widening `regexp.cpp` (plug-in
  service and the Renamer depend on it) rejected.
- **D9 DB Viewer's history.** The registry service already stores and returns UTF-8 text as Unicode; the plug-in put
  code-page bytes in and read UTF-8 back as code page (a non-ASCII entry came back garbled). Holding UTF-8 repairs it
  with no change of the stored format: an ASCII or code-page entry has the same registry value as before.
- **D10 Copy to file** of a part of UTF-16 content starts with the mark; a part of UTF-8 content is written as today.
- **Baseline speed** (`probe/speed_before.txt`, Release): 10,000 small files 810 ms, 400 MB 377 ms for an ASCII text.

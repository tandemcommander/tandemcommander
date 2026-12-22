# Data model: 530

- **Encoding** `STE_LEGACY 0, STE_UTF8 1, STE_UTF16LE 2, STE_UTF16BE 3` (= the viewer's `VCE_*`), mark length 0 / 2 / 3.
- **Search text**: 1-200 code points; each with 1-n variants; each variant 1-4 bytes in the target encoding.
- **Expression**: program of char / any / class / split / jump / begin / end / match; line at most 10,000 characters
  (viewer, Find Files), a cell in the DB Viewer.
- **Line layout state**: column, columns of the window or none, tab size; result per character: cells or "wraps before".
- **Viewer state**: unchanged fields; `ContentEncoding` now takes the UTF-16 values; `StartSelection`, `EndSelection`,
  `SeekY`, `FindOffset` stay byte offsets and in wide content stand at character starts.

# Quickstart - validating 440

Automatic (the run):

1. `build.cmd` -> `BUILD SUCCEEDED`; `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
2. Regression: an existing PictView probe that opens a file (`specs/120-pictview-leftovers/probe` or
   `specs/267-pictview-exif-rotate/probe`) still passes on the hidden desktop (the open path's error
   message was factored into `ShowOpenError`).

By a person (release checklist; the probe may not write the maintainer's clipboard):

1. Win+Shift+S, select an area; in a Tandem Commander panel press Ctrl+Shift+B -> a PictView window
   shows the picture at its size, titled `<Clipboard>`; Save As proposes `Clipbrd…`; another program
   can still paste the same picture.
2. Open any image in PictView, copy a screenshot, choose Edit > Paste -> the window shows the
   screenshot; with text on the clipboard Paste is disabled.

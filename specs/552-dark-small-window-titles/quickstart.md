# Quickstart

1. Builds: `build.cmd full portable` -> `build\tandemcommander\Debug_x64_portable`; the state before is the portable build of 0.7.0.
2. `powershell -File specs\552-dark-small-window-titles\probe\run552.ps1 -Before <dir> -After <dir>`: every part runs in its own portable copy on a hidden desktop, side by side.
   Expected: `before` FAIL in the Dark rows `wait`, `save`, `import`, `switch`; `after` no FAIL.
3. `python tools\check_dark_titles.py` -> `TOTAL: 0`; `python tools\test_check_dark_titles.py` -> OK.
4. By hand (Dark): delete or copy a folder with tens of thousands of files -> the window "Reading directory tree..." has a dark title bar. PictView > Scan Image -> the progress window is dark.

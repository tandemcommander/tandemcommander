# Quickstart

1. `build.cmd full` - 22 modules x 11 languages.
2. `python probe/layout549.py <tree>/<Config> <language>.slg` - dialogs measured at every scaling of Windows (100 to 350 %); `{}` for each of the 11 languages
   and `english.slg`, for Chinese also with `--face SimSun`. `python probe/lists549.py` - the closed drop-down lists; TOTAL 0.
3. `python probe/coverage549.py` - 0 stale pins, 0 repeated access keys; what it still prints (about 340 lines) is for a reader: 300
   Chinese texts with "你", names that are the same in English, texts whose shortcut or number of forms differs on purpose.
4. `probe/run549.ps1` (hidden desktop) for each language and theme; `probe/sbx549.ps1` (Windows Sandbox) under 1250 and 1252.
5. `saltests` - the plural table of `contracts/plural-rule.md`.
6. `build.cmd full release`; the language chooser lists eleven languages and English.

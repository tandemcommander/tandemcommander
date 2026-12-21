# Quickstart - validating 516

1. `.\build.cmd` → `BUILD SUCCEEDED`.
2. `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `0 failed`; the new checks cover the
   reader (wide / narrow 1252 / 932, 300 units, 87 CJK, 32,766 / 32,767 units, malformed blocks,
   offset into the header, missing terminators, count) and `SalEditInsertFits`.
3. `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
4. The measurement program `%TEMP%\tc516m\measure.cpp` re-run against the new reader
   (`measure_after.cpp`, the same four cases) → no overwrite, exact name, whole paths.
5. Owed to a person (release checklist): drag a file named `C:\T\` + 87 Chinese letters and a
   300-character path onto the user menu bar, the command line, the internal viewer and (a folder)
   the directory line; each takes the exact whole path. A path that does not fit the command line is
   refused with "The path specified is too long.".

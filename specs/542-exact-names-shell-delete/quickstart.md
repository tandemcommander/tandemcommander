# Quickstart - 542
1. `.\build.cmd full` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`; `python tools/check_encoding.py --strict` -> `TOTAL: 0`.
2. `probe/exact542_sbx.ps1` (host script; starts Windows Sandbox on the hidden desktop) with the build before and after:
   before - rows of the three parts FAIL, after - every row PASS.
3. `tools/regression/run-regression.ps1` on a Release tree, groups copy, move, delete, browse -> no failure, no known failure of this item.
4. By hand: a folder with `twin.` and `twin`; drag `twin.` to the other panel -> `twin.` is copied; right-click it -> a
   message names it; F8 on a folder with a lone `dot.` -> the program's question, Yes deletes it.

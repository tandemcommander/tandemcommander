# Quickstart

1. `build.cmd` -> `BUILD SUCCEEDED`; `saltests.exe` -> 0 failed.
2. `python specs/526-lossy-code-page-fallbacks/check_lines.py` -> every line sorted, exit 0.
3. `powershell -File specs/526-lossy-code-page-fallbacks/probe/cp526_sbx.ps1 -Builds after=<Release_x64> -Out <dir>` -> no FAIL row
   (before: STREAM, STREAM-MANY, COMSPEC, POLICY fail, see `probe/result_before.txt`).

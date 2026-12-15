# Quickstart - validating 498

Prerequisites: Debug x64 build (`.\build.cmd`), no other `tandemcommander.exe` running.

1. The feature's probe (PowerShell tool, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\498-filter-long-off\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\498-filter-long-off\probe\fltlong_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\498-filter-long-off\probe\out_after.txt"
   ```

   Expected: every RUN and END row PASS (8 + 8); before the fix 6 RUN rows FAIL
   (`probe/result_before.txt`, `probe/result_before_groups.txt`).

2. Regression: feature 392's probe (`specs/392-filter-dialog-backup/probe/flt392_probe.ps1`),
   8 / 0 expected.

3. `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`;
   `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`.

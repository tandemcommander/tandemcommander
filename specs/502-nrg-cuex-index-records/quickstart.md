# Quickstart - validating 502-nrg-cuex-index-records

Prerequisites: Debug x64 build (`.\build.cmd`), Python, WSL Ubuntu (genisoimage seeds of feature 365).

1. Unit rule: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestNrgCuexRecords502`).
2. This feature's probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\502-nrg-cuex-index-records\probe\result_after_log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\502-nrg-cuex-index-records\probe\nrg502_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\502-nrg-cuex-index-records\probe\result_after.txt"
   ```

   Expected: C-DPLAIN, R-DIDX3, R-DIDX99, C-APLAIN, R-AIDX all PASS (before: the three R rows FAIL).
3. Regressions: `specs\350-nrg-cuex-bounds\probe\nrg350_probe.ps1` (20 / 0),
   `specs\365-nrg-ccd-track-tables\probe\iso365_probe.ps1` (22 / 0),
   `specs\369-nrg-sinf-chunk-size\probe\iso369_probe.ps1` (10 / 0),
   `specs\501-nrg-etnf-bounds\probe\nrg501_probe.ps1` (24 / 0), the same way.

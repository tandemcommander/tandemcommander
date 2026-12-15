# Quickstart: validating NRG ETNF chunk bounds

1. Build: `.\build.cmd` → `BUILD SUCCEEDED`.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` → `saltests: <n> checks, 0 failed`.
3. Probe (PowerShell, repository root, hidden desktop):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\501-nrg-etnf-bounds\probe\result_after_log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\501-nrg-etnf-bounds\probe\nrg501_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\501-nrg-etnf-bounds\probe\result_after.txt"
   ```

   Expected: all 8 rows PASS (before the fix: E-PAST 1097 MB, E-HUGE 4169 MB, E-INSIDE / E-MANY /
   E-ETN2MANY not answering for 180 s), registry restored and identical.

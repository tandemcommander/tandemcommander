# Quickstart - validate 491

1. `.\build.cmd full` (the new string) -> `BUILD SUCCEEDED`.
2. `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (`TestUndeleteStreamName491`).
3. Probe on the hidden desktop:
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\491-undelete-stream-names\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\491-undelete-stream-names\probe\undel491_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every row PASS (NOT DRIVEN: EFS, raw volumes); before the fix 13 FAIL
   (`result_before.txt`).
4. Probe also re-run of feature 489 (`undel489_probe.ps1`) -> its rows PASS (no regression of listing and
   restore of the 489 images).

# Quickstart - 499

1. `.\build.cmd` -> `BUILD SUCCEEDED`.
2. `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (group `TestNrgAudioName499`).
3. Probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\499-nrg-audio-names\probe\result_after_log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\499-nrg-audio-names\probe\nrg499_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\499-nrg-audio-names\probe\result_after.txt"
   ```

   Expected: `Rows: PASS 10, FAIL 0` (before the fix: PASS 8, FAIL 2 - L-BSLASH, L-LATIN1).

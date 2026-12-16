# Quickstart - 508

1. `build.cmd` (Debug x64) -> `BUILD SUCCEEDED`.
2. `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed` (TestGit508).
3. Probe on the hidden desktop (PowerShell, no other copy of the program running):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\508-git-history-background-tab\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\508-git-history-background-tab\probe\probe508.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -ShotDir specs\508-git-history-background-tab\probe\shots_after"
   ```

   Expected: SWITCH-DURING-LOAD, RESTORE-START, HEADER-CLEARED, FILTER-SWITCH PASS (before: all four
   FAIL, `result_before.txt`), LEAKS-*, EXIT-*, BUGREPORTS PASS.
4. Regression: the Git Client probes of the tab area (462 `probe462.ps1`, 459 `probe459.ps1`) keep
   their results.

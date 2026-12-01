# Quickstart - validating feature 442

Prerequisites: a Debug x64 build (`.\build.cmd`), no `tandemcommander.exe` running.

1. Unit rule (PowerShell):

   ```text
   & "build\tandemcommander\Debug_x64\saltests\saltests.exe"
   ```

   Expected: last line `saltests: <n> checks, 0 failed`; the four `SalUpdLevelChoiceEnabled`
   combinations are among them.

2. GUI probe on the hidden desktop (PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\442-update-level-unpacked\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\442-update-level-unpacked\probe\level442_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Result specs\442-update-level-unpacked\probe\level442_result_after.txt"
   ```

   Expected: `TOTAL: 7 PASS, 0 FAIL, 0 NOT DRIVEN; registry restored: True`.
   Before the fix (HEAD 3ec788c7): U1 and U2 FAIL (list and label enabled in the build tree).

3. By hand (optional): run the build tree's `tandemcommander.exe`, Configuration > General: the
   list *When a new version is found* is greyed out with the check box on or off.

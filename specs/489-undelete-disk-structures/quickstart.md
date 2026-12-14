# Quickstart - feature 489

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Unit rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed` (TestUndeleteDisk489).
3. Fixtures only: `python specs\489-undelete-disk-structures\probe\make_images489.py --selftest`.
4. GUI probe (hidden desktop, PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\489-undelete-disk-structures\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\489-undelete-disk-structures\probe\undel489_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS (OPEN / RESTORE / CONTENT / END), 2 NOT DRIVEN (raw volumes, the Connect dialog).
   Control: the same with `-Exe build\tandemcommander\Debug_x64_pre489\tandemcommander.exe -Expect before` shows the crashes and hangs.

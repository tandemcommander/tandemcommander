# Quickstart - 433 Portables file operations

1. Build Debug: `.\build.cmd` (`.\build.cmd full` after the translations).
2. `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` - the `TestWpdRules433` checks pass.
3. Probe on the hidden desktop (registry backed up and restored by the probe):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\433-portables-file-ops\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\433-portables-file-ops\probe\wpd433_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   It creates `%TEMP%\tc433\dev` (the simulated device, via `TC_WPD_FAKE_DEVICE`) and `%TEMP%\tc433\disk`,
   starts the program with the left panel on `pd:\TC Fake Device\Internal storage\...` and the right one on
   the disk folder, and drives copy / move / delete / create folder / rename each way; every row compares
   the files byte for byte. Expected: every row PASS.
4. Manually with a real Android phone (owed to a person, release checklist): connect, allow file transfer,
   copy a photo to the disk and back, overwrite it (Yes), delete it, create and rename a folder.

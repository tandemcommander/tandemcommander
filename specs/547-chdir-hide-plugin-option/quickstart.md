# Quickstart: 547

1. `build.cmd` → `BUILD SUCCEEDED`.
2. The probe (about 75 s), every row PASS:

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log <log> -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\547-chdir-hide-plugin-option\probe\chdir547_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -Behaviour"
   ```

3. By hand: Shift+F7 on a disk → no check box; go to `reg:\HKEY_CURRENT_USER`, Shift+F7 → the check box as before.

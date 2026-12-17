# Quickstart - verify 511

1. Build: `.\build.cmd` (Debug x64) -> `BUILD SUCCEEDED`.
2. Rule: `& build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (the `ThemeMenuDisabled*` checks of feature 511 among them).
3. Probe (no other tandemcommander.exe running; registry backed up and restored by the probe):

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 `
     -Log specs\511-dark-pictview-menus\probe\result_after.txt `
     -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\511-dark-pictview-menus\probe\pvdark511_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -Label after"
   ```

   Expected (`probe/result_after_rows.txt`): Dark rows `MENU-*`, `PV-PAGES`, `PV-LINE`, `PV-BACK`,
   `PV-CAPTION-*`, `PV-SEP-*`, `PV-SHEET-*` PASS; Default `DEFAULT-SAME` 0 pixels for every menu and
   the PictView window; `registry restored+identical: True`; `ROWS: 0 FAIL`.
4. Visual: compare `probe/captures_before/` with `probe/captures_after/` (verification agents).
5. Person check (real desktop): PictView in Dark - menus with disabled items, *View > Pages*, the
   settings sheet's tabs with the keyboard (focus rectangle), a live theme switch with PictView and
   the Histogram open.

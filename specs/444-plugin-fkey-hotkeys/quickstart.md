# Quickstart - validating 444-plugin-fkey-hotkeys

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestPluginHotKey444`, contract [plugin-hotkey-lookup.md](contracts/plugin-hotkey-lookup.md)).
3. Probe (hidden desktop, registry backed up and restored; no other instance running):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\444-plugin-fkey-hotkeys\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\444-plugin-fkey-hotkeys\probe\hk444_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: all 9 rows PASS (before the fix: F6-NOT-U, F6-RUNS, NUM1-NOT-A FAIL).
4. By hand (owed to a person, real keyboard): bind an Undelete command to Ctrl+Alt+F6 in Plugins
   Manager, press it in a panel and in the command line - Undelete opens; Ctrl+Alt+Numpad1 with a
   Ctrl+Alt+A binding runs nothing.

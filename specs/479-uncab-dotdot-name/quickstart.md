# Quickstart - validating 479

1. Build: `.\build.cmd full` (a new UI string) -> `BUILD SUCCEEDED`.
2. Unit rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed` (`TestCabNames479`).
3. Probe (hidden desktop, PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\479-uncab-dotdot-name\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\479-uncab-dotdot-name\probe\cab479_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: every RUN row PASS (before the change: 9 FAIL - DOTDOT-UNP/-COPY, STREAM-UNP/-COPY, DRIVE-UNP,
   DEV-UNP, NEXT-UNP, NEXTDISK-UNP, NEXT-OPEN), registry restored and identical, fixture removed.
4. Negative control: the same probe against the plug-in built without the change fails the same 9 rows.

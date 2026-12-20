# Quickstart - 515

1. Build: `.\build.cmd` (PowerShell) -> `BUILD SUCCEEDED`.
2. Rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed` (TestNestedClose515).
3. Probe on the hidden desktop (no clipboard rows - they would replace the user's clipboard):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\515-viewer-close-in-box\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\515-viewer-close-in-box\probe\hcf3_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo <repo> -Label after"
   ```

   Expected: every Q / X / I / L row PASS, the clipboard rows NOT DRIVEN. Before the fix: the Q and
   X rows FAIL (access violation in `FindPreviousEOL`).
4. Windows Sandbox (page heap, both `LongPathsEnabled` values, clipboard rows): `probe/run_sandbox.ps1`
   starts `probe/sbx_run.ps1` inside; expected: no access violation, no 0xc0000374, every row PASS.

# Quickstart - validating 512

From the repository root, PowerShell.

1. Build: `.\build.cmd` (after a fresh worktree: `.\build.cmd full`) -> `BUILD SUCCEEDED`.
2. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (includes `TestDarkControls512`).
3. Material (one probe at a time; each takes the mutex `Local\Tandem512Probe`):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 3000 -Log specs\512-dark-program-wide\probe\result_<label>_core.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\512-dark-program-wide\probe\dark512_core.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -Label <label>"
   powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 3000 -Log specs\512-dark-program-wide\probe\result_<label>_plugins.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\512-dark-program-wide\probe\dark512_plugins.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -Label <label>"
   ```

4. Expected after the fixes (measured rows of the probes):
   - `VIEW-LINE-codeview`, `VIEW-LINE-mdview`: light pixels in the row under the menu bar, Dark: 0;
   - `MENU-ARROW-*`: the submenu arrow's contrast to the menu, Dark: >= 4.5; no black pixel in the
     arrow column;
   - `CHECK-*`: accent-hue pixels in a checked checkbox, Dark: 0;
   - `FIELD-FOCUS-*`: a focused edit / combo border darker than `#A0A0A0` and >= 1.5:1 from the rest border;
   - `GROUP-*`: group box frame contrast >= the palette table's frame contrast;
   - `DEFAULT-SAME`: Default captures equal `before`.
5. The UI checkers' last iteration: `ITERATION PASS` from each checker (`review/check_<n>_*.md`).

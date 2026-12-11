# Quickstart - validating 463

1. Build: `build.cmd` -> `BUILD SUCCEEDED`.
2. Rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed` (the 463 tests:
   the slot rule equals the panel strip's for equal widths, both ends reachable for random widths,
   monotonic in the left; the ease equals `SalTabEaseOut`).
3. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\463-git-tab-drag-live\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\463-git-tab-drag-live\probe\probe463.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS except MOUSE-REAL (NOT DRIVEN); the registry restored identical.
4. Regression: `probe462.ps1` the same way -> its rows as after 462 (26 PASS, 0 FAIL, 1 NOT
   DRIVEN).
5. By hand (a person, release checklist): open the Git Client with four repositories, drag a tab
   slowly right and left, release, press Esc during a drag; Light, Dark, High Contrast; 150 % DPI;
   Windows *Animation effects* off -> no glide.

# Quickstart - validating 452

Prerequisites: `build.cmd full` (strings changed), Python, Git >= 2.41 on PATH. Never run the
GUI probe on the maintainer's desktop.

1. Pure rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`; the 452
   checks are in `src/saltests/git452_tests.inc` (contract: `contracts/page-rules.md`).
2. Source inventory: `python specs/452-git-client-new-tab-panel/probe/inventory.py` -> every
   offered command has a handler, every shortcut shown is an accelerator, no help string; writes
   `probe/inventory.md`; exit 0.
3. GUI probe (both themes), from the repository root in PowerShell:

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\452-git-client-new-tab-panel\probe\result_after_light.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\452-git-client-new-tab-panel\probe\probe452.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Theme light"
   ```

   and `-Theme dark`; negative control with `-Exe %TEMP%\tc452_before\Debug_x64\tandemcommander.exe`
   (`result_before_light.txt`) - most rows must FAIL there.
4. Regression: the 449 probes I1-I4 and probe451 (light) stay green.
5. Expected rows: see `contracts/ui-behaviour.md`; NOT DRIVEN rows (real keyboard / mouse,
   Narrator, 150 % DPI, High Contrast) become lines of the release checklist.

# Quickstart - validating 504

1. `.\build.cmd` -> BUILD SUCCEEDED; `& build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`
   (the 504 checks: the bound's table rows, identity with the old rule within the bound, redaction at
   the bound, the high-water measurement and its positive control).
2. The feature's probe on the hidden desktop (PowerShell, repository root):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\504-git-diff-peak-memory\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\504-git-diff-peak-memory\probe\probe504.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every P8 row PASS (growth < 150 MB, one notice row), P8-SMALL shown whole.
3. 455 part E: `probe455_e.ps1` -> P8-BIGDIFFMEM PASS.
4. Negative control: the same probe against a copy of the program with the plug-in built before the
   fix -> the one-line rows FAIL.
5. The regression probes of `plan.md`.

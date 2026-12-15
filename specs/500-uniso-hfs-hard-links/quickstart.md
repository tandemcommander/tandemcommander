# Quickstart - validate feature 500

Prerequisites: WSL Ubuntu (xorriso is fetched into `~/tc-xorriso` once, as 332 / 349), Python, a Debug
x64 build.

1. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0
   failed` (block `TestHfsLinks500`).
2. Probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\500-uniso-hfs-hard-links\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\500-uniso-hfs-hard-links\probe\iso500_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: H-SEED, H-LINK, H-NOLINK, H-DIRLINK PASS (8 rows with the END rows); `-Before` gives the
   expectations of `main` before 500 (8 / 0 on `b84392b0`).
3. Regression: the probes of 332, 339 and 349 with the same command line shape.

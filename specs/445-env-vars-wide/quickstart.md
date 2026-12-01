# Quickstart - validate 445

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestEnvDiff445`: parse, lookup of every element of 1..12-element arrays, the old lookup misses at least
   one - negative control, launcher-only set with CJK / Greek / case variants).
3. Probe (hidden desktop, PowerShell tool):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\445-env-vars-wide\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\445-env-vars-wide\probe\env445_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: every row PASS (ASCII, CJK, MIXED, NAME, KEEP, REGEN-CJK, REGEN-MIXED, REGEN-NAME, REGNEW,
   REGDEL), registry restored + identical, HKCU\Environment probe values left 0. Before the fix: CJK, MIXED,
   NAME and their REGEN rows FAIL.

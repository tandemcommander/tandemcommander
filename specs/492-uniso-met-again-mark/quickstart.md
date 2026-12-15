# Quickstart - validating 492-uniso-met-again-mark

1. Build: `.\build.cmd` (PowerShell, repository root) -> `BUILD SUCCEEDED`.
2. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestIsoWalk492`).
3. Probe (hidden desktop):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\492-uniso-met-again-mark\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\492-uniso-met-again-mark\probe\iso492_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: IS-HLINK and IS-LOOP keep the image (files as in 401, no window); IS-SHARE, IS-SHARE2,
   IS-MANY delete it with all files; registry restored and identical.
4. Regressions: the probes of 328 (`iso328_probe.ps1`), 400 (`iso400_probe.ps1`) and 401
   (`iso401_probe.ps1`: now IS-HLINK and IS-LOOP fail by design - the image is kept) on the same build.

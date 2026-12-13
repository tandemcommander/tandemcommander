# Quickstart - validate 474

1. `build.cmd` (Debug x64), then `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`
   (`TestRegToolsPolicy474`).
2. Probe on the hidden desktop (PowerShell, repository root):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\474-regedt-registry-policy\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\474-regedt-registry-policy\probe\regtools474_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every row PASS: with the seam's value 0 / absent the registry opens, Find and Export open their
   windows; with 1 / 2 (user) and 1 (machine) each is refused with the message.
3. The same probe against the build of `main` (negative control): the blocked rows FAIL.

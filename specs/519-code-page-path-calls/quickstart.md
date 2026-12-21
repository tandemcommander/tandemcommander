# Quickstart - validating 519

1. API facts: `python specs/519-code-page-path-calls/probe/measure_api.py %TEMP%\cp519m D:\` -
   A calls with the UTF-8 bytes fail for Czech / Chinese / long names, W calls succeed.
2. Build: `.\build.cmd` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed` (the cp519 checks: the
   compressed size, the volume name of `C:\`, `\\?\C:\` and of a junction named `Zálohy`, the module
   path, on real files under `%TEMP%`).
3. Probe on the hidden desktop (registry backed up and restored):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\519-code-page-path-calls\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\519-code-page-path-calls\probe\cp519_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   Rows: MOVE-ASCII / MOVE-CZ / MOVE-ZH / MOVE-LONG / MOVE-DIRCZ (no permission question, item
   moved, owner + group + access list equal), OCC-ASCII / OCC-INTL (no compressed-size error),
   DRV-ASCII / DRV-CZ (Drive Information on a junction to another volume's root shows the mount point
   and GUID), UNC-* (Debug seam log names the exact root).
4. Person: a share named outside ASCII that asks for a sign-in shows Windows' dialog (release
   checklist).

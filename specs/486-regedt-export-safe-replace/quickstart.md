# Quickstart - validating 486

1. Build: `.\build.cmd` (PowerShell, repository root) -> `BUILD SUCCEEDED`; `.\build.cmd full` after the
   string and translation changes.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestRegExport486`, [contract](contracts/regexport-rules.md)).
3. Probe (hidden desktop; registry key backed up and restored by the probe):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\486-regedt-export-safe-replace\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\486-regedt-export-safe-replace\probe\regexport486_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: 8 / 0 (NEW, REPLACE, ANSWER-NO, READONLY, KEY-GONE, QUOTE, NO-CREATE, WHOLE). The HEAD
   build before the fix gave 4 / 4 (`result_before.txt`) - the negative control.
4. `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.

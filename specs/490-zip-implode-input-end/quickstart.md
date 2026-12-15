# Quickstart - validating 490

1. ASan harness (from the repository root, Bash):
   `python specs/490-zip-implode-input-end/probe/mutate490/mutate490.py <root> <work dir> <vcvars64.bat> 300`
   -> explode / unreduce / inflate: findings 0; the 16 KiB-cut Deflate row: clean; the valid-Implode rows:
   every case `ok` (output hash = the original's).
2. Valid fixtures: `python specs/490-zip-implode-input-end/probe/mkimplode490.py <dir>` writes the archives;
   `7z t` on each -> `Everything is Ok`.
3. GUI probe (PowerShell, hidden desktop):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\490-zip-implode-input-end\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\490-zip-implode-input-end\probe\zip490_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every row PASS; before the fix the SHORT rows crash or leave garbage.

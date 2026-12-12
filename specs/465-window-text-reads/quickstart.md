# Quickstart - validating 465-window-text-reads

1. `build.cmd full` (new string) -> `BUILD SUCCEEDED`.
2. `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`; the
   same in a UTF-8 manifest copy of `saltests.exe` (mt.exe, as feature 464).
3. Probe on the hidden desktop, plain and UTF-8 copy:
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\465-window-text-reads\probe\result_after_utf8.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\465-window-text-reads\probe\wt_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Acp UTF-8 -Label after-utf8"`
   Expected: 0 FAIL; master password rows over 127 bytes refused "too long", the others set and
   accepted back; field rows stored whole or refused.
4. `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.

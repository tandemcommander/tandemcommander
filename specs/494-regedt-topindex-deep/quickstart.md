# Quickstart - validating 494

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (the 494 checks: a 544-character path remembered and popped in the Registry Editor's
   instantiation; a path of `PathCap` characters refused and the canary after the object intact; the
   continuation, drop-oldest and pop rules; the negative control - the old capacity 260 does not
   keep a 370-character path).
3. Probe (hidden desktop, PowerShell):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\494-regedt-topindex-deep\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\494-regedt-topindex-deep\probe\topindex494_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`
   -> rows SHORT and DEEP: RUN PASS, END PASS (before the fix: DEEP fails with "Buffer is too small").
4. Encoding guard: `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.

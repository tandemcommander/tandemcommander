# Quickstart - validating 484

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestIszGeometry484`).
3. Probe (hidden desktop, PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\484-uniso-isz-header\probe\run_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\484-uniso-isz-header\probe\isz484_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\484-uniso-isz-header\probe\result_after_debug.txt"
   ```

   Expected: 16 RUN rows PASS (5 valid images unpack whole and are deleted; 11 crafted images show
   "does not contain a valid ISZ header", no memory box, kept), every END row PASS, registry restored.
4. Before (main): the same probe gave C-SECT0 and C-OVERFLOW a program end with a bug report.

# Quickstart: 557-mark-without-freeze

1. `.\build.cmd full` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`.
2. Probe on the hidden desktop (no Tandem Commander may run), in parts to keep each under two minutes:
   `powershell -NoProfile -File tools\run_on_hidden_desktop.ps1 -Log <log> -WaitSeconds 300 -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\557-mark-without-freeze\probe\mark557_probe.ps1 -Exe <exe> -Only GAP"`
   Every row PASS; rows are described at the top of the probe.
3. ReFS and exFAT: `probe\mark557_sbx.ps1` in Windows Sandbox with a Release build from its own folder.
4. Older probes of the area: 554, 524, 204, 176, 153, 113, 093.

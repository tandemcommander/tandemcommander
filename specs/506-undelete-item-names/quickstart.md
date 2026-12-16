# Quickstart - validating 506

1. `.\build.cmd full` -> BUILD SUCCEEDED; `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> 0 failed
   (`TestUndeleteItemName506`).
2. Probe (hidden desktop, PowerShell, repository root):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\506-undelete-item-names\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\506-undelete-item-names\probe\undel506_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every row PASS, 2 NOT DRIVEN (raw volume, EFS). Again with `-Move` (F6).
3. The area's probes with this build (114 with 148's rows, 115, 489, 491): the same rows as the build before.
4. Negative controls: the rule forced to accept every name -> the ESCAPE rows fail again; nested Cancel not
   propagated -> the cancel rows fail (zz.txt written).

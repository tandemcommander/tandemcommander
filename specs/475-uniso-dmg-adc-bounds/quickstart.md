# Quickstart - 475-uniso-dmg-adc-bounds

1. `.\build.cmd full` (the new string) -> BUILD SUCCEEDED.
2. `& build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (`TestDmgAdc475`).
3. The probe, on the hidden desktop:
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\475-uniso-dmg-adc-bounds\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\475-uniso-dmg-adc-bounds\probe\dmg475_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\475-uniso-dmg-adc-bounds\probe\result_after_debug.txt"`
   -> 34 PASS / 0 FAIL (17 rows: 4 valid images unpacked whole and deleted; 13 crafted refused with
   their message, no fatal window, no memory box, image kept).

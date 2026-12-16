# Quickstart - validating 509

Prerequisites: WSL Ubuntu (the seeds of 505), Python, a Debug x64 build; no tandemcommander.exe running.

1. `.\build.cmd` -> `BUILD SUCCEEDED`.
2. `& build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (includes `TestIsoFlatTrack_509`).
3. Probe (hidden desktop):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\509-uniso-flat-earlier-hfs\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\509-uniso-flat-earlier-hfs\probe\iso509_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`
   Expected: R-FLAT (ms2), R-FLATH (ms5), R-FLATV (msv) - last session's files, image KEPT; R-FLATQ (ms),
   R-FLATS (msu) - image DELETED (unchanged); R-F5 - one file copied, no box; R-MS2 (folders on) - unchanged.
4. Negative control: the same probe with main's plug-in (`-Label main`): R-FLAT, R-FLATH, R-FLATV FAIL
   (image deleted), the rest PASS.
5. Regression: `regress505.ps1` with `-OutDir specs\509-uniso-flat-earlier-hfs\probe`, after and with main's
   plug-in - identical rows.

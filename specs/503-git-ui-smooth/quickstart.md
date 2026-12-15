# Quickstart - validating 503

1. `.\build.cmd` → `BUILD SUCCEEDED`; `build\tandemcommander\Debug_x64\saltests\saltests.exe` → 0 failed (`TestGitSmooth503`).
2. On the hidden desktop (PowerShell):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\503-git-ui-smooth\probe\result_after_N.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\503-git-ui-smooth\probe\probe503.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Runs 3"`
   → every SHORT, LONG, BANNER, BANNER-TAB, BANNER-OFF, EXIT row PASS; registry restored identical.
3. Repeat step 2 three times (the maintainer's decision); the reviewer runs it once more.
4. Regression: probe 461 (`specs/461-git-progress-autoclose/probe/probe461.ps1`) and 457 `flicker.ps1` - rows that check "closes within 0.15 s" for runs under 1.3 s change by design (FR-008).
5. Person check (release checklist): a screen recording of a pull in Light, Dark and High Contrast shows no flicker, a soft veil, no jumping views.

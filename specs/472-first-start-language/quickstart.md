# Quickstart - validating 472

1. Build: `.\build.cmd` (Debug x64) and `.\build.cmd portable` (Debug x64 portable) → `BUILD SUCCEEDED`.
2. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` → `0 failed`
   (the `slg472` checks of [the contract](contracts/start-language-choice.md)).
3. Probe on the hidden desktop (portable edition, HKCU only compared):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\472-first-start-language\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\472-first-start-language\probe\firstlang_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -LangDir build\tandemcommander\Debug_x64\lang -Label after"
   ```

   Expected: COPY, PL, PTBR → `english.slg`, no selector; DEAT → `german.slg`; CS → `czech.slg`;
   KEPT → `german.slg`; STALE → the "not found" box, then `english.slg`. At HEAD (before): 2 PASS /
   5 FAIL with the selector in COPY.
4. With no copy of the program running, the same probe with `-Exe build\tandemcommander\Debug_x64\tandemcommander.exe`
   drives the installed-edition path (HKCU backed up and restored).

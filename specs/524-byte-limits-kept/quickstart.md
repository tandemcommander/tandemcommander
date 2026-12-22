# Quickstart - validating 524

Prerequisites: a Debug x64 build (`build.cmd`), Python, 7-Zip installed (`C:\Program Files\7-Zip\7z.exe`).

1. Unit rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (new checks `TestLongLimits524`).
2. Windows' limits (research): build `probe/m524.cpp` (see `fix-log.md` for the `cl` lines) and run
   `m524_lpa.exe <root> cwd|icon|7z <7z.exe>`; results as in `research.md`.
3. GUI probe on the hidden desktop (backs up and restores the product's registry key):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\524-byte-limits-kept\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\524-byte-limits-kept\probe\pr524_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS (rows per area at 259 / 260 units with ASCII, accented, CJK and emoji
   names); the same probe against a build of `main` fails the rows of the opened limits.
4. Person checks (release checklist): *Copy Selected To...* through the folder browser; a hand-over to a
   running copy of 0.6.1 with a long `-L` (refused with a message) and a short one (handed over).

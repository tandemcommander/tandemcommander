# Quickstart - validating 481

Prerequisites: Debug x64 build (`.\build.cmd`), Python on PATH, nothing of Tandem Commander running.

1. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestZipNames481`, contract [Z1-Z3](contracts/zip-member-names.md)).
2. Probe (hidden desktop, PowerShell from the repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\481-zip-dotdot-member-names\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\481-zip-dotdot-member-names\probe\zip481_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: 12 PASS (6 RUN + 6 END), 0 FAIL. On `main`'s `zip.spl` (negative control): UNP-DOTDOT,
   COPY-DOTDOT and ADD-OVER FAIL (files written outside the target; `_CON` stored beside `CON`).
3. Fixture by hand: `python specs\481-zip-dotdot-member-names\probe\mkdotdot481.py make %TEMP%\x` - open
   `%TEMP%\x\dotdot481.zip` in a panel: `escape1.txt`, `escape2.txt`, `ok.txt`, `trail_`, `_CON`,
   `_con.txt`, folders `x`, `sub`.
4. Timing: `probe\timing481.cpp` (instructions in its header) -> new / old per-name cost; opening a
   100,000-member archive within 10% (SC-006).

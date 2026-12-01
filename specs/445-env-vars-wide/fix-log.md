# Fix log - 445-env-vars-wide

Backlog item `environment-variables-passed-to-the-program-arrive-as`. No maintainer decisions.

## Measurement before (T001), at 6ff2e85e on `main`

- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64).
- New probe `probe/env445_probe.ps1` (hidden desktop): sets variables in its own process, starts the
  program (inherits them), reads the program's environment block from its PEB (ReadProcessMemory), then
  writes `HKCU\Environment\TC445_REG` (CJK), deletes the probe-owned `TC445_BOTH` and sends
  `WM_SETTINGCHANGE "Environment"` to the program's main window only. ACP 1250, option "Reload Environment
  Variables" = 1 (default; the probe sets it).

  ```text
  powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\env445_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
  ```

  Result `probe/result_before.txt`: PASS 3 / FAIL 7.
  - ASCII exact (control).
  - CJK (`C:\tc445\` + 90 CJK): 90 `003F`.
  - MIXED: `à` -> `a` (best fit), `Ω` -> `?`, the emoji's surrogate pair -> `??`, CJK -> `?` (4 `?`).
  - NAME (`TC445_ŘÍZENÍ_中文`): absent; the program holds `TC445_ŘÍZENÍ_??` instead.
  - REGEN-CJK / -MIXED / -NAME: the same after the refresh (the Note's first question: the refresh
    re-applies the broken copies).
  - REGNEW: a CJK value of the user's registry environment arrives exact (Note's second question: the
    regeneration is wide).
  - KEEP: a name in both the registry and the launcher takes the registry value.
  - REGDEL FAIL was the probe's wrong expectation (it expected the deleted registry variable to stay):
    a variable deleted from the user's environment leaves the program - the behaviour to keep. The row's
    expectation was corrected before the fix (absent = PASS); the corrected row passes on the old code too.
- Callers enumerated (Grep `InitEnvironmentVariablesDifferences|RegenEnvironmentVariables`):
  `salamdr1.cpp` start (option on), `dialogs4.cpp` option switched on in Configuration, `mainwnd3.cpp`
  `WM_SETTINGCHANGE` "Environment". All three only through `salamdr7.cpp`.
- Found on the way: `CEnvVariables::FindItemIndex` loops `while (left < right)` and never checks its last
  candidate - a present name can be reported absent (severity <= 5, fixed here, saltests negative control).

## Analyze

- Run 1: CRITICAL 0, HIGH 0. MEDIUM C1 (switching the option on has no probe row - same routine as the
  start, accepted), LOW C2 (option off - the routine is not called, accepted), LOW I1 (noted in SC-001).

## Implementation

- T002 `src/common/salenvdiff.h` (header-only): `SalEnvNameCompare` (CompareStringOrdinal, ignore case),
  `SalEnvParseBlock` (wide block -> sorted exact entries, `=X:` skipped), `SalEnvFind` (binary search
  `left <= right`), `SalEnvLauncherOnly` (start snapshot minus the regenerated names; a same-named
  duplicate in the start snapshot is left out with its twin).
- T003 `TestEnvDiff445` in `saltests`: parse, name rule (Path/PATH, omega/OMEGA, r-caron, two CJK names
  distinct), lookup over sorted lists of 1..12 entries (every name found, absent names not), the old
  `while (left < right)` loop as negative control (misses present names: `oldMisses > 0` holds),
  launcher-only set with CJK / Greek / case variants, empty inputs, duplicate.
- T004 `src/salamdr7.cpp`: `CEnvVariables` holds `std::vector<SalEnvEntry>`; `LoadFromProcess` =
  `GetEnvironmentStringsW` + `SalEnvParseBlock` + `FreeEnvironmentStringsW`; `FindDifferences` =
  `SalEnvLauncherOnly`; `ApplyDifferencesToCurrentProcess` re-adds with `SetEnvironmentVariableW` what
  `SalEnvFind` reports absent (a failure traced, the rest still applied); the 32-bit
  `PROCESSOR_ARCHITECTURE` correction wide; the old QuickSort / FindItemIndex / AddVarCopy removed.
  `InitEnvironmentVariablesDifferences` / `RegenEnvironmentVariables` unchanged in shape.
- T006 no code-page environment call is left in the section (`grep GetEnvironmentStrings\b|SetEnvironmentVariable\(`).
- T007 the Debug seam comment in `shellib.cpp` (`ProbeDocumentsPathW`) no longer claims the copy is code page.
- Trap met: the Bash here-document that carried the saltests block collapsed doubled backslashes (rule 123) - four string
  literals fixed with the editor before the build.

## Checks (after)

- `.\build.cmd` -> BUILD SUCCEEDED, no C4xxx warning.
- `saltests.exe` -> `saltests: 288122 checks, 0 failed`, exit 0.
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- clang-format: `salenvdiff.h` formatted, `salamdr7.cpp` clean, the saltests block formatted (lines of the block only).
- Probe after (`probe/result_after.txt`):

  ```text
  powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\445-env-vars-wide\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\445-env-vars-wide\probe\env445_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
  ```

  PASS 11 / FAIL 0 (before: PASS 3 / FAIL 7 with 10 rows). Added after the first after-run: row LATE (a
  launcher-only variable added to the user's registry before the refresh keeps the registry value - the
  lookup fix). Registry restored identical, HKCU\Environment probe values left 0.
- The item's measurement repeated: CJK value 99 units, 0 `?`; MIXED exact incl. the surrogate pair; the
  non-ASCII name present exactly.

## Findings fixed on the way

- `CEnvVariables::FindItemIndex` never checked its last candidate (`while (left < right)`): at a refresh a
  launcher-only variable the user had since added to their environment could be overwritten with the
  launcher's old value. Severity 3. Fixed by `SalEnvFind`; saltests negative control (old loop misses
  present names), probe row LATE.

- Review 1 NOTE 3: the command line (`editwnd.cpp`, `GetCmdLineLimit` and the run of a typed command) read
  `COMSPEC` with the code-page `GetEnvironmentVariable` and joined it with the UTF-8 command line for the
  UTF-8 `SalCreateProcess` - a shell outside the ANSI code page did not start ("Error Executing Command
  Line - (2) the system cannot find the file"). Severity 2. Now `SalGetEnvVarU8` (feature 071's helper,
  already in saltests; the User Menu's twin was fixed the same way in 226); a value that does not fit is
  treated as unset (before: the buffer's content was undefined). Probe row COMSPEC (a second start with
  the option off - the regeneration replaces a launcher's COMSPEC with the system one - COMSPEC = a copy
  of cmd.exe in a folder of 8 CJK letters; `copy nul "c445.flag"` + Enter): old `editwnd.cpp` built in the
  run's tree and restored -> FAIL (the error box above; `probe/result_negative_comspec.txt`), fixed -> PASS.

## Review

- Review 1 (refute-first, b819a9b3): no MUST, no SHOULD. Re-measured build / saltests 288122 / 0 / guard 0 /
  probe 11 / 0. Negative control (old core built from a worktree of HEAD~1 in its own folder):
  PASS 4 / FAIL 7 - CJK, MIXED, NAME, the REGEN rows and LATE fail (`probe/result_negative_control.txt`),
  so the LATE row discriminates. NOTEs: (1) the "before 3 / 7 with 10 rows" figure - recorded here with the
  reviewer's 11-row result; (2) FR-005 (option switched on) covered by inspection only - same routine,
  accepted in analyze C1; (3) the code-page COMSPEC reads of the command line - fixed (above); the unused
  ANSI wrapper `C__Handles::GetEnvironmentStrings` (`handles.cpp`, `mhandles.cpp`) has no caller in the
  core (neither before nor after 445) - left as is (a shim of the debug handle tracking, no behaviour).
- After the fix of NOTE 3: build SUCCEEDED, saltests 288122 / 0, guard TOTAL 0, probe PASS 12 / FAIL 0.

## Translations

None - no UI string, menu or dialog changed.

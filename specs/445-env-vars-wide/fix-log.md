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
- The "Don't run specified Windows applications" / "Run only specified Windows applications" lists
  (`CSystemPolicies::LoadList`, `salamdr5.cpp`) were read with the code-page `RegEnumValue` and compared
  with the code-page `StrICmp`, while every caller of `GetMyCanRun` passes a UTF-8 name (the typed
  command, the Command Shell's program, the associations' command): a listed program whose name has a
  letter outside ASCII was not refused (DisallowRun; RestrictRun refused it - fails closed). And the
  value-name buffer held one character, so the entries named `10` and up were never loaded (a list of ten
  or more programs let the tenth and later run). Severity 4 (review 2 SHOULD 2). Now `RegEnumValueW` with a
  256-unit name buffer, the value converted with `SalWToU8Alloc` (terminated if stored without its NUL),
  compared with `SalNameEqualOrdinalCI` (rule 092). Leftover, not this feature's: a non-ASCII COMSPEC is
  still read through the code page by the command line (`command-line-comspec-read-wide`), so a listed
  shell with such a name is no longer matched in `GetMyCanRun(cmd)` - the item's fix makes it UTF-8 too.
  - A standard user cannot write `HKCU\...\Policies\Explorer` (access denied, measured): new Debug-only seam
    `TC_PROBE_POLICIES_KEY` in `CSystemPolicies::LoadFromRegistry` reads a probe-owned key under HKCU
    instead (the loader and the check run unchanged).
  - Probe rows POLICY-OK (control: `copy nul "pol-OK.flag"` runs), POLICY-CZ (`tc445ř.cmd`, entry 1),
    POLICY-CJK (`tc445中文.cmd`, entry 2), POLICY-TEN (`tc445ten.cmd`, entry 10): refused with the
    *Restrictions* message, no shell started. Negative control (the old loader and `StrICmp` with the seam,
    built in the run's tree and restored from d4d4be4b): PASS 12 / FAIL 3 - CZ, CJK and TEN start a shell
    (`probe/result_negative_policy.txt`); fixed: PASS 15 / FAIL 0.
  - Trap: a listed batch file run as the control did not create its flag on the hidden desktop (the shell
    started, `cmd /K "tc445ok.cmd"`); the control is the builtin `copy nul` as in feature 093's probe.

## Review

- Review 1 (refute-first, b819a9b3): no MUST, no SHOULD. Re-measured build / saltests 288122 / 0 / guard 0 /
  probe 11 / 0. Negative control (old core built from a worktree of HEAD~1 in its own folder):
  PASS 4 / FAIL 7 - CJK, MIXED, NAME, the REGEN rows and LATE fail (`probe/result_negative_control.txt`),
  so the LATE row discriminates. NOTEs: (1) the "before 3 / 7 with 10 rows" figure - recorded here with the
  reviewer's 11-row result; (2) FR-005 (option switched on) covered by inspection only - same routine,
  accepted in analyze C1; (3) the code-page COMSPEC reads of the command line - see below; the unused
  ANSI wrapper `C__Handles::GetEnvironmentStrings` (`handles.cpp`, `mhandles.cpp`) has no caller in the
  core (neither before nor after 445) - left as is (a shim of the debug handle tracking, no behaviour).
- NOTE 3, COMSPEC: fixed in dc4b6e36 (`SalGetEnvVarU8` at both `editwnd.cpp` sites, probe row COMSPEC; old
  `editwnd.cpp` -> FAIL "Error Executing Command Line - (2) the system cannot find the file", fixed -> PASS,
  probe 12 / 0), then **taken out again** after review 2 (below): it is the whole of the open item
  `command-line-comspec-read-wide` (Next, severity 2), whose *Notes* also ask about the policy check - a
  run does not do or close another item's work (SKILL.md §0.4). The tested change stays in the branch
  history for that item's run: `git show dc4b6e36 -- src/editwnd.cpp specs/445-env-vars-wide/probe/env445_probe.ps1`
  (the row needs a second start with "Reload Environment Variables" off: the regeneration replaces a
  launcher's COMSPEC with the system one). Named in the closing report.
- Review 2 (refute-first, 08a046c7): no MUST. Re-measured build / saltests 288122 / 0 / guard 0 / probe 12 / 0;
  its own COMSPEC negative control (old `editwnd.cpp` in a worktree, own build folder) PASS 11 / FAIL 1.
  The core fix confirmed (same set, name rule a total order, `SalEnvFind`, callers unchanged).
  - SHOULD 1: the COMSPEC change is the open item `command-line-comspec-read-wide` - neither recorded.
    Done: the change is taken out of 445 (above) and left to that item; recorded here and in the closing report.
  - SHOULD 2: with the COMSPEC change, the policy check `GetMyCanRun(cmd)` compared a UTF-8 COMSPEC with the
    code-page DisallowRun / RestrictRun lists (`salamdr5.cpp` `CSystemPolicies::LoadList` / `StrICmp`) - a
    narrow regression for a code-page non-ASCII shell name in DisallowRun. Gone with the revert; the lists'
    code-page read is older and hits the other UTF-8 callers (the typed command `cmdLine`, `cmdshell.cpp`,
    `fileswn5.cpp`) - severity 4 (band 4-6, rare reach) -> fixed in this feature (rule 11), see *Findings
    fixed on the way*.
  - NOTE 1 (`GetCmdLineLimit` buffer) and NOTE 3 (the negative control built in the run's tree - restored,
    a copy is the safer habit, kept in mind) - moot with the revert / noted. NOTE 2 (other code-page
    environment calls: `ExpandEnvironmentStrings` fallbacks `fileswn9.cpp`, `icncache.cpp`, the legacy
    fallback `mainwnd4.cpp`, ASCII seams) - outside the item, no action.
- After the revert and the policy fix (d4d4be4b): build SUCCEEDED (no C4xxx), saltests 288122 / 0, guard
  TOTAL 0, `check_portable_regsites.py` OK (51 sites), probe PASS 15 / FAIL 0 (`probe/result_after.txt`).

- Review 3 (refute-first, 01de6385): no MUST, no SHOULD. Re-measured build / saltests 288122 / 0 / guard 0 /
  portable check OK / probe 15 / 0; its own negative controls in a worktree: the old policy loader 12 / 3
  (CZ, CJK, TEN start a shell), the old environment code 5 / 10. NOTEs:
  1. a COMSPEC whose own file name holds a code-page letter is not matched in `GetMyCanRun(cmd)` - the
     open item `command-line-comspec-read-wide` closes it; nothing here.
  2. `GetMyCanRun` let a name of `MAX_PATH` bytes or more pass DisallowRun unchecked (`return RestrictRun
     == 0`) - with UTF-8 names about 87 CJK letters. Severity 3, fixed: the name is compared whole
     (`FindNameInList` takes a length; no fixed buffer, nothing cut; RestrictRun still refuses an unlisted
     name). Probe row POLICY-LONG (entry 11 = `tc445` + 90 CJK + `.cmd`, 279 bytes): the old guard
     (built in the run's tree, restored from b446251f) FAIL - a shell starts
     (`probe/result_negative_policy_long.txt`, 15 / 1); fixed PASS.
  3. the refusal criterion accepted any window - now the `#32770` *Restrictions* box (read before the
     windows are closed - the first try read the titles of closed windows and failed every row).
  4. the seam documented in `contracts/probe-seams.md`.
- After review 3's NOTEs (b446251f + this record): build SUCCEEDED, saltests 288122 / 0, guard TOTAL 0,
  portable check OK, probe PASS 16 / FAIL 0.

- Review 4 (refute-first, d9b3855e): no MUST, no SHOULD. Re-measured build / saltests 288122 / 0 / guard 0 /
  portable OK / probe 16 / 0; the item's measurement repeated (exact at start and after the refresh). The
  `GetMyCanRun` change is never less strict than `main` (a whole command line: DisallowRun now checked,
  RestrictRun still refuses an unlisted one). NOTEs:
  1. no RestrictRun row - the reviewer's variant `probe/env445_restrict_probe.ps1` (RestrictRun=1, listed
     r-caron / upper case / CJK / entry 10 / 279-byte / spaced names run, entry 12 `cmd.exe` loaded, unlisted
     names refused) is added to the feature and re-run from the repository: PASS 19 / FAIL 0
     (`probe/result_restrict_after.txt`).
  2. the code-page COMSPEC against the UTF-8 lists (a shell whose own file name has a code-page letter: not
     matched under DisallowRun, refused under RestrictRun even when listed) - belongs to the open item
     `command-line-comspec-read-wide` (its *Notes* ask for this check); named in the closing report.
  3. `len > INT_MAX` cannot be true for the callers' buffers - harmless, kept as a guard for the cast.
  4. matching only the leaf of a typed command (`bad.exe x`, a quoted path, `bad.exe.`) lets a listed
     program past DisallowRun - older, unchanged on `main` and the branch, outside the item. Not recorded
     as an item: a typed command runs through the shell, where any program can be reached indirectly
     (`start`, `call`, a batch file), so no name rule can enforce the list there; the policy itself only
     covers programs started by File Explorer (its policy text says so).

## Translations

None - no UI string, menu or dialog changed.

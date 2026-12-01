# Fix log - 442 update level in an unpacked copy

Backlog item `update-level-offered-in-unpacked-copy` (source `review:428`). No maintainer
decisions on the item.

## Measurement before (HEAD 3ec788c7, on `main`)

- Code: `CCfgPageGeneral::EnableControls` (`src/dialogs4.cpp`) enables `IDC_UPDATELEVEL_LABEL` /
  `IDC_UPDATELEVEL` on `IDC_CHECKNEWVERSION` alone; `CUpdateNoticeDialog::RefreshLevel`
  (`src/upddlg.cpp`) uses `Eligible && check`. The finding of 428's review
  (`specs/428-portable-build/fix-log.md`, "Findings on the way") holds.
- Reachable: Configuration (command 686) > General in any copy of the normal edition whose
  folder no uninstall entry names (the build tree, an unpacked or copied folder).
- Probe `probe/level442_probe.ps1` (new; style of 420's group G) on the Debug build of HEAD,
  hidden desktop:

  ```text
  powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\442-update-level-unpacked\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\442-update-level-unpacked\probe\level442_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Result specs\442-update-level-unpacked\probe\level442_result_before.txt"
  ```

  Result: `TOTAL: 5 PASS, 2 FAIL, 0 NOT DRIVEN; registry restored: True` -
  U1 FAIL (check on, stored level 2: list enabled True, label enabled True),
  U2 FAIL (the list follows the check box), U3 PASS (OK keeps level 2 - the list was not
  touched), U4 PASS (check off: disabled), I1-I3 PASS (Debug seam "installed": the list
  follows the check box, a choice is stored).
  (The probe was written and run on `main` before the branch existed and moved into this
  folder when the branch was made.)

## Decisions

- Disable, no new text (spec Clarifications, conservative): no new string, no dialog change, no
  `.slt` refresh; the notification window already explains why a copy cannot update itself.
- The disabled list shows the stored level and is never written by the page (spec
  Clarifications): `Transfer` writes only a level the user changed.
- One rule for both windows: `SalUpdLevelChoiceEnabled(checkOn, eligible)` in
  `src/common/salupdinstall.h`.

## Implementation

- `src/common/salupdinstall.h`: `SalUpdLevelChoiceEnabled(checkOn, eligible)` = both.
- `src/saltests/saltests.cpp`: 4 checks (all combinations), next to 420's `SalUpdLevelFromStored`.
- `src/dialogs4.cpp` `CCfgPageGeneral::EnableControls`: label and list enabled by the rule with
  `UpdInstall_IsEligible(NULL)` (cached per process after the first call; `updinstall.h` already
  included). `Transfer` unchanged (T006): it writes a level only when the selection differs from
  the one shown at opening, which a disabled list cannot - probe U3 (unpacked, OK keeps level 2)
  and I3 (installed, choice 2 stored) confirm both sides.
- `src/upddlg.cpp` `CUpdateNoticeDialog::RefreshLevel`: `Eligible && check` replaced by the same
  rule (identical result; FR-004 one rule).
- `TC_PORTABLE`: the page hides the list and label at `ttDataToWindow` (428); `EnableControls`
  now disables the hidden controls there (eligibility is FALSE in the portable edition) - no
  visible change.
- No UI text, dialog or resource change: `git diff main --stat -- src/lang src/texts.rh2` empty,
  so no `.slt` refresh (stop-rules 2.13 does not apply).

## Checks

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED`; `saltests.exe` → `saltests: 287804 checks, 0 failed`.
- `.\build.cmd portable` → `BUILD SUCCEEDED` (`Debug_x64_portable`).
- clang-format (VS 2022 LLVM, `--style=file`): the changed lines need no change (the files have
  older unrelated differences, left as they are).
- Probe after (same command, `-Result ...level442_result_after.txt`, log `result_after.txt`):
  `TOTAL: 7 PASS, 0 FAIL, 0 NOT DRIVEN; registry restored: True` - U1 list/label disabled with
  the check on (stored level 2 shown), U2 they stay disabled while the box is toggled, U3 OK
  keeps level 2 and the check, U4 check off disabled, I1-I3 the installed copy unchanged.

## Negative controls

- Probe: the before-run on HEAD 3ec788c7 (U1, U2 FAIL) is the probe's negative control.
- saltests: the rule changed to `return checkOn;` (temporarily, in the working tree) →
  `FAIL ...saltests.cpp(10500): !SalUpdLevelChoiceEnabled(TRUE, FALSE)`,
  `saltests: 287804 checks, 1 failed`; restored, rebuilt → 0 failed.

## Findings fixed on the way

None.

## Review

Round 1 (independent agent, refute-first): **no MUST, no SHOULD**. It re-ran the probe on the
branch (7 PASS, registry restored) and, as a negative control, on `main` 3ec788c7 built in its own
worktree and build folder (5 PASS, 2 FAIL: U1, U2) - the probe tells old from new; saltests
287804 / 0 failed; `check_encoding.py --strict` and `check_portable_regsites.py` pass; all
callers of `UpdInstall_IsEligible` run on the main thread with a per-process cached answer.
NOTEs and what was done:

1. U3 passes on old and new code (the level is never changed on the page) - accepted: a probe
   cannot change a disabled list as a user would (a programmatic `CB_SETCURSEL` changes even a
   disabled list), so "nothing written" rests on U1/U2 (disabled) and the unchanged `Transfer`
   (writes only a changed selection). Recorded here; no change.
2. `CUpdateNoticeDialog::RefreshLevel` is covered by reading only - the expression is the same as
   before (`Eligible && check`); accepted.
3. Behaviour change: the level can no longer be changed from an unpacked copy's page (the copies
   share one configuration); the notification window has done so since 421 - named in the
   CHANGELOG entry.
4. CHANGELOG entry owed - written at closing (step 8.5).

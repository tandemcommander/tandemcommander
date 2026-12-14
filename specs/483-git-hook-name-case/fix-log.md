# Fix log - 483 Git hook name case

Backlog item `git-client-trust-scan-misses-a-hook-named-in-another-case` (severity 7, source
analysis:2026_12_13, TC-SEC-008). No maintainer decisions.

## Measurement before (main 976e6462)

1. Git for Windows 2.51.1, fresh repository, `.git/hooks/Post-Checkout` = `#!/bin/sh` +
   `echo MIXEDCASE-HOOK-RAN`, `git checkout b` → printed `MIXEDCASE-HOOK-RAN`: Git runs the
   mixed-case hook.
2. Standalone program (`%TEMP%\tc_m\hookcase.cpp`, `cl /std:c++latest /EHsc` with
   `/I src\common`, `<windows.h>` + `salgitrules.h`):

   ```text
   post-checkout        1
   Post-Checkout        0
   PRE-COMMIT.EXE       0
   pre-commit.exe       1
   pre-commit.sample    0
   pre-commit.SAMPLE    1
   README               0
   findings for Post-Checkout: 0
   ```

3. Reachable: opening a repository tab → `GcTrustScan` (gcdialogs.cpp) → `SalGitTrustFindingsAt`
   with `GcListHooks` (gcgit.cpp: the repository, the common dir of a linked worktree, submodules)
   → `SalGitIsHookFile`. No findings = opened trusted, no question.

## Consumers (fix protocol)

`SalGitIsHookFile` is called only by `SalGitTrustFindingsAt` and `SalGitTrustFindings`
(salgitrules.h); both push `"hook:" + <the name as given>`. `GcFindingTextAt` shows the part after
`hook:` (IDS_TR_HOOK). Nothing else in `src/` calls it.

## Work

### T002 - unit rows, negative control

`src/saltests/git483_tests.inc` (`TestGitHookCase483`, 30 checks), wired into `saltests.cpp` after
482. Built (`.\build.cmd` → BUILD SUCCEEDED) and run with the unchanged rule:
`saltests: 658517 checks, 16 failed` - exactly the new rows for mixed / upper case, `.EXE`,
`.SAMPLE`, the on-disk key, the trust value and the four rider-key rows. The negative control fails.

### T004 / T005 - probe before

`probe/probe483.ps1` on the 455 / 449 / 098 probe libraries (fixtures `C:\tc455_probe\h483_*`).
Two probe-writing slips fixed on the way (not product findings): the right panel's start folder
(`$StartDir`, the 098 library's default does not exist → an *Error Changing Directory* box) and a
variable `$rows` that overwrote the library's `$script:Rows` (PowerShell names are case-insensitive).

`result_before.txt` (build of T002, old rule; gitclient.spl F2350F1C...): HOOK-LOWER PASS (control:
the question lists `Hook: post-checkout`), **HOOK-MIXED FAIL** (opened, no window), **HOOK-EXE FAIL**
(opened, no window), **HOOK-SAMPLE FAIL** (asked for `post-checkout.SAMPLE`), LEAKS / EXIT /
BUGREPORTS PASS; registry restored, identical=True. FAIL rows: 3.

### T003 / T006 - the fix

`SalGitIsHookFile` folds the name with `SalGitLower` (ASCII only) before the `.sample` and the
hook-name tests; the callers still push the on-disk name. `SalGitIsProgramKey`'s exact list holds
`merge.guitool`, `diff.guitool`, `mergetool.guidefault` (rider).

## Measurement after

- `.\build.cmd` → BUILD SUCCEEDED; `saltests: 658517 checks, 0 failed`.
- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`; clang-format: no difference
  in the two changed source files.
- Probe `result_after.txt` (gitclient.spl 91BACC08...): HOOK-LOWER, HOOK-MIXED (`{list: Hook:
  Post-Checkout}`), HOOK-EXE (`{list: Hook: PRE-COMMIT.EXE}`), HOOK-SAMPLE (opened, no window),
  LEAKS-483, EXIT-483, BUGREPORTS-483 all PASS; registry restored, identical=True. FAIL rows: 0.
- The standalone program of step 3 against the new header: `Post-Checkout 1`, `PRE-COMMIT.EXE 1`,
  `pre-commit.SAMPLE 0`, others unchanged, `findings for Post-Checkout: 1`.

## Notes

- 8.3 short names: Git opens the long name `hooks/<hook>`; a file whose *short* name equals a hook
  name would need `SetFileShortName` (restore privilege) and is not carried by an archive or a copy -
  not a reachable way past the scan; not changed.
- Translations: no UI string, menu or dialog changed - no `.slt` refresh.

## Review

Review 1 (refute-first, independent agent): **no MUST, no SHOULD.** It re-ran Git 2.51.1
(`Post-Checkout` ran on checkout, `PRE-COMMIT` on commit), created U+017F / U+212A / U+0131 / U+0130
look-alike and trailing-dot hook names through `\\?\` (none opens as the ASCII hook name - ASCII
folding is enough), built the 483 rows plus 6 of its own as a standalone program against main's and
the branch's header (main 20 of 36 fail, branch 0; `POST-CHECKOUT.exe`, `Post-Checkout.`,
`FSMONITOR-WATCHMAN`, `P4-Pre-Submit` findings, `Pre-Commit.exe.sample` not), re-ran saltests
(658517 / 0), the encoding guard (0) and the probe on the hidden desktop (all PASS, registry
identical), and checked the callers (`gcgit.cpp` three `GcListHooks` sites, `GcFindingTextAt`,
`SalGitNeutralizeArgs` skips `hook:` keys) and that Open Safely's `-c mergetool.guiDefault=` reads as
false in `git-mergetool--lib`.

NOTEs (all severity 1 → one Inbox item by the maintainer's rule for rounds with only severity 1-3
findings, `git-client-trust-scan-leftovers-of-483-difftool-guidefault`):
1. probe row HOOK-MIXED matches with `-like` (case-insensitive) - the unit row and the log prove the
   on-disk name; `-clike` would make the row prove it too;
2. `difftool.guiDefault` is not in the rider (Git reads it; the plug-in never runs difftool);
3. the trust value changes once for a trusted repository with a rider key or a `*.SAMPLE` file beside
   other findings (asked again once), and a repository whose only finding was a `*.SAMPLE` file now
   opens without a question - intended; named in the CHANGELOG entry. Cosmetic: `mergetool.guiDefault`
   is shown as "An external diff or merge program: true" (in the Inbox item).

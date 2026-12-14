# Closing report - 483-git-hook-name-case
Backlog item: git-client-trust-scan-misses-a-hook-named-in-another-case - Git Client trust scan misses a hook whose name differs only in letter case
Outcome: closed

## What changed

- `src/common/salgitrules.h` `SalGitIsHookFile`: the hooks-folder name is folded ASCII-only
  (`SalGitLower`) before the `.sample` test and the hook-name test, so `Post-Checkout`,
  `PRE-COMMIT.EXE` and the like are trust findings and `*.SAMPLE` files are not. The finding keeps
  the on-disk name (`hook:Post-Checkout`); letters outside ASCII are not folded.
- `SalGitIsProgramKey`: `merge.guitool`, `diff.guitool`, `mergetool.guiDefault` are findings (the
  item's optional rider).
- `src/saltests/git483_tests.inc` (`TestGitHookCase483`, 30 checks), wired into `saltests.cpp`.
- Probe `specs/483-git-hook-name-case/probe/probe483.ps1`.

## Measurements (before / after, commands)

- Git for Windows 2.51.1: `.git/hooks/Post-Checkout` ran on `git checkout` (the defect is reachable).
- Standalone program against `salgitrules.h` (`cl /std:c++latest`): main `Post-Checkout 0`,
  `PRE-COMMIT.EXE 0`, `pre-commit.SAMPLE 1`, findings for `Post-Checkout` 0 → branch `1`, `1`, `0`, `1`.
- Probe on the hidden desktop: `result_before.txt` (main's rule) HOOK-LOWER PASS, HOOK-MIXED /
  HOOK-EXE FAIL (opened without a question), HOOK-SAMPLE FAIL (asked for `post-checkout.SAMPLE`),
  4 PASS / 3 FAIL → `result_after.txt` 7 PASS / 0 FAIL; registry restored identical both times.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED` (no UI string, resource or language file changed - no `full`).
- saltests: negative control at main's rule `658517 checks, 16 failed` (exactly the new rows) →
  `saltests: 658517 checks, 0 failed`.
- Probe `probe483.ps1`: 7 / 0 (rows HOOK-LOWER, HOOK-MIXED, HOOK-EXE, HOOK-SAMPLE, LEAKS-483,
  EXIT-483, BUGREPORTS-483).
- clang-format: no difference in the changed sources.

## Reviews (findings and what was done)

- Review 1 (refute-first): no MUST, no SHOULD. It re-ran Git, tested non-ASCII look-alike and
  trailing-dot names through `\\?\` (none reaches the ASCII hook name), a 36-row standalone negative
  control (main 20 fail, branch 0), saltests, the encoding guard and the probe (all PASS). Three
  severity-1 NOTEs (probe row uses `-like`; `difftool.guiDefault` not in the rider; the guiDefault
  finding's wording) → one Inbox item by the maintainer's rule for rounds with only severity 1-3
  findings; the once-more question for some trusted repositories is intended and named in the
  CHANGELOG entry below.

## Owed to a person (the lines added to the release checklist)

- None to the release checklist (every row was driven on the hidden desktop).
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); add this entry under
  the next release's heading:

  ```text
  - **A repository whose hook was named in capitals opened in the Git Client without the trust question** (feature 483).
    - **Before:** a repository copied with its .git folder (an archive, a copy, a share) whose hooks folder held
      `Post-Checkout` or `PRE-COMMIT.EXE` opened trusted without asking, although Git for Windows runs such a
      file as the hook - it ran at the next Switch, Commit or Pull, and Open Safely was never offered.
    - **Now:** hook names are recognized in any letter case and the trust question lists the hook under its
      name on disk; sample files (`.sample` in any case) are never findings. The repository's choice of a
      graphical merge or diff tool (`merge.guitool`, `diff.guitool`, `mergetool.guiDefault`) is listed too.
      A repository you already trusted that holds such a hook or setting asks once more.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- None in the product. Two probe-writing slips (the right panel's start folder, a `$rows` variable that
  overwrote the probe library's `$script:Rows`) were fixed in the probe before its first valid run.

## New Inbox items (slug - title)

- git-client-trust-scan-leftovers-of-483-difftool-guidefault - Git Client trust scan leftovers of 483:
  difftool.guiDefault, probe case, guiDefault text

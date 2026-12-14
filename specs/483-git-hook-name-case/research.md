# Research - 483 Git hook name case

## R1 Which names does Git for Windows run as a hook?

- Decision: a hooks-folder file whose name equals a hook name ASCII case-insensitively, also with an
  `.exe` suffix; the existing rule's wider "stem before the first dot" stays (over-reports, the safe side).
- Rationale: measured at 976e6462 with Git for Windows 2.51.1: `.git/hooks/Post-Checkout` ran on
  `git checkout`. The item measured that U+017F / U+0131 look-alikes did not run (NTFS does not fold
  them to ASCII). `SalGitLower` folds only `A`-`Z`, exactly that.
- Alternatives considered: report every non-sample file (the analysis report's suggestion) - rejected:
  files Git never runs (`README`) would bring the question (spec Clarifications); fold with the
  file system's upcase table (`CompareStringOrdinal(..., TRUE)`) - unnecessary for ASCII names and
  would make the header depend on Windows in a function `saltests` checks on plain strings.

## R2 The `.sample` suffix

- Decision: test the suffix on the folded name.
- Rationale: Git never runs `<hook>.sample` in any case; the old test made `pre-commit.SAMPLE` a
  finding (harmless over-report) - the item asks for `X.SAMPLE` to be a non-hook.

## R3 Callers

- `SalGitTrustFindingsAt` (gcgit.cpp: the repository, linked worktrees' common dir, submodules -
  three call sites of `GcTrustScan`) and `SalGitTrustFindings` (the 449 form, tests). Both push
  `"hook:" + <on-disk name>`; unchanged, so the finding shows the on-disk name (FR-004).
- No other caller of `SalGitIsHookFile` (Grep over `src/`).

## R4 Rider keys

- Decision: add `merge.guitool`, `diff.guitool`, `mergetool.guidefault` (keys are compared folded)
  to the exact list. They are shown by `GcFindingTextAt`'s `merge.` / `diff.` / `mergetool.` branch
  (IDS_TR_DIFFEXT) - no new text.

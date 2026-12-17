# Closing report - 510-lfs-progress-stdout
Backlog item: git-client-lfs-progress-on-stdout-not-shown - Git Client: a Git LFS download shows "Connecting to the remote" instead of its progress
Outcome: closed

## What changed

- The Git Client's progress window, its strip and the taskbar take the status line from Git LFS's meter on
  stdout too (`SalGitProgressForStatusStream`, `src/common/salgitprogress.h`; `CGcOpRun::Output`,
  `gcprogress.cpp`): only a line in Git's exact progress form (458 round 16), without "remote: ", naming
  "Downloading / Uploading / Checking out LFS objects". *Fetch LFS Content*, *Pull LFS Content* and a push
  that uploads LFS files show "Downloading / Uploading Git LFS files" with the bar, the counts, amount and
  rate; no "Contacting ..." while the meter runs.
- New phase "Checking out Git LFS files" (`IDS_PW_PH_LFSCHECKOUT`, id 2196 in bundle 137), translated into the
  8 enabled languages (6 pinned to the module's "Checkout" term).
- Found on the way (severity 5, fixed): *Checkout LFS Files* and the checkout step of *Pull LFS Content* did
  nothing at all (Git's `--literal-pathspecs` reached git-lfs as `GIT_LITERAL_PATHSPECS=1`).
  `SalGitLiteralPathspecsFor` (`src/common/salgitrules.h`, used by `GcFullArgs`): `lfs checkout` / `lfs pull`
  without a path run without the option; the 449 invocation contract amended
  (`contracts/literal-pathspecs.md`).

## Measurements (before / after, commands)

- Streams at 6e655f1c (Git 2.51.1, git-lfs 3.7.1): `git lfs fetch`, `git lfs checkout` and `git push` (LFS
  pre-push hook) print the meter on stdout; stderr holds none of it (fix-log.md).
- `git --literal-pathspecs lfs checkout` -> exit 0, files stay pointers; without the option -> content.
- probe510 (hidden desktop; slow custom transfer agent): before (HEAD build) L1 FAIL "Contacting origin..."
  x140, L2 FAIL 6/6 pointers; after 5 / 0 (L1 "Downloading Git LFS files" x140, bar value, "5 of 6 · 124 MB ·
  12 MB/s", taskbar value; L2 0/6 pointers; L3 "Uploading Git LFS files" x69); old-rule build 2 / 3; final 5 / 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: TOTAL: 0 finding(s).
- `build.cmd` and `build.cmd full`: BUILD SUCCEEDED.
- saltests: 660,433 checks, 0 failed (`TestGit510`); rule mutants: old behaviour 8 failed, no LFS filter 5 failed.
- Translations: 1 gap per language, 208 DeepL characters, 0 validation failures, 6 pins; `slt --verify` 306
  files byte-exact.
- Probes: probe510 5 / 0 (after, final); regression probe 507 8 / 0.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD 1 (the exception contradicted the 449 contract) - contract amended, 510 contract
  written. NOTE 1 (the checkout phase is never sampled) - release-checklist line. NOTEs 2-4 accepted (unused
  `pull` exemption harmless; a fake stdout meter carries no free text; "Working..." before the first meter
  is the existing Inbox item `git-client-progress-window-shows-its-first-phase-text-only`).
- Review 2: no MUST, no SHOULD. NOTE 2 (name the deleted-file behaviour in the contract) - done; NOTEs 1 and 3
  need no change.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: 1 line - a long Git LFS checkout shows "Checking out Git LFS
  files" (translated) with a moving bar (feature 510).
- The CHANGELOG entry below goes into the `## [0.6.1]` section when `/tandem-release 0.6.1` runs again (the
  tree has no `[Unreleased]` section).

CHANGELOG entry (for the 0.6.1 section, after the feature 509 entry or in the Git Client group):

```text
- **The Git Client said "Contacting the remote..." during a whole Git LFS download, and Checkout LFS Files did
  nothing** (feature 510): while *Fetch LFS Content* or *Pull LFS Content* downloaded, and while a push
  uploaded LFS files, the progress window, its strip and the taskbar showed only the connecting text with an
  activity bar, although *Details* showed Git LFS's progress. They now show "Downloading Git LFS files" /
  "Uploading Git LFS files" (and the new "Checking out Git LFS files") with the percentage on the bar and the
  counts, amount and rate. *Checkout LFS Files* and the second step of *Pull LFS Content* left the LFS files as
  small pointer files - they now put the files' content into the working tree. Still open: the text shown
  before the first progress line arrives.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Checkout LFS Files / Pull LFS Content's checkout did nothing (`--literal-pathspecs` -> `GIT_LITERAL_PATHSPECS=1`
  in git-lfs), severity 5: fixed with `SalGitLiteralPathspecsFor`, `TestGitLiteralPathspecs510`, probe row L2
  (6/6 pointers -> 0/6).

## New Inbox items (slug - title)

None.

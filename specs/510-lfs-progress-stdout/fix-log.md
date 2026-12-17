# Fix log - 510-lfs-progress-stdout

Backlog item `git-client-lfs-progress-on-stdout-not-shown` (severity 4). No maintainer decisions.

## Measurement at HEAD 6e655f1c (before any change)

Git 2.51.1.windows.1, git-lfs 3.7.1, `GIT_LFS_FORCE_PROGRESS=1`, a local bare remote (`%TEMP%\tc_lfs_m`)
with three 5 MB LFS files, stdout / stderr into separate files (`cat -A`):

- `git lfs fetch` -> stdout `Downloading LFS objects:   0% (0/1), 0 B | 0 B/s<pad>^M ... 100% (3/3), 0 B | 0 B/s<pad>^M`;
  stderr `Fetching reference refs/heads/main`.
- `git lfs checkout` -> stdout `Checking out LFS objects:   0% (0/1), 0 B | 0 B/s<pad>^MChecking out LFS objects: 100% (3/3), 15 MB | 0 B/s, done.$`; stderr empty.
- `git push -q origin main` (the LFS pre-push hook uploads) -> stdout `Uploading LFS objects:   0% (0/1) ... 100% (3/3), 0 B | 0 B/s, done.$`; stderr empty.
  New on the way: the push route carries the meter on stdout too (the item named only the `git lfs` routes).
- `git lfs prune` -> stdout `1 local object, 0 retained ... 3 local objects, 3 retained, done.` (no meter form).
- `git clone` (smudge) -> no meter.

Code at HEAD (by name, not line):

- `CGcOpRun::Output` (`src/plugins/gitclient/gcprogress.cpp`): `Snap.Line` only `if (err)`, through
  `SalGitProgressForStatus`.
- `GcRun` stdout thread (`gcprocess.cpp`): stdout pieces split at CR / LF, `run.OnOutput(line, cr, false)`.
- `GcPwPhase`: no progress line -> `IDS_PW_CONTACT` / `IDS_PW_CONTACT_ANY` for a non-write step,
  `IDS_PW_PH_WORKING` for the LFS checkout (write step, `default:`).
- Routes in `gccommands.cpp`: `{lfs, fetch}` (network), Pull LFS = `lfs fetch` + `lfs checkout`, `{lfs, checkout}` (write).
- `SalGitPhaseOf` (`salgitprogress.h`) has no "Checking out LFS objects".

Consumers of `CGcOpRun::Output`: only `CGcOpRun::Attach`'s `run.OnOutput` lambda (every step of a
progress-window run). Consumers of `Snap.Line`: `GcPwPhase`, `GcPwDetail`, `GcRunPace` (`Bar.Feed`) - the
window, the strip and the taskbar all read the paced values of `GcRunPace` (503).

## Design

See research.md R2: stdout -> status only for Git's exact progress form + an LFS meter phase + no
`remote: ` prefix (`SalGitProgressForStatusStream`). Analyze findings accepted: C1 (strip / taskbar share
`GcRunPace` with the window - the probe reads the window), C2 (the checkout is too quick to sample
reliably - its phase is proved by saltests), C3 (Details unchanged: `Out.Add` untouched).

## Finding fixed on the way (severity 5, stop-rules rule 11)

**Checkout LFS Files and the checkout step of Pull LFS Content did nothing.** Every Git run of the Git
Client passes Git's global option `--literal-pathspecs` (`GcGlobalOptions`, `gcprocess.cpp`); Git hands it on
to git-lfs as `GIT_LITERAL_PATHSPECS=1`, and `git lfs checkout` then matches its default "every file" filter
literally: exit 0, no output, the files stay pointers. Measured in the probe fixture
(`C:\tc510_probe\fx\work`, pointers restored with `GIT_LFS_SKIP_SMUDGE=1 git checkout -- .`):
`git --literal-pathspecs lfs checkout` -> rc 0, `big1.bin` still `version https://git-lfs...`;
`git lfs checkout` -> the meter, 6/6, the content. In the product (probe 510 L2 before): the command log shows
`git lfs checkout` exit 0 in 250 ms and 6/6 files still pointers. Severity: a function does not work, a
workaround exists (the command line) - band 4-6; unsure -> 5. It is also needed by the item's own
*Expected* (the checkout phase can only show when the checkout prints its meter).
Fix: `SalGitLiteralPathspecsFor(args)` (`src/common/salgitrules.h`) - `lfs checkout` / `lfs pull` with no
further argument (the Git Client's own form; no name of the user's) run without `--literal-pathspecs`; every
other command keeps it. Test: `TestGitLiteralPathspecs510`; probe L2 6/6 pointers -> 0/6.

## Changes

- `src/common/salgitprogress.h`: `sgphLfsCheckout` (appended before `sgphCount`), the row "Checking out LFS
  objects", `SalGitPhaseIsLfs`, `SalGitProgressForStatusStream(piece, err)`.
- `src/common/salgitrules.h`: `SalGitLiteralPathspecsFor`.
- `src/plugins/gitclient/gcprogress.cpp`: `CGcOpRun::Output` takes the status line from both streams through
  the stream rule; `GcPwPhaseText` maps the new phase to `IDS_PW_PH_LFSCHECKOUT`.
- `src/plugins/gitclient/gcprocess.cpp`: `GcFullArgs` leaves `--literal-pathspecs` out by the rule.
- `src/plugins/gitclient/gitclient.rh2` / `lang/lang.rc2`: `IDS_PW_PH_LFSCHECKOUT 2196` "Checking out Git LFS
  files" (free slot of bundle 137, rule 084).
- `src/saltests/git510_tests.inc` + `saltests.cpp`: `TestGit510`.
- Push route (US3): no code of its own - the pre-push hook's upload meter arrives on stdout and the stream
  rule takes it (`gcops.cpp` push steps use the same `CGcOpRun::Attach` output path).

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd` -> BUILD SUCCEEDED; `build.cmd full` -> BUILD SUCCEEDED (after the translations).
- saltests: 660,433 checks, 0 failed (`TestGit510`).
- Negative controls of the rules (temporary in-tree mutations, reverted, rebuilt):
  - A (the old behaviour: stdout never, `--literal-pathspecs` always) -> 8 failed (the accepted LFS lines and
    the two literal-pathspec checks);
  - B (stdout without the LFS filter) -> 5 failed (Fix: 12, Counting objects, Receiving objects, Rebasing,
    `remote:` meter).

## Probe 510 (`probe/probe510.ps1`, hidden desktop, slow custom transfer agent 1500 ms per object)

| Run | L1 fetch | L2 checkout | L3 push | Result |
|---|---|---|---|---|
| before (HEAD build) | FAIL: 'Contacting origin...' x140-143, 0 LFS phase, no bar value | FAIL: 6/6 pointers | (row added later) | `result_2026-12-17_before.txt` |
| after | PASS: 'Downloading Git LFS files' x140, 0 contacting after it, bar 119 value samples (max 83), detail '5 of 6 · 124 MB · 12 MB/s', taskbar value 140 | PASS: 0/6 pointers | PASS: 'Uploading Git LFS files' x69, bar value, 6 -> 9 objects | `result_2026-12-17_after.txt` (5 / 0) |
| negative control (mutation A built) | FAIL (contacting x140) | FAIL (6/6) | FAIL ('Contacting origin...' x70 while uploading) | `result_2026-12-17_negctl_oldrule.txt` (2 / 3) |
| final build | PASS | PASS | PASS | `result_2026-12-17_final.txt` (5 / 0) |

Registry restored identical in every run. Probe fixes on the way (probe only): `$StartDir` for the right
panel (as probe 507), wait for the lock / veil before the next command (461 / 503 hold).

Limit: the LFS checkout of six 20 MB files lasts 0.25 - 0.8 s - shorter than the first phase's dwell (503,
0.8 s), so L2 never samples "Checking out Git LFS files" (it shows "Working..." then the end); the phase is
proved by saltests (`TestGitLfsStdout510`, the measured line) and by the same path as L1 / L3. A long
checkout shows it.

Regression: probe 507 on the final build 8 / 0 (`probe/regress_507.txt`).

## Translations (stop-rules §2.13, module gitclient)

- Step 0: one new entry `IDS_PW_PH_LFSCHECKOUT` (STRINGTABLE id 2196); no changed entries; no leftover
  `english_fallback` rows in any `gitclient.origin`.
- Export `build_langs.cmd --export-templates --module gitclient`; dry run: 1 unique gap, ~26 chars per
  language (8 languages); merge `--formality prefer_more --budget 2416`: DeepL characters sent 208, validation
  failures 0.
- Read-back: cs 'Odebrání souborů Git LFS' (removing), sk 'Odhlásenie' (logging off), hu 'kivezetése', fr / es /
  ro 'Extraction' / 'Extracción' / 'Extragerea' - the module says 'Checkout' (menu IDS_M_LFS_CHECKOUT, id 1074).
  Pinned in `translations/ui-overrides.json` (`_feature_510`): cs 'Checkout souborů Git LFS', sk 'Checkout
  súborov Git LFS', hu 'Checkout: Git LFS-fájlok', ro 'Checkout pentru fișierele Git LFS', es 'Checkout de
  archivos Git LFS', fr 'Checkout des fichiers Git LFS'; de 'Auschecken von Git-LFS-Dateien' / nl 'Git
  LFS-bestanden uitchecken' kept (the module's auschecken / uitchecken). Second merge: 0 characters.
- `slt --verify`: 306 files, round-trip byte-exact. Re-laid-out controls: 0 (a string only).

## Review

### Review 1 (refute-first, independent agent) - no MUST

- Re-ran the measurement (git-lfs pads the meter to 80 columns, `COLUMNS=300` changes nothing - below the
  256-character bound); `git --literal-pathspecs lfs pull` leaves pointers too (the `pull` exemption is right).
- Every `lfs` command the plug-in runs compared with / without `--literal-pathspecs` (`track`, `untrack`,
  `track --filename 'a[1].txt'`, `fetch`, `prune --dry-run`, `ls-files`): identical; only `checkout` / `pull` differ.
- Data: a content-edited LFS file and a hand-edited pointer are left untouched by the checkout (both `M`).
- Own negative controls on header copies: 5 mutations, each caught (1 - 4 failed checks each).
- probe510 from a scratch copy: 5 / 0, registry identical.
- **SHOULD 1** the exception contradicts `specs/449-git-client-plugin/contracts/git-invocation.md` ("pathspecs
  are always literal") -> fixed: the 449 contract amended (with a pointer), 510 contract
  `contracts/literal-pathspecs.md` written.
- NOTE 1 the new phase text is never sampled in the GUI (the checkout is < 1 s) -> one line added to the release
  checklist `manual-checks-owed-before-the-next-release` (a long LFS checkout).
- NOTE 2 the `pull` exemption is unused today (no route runs `git lfs pull`) - kept, harmless and measured.
- NOTE 3 a stdout line in the exact LFS meter form from another command would become the headline - no route
  found where such a line stands alone; the strict form carries no free text (458 kept) - accepted.
- NOTE 4 "Working..." before the first step's meter (`st == nullptr`) is pre-existing (HEAD shows it too); it is
  the area of the existing Inbox item `git-client-progress-window-shows-its-first-phase-text-only` (503) -
  nothing new recorded.

### Review 2 (refute-first, independent agent, on the review-1 fixes and the whole change) - no MUST, no SHOULD

- Re-ran the stream measurement and the `--literal-pathspecs` defect (also with a name `a[1].bin`); checked data
  safety of the now-working checkout (an edited file kept, a staged deletion kept, an unstaged deleted LFS file
  recreated as any checkout does); callers of the rule and of `GcFullArgs`; translations, contracts, the
  checklist line; own negative control (removing the `p.Server` check) caught at `git510_tests.inc:54`;
  probe510 from a scratch copy 5 / 0, registry identical.
- NOTE 1 the `case sgphLfsCheckout` -> `IDS_PW_PH_LFSCHECKOUT` mapping is proved by no automated check (L2 never
  sees the phase) - the release-checklist line of review 1 covers it; accepted.
- NOTE 2 the contract could name the deleted-file behaviour -> added to `contracts/literal-pathspecs.md`.
- NOTE 3 started from PowerShell 7 the probe runner fails at once (Get-FileHash module path) before touching the
  registry; Windows `powershell -File` (as quickstart.md says) works - no change.

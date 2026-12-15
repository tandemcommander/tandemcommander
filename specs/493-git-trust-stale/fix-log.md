# Fix log - 493 git trust stale

Backlog item `git-client-trust-decision-goes-stale-when-the-config-changes` (analysis 2026_12_13,
Codex SEC-05). No maintainer decisions in the item.

## Measurement before (main 7def073c)

Probe `probe/probe493.ps1` on the Debug build of HEAD (hidden desktop, `probe/result_before.txt`):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\493-git-trust-stale\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\493-git-trust-stale\probe\probe493.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
```

- KEEP-TRUSTED PASS (control).
- FSM-TRUSTED FAIL: a repository opened without a question, `core.fsmonitor = <marker>` written to
  `.git\config`, one refresh: the marker ran twice (fsmonitor protocol 2 and 1), the tab stayed trusted.
- FSM-TRUSTBTN FAIL: no Trust question for that tab (the band needs an untrusted tab).
- HOOK-TRUSTED FAIL: a `post-index-change` hook added to a trusted tab: it stayed trusted (the hook
  itself did not run on the plug-in's status - the row's check is the drop).
- FLT-SAFE FAIL: a tab opened safely (finding `core.editor`, no include); `filter.y.clean = <marker>`,
  `*.txt filter=y`, a.txt touched: the refresh's status ran the filter (455's recheck was for tabs
  with includes only).
- FLT-TRUSTBTN FAIL: the Trust question listed only the opening's `notepad.exe`.
- FLT-TRUST, FLT-RUNS PASS (controls). 5 FAIL rows.

Sites at HEAD (found by name): `GcAddRepoTab` (gcdialogs.cpp) decides once; `GcTrustRecheck`
(gcgit.cpp) returned unless untrusted with `Live` (only tabs with includes had `Live`);
`GcFullArgs` (gcprocess.cpp) adds the switches only for `run.Untrusted`; `CM_B_TRUST`
(gccommands.cpp) hashed `repo->Findings` of the opening. Reachable with the default configuration:
every refresh of an open tab (auto refresh on a file change, F5).

## Design (plan.md, research.md)

- `CSalGitTrustState`, `SalGitTrustRescanned`, `SalGitTrustAccept` (`src/common/salgitrules.h`).
- `CGcTrustLive` for every tab; `CGcRepoCtx::Make` puts it into every `CGcRun` (`CGcRun::Trust`);
  `GcRun` first calls `GcTrustCheckRun`: the stamp (sizes, times, folder entries) of what the last
  scan read, a full scan on a change, the decision applied to the run. `GcTrustRecheck` at batch
  starts (refresh, job step, diff load, Undo) for every tab: the stamp with the configuration files'
  SHA-256; a tab with an include scans in full (455 D-F1, now also when trusted).
- The window copies the state (`SyncTrust`) on `WM_GC_TRUSTCHANGED`, at a refresh's end, in
  `UpdateBanner` and before Trust; probe property `TcGit.Untrusted`.
- Trust lists the state's current findings and passes the shown set's value to `SalGitTrustAccept`:
  stored; trusted only when that set is still the current one. The band offers Trust for every
  untrusted tab (also when the findings went).
- Status reads decide `--ignore-submodules` after the check (`GcReadStatus`); `GcStepHasHook` and the
  sign-in failure text read `ctx.IsUntrusted()`.

## Implementation notes and measurements

1. First build: probe493 0 FAIL. Then the cost (`probe/cost493.ps1` + `cost493.cpp`, the Debug-only
   export `GcTest493Stamp`; the stand-alone load needs the Common Controls 6 manifest, else error 182):
   - first version, a repository with 5 submodules: 114 watched items (the whole `.git\modules`
     tree), stamp **never equal** (0/200 - the inside of the module Git folders changes with Git
     runs there): every run would rescan (870 ms). Fix: the `.git\modules` walk stamps only the
     folder names of folders that can hold a module ('N'), not the inside of a module's Git folder.
     Now 24 items, 200/200 equal.
   - a check cost 0.5-3.6 ms in Debug; the per-call `BCryptOpenAlgorithmProvider` was not the main
     cost (opened once now); per item: config file 60 us, missing file 38 us, hooks folder 275 us
     (14 `*.sample` files), 'N' 115 us. Fix: `*.sample` entries are left out of the hooks stamp (Git
     never runs one; a renamed sample is a new name) - hooks folder 90 us; the run's check uses sizes
     and times only, the batch check adds the SHA-256; a run's check within 250 ms of the tab's last
     check is skipped (the runs of one batch).
   - final (`probe/result_cost.txt`): 5 submodules - run check 2.0 ms, batch check 2.5 ms; 3000
     files - 0.25 / 0.33 ms; a refresh (12 runs, about 480 / 390 ms) pays about 6.5 ms (1.4 %) /
     1 ms (0.3 %) (Debug). SC-004 (<= 5 %) met.
2. saltests: `TestGitTrustState493` (47 checks): 659,373 -> 659,420, 0 failed. Negative control: the
   same tests compiled under `%TEMP%` against the rule as at main (a scan never changes the decision,
   Trust always trusts): **19 of 47 fail**.
3. Probe rows INC-TRUSTED / INC-SAFE added (a work-tree file included by `.git\config`, a filter
   written into it afterwards - the route of a pull): the included file is not in the stamp; the full
   scan at the batch start finds it.

## Measurement after

- `probe/result_after.txt`: 13 rows, **0 FAIL** (KEEP-TRUSTED, FSM-TRUSTED, FSM-TRUSTBTN, HOOK-TRUSTED,
  FLT-SAFE, FLT-TRUSTBTN, FLT-TRUST, FLT-RUNS, INC-TRUSTED, INC-SAFE, LEAKS, EXIT, BUGREPORTS).
- Negative control `probe/result_negative.txt`: main's `gitclient.spl` (built from a worktree of
  7def073c into `%TEMP%`, swapped into the build for the run and restored - hash verified): **7 FAIL**
  - FSM-TRUSTED (marker ran), FSM-TRUSTBTN, HOOK-TRUSTED, FLT-SAFE (marker ran), FLT-TRUSTBTN,
  INC-TRUSTED (marker ran), INC-SAFE (the marker did not run on main - 455 kept it; the row fails only
  on the probe property main does not have).
- Regression: `specs\483-git-hook-name-case\probe\probe483.ps1` 0 FAIL
  (`probe/result_regression_483.txt`); `probe455_a.ps1` 0 FAIL (`probe/result_regression_455a.txt`);
  455 b, d, f 0 FAIL; 455 c and e one FAIL each - both measured as not caused by 493 (below).

## Regression rows that failed (455 c G3, 455 e P8)

- **P8-BIGDIFFMEM** (455 e, a 170 MB diff; bound: peak working set grows < 150 MB): FAIL with the
  493 plug-in (growth 262 MB) and **identically with main's plug-in** (`result_regression_main_455e.txt`:
  96 -> 358 MB, growth 262 MB). Not this feature; 455 measured +63 MB, so a later change of the
  diff path undid the bound - severity 6 (a memory bound against large output gone, cause unknown,
  outside this item's area): Inbox item `git-client-a-170-mb-diff-grows-the-peak-working-set-by-262`
  (`measure:493`).
- **G3-LOCALUPSTREAM** (455 c, quick Pull of a branch whose upstream is the local `main`): FAIL with
  the 493 plug-in in 3 runs; PASS with main's in the first run. Traced (diagnostic copy
  `probe/diag_g3.ps1`: the Git processes and, with cdb attached, every thread and first-chance
  exception): no exception and no hang - the job's worker ends normally, the probe's slow-git log
  shows the fetch started and never logged its end, the job's closing reads follow 130 ms later. The
  row answers the first new window with button 1; the progress window appears 300 ms after the start
  (461) and answering it while the fetch (a cancellable step) runs cancels the fetch. With main's
  plug-in the fetch had ended just before the answer. Timing compared (`result_regression_main_455c_timing.txt`
  and `result_regression_455c_timing.txt`, the slow-git logs of both): from the pull's planning to
  the fetch's start **994 ms with main's plug-in, 986 ms with 493's**, every Git call at the same
  offsets within 10 ms - and **main's plug-in failed the row too** in that run. A timing-fragile row,
  not a regression. Fixed on the way (severity 2, a probe row): G3 now posts Pull, waits until `work`
  = `main` (up to 15 s), then describes and closes the windows left (`Collect`). With the changed
  row: 493's plug-in twice 0 FAIL (`result_regression_455c_g3fix1.txt`, `_g3fix2.txt`), main's
  plug-in 0 FAIL (`result_regression_main_455c_g3fix.txt`); the old row is the negative control
  (failed with main's plug-in in 1 of 2 runs, with 493's in 3 of 3).

## Final checks (after the last source change - review 3's fixes)

- `build.cmd`: BUILD SUCCEEDED (plug-in `AB993EBDF8C698D3`); saltests **659,461 checks, 0 failed**.
- probe493 `result_after_review3.txt` on that plug-in: 16 rows, **0 FAIL**.
- `probe/review3_stamp.ps1` (`result_review3_stamp.txt`): 5 rows, 0 FAIL; negative control
  (`result_review3_stamp_negative.txt`: HEAD only stamped, the last refStorage value taken) 2 FAIL -
  R3-REFSTORAGE (`full=0`) and R3-SYMCHAIN (`after=1/1`), the other three PASS.
- cost `result_cost.txt`: 5 submodules - run check 2.4 ms, batch check 3.3 ms; 3000 files - 0.25 /
  0.33 ms; include repository - 0.67 / 0.98 ms (its full scan 235 ms); `full=0`, 200/200 equal.
- After review 1 (unchanged paths since): `probe455_a` 18 PASS / 0 FAIL, `probe455_b` 20 PASS / 0
  FAIL, `probe483` 7 PASS / 0 FAIL, `probe458 -Rows` (the 11 rows of the sign-in dialog and question)
  11 / 0 (`result_review1_*.txt`).
- `python tools/check_encoding.py --strict`: TOTAL: 0. clang-format: the changed files clean except
  two comment alignments of `gcops.h` that HEAD already had.

## Review

### Round 1 (independent agent, refute-first)

Findings and what was done:

- **M1 (MUST)**: `GcRun`'s trust check copied the run (`CGcRun checked = runIn`) and never wiped the
  copy's standard input - a sign-in's password (458 V1-1) stayed in freed heap. Fixed: the copy is
  wiped (`GcWipe(checked.Stdin)`) after the run (`gcprocess.cpp`). Proof with the 458 g5 harness
  (`specs/458-git-credential-security-audit/probe/g5`, built into `%TEMP%\tc493_m1`): wb-approve
  `freed-with-secret=0`, `stored=1`; wb-fill 0. Negative control (the wipe commented out, rebuilt,
  source restored afterwards): wb-approve `freed-with-secret=1`.
- **S1 (SHOULD)**: a submodule's `.git` that did not exist at the scan was not stamped, so its later
  creation (a repository with an fsmonitor) went unseen. Fixed: the entry is stamped (new kind 'E':
  exists, folder or file) before the existence check. Probe row **SUB-LATE**.
- **S2 (SHOULD)**: the plug-in's own writes - *Enable LFS for this repository* (`lfs install --local`:
  filter.lfs.* and four hooks) and the GCM sign-in's `credential.helper = manager` - dropped a trusted
  tab to Open Safely. Fixed: `GcTrustAdoptOwnWrite` rescans after the write and keeps the tab trusted
  only when every new finding is exactly what the command writes (`SalGitTrustOwnWrite`,
  `SalGitLfsInstallWrites`; a hook only at its own name); anything else is the usual drop. The LFS step
  runs it from the step's `AfterOk` inside the job, the sign-in on its own thread. saltests +20 checks.
  Probe row **LFS-OWN**. The GCM route is reached only with Git Credential Manager installed - not
  driven (the rule is the same function, tested in saltests).
- **S3 (SHOULD)**: a trusted tab whose `.git\config` holds an include scanned in full before every
  batch (about 200 ms in Debug), unmeasured. Fixed: the top repository's includes are stamped
  (`GcStampIncludes`: `config --includes --show-origin --get-regexp` at local and worktree level; the
  origin files and the targets, also missing ones; HEAD for `onbranch:`; `gitdir:` is fixed for the
  tab); a condition or path the stamp cannot follow (`hasconfig:`, `~`, `%(prefix)`) keeps the full
  scan (`Watch.Full`). Cost (`result_cost.txt`): include repository - full scan 204 ms, run check
  0.85 ms, batch check 1.6 ms, 200/200 equal, `full=0`. Probe row **INC-ONBRANCH** (a filter in an
  `includeIf onbranch:` file comes into force by `git switch` outside).
- **N1 (NOTE)**: a cancelled scan kept the old stamp - the next check could call the half-seen state
  equal. Fixed: the stamp is cleared, the next check rescans.
- **N2 (NOTE)**: three readers used the tab's copied `Untrusted` instead of the live state (the
  *verification skipped* status text, the band's untrusted check, the background fetch). Fixed:
  `CGcTabRepo::UntrustedNow()`.
- **N3, N4 (NOTE)**: recorded under *Limits*.

Checks after the fixes: `build.cmd` BUILD SUCCEEDED; saltests 659,440 checks, 0 failed; clang-format
clean; probe493 `result_after_review1.txt` **16 rows, 0 FAIL**. Negative control with the plug-in
as before the review (built from a worktree of a1f49ec1 into `%TEMP%`, swapped in, restored - hash
verified): `result_negative_review1.txt` **2 FAIL** - SUB-LATE (the marker ran) and LFS-OWN (the tab
dropped); INC-ONBRANCH passes there because that build scans include tabs in full at every batch.
The new stamp path's own negative control (HEAD not stamped for `onbranch:`):
`result_negative_onbranch.txt` **1 FAIL** - INC-ONBRANCH (the marker ran); every other row PASS. Source
restored from the copy and rebuilt.

### Round 2 (independent agent, refute-first) - no MUST

The reviewer re-ran probe493 (16 rows, 0 FAIL, registry identical) and saltests, checked M1, S1, S2
(apart from N-A), N1, N2 and the job's `AfterOk` as correct, the lock order of `GcTrustAdoptOwnWrite`
/ `GcTrustCheck` (`ScanLock` before `Lock` everywhere) as free of inversion. Findings, all fixed:

- **S-A (SHOULD)**: the include targets and HEAD were stamped *after* the configuration was read
  (`GcStampIncludes` ran after `readConfig`): a change in between was taken into the stamp but not
  into the decision. The reviewer's reproduction (a git.exe wrapper under `%TEMP%\rv493` appending a
  filter to the included file at the listing call): scan 1 `findings=1`, stamp equal 200/200, scan 2
  `findings=2` - a trusted tab would run the filter. Fixed: when the configuration has an include it
  is read again after the stamp and the decision rests on that read; an include that came or went in
  between (the listing's include entries differ from the read's) sets `Watch.Full`. Same
  reproduction after the fix (`%TEMP%\rv493me`): scan 1 `findings=2`, scan 2 `findings=2`.
- **S-B (SHOULD)**: in a reftable repository `.git\HEAD` is a fixed stub - an `onbranch:` include
  coming into force by a switch changed no stamped file. Fixed: with `extensions.refStorage` other than
  `files` an `onbranch:` include is not stamped and keeps the full scan (`full=1` measured on a
  `git init --ref-format=reftable` repository with `includeIf.onbranch:other.path`).
- **S-C (SHOULD)**: FR-003 still demanded the full scan of every include tab. Amended in `spec.md`
  (FR-003 and the index assumption), `plan.md`, `data-model.md`, `research.md`, the contract (the own
  write) and the `CGcTrustLive` comment.
- **N-A (NOTE)**: `"*"` accepted any content at the four LFS hook names: a hook swapped in the
  ~100 ms between `git lfs install` and the adoption scan would have been adopted. Fixed: the written
  value is `lfs-hook` - the hook's text is read (`GcReadHookText`: only when the file has exactly the
  scan's size and time, opened without write sharing, at most 4 KiB) and must be git-lfs's own three
  lines (`SalGitIsLfsHookText`: the shebang, the "git-lfs not found" guard whose message cannot run
  anything, `git lfs <name> "$@"`; checked against git-lfs 3.7.1's files; the echo form of 2.x / 3.0 added in round 3). saltests
  +18 checks (texts with a fourth line, another command, `$(...)`, a backtick, a closed quote, a
  backslash, a 5000-byte file, no text, a hook git-lfs does not write).
- **N-B (NOTE)**: `config --worktree` exits 128 without `extensions.worktreeConfig`, so every include
  repository with a linked worktree fell back to the full scan. Fixed: that level is listed only with
  the extension (`full=0` measured for the main and the linked worktree).
- **N-C (NOTE)**: the SHA-256 algorithm handle was opened once and never closed. Fixed: the
  `BCRYPT_SHA256_ALG_HANDLE` pseudo-handle (nothing to open or close).

### Round 3 (independent agent, refute-first) - one MUST

The reviewer re-ran saltests (659,458 / 0) and probe493 on the then current plug-in (16 rows, 0 FAIL -
the committed `result_after_review2.txt` had been recorded on the build before the last header
format; N2), confirmed S-A (the wrapper reproduction gives `findings=2` in the first scan),
`SalGitIsLfsHookText` (no passing text runs anything but `git lfs <name>`), `GcReadHookText` and the
LFS-OWN row (the real git-lfs 3.7.1 hooks pass the rule, mutated ones do not).

- **M1 (MUST)**: the reftable guard took `extensions.refStorage` from the listing with includes, last
  value winning - Git takes it from the repository's own file only. An include saying `refStorage =
  files` made a reftable repository stamp its `.git\HEAD` stub, so `git switch` to the `onbranch:`
  branch changed nothing stamped; on main a tab opened safely was scanned in full at every batch
  start - a regression of Open Safely. Fixed: any value but `files` anywhere, or a `reftable` folder in
  the common or the Git folder, counts as reftable (`full=1`). Row R3-REFSTORAGE.
- **S1 (SHOULD)**: `onbranch:` resolves HEAD through every symbolic ref; only HEAD was stamped, so
  pointing `refs/heads/main2` (HEAD's target) at another branch went unseen. Fixed: the chain is
  stamped (`GcStampHeadChain`, at most 8 links, a name outside `refs/` or with `..` -> full scan) with
  a new kind 'R' - a symbolic ref's target, an object id as just "o", so a commit does not rescan
  (R3-COMMIT `after=1/1`). Row R3-SYMCHAIN.
- **N1 (NOTE)**: the "git-lfs 2.x" test was not what 2.x writes (`echo >&2 "..."`, also 3.0). Fixed:
  the echo form is accepted under the same message rules; tests +3; the claim corrected.
- **N2 (NOTE)**: evidence on an older binary - the round-3 results above are on the committed one.
- **N3 (NOTE)**: the trusted-tab side of M1 / S1 is no regression (main never rechecked trusted tabs).

The Debug export `GcTest493Stamp` takes an optional command run after the scan and reports whether
the stamp still equals (`after=<quick>/<batch>`); `cost493.cpp` passes it.

### Round 4 (independent agent, refute-first) - one MUST: the run stops

The reviewer confirmed the round-3 fixes (saltests 659,461 / 0; `review3_stamp.ps1` 5 / 0; the echo
form of `SalGitIsLfsHookText` safe) and found two more ways for configuration to come into force in a
tab **opened safely** with an include while every stamped item stays equal - where main rescanned
such a tab in full at every batch start (455 D-F1). Scripts and fixtures: `%TEMP%\rv493_4`
(`rv4.ps1`, `rv4b.ps1`, `rv4c.ps1`), not kept in the repository.

- **M1 (MUST)**: an include target (or `.git\config`, `config.worktree`) that is a **symbolic link**:
  `GcStampFile` (`GetFileAttributesExW`) stamps the link itself (size 0, the link's times) and the
  digest reads one byte; Git follows the link. `include.path = ../../inc.cfg`, `inc.cfg` a link to
  `real.cfg`, `real.cfg` rewritten with a filter after the scan: `full=0 after=1/1`, the filter in
  force (a plain file: `after=0/0`). Reached with `core.symlinks=true` and Developer Mode or admin,
  a tracked `.gitconfig` link arriving by a pull.
- **S1 (SHOULD)**: the repository the tab's commands reach can be redirected without a stamped item
  changing: a work tree's gitfile `.git` rewritten to `gitdir: <Y>`, or a linked worktree's
  `commondir` pointed at Y (Y with a filter): `after=1/1`, the filter in force. Needs a non-Git
  writer into `.git`.
- **N1 (NOTE)**: a ref file that is a symbolic link (`mklink HEAD refs\heads\safe`): `GcStampRef`
  follows the link and stamps the content; Git reads the link as a symbolic ref - re-pointing it at
  `evil` gives `after=1/1`. Git for Windows never writes such refs.
- **N2 (NOTE)**: a symbolic ref of more than 1024 bytes is cut by `GcStampRef` and the chain follows a
  wrong path.

**Stop (stop-rules row 3, SKILL.md step 7):** the review rejected the fix with MUST findings three
times (rounds 1, 3 and 4). Every MUST of rounds 3 and 4 comes from one design choice made for round
1's S3 (the cost of a full scan per batch for a trusted tab with an include): tabs with an include no
longer get main's full scan at every batch start but rely on the include stamp, and each round found a
way around the stamp.

**What the next run should do** (the code on this branch otherwise reviewed clean):

1. Give a tab **opened safely** whose findings hold an include main's full scan at every batch start
   again (`GcTrustRecheck`: `full = State.Rescan && (Watch.Full || State.Untrusted)`): nothing then
   regresses against main for Open Safely tabs, whatever the stamp misses.
2. For a **trusted** tab with an include (main never rechecked it at all), either keep the include
   stamp with round 4's fixes - a reparse point among the stamped config / include files or refs sets
   `Watch.Full`; `TopLevel\.git` (`Entry`) and `GitDir\commondir` (`File`) stamped; a symbolic ref
   over 1024 bytes ends the chain as not followable - or use the full scan there too (about 200 ms in
   Debug per batch for such tabs; FR-003 as first written).
3. Re-run `review3_stamp.ps1`, the reviewer's `rv4*.ps1` cases as new rows, probe493, and a fresh
   review.

## Accepted analyze findings

- I1 (LOW): FR-007 "the band appears" vs. the edge case "a dismissed band stays dismissed" - the
  edge case narrows FR-007; a trusted tab that drops never had the band dismissed.
- U1 (LOW): T008's "restore path" - located (`CGcFrame::OpenPath` worker, `gcframe.cpp`).

## Limits

- The index is not stamped: a submodule added later (a **new gitlink** with an initialized Git folder
  in the work tree) is scanned at the next scan another change triggers or at the next opening. A
  gitlink known at the scan whose `.git` appears later is seen (review 1, S1).
- A submodule's or a module Git folder's configuration with an `include` still makes every batch
  start of the tab a full scan (only the top repository's includes are stamped, review 1 S3).
- Stamp cost on a network share is not measured (review 1, N3): a check is a few `GetFileAttributesEx`
  calls per watched item (24 for 5 submodules) plus, at a batch start, reading the config files.
- A trust drop in the middle of a job turns off the LFS filters for the job's later steps (review 1,
  N4): by design - the drop's point is that the repository's programs stop running.
- A change made within 250 ms after a check and followed by a run inside that window is seen by the
  next check (the next batch start at the latest).
- Hooks are stamped by size and times (as the finding itself; strength of the value: item
  `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is`).
- A configuration file above 1 MiB is stamped by size and times only.

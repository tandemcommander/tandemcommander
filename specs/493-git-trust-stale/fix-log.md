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
  455 b-f: see below.

## Accepted analyze findings

- I1 (LOW): FR-007 "the band appears" vs. the edge case "a dismissed band stays dismissed" - the
  edge case narrows FR-007; a trusted tab that drops never had the band dismissed.
- U1 (LOW): T008's "restore path" - located (`CGcFrame::OpenPath` worker, `gcframe.cpp`).

## Limits

- The index is not stamped: a submodule added later (a new gitlink with an initialized Git folder in
  the work tree) is scanned at the next scan another change triggers, at a batch start of a tab with
  an include, or at the next opening.
- A change made within 250 ms after a check and followed by a run inside that window is seen by the
  next check (the next batch start at the latest).
- Hooks are stamped by size and times (as the finding itself; strength of the value: item
  `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is`).
- A configuration file above 1 MiB is stamped by size and times only.

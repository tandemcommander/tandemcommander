# Research - 493 git trust stale

## R1 Where to check

- **Decision**: at the top of `GcRun` (`gcprocess.cpp`) for every run carrying the tab's shared state
  (`CGcRun::Trust`, set by `CGcRepoCtx::Make`), plus the existing batch-start calls of
  `GcTrustRecheck` (refresh, job step, diff load, Undo) which now check every tab.
- **Rationale**: every Git process of a tab is started through `GcRun` (`GcRunRaw` is called directly
  only inside `gcprocess.cpp` for sub-queries copied from the already-checked run). The item asks
  for "before the next command of any tab"; a site-by-site list (history, details, blame, view at
  commit, background fetch, sign-in reads) would miss one sooner or later.
- **Alternatives**: in `Make()` - it also runs on the window thread to build runs and is `const`
  with no knowledge of cancel; only at batch starts - leaves history / details / file reads and the
  background fetch unchecked.

## R2 What the stamp covers

- **Decision**: the scan records, immediately before it reads each item: each configuration file it
  reads (`<common>\config`, `<gitdir>\config.worktree`, `.git\modules\...\config`) - existence, size,
  write and creation time and, up to 1 MiB, its SHA-256 ('F'); each hooks folder it lists - its
  entries except `*.sample` (Git never runs a sample; one renamed to a hook is a new name) with size
  and times ('D'); each folder of the `.git\modules` walk that can hold a module's Git folder - only the
  names of its folders ('N'; the inside of a module's Git folder - objects, refs, index - changes with
  every Git run in the submodule and holds no module). Stamping before the read makes a change during
  the scan visible at the next check.
- **Two depths** (measured, R6): before every run only sizes, times and folder entries ("quick"),
  skipped when the tab's last check began less than 250 ms ago (the runs of one batch); before every
  batch (refresh, job step, diff load, Undo) also the files' SHA-256 (an edit that kept the size and
  put the old time back).
- **Not covered**: the index (the gitlinks): `git status` rewrites it at refreshes, a stamp of it
  would rescan at nearly every refresh; include targets: a tab with an include is scanned in full
  at every batch start (455 D-F1), now also when trusted. (Superseded by reviews 1 and 2: the top
  repository's include targets and, for `onbranch:`, HEAD are stamped; only includes the stamp
  cannot follow keep the full scan - spec FR-003 as amended.)
- **Alternatives**: `git config --list` output hashed per run - two extra Git processes per run (and
  per submodule); whole folder listings of `.git\modules` (first version: 114 items in a repository
  with 5 submodules, never equal - every run rescanned, 14.5 ms per check).

## R3 State transition (pure rule)

- **Decision** `SalGitTrustRescanned(state, findings)`: trusted and (findings empty or their value =
  the trusted value) → unchanged, trusted; trusted otherwise → untrusted, findings shown = the new
  ones, switched off = their keys; untrusted → switched off ∪= the new keys, findings shown = the new
  ones. `Rescan` = the findings hold an include. Returns whether anything the window shows changed.
- `SalGitTrustAccept(state, shownValue)`: the trusted value becomes the shown one; the tab becomes
  trusted (switched-off keys cleared) only when the current findings' value equals it.

## R4 Concurrency and cancel

- One `std::mutex` per state serialises check + scan: concurrent runs of a tab wait for one scan and
  then see the new stamp. The scan's own runs carry no state (no recursion).
- A scan whose runs were cancelled (`CGcCancel::Requested` of the run) commits nothing; the run is
  made untrusted for itself and `GcRunRaw` reports the cancel.

## R5 Window update

- A state change increments `Serial` and posts `WM_GC_TRUSTCHANGED` (tab id) to the tab's window;
  the handler and every refresh completion copy the state into `CGcTabRepo` (`Untrusted`,
  `Findings`, `Neutralize`) and update the band. Window-thread decisions keep reading the tab's
  fields.

## R6 Measured cost (SC-004)

`probe/cost493.ps1` (Debug build, the Debug-only export `GcTest493Stamp`, `probe/result_cost.txt`):
a repository with 5 submodules - 24 items, a run's check 2.0 ms, a batch check 2.5 ms, the full scan
870 ms; a repository of 3000 files - 4 items, 0.25 / 0.33 ms, scan 125 ms. A refresh is 12 Git runs
(`git status` 160 / 71 ms, a small run 29 ms: about 480 / 390 ms): with the 250 ms skip it pays one
batch check plus about one run check per 250 ms of the refresh - about 6.5 ms of 480 ms (1.4 %) with
5 submodules, about 1 ms of 390 ms (0.3 %) without (Debug; Release is faster). The full scan runs
only on a change - and, as since 455, at every batch start of a tab with an include.

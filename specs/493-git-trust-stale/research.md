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
  write and creation time and, up to 1 MiB, its SHA-256; each hooks folder it lists and each
  `.git\modules` folder it walks - its entries (name, attributes, size, write and creation time).
  Stamping before the read makes a change during the scan visible at the next check.
- **Not covered**: the index (the gitlinks): `git status` rewrites it at refreshes, a stamp of it
  would rescan at nearly every refresh; include targets: a tab with an include is scanned in full
  at every batch start (455 D-F1), now also when trusted.
- **Alternatives**: `git config --list` output hashed per run - two extra Git processes per run (and
  per submodule); metadata only - `touch -r` with the same size keeps it.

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

To be measured during implementation (fix-log): a refresh of a repository with submodules, command
log timing before/after.

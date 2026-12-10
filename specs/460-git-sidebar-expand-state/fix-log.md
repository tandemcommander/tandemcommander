# Fix log — 460 Git Client sidebar remembers its folds per repository

Session with the maintainer, 2026-12-10 (`/speckit-specify` + implementation in one session).

## Measured before the change (the maintainer's assumption)

Read in the code at `main` bffe8ceb:

- `gcframe.h` `CGcTabRepo::SidebarCollapsed = {"S:tags", "S:stashes"}` - a set of collapsed group
  keys **in the memory of the tab only**; created with every tab, never stored. So: WORKSPACE,
  BRANCHES and REMOTES expanded, TAGS and STASHES collapsed; every branch folder and remote
  expanded. **Assumption confirmed** ("Branches and Remote Branches expanded"; also WORKSPACE).
- Nothing about the sidebar in `gcconfig.cpp` (`CGcRepoSettings`, `Recent\<n>`): closing the tab,
  the window or the program forgot the folds; switching tabs kept them (per tab).
- `gcviews.cpp` `Rebuild`: an empty section is always shown collapsed; while the branch filter
  holds text every group shows expanded. `ListClick` / `ListKey` toggled the hidden state even
  there - a click on an empty STASHES header or on a header while filtering flipped a fold the
  user could not see (found on the way, severity 3: with persistence it would become lasting;
  fixed here, FR-007).

## Decisions

- Maintainer: remember per repository; defaults only BRANCHES expanded among the ref sections;
  WORKSPACE stays expanded (question in the session).
- Informed defaults (spec *Clarifications*): every foldable group remembered (sections, branch
  folders, remotes); a folder / remote without a state expanded; stored with the recent entry
  (follows *Save history*, *Clear History*, *Remove from List*); written at the change.

## Design

- Pure rules `src/common/salgitsidebar.h` (header-only, saltests `git460_tests.inc`): defaults,
  key validity, encode `1\n<key>\n...` (sections first, at most 256 keys of at most 1024 bytes),
  decode (anything else = no state = defaults), prune (folders / remotes the repository no longer
  has), `SalGitSidebarCanToggle` (not while filtering, not on an empty section).
- `CGcRepoSettings::Sidebar` (registry `Recent\<n>\Sidebar`, UTF-8 `REG_BINARY`, written only when
  not empty); `GcRepoSetSidebar` updates the entry without reordering it.
- `GcAddRepoTab` (the one place a tab is made) decodes it into `SidebarCollapsed`.
- `GcToggleCollapsed` prunes (only after a successful refs read), encodes, stores at once.
- Probe seam: `TcGit.SideFold` (sections shown collapsed + count of collapsed folders / remotes),
  `TcGit.SideSection` (focused section), removed at `WM_DESTROY`.
- `PRIVACY.md` *Git Client* and the storage contract (`specs/449-*/contracts/gitclient-storage.md`)
  name the stored state (branch-folder and remote names are now stored).

## Verification

- Build Debug x64: OK. `tools/check_encoding.py`: TOTAL 0. clang-format: only pre-existing
  findings in touched files (`gcviews.cpp:187`, `gcframe.cpp:1865`).
- saltests 657,542 -> 657,571, 0 failed. **Negative control:** old defaults
  `{stashes, tags}` + a `CanToggle` that always says yes -> 5 FAIL (lines 14, 15, 89-91).
- Probe `probe/probe460.ps1` on the hidden desktop (`probe/result_after.txt`): DEFAULTS, TOGGLE,
  REOPEN-TAB, OTHER-REPO, FILTER-NOFLIP, STORED, RESTART, PRUNE, LEAKS, EXIT, BUGREPORTS PASS;
  CLICK-EMPTY NOT DRIVEN (no mouse on the hidden desktop - manual-checks item); registry restored
  identical (SHA-256). Screenshots `probe/shots/` (defaults, toggled, restart).
- Regression on the same build: probe459 17 PASS / 0 FAIL / 2 NOT DRIVEN (`probe/regress459.txt`),
  probe452 36 PASS / 0 FAIL / 4 NOT DRIVEN incl. ESC-RESULT (`probe/regress452.txt`); registry restored identical.

## Review (refute-first, 1 round)

- MUST-1 fixed: `GcRepoTouch` replaced the whole entry with the caller's copy - a second window of
  the same repository (splitter drag, window close) or the trust box's copy moved an older
  `Sidebar` back. Now `GcRepoTouch` keeps the stored `Sidebar` of an existing entry; it changes
  only through `GcRepoSetSidebar` (the caller's value counts only for a new entry).
- MUST-2 fixed: `PRIVACY.md` and the storage contract updated in this change.
- SHOULD-1 fixed: a failed `for-each-ref` left `Refs` empty with `Loaded` true - the next toggle
  would prune every folder and remote. `CGcTabRepo::RefsOk` (from the refresh's `RefsErr`) gates
  the prune.
- SHOULD-2 fixed: `TcGit.SideFold` reset to 0 when the sidebar has no repository (New Tab page).
- NITs left: the 256-key cap drops the last folders in name order silently (theoretical with the
  prune); Left on an expanded folder while filtering does nothing (no regression); an open tab
  writes its entry back after *Clear History* at window close (pre-existing for every
  per-repository setting, not caused by 460).

## Limits

- The state reaches the next run when the program saves its configuration (at the exit), like
  every other per-repository setting; *Save history* off keeps it for the run only.
- A repository that falls out of the recent list (size 1-20) loses its folds.

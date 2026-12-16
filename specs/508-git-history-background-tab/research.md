# Research - 508 Git Client: a tab read in the background shows its History

## R1 Where the history load is lost

- Decision: the completion of `CGcFrame::Refresh` (`gcframe.cpp`, the UI-thread lambda) returns at
  `if (repo != Repo()) return;` before `if (history || refsChanged) LoadHistory(repo);`. Measured on
  the build of `4a6fbb65` (probe508 SWITCH-DURING-LOAD and RESTORE-START: 0 of 5 rows).
- The other early returns: `TabById(id) == nullptr` (the tab closed - nothing to load) and
  `repo->Generation != gen` (cannot happen while `Refreshing` keeps a second read from starting; the
  queued read `RefreshAgain` carries its own history wish) - unchanged.
- `UpdateStatusBar`, `Sidebar.Rebuild`, `RebuildStatusLists` and the toolbar skipped for a background
  tab are all rebuilt by `ActivateTab`; the history is the only skipped part that nothing rebuilds.

## R2 Load on activation, or at once in the background

- Decision: on activation (`HistoryWanted` kept by the completion).
- Rationale: `LoadHistory` is not view-neutral for an inactive tab (it sets
  `History.ShowWorktreeRow` and takes the filter of the shown view, `History.AuthorFilter`); loading
  at once would run `git log` for every restored tab at the start (the item asks to measure that
  first). The activation load is what F5 did by hand.
- Alternatives: load in the background (rejected above); "`Loaded && Commits.empty()`" as the test
  (rejected: an unborn repository or an empty filtered list is a legitimate empty History and
  would be read on every activation; the wish says exactly whether a load was skipped).

## R3 The filter fields (finding of the measurement)

- `ActivateTab` clears `History.AuthorFilter` / `MessageFilter` but not the two edit fields
  (measured: the field keeps `nobody-508` on the other tab, which lists unfiltered commits; back on
  the filtered tab, the list is still the filtered one).
- Decision: a switch clears the fields as well (the intent of the existing clearing), and a tab whose
  list was loaded with a filter (`GraphMode == sggmFiltered`) is loaded again. Clearing the fields
  posts `EN_CHANGE` -> the 500 ms timer -> `ApplyHistoryFilters` finds field and filter equal ("")
  and does nothing - no second load.
- Alternative: keep the filters across tabs (window-wide) - rejected: reverses the existing
  explicit clearing; per-tab filters would be a new feature.

## R4 The header

- Decision: `ActivateTab` sets `Changed.Header` item 1 to "" with the list it already clears
  (measured: HEADER-CLEARED, the second visit of a loaded tab without commits kept "2 files").

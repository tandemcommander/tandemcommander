# Data model - 455

Only what changes; the entities of 449 / 451 stay as they are.

## Trust finding (`CSalGitTrustFinding`, `salgitrules.h`)

| Field | Before | After |
|---|---|---|
| Key | config key or `hook:<name>` | also `submodule:<path>:<key>` for a submodule's key, and the scan markers `scan:reparse`, `scan:incomplete`, `scan:unresolved` (values: the path) |
| Value | config value; empty for a hook | a hook: `<size>:<last-write time hex>` |

The trust answer (`CGcRepoSettings::Trust`) stays the FNV-1a hash of the findings
(`SalGitTrustHash`): a repository whose finding set changed asks again.

Neutralizing values (`SalGitNeutralizeArgs`): `protocol.<x>.allow` / `protocol.allow` →
`=never`; other keys `=` (empty); hooks, `core.hooksPath`, includes and scan markers produce no
value (hooks are off by `core.hooksPath=NUL`). A submodule finding is neutralized by its key
(the `-c` value reaches the submodule through `GIT_CONFIG_PARAMETERS`).

## Job (`CGcJob`, `gcops.h`)

- `TabId` (new, 0 = the active tab): the tab the job runs in.
- Step flag `Cancellable` (new): a write-class step the user may cancel (the merge tool).

## Journal entry (`CSalGitJournalEntry`)

Unchanged fields. Undo gate (pure `SalGitUndoIndexGate`): an operation that touches the index
(`stage`, `unstage`, `stoptracking`, `discard`, `remove`, `reset`) is undoable only when both
`IndexBefore` and `IndexAfter` are recorded.

## Repository state (`CGcRepoState`)

- `CherryPick` / `Revert` also true when `sequencer/todo` holds a `pick` / `revert` queue
  (`SequencerQueue` new: the queue exists).

## Tab (`CGcTabRepo`)

- `Paths.PanelTop` (new, in `CGcRepoPaths`; planned as `OpenedFrom`): the top level in the
  spelling of the folder the repository was discovered from (a SUBST drive, a mapped share) -
  the opened folder minus Git's `rev-parse --show-prefix` (`SalGitPanelTop`); empty when it equals
  Git's spelling. Used for panel refreshes and *Show in Panel* (H1). Not stored.
- `GraphMode` (new): the graph mode of the loaded history (full, first-parent, filtered; O2);
  `HistoryCancel` (new): cancels a history read that a newer one or the tab's close replaces
  (P9); `BgCancel` (new): cancels the background fetch only when the tab closes (P6).

## Recent list (`gcconfig.cpp`)

One entry per path (`SalPathEqualOrdinalCI`); loading keeps the first (most recent) entry of a
path. Stored format unchanged.

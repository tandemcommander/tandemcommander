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

- `OpenedFrom` (new): the folder spelling the tab was opened from (panel, recent entry, dialog);
  used for panel refreshes and *Show in Panel* (H1). Not stored.

## Recent list (`gcconfig.cpp`)

One entry per path (`SalPathEqualOrdinalCI`); loading keeps the first (most recent) entry of a
path. Stored format unchanged.

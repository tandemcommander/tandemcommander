# Data model — 449 Git Client

Entities of `spec.md` *Key Entities* as the plug-in holds them. Strings are UTF-8 / WTF-8
(`std::string`) unless marked wide; object ids are 20-byte binary (`CGcOid`, SHA-1; SHA-256
repositories use 32 bytes — `CGcOid` holds up to 32 with a length).

## Git installation (`CGcGitInfo`)

| Field | Notes |
|---|---|
| `GitPath` (wide) | absolute path of `git.exe` (D4) |
| `Version` (major, minor, patch, text) | refuse < 2.41, warn < 2.45.1 |
| `LfsVersion` (text, empty = none) | |
| `AskPass` (wide) | Git for Windows' `git-askpass.exe` or empty |
| `CredentialHelper` (text) | `git config --get credential.helper` (display only) |
| `State` | `ok`, `missing`, `offPath(<install path>)`, `tooOld(<ver>)` |

## Repository (`CGcRepo`, one per tab; UI thread)

| Field | Notes |
|---|---|
| `TopLevel` (wide + UTF-8), `GitDir`, `CommonDir` | from discovery |
| `Identity` | volume serial + file id of `TopLevel` (tab identity, FR-011) |
| `Kind` | main, linked worktree, submodule (with `SuperProject`), bare |
| `Flags` | shallow, sparse, partial, unborn, detached, untrusted, ownershipOnce, lfsUsed, lfsMissing, readOnly (LFS missing) |
| `OpState` | none, merge, rebase(interactive/apply), cherry-pick, revert, bisect (+ step, conflicts) |
| `Refs` (`CGcRefs`) | local branches (name, oid, upstream, ahead, behind, isHead), remote branches (remote, name, oid), tags (name, oid, peeled oid, annotated), stashes (index, oid, message), HEAD (oid, branch or detached) |
| `Status` (`CGcStatus`) | entries (below), branch header (oid, head, upstream, ab), counts |
| `History` (`CGcHistory`) | commits + graph rows, loading state, cap, filter |
| `Generation` | incremented on every refresh; stale results are dropped |
| `WriteBusy` | the write queue's running operation or none |
| `Settings` | per-repository options (storage contract) |

## Working-tree change (`CGcStatusEntry`)

`Path`, `OrigPath` (rename/copy), `IndexState` and `WorktreeState` (`.` M T A D R C U), kind
(ordinary, renamed, copied, unmerged with the conflict kind `DD AU UD UA DU AA UU`, untracked,
ignored), `Submodule` (`N...` or `S<c><m><u>`), `ModeHead/Index/Worktree`, `IsLfs`
(from `.gitattributes` check — `git check-attr filter -z --stdin` for the listed paths, batched,
only when the repository uses LFS), `Size` (from the file system, only for the large-file rule
on staging). Derived: appears in *Staged* when `IndexState != '.'`, in *Unstaged* when
`WorktreeState != '.'` or untracked.

## Commit and graph row (`CGcCommit`, `CSalGitGraphRow`)

`CGcCommit`: `Oid`, `Parents[]`, `AuthorName`, `AuthorEmail`, `AuthorTime`, `CommitterName`,
`CommitterEmail`, `CommitTime`, `Refs` (decoration text → parsed badges), `Subject` (arena
offsets). Body loaded on selection.

`CSalGitGraphRow` (pure): `Lane` of the commit, `ColorIndex`, `Segments[]`
(`fromLane, toLane, color, kind: pass | start | end | merge-in | fork-out | continues | boundary`),
`LaneCount` (row width). Invariants (tested): every segment ending at row *r* bottom starts at
row *r+1* top on the same lane; a lane keeps one colour from start to end; adjacent lanes at a
row never share a colour when the palette allows; no lane is open after the last row of a
complete history; a parent not loaded gives `continues`.

## Diff (`CSalGitDiff`, pure)

`OldPath`, `NewPath`, `Kind` (modified, added, deleted, renamed (+ similarity), copied, mode
change, binary (+ old/new sizes), LFS pointer (oid, size old/new)), `Hunks[]`: `OldStart`,
`OldCount`, `NewStart`, `NewCount`, `Header` (text after `@@`), `Lines[]`: `Op` (`' '`, `+`, `-`),
`Bytes` (exact, without the trailing `\n`, `\r` kept), `NoNewlineAtEnd`, `OldNo`, `NewNo`.
Selection (`CSalGitLineSel`): set of (hunk, line) indexes; the partial patch builder (D9)
turns a diff + selection + mode (stage / unstage / discard) into patch bytes.

## Operation and journal entry

`CGcOperation`: `Kind`, `SafetyClass` (0 read-only, 1 recoverable by Git's reflog, 2
recoverable by the plug-in's record, 3 not recoverable by Git, 4 remote-changing — FR-094),
`Preview` (the ids / files shown), `Commands[]`, `Progress`, `Output`, `Result`.

Journal line (`journal.log`, UTF-8, tab-separated, one per operation, newest last):

```text
<ISO time>\t<op>\t<class>\t<result>\tref=<name>:<old>:<new>[;…]\tindex=<before tree>:<after tree>\tsnapshot=<ref>\tfiles=<n>\t<summary>
```

## Command log entry (memory only)

`Time`, `CommandLine` (redacted), `ExitCode`, `DurationMs`, `Stdout` (truncated to 256 KiB),
`Stderr` (truncated to 1 MiB) — per window, cleared on close (Q088).

## Recent repository entry and settings

As `contracts/gitclient-storage.md`.

## State transitions

- Tab: `discovering → (needsTrust | needsOwnership | refused) → loading → ready ⇄ refreshing`;
  `ready → readOnly` when LFS is missing; any state → `closed`.
- Write queue: `idle → confirming → running → (succeeded | failed) → idle`; while `running` the
  window is not "closes unattended".
- History load: `idle → streaming → (capped | complete | cancelled)`; `capped → streaming` on
  demand.

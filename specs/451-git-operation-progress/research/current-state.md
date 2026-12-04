# 451 — Current state of operation feedback in the Git Client (code reading, 2026-12-04)

Read at `main` 03d23a96 (feature 449 shipped, 450 on top). Everything below is from the source;
nothing was measured on a running build yet — the plan's first step measures it (CLAUDE.md
*Measure first*).

## What the user sees today

- One **progress strip** at the bottom of the Git window, above the status bar
  (`CGcFrame::Progress`, `gcframe.cpp:1773`; `CGcBand ProgressBar`, `gcframe.h:327`). Text:
  `IDS_ST_RUNNING` = `"%s..."` with the operation name, then git's phase name and `NN %` when
  git printed one — e.g. `Pull...  Receiving objects  45 %`. A *Cancel* button at the right.
  No bar, no elapsed time, no step, no counts or speed, no output.
- `BeginOp` (`gcframe.cpp:1906`) shows the strip at once with only `Pull...`; it changes only
  when a parsable progress line arrives.
- On failure the same strip becomes a red error panel (`ShowError`, `gcframe.cpp:1830`):
  headline in words (`SalGitFailureHeadline`), *Details* (full output), *Copy*, close.
- On cancel: an information box `IDS_P_CANCELLED` (`gcops.cpp:547`).
- The status bar shows `Pull...` too (`UpdateStatusBar`, `gcframe.cpp:1611`); the tab shows a
  busy mark (`gcframe.cpp:1114`).

Decision of 449 behind this: Q024 / FR-039 — "a non-modal progress strip (last line, *Show
output*, *Cancel* where allowed)", chosen against SourceTree's modal *Process* dialog for every
operation (research 01 F14/F15).

## Why "nothing happens" is a fair description

1. **Silent phases.** Progress exists only while git prints counters. Connecting, name lookup,
   TLS, authentication (also a credential window waiting for the user), the server's
   "Enumerating / Counting objects" before the first counter, hooks (pre-push, LFS pre-push
   upload start), the merge part of a pull, and the stash steps print nothing — the strip
   then shows a static `Pull...` for as long as it takes.
2. **Detail thrown away.** `SalGitParseProgress` (`src/common/salgitparse.h:967`) returns
   `Phase`, `Percent` and `Detail` (`"(450/1000), 1.20 MiB | 2.00 MiB/s"`); the callers in
   `GcRunJob` (`gcops.cpp:477`), `RunOpSeq` (`gcframe.cpp:2023`) and clone
   (`gcdialogs.cpp:470`) pass on only Phase and Percent.
3. **Percent of what.** Each git phase restarts at 0 %. A pull goes through several phases and
   up to three steps (stash push → pull → stash pop, `GcRunPull`, `gccommands.cpp:711`); the
   strip never says which step or that more follow, so 100 % is not "almost done".
4. **Only network-class runs report progress.** `OnProgress` is wired only for `gccNetwork`
   (`gcops.cpp:474`). Write-class operations — commit (`gccommands.cpp:354`, hooks included),
   checkout, merge, rebase, cherry-pick, revert, reset, stash, `lfs checkout`
   (`gccommands.cpp:2754`) — never pass `--progress` and show only `Commit...`.
5. **Easy to miss.** One line of normal text at the bottom edge of a large window; nothing
   moves while a phase is silent.
6. **Background tabs.** Progress of a tab that is not active is dropped
   (`r == f->Repo()` check, `gcops.cpp:487`); switching to it shows the strip only from the
   next progress line.

## Cancel today

- `CGcCancel` (`gcprocess.h`) + job object: cancelling ends git and its children
  (`gcprocess.cpp:394-458`). Allowed for `gccRead` and `gccNetwork`; **never** for `gccWrite`
  (`run.Cancel = j.Class == gccWrite ? nullptr : ...`, `gcops.cpp:471`, `gcframe.cpp:2022`) —
  449 Q011 / research 05 WF-Q45 A: a killed local write can leave `index.lock` or a half-done
  state.
- **Defect (severity ≤ 5, fixed inside 451):** `BeginOp` always creates `OpCancel`
  (`gcframe.cpp:1917`), so the strip shows *Cancel* for write operations too
  (`gcframe.cpp:1789`) and Esc "cancels" them (`gccommands.cpp:1228`) — the request is silently
  ignored, git runs on.
- **Defect (severity ≤ 5):** `RunOp` with stdin (`gcframe.cpp:2062`) never sets `run.Cancel`,
  so even a network/read command run that way cannot be cancelled although *Cancel* is shown.
- A multi-step network job (pull with stash) is cancellable in its network step only; a cancel
  between steps stops the job, and the pop step that would bring the stashed changes back does
  not run — the existing `StashKept` message (`IDS_E_STASHKEPT`) says so.
- FR-039's *Show output* in the strip was never built.

## Paths that start an operation (all must get the new feedback)

| Path | Where | Class(es) | Progress wired |
|---|---|---|---|
| `GcRunJob` (most operations, journaled) | `gcops.cpp:394` | write / network | network only |
| `GcSimpleJob` → `GcRunJob` | `gccommands.cpp:609` | both | network only |
| `CGcFrame::RunOpSeq` / `RunOp` | `gcframe.cpp:2005`, `2061` | any | yes / **no** (stdin) |
| Undo | `gcops.cpp:973` | write | no |
| Clone (no tab yet, `CloneCancel`) | `gcdialogs.cpp:455` | network | yes |
| Refresh / history load (reads) | `gcframe.cpp:493`, `gccommands.cpp:1093` | read | — (uses the strip with `IDS_OP_REFRESH`) |
| Background fetch (quiet, no UI) | `gcframe.cpp:1929` | network | — (must stay quiet) |

## Related facts that constrain the design

- One write/network operation per repository at a time (`BeginOp` refuses with `IDS_E_BUSY`).
- Several repository tabs may each run one operation at once.
- Credential prompts are windows of git's helpers (Git Credential Manager, ssh-askpass); the
  plug-in does not own them (backlog item *own themed dialog for passwords* was rejected).
- Follow-up questions after a job (pull diverged: Merge / Rebase / Cancel; push rejected:
  Pull / Force push) are `CGcForm` dialogs shown from the job's `After`.
- Closing the window / Tandem Commander during a write asks *Wait for it / Cancel closing*
  (Q011); an installer's unattended close is refused while a write runs (FR-016).
- Reads that print nothing for 30 s raise a banner "Git does not answer" (`GcStalledReads`,
  timer 3 in `gcframe.cpp:2275`).
- The command log keeps every command with output (memory only, redacted — FR-040, Q088).
- Dialogs are `CGcForm` (`gcform.h`: 8 DIP grid, buttons bottom right, default first, themed
  by the core); palette and icons in `gcui.*`, `gcicons.h`, Fluent 2 icons with dark variants.

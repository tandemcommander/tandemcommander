# Contract — operation steps, cancelling and Git's progress (451)

Binding for `gcops.cpp`, `gccommands.cpp`, `gcframe.cpp`, `gcdialogs.cpp`, `gcprocess.cpp` and
`src/common/salgitprogress.h`.

## 1. Every operation is a run of steps

| Path | Steps |
|---|---|
| `GcRunJob(job)` | `job.Steps`, each with its own class (below) |
| `GcSimpleJob(opId, args, cls)` | one step of class `cls` |
| (`CGcFrame::RunOp` / `RunOpSeq` of 449 had no callers left: removed, every operation is a job) | |
| Undo (`GcUndoLast`) | its own steps, class `gccWrite` |
| Clone (`GcCloneDialog`) | one step `gccNetwork`, title *Copy the repository from %s* |

A step's class decides two things:
- the process class (`CGcRun::Class`: environment, read watchdog);
- whether it can be cancelled: `run.Cancel = step.Class == gccWrite ? nullptr : cancel`.

## 2. Step classes and titles

| Step | Class | Title (`IDS_PW_ST_*`) | Restores |
|---|---|---|---|
| `stash push` of an operation (`GcStashPushStep`) | write | Stash local changes | – |
| `stash pop` of an operation (`GcStashPopStep`) | write | Apply the stashed changes again | **yes** |
| `fetch` (Fetch) | network | Fetch from %s | – |
| step A of a two-step pull (§6) | network | Download changes from %s | – |
| step B of a two-step pull (§6) | write | Merge %s into %s / Rebase %s onto %s / Fast-forward %s to %s | – |
| one-step `pull` (the fallback, §6) | **write** (not cancellable, `IDS_PW_NOCANCEL_PULL` naming the setting) | Pull %s into %s | – |
| `push` | network | Push %s to %s | – |
| `commit` (hooks included, Q3) | write | Commit to %s | – |
| `add` before a commit | write | Stage the changes | – |
| `checkout` / `switch` | write | Check out %s | – |
| `clone` | network | Clone into %s | – |
| `lfs fetch` / `lfs push` | network | Download / Upload Git LFS files | – |
| *Pull LFS Content* = `lfs fetch` (network) + `lfs checkout` (write; review 451: `lfs pull` checks files out and was killed inside its checkout) | network, then write | Download Git LFS files / Put the Git LFS files into the working tree | – |
| `lfs prune` | write (deletes local objects; the code's class) | Prune old Git LFS content | – |
| Undo | write | Undo %s | – |
| any other step | the job's class | the operation's name (one step) or Run git %s | – |

Known differences of *Pull LFS Content* from `git lfs pull` (review 451 round 3, git-lfs 3.7.1): with `lfs.fetchinclude` / `lfs.fetchexclude` set, `lfs checkout` prints `Skipped checkout for "<file>", content not local.` for each excluded file (the output only; the end state and exit code are the same); when the download fails part-way, nothing is checked out (`lfs pull` checks out what did download) - run it again.

Step states: pending, running, done, failed, skipped (not started), **stopped** (it ran and Cancel
ended it - probe 451 showed a cancelled download as "skipped").

A run of one step shows no step list (FR-007).

## 3. Cancelling (FR-016 to FR-020)

1. *Cancel available* = the run is `Running` and its current step's class is not `gccWrite`.
2. A cancel request sets the run's `CGcCancel`. The running non-write step's process tree ends
   through its job object.
3. The job's worker then **skips** every remaining step except those with `Restores`. It **runs**
   the `Restores` steps: they bring back what the job put aside. The steps of the skipped part are
   marked `Skipped`.
4. The same skipping, with the `Restores` steps run, happens after a **failure of a network
   step**. Nothing local moved since the changes were put aside, so the pop applies onto the same
   commit.
5. After a failure of a write step nothing more runs, as in 449. If the job's stash is still in
   the list, `IDS_E_STASHKEPT` is added to the message.
6. The result is *cancelled* only when `CGcResult::Cancelled` of a step is set: the process was
   ended by the request. A request after the last step ended changes nothing.
7. Esc in the Git window does not cancel (`CM_ESCAPE`). The strip's `CM_B_CANCEL` and the window's
   *Cancel* both check *Cancel available* first.

## 4. Git's progress output

- Every step's stderr and stdout go, piece by piece, to the run. stderr pieces are split at `\r`
  and `\n`, and the separator is kept. The run:
  - parses each stderr piece with `SalGitProgressClassify`;
  - adds every piece to `CSalGitOutputBuffer`, where a `\r` piece replaces the previous line;
  - stamps the time of the last output.
- Before each step the run's output gets the line `> git <args>`, redacted, as the command log
  shows it.
- Progress switches (D14) are added only where research/pull-two-step.md §4 shows the command
  takes them; see §5.
- The two-step pull, its rule and its arguments: §6.

## 5. Progress switches added

Measured in research/pull-two-step.md §4 (git 2.51.1): `--progress` is accepted only by `fetch`,
`pull`, `clone`, `push`, `merge`, `checkout`, `switch`, `restore`. Added or kept:

- `fetch --progress`, `push --progress`, `clone --progress`, `pull --progress` (as in 449);
- `switch --progress` for a checkout job (`GcCheckoutJob`);
- `merge --progress` in step B of the two-step pull (the pull forwards its own `--progress`);
- `GIT_LFS_FORCE_PROGRESS=1` for every step of a non-read job: Git LFS prints nothing to a pipe
  without it.

Not added (not accepted, or nothing printed): `rebase` (prints `Rebasing (n/m)` by itself),
`stash`, `cherry-pick`, `revert`, `commit`, `reset`, `lfs *` options.

## 6. The two-step pull

The two steps are exactly the children `git pull` runs (research/pull-two-step.md §0-§3, about
200 compared pulls); the pure rules are `SalGitPullPlan`, `SalGitPullStepA`, `SalGitPullStepB`,
`SalGitPullReflogAction` in `salgitprogress.h` (saltests `TestGitPullPlan451`).

1. **Inputs**, read when the pull starts: `git config -z --list` (`pull.rebase`,
   `branch.<b>.rebase`, `pull.ff`, `pull.autostash`, `rebase.autostash`, `branch.<b>.remote`,
   `branch.<b>.merge` (all), `submodule.recurse`, `remote.<r>.fetch` (all)); the upstream's full
   name; a merge / rebase / cherry-pick / revert in progress or unmerged entries
   (`GcReadRepoState`, the status); tracked changes (none when the plug-in's own stash runs first).
2. **One pull** (not cancellable; the setting is named when there is one) when: detached HEAD,
   unborn branch, an operation in progress or unmerged files; `submodule.recurse` true; a
   `remote.<r>.fetch` value of the remote that does not write under `refs/remotes/`; no branch
   given and (another remote than the branch's, or not exactly one `branch.<b>.merge`); a branch
   given as `HEAD`, `refs/...`, `heads/...`, `tags/...`, `remotes/...` or anything but a plain branch
   name (`main:main`, `+main`, a pattern - `SalGitPullPlainBranch`); a value Git would not accept
   as the plug-in reads it (`pull.rebase` / `branch.<b>.rebase` other than a boolean, `merges`,
   `m` - so `interactive`; `pull.ff` other than a boolean or `only`; the autostash settings not
   booleans - a boolean is true / yes / on / false / no / off, an empty value (false) or a plain
   decimal integer within int, anything else (` 1`, `0x10`, `08`) is "not known" and gives one
   pull; `submodule.recurse` set to anything but false); no flag and neither `pull.rebase` nor `pull.ff` set; the rebase path without an
   autostash on a dirty tracked tree (the pull refuses before it fetches).
3. **Step A** (network, cancellable): `git fetch --update-head-ok --progress --end-of-options <R>
   [<B>]`. Its `Prepare` first reads again what the plan read from the tab's last refresh and
   fails the step (nothing fetched) when it changed: the checked-out branch (`symbolic-ref`),
   unmerged files (`ls-files -u`) and `MERGE_HEAD` (with pull's own words), the branch's upstream
   when no branch was given, and on the rebase path without an autostash a clean tree
   (`diff [--cached] --quiet --no-ext-diff --ignore-submodules`, both messages as pull prints
   them). On the rebase path it then reads the fork point as pull does:
   `git merge-base --fork-point <refs/remotes/<R>/<B> or the upstream> <b>` (the short name).
4. **Step B** (write, not cancellable), decided on the worker after step A
   (`CGcJobStep::Prepare`): `MH` = the one line of the FETCH_HEAD file (`rev-parse --git-path
   FETCH_HEAD`) not marked `not-for-merge` (`SalGitFetchHeadMergeOids`; none or several: the step
   fails with pull's words),
   `canFf = merge-base --is-ancestor HEAD MH`, and for the rebase path whether the fork point is an
   ancestor of `MH`. Then
   - rebase path, fast-forward possible or only allowed:
     `git merge --progress --no-edit --ff-only <--[no-]autostash> FETCH_HEAD`;
   - rebase path otherwise: `git rebase [--rebase-merges] <--[no-]autostash> --onto MH <FP or MH>`;
   - merge path: `git merge --progress --no-edit [--ff-only | --ff | --no-ff] [--[no-]autostash] FETCH_HEAD`.
5. Both steps carry `GIT_REFLOG_ACTION="pull <the pull's arguments>"`; step B `GIT_EDITOR=true`.
6. The one known difference: a fast-forward-only pull of diverged branches runs the merge, which
   fails with Git's own text and exit code as the pull does, but writes `ORIG_HEAD` (= the
   unchanged HEAD); nothing in the plug-in reads `ORIG_HEAD`.
7. Probe 451 rows PULL-MERGE-EXACT and PULL-REBASE-EXACT compare the two steps with `git pull` in
   a copy of the repository: the same tree, parents, subjects and reflog text.

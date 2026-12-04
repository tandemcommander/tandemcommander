# 451 research: the pull in two steps (fetch, then merge / rebase)

Measured 2026-12-04 on **git 2.51.1.windows.1** (git-lfs 3.7.1), Git Bash, `LC_ALL=C`,
`GIT_EDITOR=true`, `GIT_CONFIG_NOSYSTEM=1`, an empty global configuration, fixed author/committer
dates (so the same work gives the same object ids in both copies). Scripts:
`%TEMP%\gc451pull\lib.sh`, `exp1.sh` ... `exp13.sh` (outside the repository).

Method: every case builds `up.git` (bare), `A` (pushes), `B` (pulls), then copies `B` to `B1` and
`B2`. `B1` runs the plug-in's one `git pull`, `B2` the two steps. Compared: `HEAD`, `HEAD^{tree}`,
`git log --format='%H %P %s' -6`, the full message of `HEAD`, `for-each-ref` (all refs),
`stash list`, `status --porcelain -b`, the state files in `.git` (`MERGE_HEAD`, `rebase-*`,
`ORIG_HEAD`, `AUTO_MERGE`), `FETCH_HEAD`, and the reflogs of `HEAD` and the branch.
`GIT_TRACE=1` showed exactly which child commands `git pull` runs.

## 0. What `git pull` is (the key fact)

`git pull` does a few decisions itself and runs everything else as child processes
(`GIT_TRACE`, exp1/exp2/exp3):

```
[rebase only, BEFORE the fetch]  git merge-base --fork-point <tracking-ref> <branch>
git fetch --update-head-ok --progress [<remote> [<branch>]]           (--end-of-options is dropped)
git merge --progress --no-edit [ff] [autostash] FETCH_HEAD             (merge path, and the
                                                                          fast-forward of the rebase path)
git rebase [--rebase-merges|--interactive] --[no-]autostash --onto <MH> <up>   (rebase path)
[submodule.recurse=true]         git submodule update --recursive --checkout   (merge path; traced)
```

with `GIT_REFLOG_ACTION="pull <its arguments joined by one space>"` exported to all of them.
So two steps are **identical** when step A is pull's fetch child, step B is pull's merge/rebase
child (same arguments, same `GIT_REFLOG_ACTION`), and the plug-in makes pull's own in-process
decisions the same way. Those decisions are:

1. refusals **before** the fetch: unmerged index ("Pulling is not possible because you have
   unmerged files."), `MERGE_HEAD` ("You have not concluded your merge"), and on the rebase path a
   dirty tracked tree without autostash ("cannot pull with rebase: You have unstaged changes." /
   "Your index contains uncommitted changes.") - exp4 x-dirty-rebase, exp10;
2. the fork point, read **before** the fetch (rebase path only; not for a detached HEAD);
3. after the fetch: the merge heads (none -> "You asked to pull from the remote ..." /
   "There is no tracking information ..."; more than one on the rebase path -> "Cannot rebase onto
   multiple branches."), `can_ff` (HEAD is an ancestor of the merge head), "diverged" for
   `--ff-only`, and which `<upstream>` the rebase gets;
4. an unborn branch: pull checks the commit out itself ("initial pull");
5. a fetch that moved the checked-out branch: pull updates the work tree itself;
6. `submodule.recurse`: pull updates the submodules after the merge/rebase.

## 1. Step A and step B

Notation: `P` = the plug-in's pull argument list as it would be passed today
(`pull --progress --no-edit [<flag>] [--end-of-options <R> [<B>]]`); `F` = the flag in `P`
(`none` when the configuration decides, `--rebase`, `--no-rebase`, `--ff-only`); `b` = the current
branch; `R`, `B` = the explicit remote / branch (`B` empty = the upstream).
`RA = "pull " + join(P without the leading "pull", " ")`, e.g.
`pull --progress --no-edit --no-rebase --end-of-options origin main` - set as
`GIT_REFLOG_ACTION=RA` on step A **and** step B (plus `GIT_EDITOR=true` as today).

**Before step A (a local read, rebase path only):**
`FP = git merge-base --fork-point <T> <b>` (exit 1 = no fork point), where pull's `<T>` is
(exp5, traced): `B` given -> `refs/remotes/<R>/<B>` **literally, whatever `remote.<R>.fetch`
maps** (custom refspec `main:refs/remotes/origin/mymain` + `pull origin main` still used
`refs/remotes/origin/main`); `B` empty -> the upstream's full name
(`git rev-parse --symbolic-full-name <b>@{upstream}`; the custom refspec gave
`refs/remotes/origin/mymain`). Detached HEAD: pull computes none.

**Step A (network, cancellable)** - identical in every case:
`git fetch --update-head-ok --progress --end-of-options <R or branch.<b>.remote> [<B>]`

| plug-in call | pull's own child (traced) |
|---|---|
| `pull ... --no-rebase` (no remote) | `git fetch --update-head-ok --progress` |
| `pull ... --end-of-options origin` | `git fetch --update-head-ok --progress origin` |
| `pull ... --end-of-options origin main` | `git fetch --update-head-ok --progress origin main` |

Without `GIT_REFLOG_ACTION` the remote-tracking ref's reflog says `fetch ... origin main:
fast-forward` instead of `pull ...: fast-forward` (exp6 §1; needs `core.logAllRefUpdates`).

**Between A and B (local reads on the worker):** (as implemented after review 451: the FETCH_HEAD
file's line not marked `not-for-merge`, contracts/git-steps.md §6.4) `MH = git rev-parse FETCH_HEAD` (the for-merge
line is always first, exp6 §3: `zzz` before `aaa`/`bbb`/`main` marked `not-for-merge`);
`canFf = merge-base --is-ancestor HEAD MH`; `upToDate = merge-base --is-ancestor MH HEAD`;
`diverged = !canFf && !upToDate`.

**Step B (local write, not cancelled)** - the mapping read off 144 traced pulls (exp3:
18 configurations x 4 flags x {diverged, fast-forward}) plus exp12:

```
rebaseCfg  = F=="--rebase" ? "true" : F=="--no-rebase" ? "false"
           : (branch.<b>.rebase is set ? branch.<b>.rebase : pull.rebase)      // F none or --ff-only
rebasePath = bool(rebaseCfg)==true || rebaseCfg in {"merges","m","interactive","i"}
kind       = F=="--rebase" ? "" : rebaseCfg in {"merges","m"} ? "--rebase-merges"
           : rebaseCfg in {"interactive","i"} ? "--interactive" : ""
ffOnly     = F=="--ff-only" || (F==none && pull.ff=="only")
mergeFf    = F=="--ff-only" ? "--ff-only"
           : pull.ff=="only" ? (F=="--no-rebase" ? "--ff" : "--ff-only")   // --no-rebase overrides only
           : pull.ff false ? "--no-ff" : pull.ff true ? "--ff" : ""
asRebase   = pull.autoStash set ? (true ? "--autostash" : "--no-autostash")
           : (rebase.autoStash true ? "--autostash" : "--no-autostash")    // always explicit
asMerge    = pull.autoStash set ? (true ? "--autostash" : "--no-autostash") : ""   // else merge reads merge.autoStash

if rebasePath:
    if ffOnly or canFf:  git merge --progress --no-edit --ff-only <asRebase> FETCH_HEAD
                         (ffOnly && diverged: pull itself dies, see note *)
    else:                up = (FP != "" && !is-ancestor(FP, MH)) ? FP : MH
                         git rebase <kind> <asRebase> --onto <MH> <up>
else:
    git merge --progress --no-edit <mergeFf> <asMerge> FETCH_HEAD
    (ffOnly && diverged: pull itself dies, see note *)
```

`--progress` / `--no-edit` are forwarded only because `P` has them; pull never forwards them to
`rebase` (it has no `--progress`). Argument order as traced (it does not matter to Git, but keeps
the command log the same). The `<up>` rule is pull's "drop the fork point when it is the octopus
merge base of HEAD, MH and FP"; FP is always an ancestor of HEAD, so that is exactly
`is-ancestor(FP, MH)`.

(*) `--ff-only` and diverged: pull prints the hint and
`fatal: Not possible to fast-forward, aborting.` (exit 128) **without running merge**. Running
`git merge --ff-only FETCH_HEAD` prints the same hint and line, exit 128, but writes `ORIG_HEAD`
(= the unchanged HEAD) - the only difference found (exp1 f-rb-div, f-up-div). The plug-in does not
read `ORIG_HEAD` (grep: no use in `gitclient/`); after the Merge / Rebase answer the next merge or
rebase writes `ORIG_HEAD` anyway, so only Cancel leaves it differing. Exact alternative: with
`ffOnly && diverged` the worker skips step B and fails the job with that text (git's output is then
not real). Maintainer's choice; recommended: run the merge, record the `ORIG_HEAD` difference.

Detection stays valid: both forms print `Not possible to fast-forward` and
`Diverging branches can't be fast-forwarded` (`SalGitPullDiverged`). Conflicts: step B prints
exactly what pull printed (`CONFLICT (content)...`, `Automatic merge failed`, `error: could not
apply ...`, `Resolve all conflicts`) with the same exit code 1 and the same state
(`MERGE_HEAD` / `REBASE_HEAD` + `rebase-merge`) - exp4 x-mconflict, exp2 r5 - so
`GcConflictsAreState` sees it unchanged.

The plug-in's "unset" mode passes `--ff-only` (`GcRunPull`), so the flag-less refusal
`fatal: Need to specify how to reconcile divergent branches.` never occurs; a plain
`git merge FETCH_HEAD` / `git rebase` would not refuse at all (they just merge / rebase), so the
unset mode must stay `F = --ff-only` for the question Merge / Rebase / Cancel to keep working.
After the answer today's code runs a whole pull again; to stay identical run A + B again (the
fork point is then read after the first fetch, as the second pull does today).

## 2. Evidence (two steps = the replay above unless named)

| Configuration / case | Same? | Evidence |
|---|---|---|
| merge, diverged: no remote / `origin` / `origin main` | yes | exp1 m-up-div, m-r-div, m-rb-div: same HEAD, tree, parents, message `Merge branch 'main' of C:/.../up`, refs, reflog `pull --progress --no-edit --no-rebase ...: Merge made by the 'ort' strategy.` |
| merge / ff-only, fast-forward | yes | exp1 m-rb-ff, f-rb-ff: reflog `pull ...: Fast-forward` both |
| ff-only, diverged | yes but `ORIG_HEAD` | exp1 f-rb-div, f-up-div: same output, exit 128; `ORIG_HEAD` only in B2 |
| rebase, diverged | yes | exp2 r1: `rebase --no-autostash --onto 9e7f.. 9e7f..`; reflog `(start)/(pick)/(finish)` same |
| rebase, upstream force-pushed (fork point used) | yes | exp2 r2: pull `--onto 2ebe.. 9e7f..` (= FP); replay same. `git rebase FETCH_HEAD`: CONFLICT in `remote 1` - **differs** |
| rebase, force-pushed + local patch already upstream and changed later | yes | exp13 r6: pull and replay stop on CONFLICT in L; plain **`git rebase` (no arguments) succeeds** ("skipped previously applied commit") - **differs** |
| rebase, fast-forward | yes | exp2 r3: pull runs `merge --ff-only --no-autostash FETCH_HEAD`; hooks `post-merge`. Plain `git rebase`: `pre-rebase` + `post-checkout`, reflog `(finish)` - **differs** (exp13 r7) |
| rebase, local commit cherry-picked upstream | yes | exp2 r4 |
| rebase conflict | yes | exp2 r5: exit 1, same text, `REBASE_HEAD` + `rebase-merge` |
| local ahead / up to date, `--rebase`, `--ff-only` | yes (traced) | exp12: rebase `Current branch main is up to date.` / merge `Already up to date.` |
| `pull.rebase` true/false/merges, `branch.<b>.rebase` over `pull.rebase`, `pull.ff` only/false/true, `merge.ff`, combinations | mapping above | exp3 matrix (e.g. `pull.ff=only` + `--no-rebase` -> `merge --ff`; `pull.rebase=true` + `pull.ff=only`, no flag -> ff-only; `--rebase` overrides `pull.ff=only`) |
| `pull.rebase=merges` with a local merge commit | yes | exp4 x-merges: 7-step todo, same commits and reflog |
| `pull.rebase=interactive` | same failure | exp11: under the plug-in's `GIT_SEQUENCE_EDITOR=false` pull fails `error: there was a problem with the editor 'false'` (exit 1, no rebase state) |
| `rebase.autoStash=true`, dirty | yes | exp4 x-autostash: `Created autostash` / `Applied autostash`, stash list same |
| `merge.autoStash=true`, dirty, merge | yes | exp4 x-mautostash (merge reads it itself) |
| `pull.autoStash` true/false over `merge.autoStash` / `rebase.autoStash` | mapping above | exp6 §2 (pull passes `--autostash` / `--no-autostash` explicitly) |
| dirty tracked tree, rebase, no autostash | **no** | exp4 x-dirty-rebase, exp10: pull refuses before fetching (origin/main unchanged, no FETCH_HEAD); two steps fetch first |
| unmerged files, `MERGE_HEAD` (any mode) | **no** | exp10: pull refuses before fetching; two steps fetch, then `merge` refuses with "Merging is not possible ..." |
| `CHERRY_PICK_HEAD` resolved | yes | exp10: both fetch, then the same merge refusal |
| untracked file in the way (ff) | yes | exp4 x-dirty-merge: same error, exit 1 |
| `fetch.prune=true`, tags (auto-follow), remote-only form | yes | exp4 x-tags-prune: same `[deleted]`, `[new tag]`, refs |
| `branch.<b>.merge` with 2 values, merge | yes | exp4 x-octopus: same octopus merge |
| same, rebase | **no** | pull: `fatal: Cannot rebase onto multiple branches.` (after the fetch); replay rebased onto the first |
| `pull.twohead=ours` | yes | exp4 x-twohead (`git merge` reads `pull.twohead` / `pull.octopus` itself) |
| no upstream, `pull origin` / `pull` | **no** | exp4 x-noup: pull exit 1 "You asked to pull from the remote 'origin', but did not specify a branch" / "There is no tracking information"; `merge FETCH_HEAD` says **`Already up to date.` exit 0** (all lines `not-for-merge`) |
| detached HEAD, `origin main`, merge and rebase | yes | exp4 x-detached (pull reads no fork point there) |
| unborn branch, merge | yes | exp4 x-unborn: reflog `initial pull` both (pull checks out itself; merge does the same) |
| unborn branch, rebase | **no** | `git rebase ...`: `fatal: Could not resolve HEAD to a commit` |
| `submodule.recurse=true` | **no** | exp6 §4: pull then runs `git submodule update --recursive --checkout`; two steps leave the submodule at the old commit |
| hooks | yes | exp6 §5: merge `pre-merge-commit`, `post-merge`; rebase `pre-rebase`, `post-checkout`, `post-rewrite` - same in both (they run in the same children) |

Journal / Undo: `GcRefMoves` compares `refs/heads`, `refs/tags` and HEAD before and after the
whole job (`gcops.cpp` `GcReadRefState`); both steps are one job, so the journal entry is the
same. No reflog text is read anywhere in `gitclient/` (grep `reflog`, `ORIG_HEAD`).

## 3. The rule (decided before the pull)

Reads (all `git config --get`, `--get-all` where noted, plus the repository state the refresh
already has): `b = symbolic-ref --short HEAD`; unborn = `rev-parse --verify HEAD` fails;
`branch.<b>.rebase`, `pull.rebase`, `pull.ff`, `pull.autoStash`, `rebase.autoStash`,
`branch.<b>.remote`, `branch.<b>.merge` (`--get-all`), `submodule.recurse`,
`remote.<R'>.fetch` (`--get-all`, `R'` = R or `branch.<b>.remote`); state files; tracked
changes (`diff --quiet`, `diff --cached --quiet`; pull's own check ignores submodules - not
measured, so a changed submodule alone also counts as dirty here: conservative).

```
ONE PULL if any of:
  b == "" (detached)  or unborn                                  // pull's own paths (no fork point / checkout)
  MERGE_HEAD, CHERRY_PICK_HEAD, REVERT_HEAD, rebase-merge/, rebase-apply/ exists, or unmerged entries
                                                                  // pull refuses before fetching (CHERRY_PICK_HEAD
                                                                  // alone was equal, REVERT_HEAD not measured: conservative)
  bool(submodule.recurse) == true                                 // pull updates the submodules after
  some remote.<R'>.fetch value is not "[+]<src>:refs/remotes/<...>" (negative "^..." values are fine)
                                                                  // the fetch could move b
  B == "" and (R != "" and R != branch.<b>.remote)                // pull: "did not specify a branch"
  B == "" and count(branch.<b>.merge) != 1                        // 0: no candidate; 2+: octopus/refusal
  B != "" and (B starts with "refs/", "heads/", "tags/", "remotes/" or B == "HEAD")
  a value outside its accepted set:
      pull.rebase, branch.<b>.rebase: unset | bool | merges | m   (interactive / i -> one pull)
      pull.ff: unset | bool | only;   pull.autoStash, rebase.autoStash: unset | bool
      (bool = true/yes/on/1/false/no/off/0, case-insensitive; merges/m/only exact, lower case)
  F == none and rebaseCfg unset and pull.ff unset                 // pull's own "Need to specify" (unreachable)
  rebasePath and asRebase == "--no-autostash" and the tracked tree or index is dirty
                                                                  // pull refuses before fetching
otherwise TWO STEPS: read FP (rebase path), step A, then step B by section 1.
```

Not needed for two steps (proved equal): `merge.ff`, `merge.autoStash`, `pull.twohead`,
`pull.octopus`, `fetch.prune`, `remote.<r>.prune`, tags, `fetch.recurseSubmodules` (all read by
the child itself), hooks, a custom `remote.<r>.fetch` into `refs/remotes/` (the fork-point ref
follows pull's own formula in section 1). Being conservative it costs nothing to keep
`pull.twohead`/`pull.octopus` as one pull, but the evidence does not require it.

## 4. Progress

- `git fetch --progress` prints the same phases as `git pull --progress` (12,044 objects, exp7):
  `remote: Enumerating objects`, `remote: Counting objects: N% (x/y)`, `remote: Compressing
  objects`, `Receiving objects: N% (x/y)`, `remote: Total ...` (`Resolving deltas` would follow;
  this pack had no deltas), then `From <url>` and the ref lines. Pull adds only the merge's
  `Updating files: N% (x/y), done.` afterwards. All on stderr, `\r`-separated, also to a pipe.
- `--progress` accepted (`git <cmd> -h`, 2.51): `fetch`, `pull`, `clone`, `push`, `merge`,
  `checkout`, `switch`, `restore` (and `submodule update` per its manual; its `-h` does not list
  it). Not accepted: `rebase`, `reset`, `stash`, `cherry-pick`, `revert`, `commit`, `clean`, `gc`,
  `am`, `worktree`, `read-tree`, `lfs pull/fetch/checkout`.
- Real output to a pipe, 9,000-12,000 files (exp7, exp8): fast-forward `merge` prints
  `Updating files` **even without `--progress`**; `checkout --progress`, `switch --progress`:
  `Updating files`; `reset --hard` prints `Updating files` without any option; `rebase` prints
  `Rebasing (n/m)` per commit on stderr (no option needed) but nothing for its checkouts;
  `cherry-pick`, `revert`, `stash push/pop`, `commit`: no progress at all (only their summary on
  stdout). All "Updating files" lines are *delayed progress*: they appear only after 2 s;
  `GIT_PROGRESS_DELAY=0` shows them at once (useful for probes, not needed in the product).
- Hooks: Git prints nothing of its own while a hook runs; the hook's stdout is redirected to
  stderr (exp7: a hook's `echo hook-stdout` arrived on stderr, stdout empty).
- Git LFS: `git lfs pull` to a pipe prints **nothing** without `GIT_LFS_FORCE_PROGRESS=1`; with it
  `Downloading LFS objects:  50% (1/2), <size> | <rate>`. A checkout/merge that smudges LFS files
  shows Git's own `Filtering content: N% (x/y), 38.15 MiB | 99 MiB/s, done.` with `--progress`
  (also without the LFS variable), nothing without `--progress` (exp9).

## 5. Other things that would make the two steps differ

1. **Step B is not always network-free.** In an LFS repository the merge/rebase's checkout
   downloads LFS objects through the smudge filter; in a partial clone (`extensions.partialClone`)
   it lazily fetches missing blobs. Step B then talks to the network while Cancel is off, and it
   must run with the network class (not `gccRead`: `-c protocol.allow=never` /
   `GIT_NO_LAZY_FETCH=1` would make it fail where pull succeeds).
2. **`FETCH_HEAD` is shared state**: nothing else may fetch in the repository between A and B
   (pull has the same window between its children, but the plug-in's own background fetch must
   not run then).
3. **Cancel during step A**: the pull stops before any merge; the job must still pop the
   plug-in's own stash (`StashToken`), as today.
4. **The draft in the working tree differs from this evidence** (`SalGitPullPlan` in
   `src/common/salgitprogress.h`, `GcRunPull` in `gccommands.cpp`, as seen 2026-12-04):
   - the rebase step is `git rebase` without arguments: differs from pull in exp13 r6 (pull
     stops on a conflict, it skips the commit) and r7 (fast-forward: other hooks, other reflog);
     it must be the replay of section 1 (FP read before the fetch, `--onto <MH> <up>`, the
     fast-forward through `merge --ff-only`);
   - `sgpaMerge` with `pull.ff=only` becomes a fast-forward; pull `--no-rebase` passes `--ff` and
     makes a merge commit (exp3 `div [pull.ff=only] --no-rebase`);
   - `pull.autoStash` / `rebase.autoStash` are not read; pull passes `--autostash` /
     `--no-autostash` explicitly (exp3, exp6 §2) - e.g. `--ff-only` with `pull.rebase=true` and
     `merge.autoStash=true`: pull `--no-autostash`, the draft's merge would autostash;
   - no pre-check for the refusals before the fetch (dirty tree on the rebase path, unmerged
     files, `MERGE_HEAD`) - unless the plug-in blocks a pull in those states elsewhere;
   - step A lacks `--update-head-ok` (harmless once the rule excludes `refs/heads/` destinations)
     and both steps lack `GIT_REFLOG_ACTION`; the merge lacks `--progress` (fewer progress lines;
     reflog `merge FETCH_HEAD: ...` instead of `pull ...: ...`, not read by the plug-in).
5. Side findings outside the two-step question (today's code):
   - `SalGitPullModeFromConfig` (`salgitrules.h`) returns Rebase for `pull.rebase=true` +
     `pull.ff=only`, and the pull then runs without a flag; Git does a fast-forward only there
     (diverged: `fatal: Not possible to fast-forward, aborting.`, exp11) - the dialog shows
     "Rebase" as the configured mode and no question follows (the mode is not unset).
   - `pull.rebase=interactive` (or `branch.<b>.rebase=interactive`) always fails under the
     plug-in's `GIT_SEQUENCE_EDITOR=false` once branches diverge (after fetching), exp11.
   - `GcPullDialog` takes the remote branch name from the tracking ref's name
     (`refs/remotes/<r>/<name>`); with a custom fetch refspec (`main:refs/remotes/origin/mymain`)
     it would pull `origin mymain`, which does not exist on the remote.

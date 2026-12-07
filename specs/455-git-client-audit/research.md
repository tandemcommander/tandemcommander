# Research - 455 Git Client stabilization

One entry per finding id: **Decision** / **Rationale** / **Alternatives** / **Test** (the test
that fails before and passes after; `saltests:` = `src/saltests/git455_tests.inc`, `probe:` =
a row of `probe/probe455.ps1`). File and line references are at `1bc9bf6e`; the reports are in
the item's `evidence/`.

## Security

**S1 - submodules escape the trust scan** (R1 F2)
- Decision: `GcTrustScan` enumerates the gitlinks of the index (`ls-files -s -z`, mode 160000,
  pure parser `SalGitParseGitlinks`), resolves each work-tree path's Git folder with
  `rev-parse --git-dir` run untrusted in that folder (an absent work tree = not initialized,
  nothing to scan), reads its `config --local --list -z --includes` and its hooks, recursively
  (depth cap 8, 200 configurations); `.git/modules` is still walked. A reparse point met in
  `.git/modules` or on the way to a submodule's Git folder, a cap reached, or a gitlink whose Git
  folder cannot be resolved while a `.git` entry exists, adds a finding
  (`scan:incomplete`, `scan:reparse`) - fail closed. For a repository that is not trusted,
  the status and change reads pass `--ignore-submodules=dirty` (Git then never starts in a
  submodule), and the neutralizing values include the submodules' findings (they reach the
  child through `GIT_CONFIG_PARAMETERS`).
- Rationale: Git enters every initialized submodule with its own configuration; the scan must
  see what Git will run. `--ignore-submodules=dirty` was verified by R1 to start nothing.
- Alternatives: always `--ignore-submodules=all` (hides submodule changes even for trusted
  repositories - loses information); scanning only `.git/modules` (the defect).
- Test: saltests `SalGitParseGitlinks`, `SalGitTrustFindings` with scan markers; probe
  `S1-FSMONITOR`, `S1-FILTER` (embedded submodule with fsmonitor / clean filter marker: open,
  refresh, Open Safely → no marker; the trust question lists the submodule key).

**S2 - program keys the scan did not know** (R1 F1)
- Decision: `SalGitIsProgramKey` also flags `protocol.*` (any), `credential.<url>.helper`
  (any `credential.` key ending `.helper`), `core.alternaterefscommand`,
  `gpg.<fmt>.defaultkeycommand`, `lfs.customtransfer.*.path`, `lfs.extension.*.clean|smudge`,
  `submodule.*.update` starting with `!`, `trailer.*.command|cmd`, `remote.*.url|pushurl` and
  `url.*.insteadof|pushinsteadof` whose value starts with `ext::`. Neutralization: a
  `protocol.<x>.allow` finding becomes `protocol.<x>.allow=never`, `protocol.allow` becomes
  `protocol.allow=never`; other keys `key=` as before (an empty `credential.helper` clears the
  list - verified by R1); an untrusted run always also gets `-c protocol.ext.allow=never`.
- Rationale: every listed key makes Git start a program; a repository flagged by them is asked
  about before anything runs.
- Alternatives: refusing network operations on untrusted repositories (loses fetch on a
  repository opened safely - not needed once neutralized).
- Test: saltests per key (flagged, value-dependent cases not flagged: `url.x.insteadof=https://`);
  saltests `SalGitNeutralizeArgs` for protocol keys; probe `S2-EXT` (fetch with `ext::` remote,
  Open Safely → no marker), `S2-CRED` (findings listed for a URL helper).

**S3 - repository `protocol.<x>.allow` beats the read guard** (R1 F3)
- Decision: every read gets `protocol.allow=never` plus `protocol.<x>.allow=never` for file,
  ext, git, ssh, http, https (pure list `SalGitReadGuardArgs`), plus `never` for each
  `protocol.<x>.allow` finding of the repository (any protocol name).
- Rationale: a specific key wins over the generic one in Git; naming every transport closes it
  also on Git versions that ignore `GIT_NO_LAZY_FETCH`.
- Test: saltests `SalGitReadGuardArgs`; probe `S3-LAZY` (partial clone with an `ext::` promisor
  and `protocol.ext.allow=always`: open, show a commit's diff → no marker).

**S4 - hook findings by name only** (R1 F4)
- Decision: a hook finding's value is `<size>:<last-write FILETIME hex>`; hooks are listed from
  the hooks folder Git uses (`core.hooksPath` when the repository sets it to a folder, else
  `<common dir>\hooks`).
- Rationale: a replaced hook changes the hash, so the user is asked again.
- Test: saltests: two finding sets differing only in a hook value hash differently.

**S5 - token as URL user name** (R1 F5)
- Decision: `SalGitRedact` redacts any user-info of an `http://` / `https://` address
  (`https://***@host/...`); `SalGitUrlHasPassword` unchanged (refusal only with a password).
- Test: saltests `SalGitRedact("https://tok@h/x")` contains no `tok`; other schemes unchanged.

**S6 - option and start hardening** (R1 F6/F7, R6 F9, R7 F9)
- Decision: `lfs track` / `untrack` refuse a file name that starts with `-` (Git LFS has no
  end-of-options marker; message `IDS_E_LFSDASH`); `branch --set-upstream-to=<full remote ref>
  --end-of-options <branch>`; `GcRunVersion` runs in the folder of git.exe with
  `GIT_CEILING_DIRECTORIES` = that folder's parent and passes the executable in the run (P9);
  pipes are created non-inheritable and the child's ends are made inheritable just before
  `CreateProcessW` and closed right after; the start passes only its own three handles
  (`PROC_THREAD_ATTRIBUTE_HANDLE_LIST`), so a concurrent start never inherits another run's
  pipe.
- Test: saltests `SalGitLfsTrackArgs` refusal; probe `S6-UPSTREAM` (local branch named
  `origin/x` exists: Track works); probe `S6-LFSCWD` (the slow-git wrapper logs the folder of
  `lfs version`: not the program's current folder); probe `S6-PIPES` (a status read started
  while a hook of a commit sleeps 20 s with no handle of its own: the read's result arrives in
  < 1 s - before, it waited for the hook through the inherited pipe).

## User data

**D1 - Discard of a submodule** (R2 F1)
- Decision: Discard (and the toolbar's discard-all) leaves `Submodule` items out; when some were
  left out, a message names them (`IDS_I_SUBMODULESKIPPED`); every `restore` step of the plug-in
  passes `--no-recurse-submodules`.
- Test: probe `D1-SUBMODULE` (submodule with a new commit + an uncommitted line,
  `submodule.recurse=true`; Discard → line kept, message shown).

**D2 - Remove of a submodule** (R2 F2)
- Decision: Remove refuses submodule items (`IDS_E_REMOVESUBMODULE`).
- Test: probe `D2-SUBMODULE` (untracked file in the submodule survives).

**D3 - Reset Hard and untracked paths in the way** (R2 F3)
- Decision: pure `SalGitResetLostUntracked(untracked, targetPaths)` returns every untracked
  path equal to a target path, inside a target path (target has a file where the untracked
  path has a folder), or above a target path (target has a folder `dir/` where an untracked file
  `dir` is); `GcPathsLostByReset` uses it with `ls-tree -r --name-only -z <target>`; the question
  lists them; `GcMakeSnapshot` stores each such file (folders are expanded to their files by
  the list itself, since `status --untracked-files=all` lists files).
- Test: saltests for the rule; probe `D3-RESETHARD` (untracked `foo/bar` and file `dir`; the
  question lists them; after the reset the snapshot holds them).

**D4 - Context lines 0** (R2 F4)
- Decision: `SalGitPartialRefusal(diff, context)` returns `"context"` when the diff was made
  with 0 lines of context; the diff window shows the existing refusal path with a new text
  `IDS_DF_REFUSE_CONTEXT`.
- Test: saltests; probe `D4-CONTEXT0` (set the option to 0, stage a hunk → refused, index
  unchanged).

**D5 - Unstage All ends a merge** (R7 F1)
- Decision: `reset -q -- .` (with a HEAD) instead of `reset -q`; unborn branch unchanged.
- Test: probe `D5-UNSTAGEALL` (merge with a conflict + a clean added file; Unstage All →
  `MERGE_HEAD` exists).

**D6 - Undo of an index operation in a sparse checkout** (R2 F5)
- Decision: Undo of an index-only operation restores only the paths that differ between the
  recorded index trees: `diff-tree -r -z --name-only <IndexBefore> <IndexAfter>`, then
  `restore --staged --source=<IndexBefore> --pathspec-from-file=- --pathspec-file-nul`; a path
  absent from `IndexBefore` is removed from the index by that restore. Entries not listed keep
  their flags.
- Test: probe `D6-SPARSE` (sparse checkout; stage a file in the cone; Undo → `ls-files -t` still
  `S` for out-of-cone entries).

**D7 - Discard of an intent-to-add file** (R2 F6)
- Decision: an unstaged item whose work status is `A` (intent-to-add) is treated as untracked:
  Recycle Bin and `rm --cached`.
- Test: probe `D7-ITA` (file content in the Recycle Bin / not truncated; never 0 bytes on disk).

**D8 - Partial unstage of a rename** (R2 F7)
- Decision: `SalGitPartialRefusal` returns `"rename"` for a diff with `rename from` / `copy
  from` headers (new text `IDS_DF_REFUSE_RENAME`).
- Test: saltests on a parsed rename diff.

**D9 - Undo fails open** (R2 F8, R3 F6)
- Decision: pure `SalGitUndoIndexGate(op, indexBefore, indexAfter)`: an index-touching
  operation with an empty before or after tree cannot be undone (`GcCanUndo` false, Undo
  refuses); `GcWriteIndexTree` retries once after 200 ms when Git reports `index.lock`.
- Test: saltests for the gate; probe `D9-LOCKED` (an `index.lock` held while a stage ends:
  Undo is not offered / refuses).

**D10 - Undo of a checkout** (R2 F9)
- Decision: `switch --end-of-options <old>` for a branch, `switch --detach --end-of-options
  <oid>` for a detached start (Git refuses a path).
- Test: saltests not applicable (argument list); probe row folded into `D10-UNDOCHECKOUT`
  (checkout of another branch, Undo → back on the old branch).

## Wrong target

**T1 - follow-ups on the active tab** (R5 F1, R3 F1)
- Decision: `CGcJob` gets `TabId`; `GcRunJob(f, job)` uses `f->TabById(job.TabId)` when set,
  else the active tab; every follow-up (`GcPullAfter`, `GcPushAfter`, the forced branch delete,
  the commit + push, the stash pop on Cancel) captures its tab id, calls `f->ActivateTabById(id)`
  before its question or job, and sets `job.TabId`. Pure: none (window state) - the probe
  proves it.
- Test: probe `T1-FORCEPUSH` (two clones of one bare remote; tab A push rejected while tab B
  is active → the Force Push question appears on tab A; answered Cancel; the remote and B
  unchanged) and `T1-DIVERGED` (Pull in A diverged, switch to B, answer Merge → A merged, B
  unchanged).

**T2 - diff windows during a question** (R5 F3)
- Decision: `CGcDiffWnd` refuses its line / hunk actions while `GcModalDepth > 0` on its thread
  (beep); `OnCommand` commands that ask first re-check after the answer that the active tab is
  the one they asked about, else do nothing.
- Test: probe `T2-MODAL` (open a question, post the diff window's stage action → index
  unchanged).

**T3 - selection by row number** (R5 F2)
- Decision: `RebuildStatusLists` keeps the selected and focused rows' keys (`staged|path`) and
  restores them after sorting (pure `SalGitRestoreSelection(oldKeys, newKeys)` returns the new
  indices); `ActivateTab` clears the status selection.
- Test: saltests for the rule; probe `T3-REFRESH` (select `b.txt`, create `a2.txt`, refresh →
  the selected row is still `b.txt`).

## Hangs, crashes, lifetime

**P1 - terminal merge tool** (R3 F2) - Decision: pure `SalGitTerminalMergeTool(name)` (vimdiff,
vimdiff1-3, gvimdiff is a GUI → no; nvimdiff*, emerge, vimdiff variants, `vim`, `nvim`); the
command refuses with `IDS_E_MERGETOOLTERMINAL`; the mergetool step is classed cancellable
(`gccNetwork`-like cancel, write class otherwise) through a step flag `Cancellable`. Test:
saltests; probe `P1-VIMDIFF` (refused at once; the tab is not busy).

**P2 - backgrounded hook holds the pipes** (R3 F3) - Decision: after the process exits,
`GcRun` waits for the reader threads up to 2 s, then `CancelSynchronousIo` on each still
blocked reader thread and closes the read ends; joins. Test: probe `P2-HOOK` (trusted repo whose
`post-commit` starts a process that sleeps 30 s holding stderr; Commit ends < 5 s).

**P3 - forced unload with running workers** (R3 F5) - Decision: a process-wide registry of the
running Git job objects (`GcJobRegistry`); `Release(force)` terminates them, then waits for the
worker queue with `KillAll(TRUE, ...)` before returning TRUE. Test: probe `P3-FORCED` (a
slow-transport fetch runs; the main window is closed; the core's `IDS_PLUGINFORCEUNLOAD`
question is answered Yes: before, a crash / bug report; after, the program ends with exit code
0 and no Git process of the run is left).

**P4 - unattended close** (R6 F1, R3 F10) - Decision: the frame calls
`SalamanderGeneral->SetWindowClosesUnattended(frame, closes)` whenever its operation count, a
clone, or a background fetch changes (`GcUpdateUnattended`): TRUE when no write / network / clone
runs; each diff window declares TRUE at creation (it has nothing to lose: its actions are
instant jobs of the frame); `Release` unattended: running reads are cancelled, not a refusal.
Test: probe `P4-UNATTENDED` (the property `SALCLOSEAPP_WINDOW_PROP` set on an idle frame,
cleared during a slow fetch).

**P5 - kill on job close** (R3 F4) - Decision: on normal completion `SetInformationJobObject`
clears `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` before the handle closes; a cancel still terminates.
Test: probe `P5-DETACHED` (post-commit hook starting a detached writer of a marker after 2 s:
marker written).

**P6 - close kills the background fetch** (R6 F4) - Decision: `WM_GC_CLOSEALL` does not cancel
a tab whose only run is the background fetch; the worker stop waits up to its 10 s; after that
the fetch is cancelled as before. Test: probe `P6-BGFETCH` (the background fetch of a remote
behind the slow transport of 451, 4 s; the Git window is closed 1 s after the fetch starts:
after, the remote-tracking ref has the remote's new commit; before, it does not).

**P7 - Git on the window's thread** (R3 F7, R6 F8) - Decision: the listed runs move into the
worker (`GcAsync`) of the operation that needs them, or into the job's `Prepare` /
`SnapshotPathsFn`: the autostash check runs in the job (a dirty tree found by `diff-index` in
`Prepare` triggers the stash step), `--contains` for the amend warning, `rev-list --count` for
the reset / delete questions and `config --list` for the pull run in a `GcAsync` worker before
the question opens; the ownership dialog's discoveries run in `OpenPath`'s worker. Test: probe
rows `P7-RESETCOUNT`, `P7-AMEND`, `P7-PULLCFG`, `P7-AUTOSTASH`: the slow-git wrapper (a
`git.exe` built by the probe that runs the real Git and sleeps 4 s first when its arguments
match a pattern) is the Git path override; while the run sleeps, `SendMessageTimeout(WM_NULL,
1000 ms)` to the Git window must answer (before: it times out). The ownership discovery:
`P7-OWNERSHIP` likewise with `GIT_TEST_ASSUME_DIFFERENT_OWNER=1`.

**P8 - diff read whole** (R3 F8) - Decision: diff reads use `OutLimit` 32 MiB; `OutCut` →
the "too large" notice. Test: probe `P8-BIGDIFF` (a 40 MB text change → the notice, the window
answers).

**P9 - leftovers** (R3 F9/F11, R5 F5) - Decisions: `CGcRun::Exe` (detection runs a candidate
without touching the global path); `CGcModalScope` around `ShellExecuteW` / `SHFileOperationW`;
a new history load cancels the superseded one through its cancel flag; the stderr line buffer
is capped at 64 KiB (the rest of a line dropped); menu texts cut by `SalGitCutAtChar`; the
`gitdir` file read whole (up to 64 KiB). Tests: saltests `SalGitCutAtChar` (menu text) and
`SalGitLineBuffer` (the bounded stderr line, made pure); probe `P9-DETECT` (Options detection of
the slow-git wrapper as a candidate, 4 s on `--version`, while a refresh runs: the wrapper's log
holds only `--version` - before, the refresh ran through the candidate); `P9-HISTCANCEL` (the
wrapper delays `log` 6 s; a second history load is started: the first `log` process is ended
within 1 s - wrapper log of its exit); `P9-GITDIR` (a work tree whose `.git` file names its Git
folder by a path longer than 4,095 characters (`\\?\` form, long-path fixture): opens -
before, refused as not a repository); `P9-SHELLSCOPE` (a Debug-only probe seam
`TC455_SHELL_DELAY_MS` makes the shell call pump messages for 2 s; a `WM_CLOSE` posted to the Git
window during it is deferred to after the call: no crash, the window closes after - before, the
window was destroyed inside the call).

## Git output

**O1** - Decision: pure `SalGitErrorMessage(text)`: drops lines `SalGitProgressClassify` calls
progress (and empty lines), keeps the rest; `CGcResult::Message` uses it. Test: saltests with
`fatal:`, `error:`, `hint:`, `CONFLICT (content):`, `To https://...`, `Receiving objects:  45% (1/2)`,
`remote: Counting objects: 5, done.`.

**O2** - Decision: `CSalGitGraph::Add` gets a mode: first-parent → only `Parents[0]`; filtered
→ no parents; a lane cap (1,024): a parent that would need a new lane past the cap is not given
one (its line ends). `uint16_t` fields can no longer wrap. Test: saltests 10,000 first-parent
merges (< 10 lanes), filtered (1 lane), 5,000 hidden parents with the cap.

**O3** - Decision: global options add `-c i18n.commitEncoding=UTF-8 -c
i18n.logOutputEncoding=UTF-8`. Test: probe `O3-ENCODING` (user config cp1250; commit with
`ž` via the plug-in → no `encoding` header, subject read back intact).

**O4** - Decision: `SalGitParseUnifiedDiff` recognizes `diff --cc` / `diff --combined` and
`@@@` headers: the diff is `Combined`, its lines kept as display rows (read only); partial
operations refused (`"combined"`). Test: saltests on a captured combined diff.

**O5** - Decision: the history runs with `-z` (Git then ends each commit's record with NUL);
the fields stay separated by `%x00`, the format's `%x1e` terminator is dropped, and the splitter
takes exactly the format's field count per record (10 for log, fields can hold no NUL). The
stash list gets the same treatment (`stash list -z`, fixed field count). RS is no longer
special. Test: saltests with 0x1e in name and subject.

**O6** - Decision: global options add `-c diff.srcPrefix=a/ -c diff.dstPrefix=b/`. Test: probe
`O6-PREFIX` (user config `diff.srcPrefix=OLD/sub/`; stage one hunk → the right file staged).

## Operations

**G1** - Decision: `GcReadRepoState` reads `sequencer/todo` (pure `SalGitSequencerKind`): a
`pick` queue = cherry-pick in progress, `revert` = revert; `CommitNow` during a queue commits
then runs `cherry-pick --continue` / `revert --continue` as a second step. Test: saltests;
probe `G1-SEQUENCER`.

**G2** - Decision: the dialog pull passes an empty branch when the chosen branch is the
upstream's branch on the upstream's remote, else `refs/heads/<name>`; `SalGitPullPlan` accepts a
`refs/heads/` name. Test: saltests; probe `G2-TAGNAME`.

**G3** - Decision: a branch whose `branch.<b>.remote` is `.` pulls with no remote (plain
`git pull`, plan refused → one plain run). Test: probe `G3-LOCALUPSTREAM`.

**G4** - Decision: the Push dialog's defaults come from `SalGitPushDest` (remote and remote
branch), falling back to the upstream. Test: saltests on the default rule; probe `G4-PUSHDEST`.

**G5** - Decision: `--cleanup=strip` with `--no-edit` (merge / cherry-pick conclusion). Test:
probe `G5-MERGEMSG`.

**G6** - Decision: `tag -a --cleanup=whitespace -F -`. Test: probe `G6-TAGHASH`.

**G7** - Decision: pure `SalGitRemoteBranchFromTracking(trackingRef, fetchRefspecs)` maps back
through each `+refs/heads/*:refs/remotes/<r>/*`-like refspec (one `*` each side, or exact);
none or more than one match → refuse (`IDS_E_REMOTEREFSPEC`). Test: saltests; probe
`G7-REFSPEC`.

**G8** - Decision: Checkout of typed text that is not a listed ref: `rev-parse --verify
<text>^{commit}` → the detach question and `switch --detach --end-of-options <oid>`, else a
message with Git's text; `CM_REBASE` disabled when `HeadBranch` is empty; Stash: Git's "No local
changes to save" → information message; the two-step pull with the upstream gone → Git's own
wording through a plain `git pull` (plan refused when the upstream ref is missing). Test: probe
rows `G8-CHECKOUTSHA`, `G8-STASHNOTHING`.

## Integration

**H1** - Decision: a tab keeps `OpenedFrom` (the folder spelling it was opened from); pure
`SalGitPanelTop(openedFrom, prefix)` strips `rev-parse --show-prefix` from it; refreshes are
posted for both spellings; *Show in Panel* prefers the panel spelling. Test: saltests; probe
`H1-SUBST` (SUBST drive; checkout adds a file; the panel's notification arrives for the SUBST
path - checked through the panel listing).

**H2** - Decision: after the ownership answer the flow opens `top`; `--add` is skipped when
`config --global --get-all safe.directory` holds the value already (pure `SalGitHasValue`).
Test: probe `H2-OWNERSHIP` with `GIT_TEST_ASSUME_DIFFERENT_OWNER=1` in the program's
environment: one question, one entry.

**H3** - Decision: pure `SalGitTempFolderName(tag, counter)`; the extraction folder is
`<tag>-<pid>-<counter>`. Test: saltests (two requests → different folders).

**H4** - Decision: identity compare (`GcIdentityOf`), `SalPathEqualOrdinalCI` fallback. Test:
probe `H4-SUBSTFOCUS`.

**H5** - Decision: `GcRepoTouch` drops entries with the same path (`SalPathEqualOrdinalCI`)
whatever their identity; loading de-duplicates (pure `SalGitDedupeRecent`). Test: saltests.

**H6** - Decision: `SplSetWindowTitleW`. Test: probe `H6-TITLE` (a diff window of a file named
with a character outside the system code page; the probe reads the stored title with
`InternalGetWindowText`: intact) plus a source check in `PR` (no `SetWindowTextW` on a top-level
window of the plug-in: fails before at `gcdiffwnd.cpp`). The diff window's class is Unicode, so
the title row may pass before too; the source check is then the failing-before half, recorded.

## Traceability

Every id above names its test; the fix-log's *Proof* table records the before / after result of
each.

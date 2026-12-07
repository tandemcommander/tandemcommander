---
title: Git Client audit: security holes, data loss, hangs and wrong-tab actions
type: bug
status: in-progress
severity: 9
area: git-client
source: review:449
who: agent
created: 2026-12-07
updated: 2026-12-07
verified: 2026-12-07 e71249a0
effort: L
feature: 455
related: []
depends-on: []
reason: -
---

# Git Client audit: security holes, data loss, hangs and wrong-tab actions

## Problem

On 2026-12-07 the maintainer had the Git Client plug-in (features 449, 451, 452) audited by
seven independent reviewers (R1 security, R2 user data safety, R3 threads / lifetime,
R4 parsers and pure rules, R5 UI code and text rules, R6 host integration / configuration /
compatibility, R7 every Git operation end to end). They found the defects below, most of them
confirmed by replaying the plug-in's exact argument lists with Git 2.51.1 in fixture
repositories. Untrusted repositories can run their own programs, several actions can lose
the user's work, some operations hang forever, and a finished operation's follow-up can act
on another tab's repository. Ids are used throughout the run (fix-log, tests, review).

**Security (R1, R6)**
- **S1 (9)** Opening a repository with a submodule runs the submodule's `core.fsmonitor` or
  `filter.*.clean`: the trust scan reads only `.git/modules`, skips reparse points and fails
  open at 200 configs / depth 8; `status --ignore-submodules=none` / `diff HEAD` run Git in
  the submodule with its own config; the untrusted overrides do not reach the submodule's
  filters.
- **S2 (9)** Program-running keys the scan does not know leave a repository "trusted" and run
  on Fetch / Commit / LFS fetch: any `protocol.*` (with an `ext::` remote or `url.*.insteadOf`),
  `credential.<url>.helper`, `core.alternateRefsCommand`, `gpg.*.defaultKeyCommand`,
  `lfs.customtransfer.*.path`, `lfs.extension.*`, `submodule.*.update=!…`, `trailer.*.cmd`;
  `protocol.ext.allow` is never forced off.
- **S3 (5)** A repository's `protocol.<name>.allow` beats the read guard `protocol.allow=never`
  (lazy fetch of a partial clone on Git without `GIT_NO_LAZY_FETCH`).
- **S4 (3)** The trust answer is keyed on hook file names only, not their contents.
- **S5 (3)** A token given as the URL user name (`https://tok@host/…`) is neither refused nor
  redacted.
- **S6 (2)** `lfs track --filename <name>` with a name starting with `-`;
  `branch --set-upstream-to=<short> <branch>` without `--end-of-options` and with an ambiguous
  short name (R7 F9); `git lfs version` at detection runs in the process's current folder (R6 F9);
  pipe ends are inheritable until `CreateProcessW` returns (R1 F6).

**User data (R2, R7)**
- **D1 (7)** Discard of a submodule item destroys the uncommitted work inside it with
  `submodule.recurse=true` (no snapshot although the question promises Undo).
- **D2 (6)** Remove (`rm -r -f`) of a submodule deletes its work tree and untracked files.
- **D3 (6)** Reset Hard deletes untracked files / folders "in the way" (a folder where the
  target has a file, a file where it has a folder) without listing them and without a snapshot.
- **D4 (6)** With *Context lines* = 0, hunk / line Stage, Unstage and Discard put lines in the
  wrong place.
- **D5 (6)** *Unstage All* (`git reset -q`) drops a merge / cherry-pick / revert in progress.
- **D6 (5)** Undo of an index operation (`read-tree <IndexBefore>`) clears skip-worktree /
  intent-to-add bits (sparse checkout: everything outside the cone shows deleted).
- **D7 (4)** Discard of an intent-to-add file (`add -N`) empties it.
- **D8 (4)** Partial Unstage of a staged rename reverts the whole rename.
- **D9 (4)** Undo of an index operation fails open: an empty `IndexBefore` (conflicts) says
  "done" and does nothing; an empty `IndexAfter` (an external `index.lock`) skips the
  "index unchanged since" check and overwrites later staging.
- **D10 (2)** Undo of a checkout runs `checkout --end-of-options <old>` without `--` (a file of
  that name is restored instead).

**Wrong target (R3, R5)**
- **T1 (8)** Follow-ups of a finished job (the pull's Merge / Rebase / Cancel-pops-stash, the
  push rejection's Pull / Force Push, the forced branch delete, commit + push) run in the
  *active* tab, not the job's tab: Force Push overwrote a remote branch from the wrong
  repository (confirmed).
- **T2 (5)** Diff windows stay usable while the Git window shows a modal question; their line
  actions switch the active tab under the pending command.
- **T3 (5)** The File Status selection is kept by row number across a list rebuild and a tab
  switch: Stage / Stop Tracking / Ignore act on files the user did not choose.

**Hangs, crashes, lifetime (R3, R6)**
- **P1 (6)** Resolve with a terminal merge tool (`vimdiff`) hangs for ever (hidden window, the
  write step cannot be cancelled).
- **P2 (6)** `GcRun` hangs after Git exits while a hook's background process holds the stderr
  pipe.
- **P3 (6)** A forced unload while a write runs frees the DLL under running workers.
- **P4 (6)** No `SetWindowClosesUnattended`: an idle Git window blocks every installer update
  and the silent auto-install; a running read also refuses the unattended close (R3 F10).
- **P5 (4)** `KILL_ON_JOB_CLOSE` kills what a successful command leaves running (detached hook
  work, the fsmonitor daemon after every status).
- **P6 (4)** Closing / unloading kills a running background `fetch --prune` (stale `*.lock`).
- **P7 (4)** Git runs on the Git window's thread (autostash status, `--contains`,
  `rev-list --count`, `config --list`, the ownership dialog's discovery and `config --add`).
- **P8 (3)** A diff is read whole (up to 256 MiB) before the "too large" decision.
- **P9 (2)** Git detection swaps the global git path while workers run; shell calls without
  `CGcModalScope` (rule 143); small leftovers of R3 F11 (superseded history load not
  cancelled, unbounded stderr line buffer, menu text cut mid surrogate, `gitdir` read cut at
  4095 bytes).

**Git output (R4)**
- **O1 (7)** `CGcResult::Message` drops every `fatal:` / `error:` / `hint:` / `CONFLICT` line
  (the progress-line filter accepts any line with `": "`): failures show an empty or stray text.
- **O2 (7)** The commit graph opens a lane per hidden parent (first-parent view, author /
  message filters): 10,000 merges -> 10,001 lanes, 363 MB, quadratic on *Load more*,
  `uint16_t` wrap past 65,535.
- **O3 (5)** `i18n.commitEncoding` / `i18n.logOutputEncoding` of the user are not neutralised
  (commits stored with a wrong `encoding` header, history decoded wrongly, amend loses text).
- **O4 (4)** The diff of a conflicted file (`diff --cc`) shows "no differences".
- **O5 (4)** An RS byte (0x1e) in an author name or subject drops or truncates a history
  record (a commit can be hidden) and a stash message.
- **O6 (3)** `diff.srcPrefix` / `diff.dstPrefix` (Git >= 2.45) are not neutralised: partial
  operations fail or target another path.

**Operations (R7, R5)**
- **G1 (5)** Commit during a multi-commit cherry-pick leaves Git's sequencer queue pending;
  the plug-in shows nothing in progress (no Continue / Abort).
- **G2 (5)** Pull from the dialog names the branch by its short name: a remote tag of the same
  name is pulled instead ("Already up to date", exit 0).
- **G3 (4)** Pull of a branch whose upstream is a local branch (`branch.<b>.remote = .`)
  always fails.
- **G4 (4)** The Push dialog's defaults ignore where Git pushes (`pushRemote`,
  `remote.pushDefault`, the upstream branch name): a new remote branch is created.
- **G5 (3)** Committing a concluded merge with an empty message keeps the `# Conflicts:` lines.
- **G6 (3)** Annotated tag messages lose every line starting with `#`.
- **G7 (3)** *Delete remote branch* assumes the default fetch refspec (a custom refspec deletes
  another remote branch).
- **G8 (3)** Silent no-ops / wrong success: Checkout of a typed commit id does nothing; Rebase
  is offered on a detached HEAD and does nothing; Stash with only untracked files (untracked
  off) reports success; the quick pull with a deleted upstream hides Git's reason.

**Host integration (R6, R5)**
- **H1 (5)** After a Git write the panel of a mapped network drive / SUBST / junction is not
  refreshed (Git's resolved top level never matches the panel's spelling); *Show in Panel*
  jumps to the resolved path.
- **H2 (4)** Opening from inside `.git` of a repository with dubious ownership loops on the
  ownership question; each *Trust* adds another `safe.directory` entry.
- **H3 (3)** Temporary copies for View / Compare collide (`<tag>\<leaf>` shared by
  `docs/README.md` and `src/README.md`, two repositories, two times).
- **H4 (3)** The focused-folder fallback (FR-008 of 449) compares strings: fails through SUBST,
  junction or a mapped drive.
- **H5 (3)** The recent list keeps a stale duplicate after a re-clone; path equality uses
  `_wcsicmp` (rule 092).
- **H6 (1)** The diff window's title uses `SetWindowTextW` (rule 100).

## Evidence

All at `1bc9bf6e` (main, 2026-12-07). The seven reports, with `file:line`, reproduction,
fix proposal and test for every finding, are in this item's `evidence/` folder:
`review-R1.md` (S1 = R1 F2, S2 = R1 F1, S3 = F3, S4 = F4, S5 = F5, S6 = F6/F7), `review-R2.md`
(D1-D4, D6-D10 = R2 F1-F9 in order), `review-R3.md` (T1 = R3 F1, P1 = F2, P2 = F3, P5 = F4,
P3 = F5, D9 also = F6, P7 = F7, P8 = F8, P9 = F9/F11, P4 also = F10), `review-R4.md`
(O1-O6 = R4 F1-F6), `review-R5.md` (T1 = R5 F1, T3 = F2, T2 = F3, G8 = F4, P9 = F5, H6 = F6),
`review-R6.md` (P4 = R6 F1, H1 = F2, H2 = F3, P6 = F4, H3 = F5, H4 = F6, H5 = F7, P7 also = F8,
S6 also = F9), `review-R7.md` (D5 = R7 F1, G1 = F2, G2 = F3, G3 = F4, G4 = F5, G5 = F6,
G6 = F7, G7 = F8, S6 also = F9, G8 = F10). The common reviewer brief is
`evidence/reviewer-brief.md`. Reviewers' fixtures (outside the repository, may be gone):
`C:\gcrev_sec\`, `C:\gcrev_data\`, `C:\gcrev_thr\`, `C:\gcrev_parse\`, `C:\gcrev_r5\`,
`C:\gcrev_int\`, `C:\gcrev_ops\`.

Main sites: `src/plugins/gitclient/gcgit.cpp` (`GcTrustScan`, `GcReadStatus`,
`GcReadRepoState`, `GcRunVersion`), `gcprocess.cpp` (`GcGlobalOptions`, `GcRun`,
`CGcResult::Message`), `gcops.cpp` (`GcRunJob`, `GcPathsLostByReset`, `GcMakeSnapshot`, Undo),
`gccommands.cpp` (`GcPullAfter`, `GcPushAfter`, `CM_DISCARD`, `CM_REMOVE`, `CM_UNSTAGEALL`,
`CM_RESET`, `CM_TAG`, `CM_DELETEREMOTEBRANCH`, the mergetool job), `gcdiffwnd.cpp`,
`gcframe.cpp`, `gcdialogs.cpp`, `gcconfig.cpp`, `gitclient.cpp`; `src/common/salgitrules.h`
(`SalGitIsProgramKey`, `SalGitTrustHash`), `salgitparse.h` (`SalGitParseProgress`, the log
splitter, `SalGitRedact`), `salgitgraph.h`, `salgitpatch.h`.

Baseline at `1bc9bf6e`: `build.cmd` BUILD SUCCEEDED; saltests 329,229 checks, 0 failed.

## Expected

Every finding above is fixed (or, where the reports' fix is not possible, refused safely with
a message - never silently), and each has a test that fails on `1bc9bf6e` and passes after:
a `saltests` check for every pure rule (new rules go into `src/common/salgit*.h`), a Git
fixture replay for behaviour that depends on Git, and a hidden-desktop probe row for GUI-only
behaviour (T1-T3, P4). In particular: no marker program of the S1 / S2 / S3 fixtures runs on
open, refresh, fetch, commit or LFS fetch of an untrusted (or newly flagged) repository;
Discard / Remove / Reset Hard / Unstage All / Undo never lose work silently; no operation
hangs on a terminal merge tool or a backgrounded hook; follow-ups act only on their own tab;
failures show Git's own error text. The probes of 449 (I1-I4), 451 and 452 and the
`inventory.py` check stay green.

## Decisions

- Fix every finding listed in *Problem* inside this one feature, whatever its severity; it is
  one stabilization item, not to be split and not moved to Inbox - the maintainer asked for
  the plug-in to be stabilized as a whole (2026-12-07)
- Stabilization only: no new functionality, no new commands or options beyond what a fix
  needs (a refusal message, a safer default) (2026-12-07)
- Every fixed finding gets a test that fails before the fix and passes after (saltests for
  pure rules, a Git fixture replay, or a probe row) - the maintainer wants the defects proven
  fixed, not only reviewed (2026-12-07)

## Approach

- Security first (S1, S2, S3): make the trust scan fail closed (enumerate gitlinks with
  `ls-files -s -z`, scan each submodule's real git dir, a reparse point or a cap = finding),
  pass `--ignore-submodules=dirty` until a submodule is scanned, extend `SalGitIsProgramKey`,
  always pass `-c protocol.ext.allow=never`, and for reads `protocol.<x>.allow=never` for every
  known protocol.
- T1: the job carries its tab id; `GcRunJob` targets that tab (activate it, as
  `CGcDiffWnd::ApplySel` does, or refuse).
- P2: join the reader threads with a timeout after Git exits, then cancel the reads.
- O1: reuse `SalGitProgressClassify` (451) in the message filter; move the filter into a pure
  helper with saltests.
- Measure first: replay each reviewer reproduction at `1bc9bf6e` and record it in the fix-log.

## Notes

- The PRIVACY.md wording about which actions use the network (R1 F7: switch / checkout /
  reset in an LFS repository or a partial clone also download) is a public claim and is not
  part of this item - see the decision item recorded with it.
- R6 F8 (ownership dialog on the UI thread) is part of P7; R3 F10 is part of P4.

## Log

- 2026-12-07 — created (source review:449)
- 2026-12-07 — moved to Next position 1: maintainer asked to fix the audit findings now; maintainer 2026-12-07
- 2026-12-07 — verified at e71249a0: still present at e71249a0: S1 S2 D1 D5 G2 replayed with git 2.51.1 (markers ran, MERGE_HEAD dropped, submodule work lost, tag pulled), O1 T1 by code
- 2026-12-07 — run started, feature 455

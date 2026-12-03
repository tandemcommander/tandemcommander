# 449 research 05 — Workflows, Git operations and data safety (prefix `WF`)

## Scope of this research

This document lists the **user workflows and Git operations** the Git Client plug-in must offer,
written as user journeys with acceptance scenarios. It uses SourceTree for Windows (the
maintainer's reference, screenshots `temp/git_client/*.png`) as the behavioural model and the git
reference documentation for exact semantics. For **every destructive or remote-changing
operation** it states what can be lost, the guard (confirmation, default button, preview, refusal
condition) and the way back. It ends with a phase decomposition (MVP / Phase 2 / Later), candidate
requirements `WF-R*` and questions `WF-Q*` for the clarify phase. Not covered here (other research
documents): the window layout and look, the commit graph rendering, how git is located and driven
as a process (argument quoting, output parsing, credentials), LFS mechanics, settings storage, and
the plug-in API. Where those touch an operation, the operation-level consequence is noted and the
detail left to them.

## Findings

### F1. The reference: SourceTree's operation inventory

Collected from the two screenshots, Atlassian's knowledge base and the Atlassian community / Jira
(sources at the end of this section). "Where" is the SourceTree entry point; "git" the command it
maps to.

| Area | Operation | Where in SourceTree | git | Notes |
|------|-----------|--------------------|-----|-------|
| Working copy | See changes | WORKSPACE > File Status; *Staged files* / *Unstaged files* lists (screenshot 2) | `status --porcelain=v2 -z` | Per-row `+` / `−` buttons, *Stage All* / *Stage Selected* / *Unstage All* / *Unstage Selected*; status glyphs (green + added, purple ? untracked, orange modified) |
| | Stage / unstage hunk | Diff pane, button *Stage hunk* / *Unstage hunk* above each hunk | `apply --cached [-R]` | |
| | Stage / unstage / discard lines | Select lines in the diff (click, drag), *Stage lines* / *Discard lines* button or context menu | `apply --cached` / `apply -R` with a hand-built patch | Known defects: buttons change to *hunk* when scrolling (accidental whole-hunk staging), a hunk truncated in the display cannot be staged, staged lines reported as not unstageable (SRCTREEWIN-12761, SRCTREE-2349) |
| | Discard file | Toolbar *Discard*; context menu *Discard* | `checkout -- f` / `restore` | Dialog with a file list; untracked files are **deleted permanently** (no Recycle Bin; SRCTREEWIN-2560 "Use Recycle Bin when deleting files" — Won't Fix) |
| | Remove | Context *Remove* | `rm` | Deletes from disk and stages the deletion |
| | Ignore / Stop tracking | Context *Ignore…* (this file, all `*.ext`, everything below folder) / *Stop Tracking* | edit `.gitignore` / `rm --cached` | |
| Commit | Commit | Bottom of File Status: message box, *Commit* button, *Commit options…* dropdown: *Amend latest commit*, *Bypass commit hooks*, *Sign commit*; checkbox *Push changes immediately to origin/<branch>* | `commit -F`, `--amend`, `--no-verify`, `-S`, then `push` | Column guide at 72 (optional), fixed-width font option, recent-messages history; no sign-off in Windows (SRCTREE-969); *Push immediately* reported as easy to tick by accident |
| Sync | Fetch | Toolbar *Fetch*: dialog *Fetch from all remotes*, *Prune tracking branches no longer present on remote(s)*, *Fetch all tags* | `fetch --all --prune --tags` | |
| | Background fetch | Tools > Options > General *Check default remotes for updates every N minutes* (default 10); per repository *Refresh remote status in the background* | `fetch` | Reported to make modal windows flicker every few minutes; global switch reported broken in some versions |
| | Pull | Toolbar *Pull*: remote, remote branch, *Commit merged changes immediately*, *Include messages from commits being merged*, *Create new commit even if fast-forward possible*, *Rebase instead of merge (warning: make sure you haven't pushed your changes)* | `pull [--rebase] [--no-ff] [--log]` | |
| | Push | Toolbar *Push*: remote, table of local branches with checkboxes and remote names, *Track*, *Push all tags*, *Select all*; *Force push* only when allowed in Options; Windows option *Use Safe Force Push* | `push [-u] [--tags] [--force-with-lease]` | Mac: the *Force push* checkbox actually runs `--force-with-lease` (SRCTREE-8122) — label misleading |
| Branches | Create | Toolbar *Branch*: new branch name, *Working copy parent* / *Specified commit*, *Checkout new branch* | `branch` / `switch -c` | |
| | Checkout | Double-click / context *Checkout*; remote branch: dialog *New local branch name*, *Local branch should track remote branch* | `switch`, `switch -c x --track origin/x` | Since 2.4.8 the switch prompt offers *Stash local changes* instead of *Discard local changes* (users asked to bring discard back) |
| | Rename / Delete | Context menu; delete dialog has *Force delete regardless of merge status*, *Delete remote branch too* | `branch -m`, `branch -d/-D`, `push --delete` | |
| | Merge | Toolbar *Merge*: pick commit/branch, *Commit merged changes immediately*, *Include messages*, *Create a new commit even if fast-forward*, *Rebase instead* | `merge [--no-ff] [--no-commit] [--log]` | |
| | Rebase | Context *Rebase current changes onto <x>* | `rebase x` | Confirmation dialog |
| | Interactive rebase | Context on a commit *Rebase children of <sha> interactively*; Repository > *Interactive rebase* | `rebase -i` | Separate "Reorder and amend" window: drag to reorder, drop onto a row / *Squash with previous*, edit message, delete; many Windows bug reports |
| | Git-flow | Toolbar *Git-flow* | `git flow …` (extension) | |
| Commits | Cherry-pick, Reverse commit, Reset current branch to this commit (Soft / Mixed / Hard with explanations), Tag, Branch, Archive, Create patch, Copy SHA-1, Diff against current, Custom actions | History row context menu | `cherry-pick`, `revert`, `reset --soft/--mixed/--hard`, `tag`, `archive`, `format-patch` | The Reset dialog labels: *Soft – keep all local changes*, *Mixed – keep working copy but reset index*, *Hard – discard all working copy changes* |
| Tags | Add (lightweight / annotated with message, *Push tag to: origin*), Delete (*Remove tag from all remotes*), Push | Toolbar *Tag*, sidebar TAGS context | `tag [-a -m]`, `tag -d`, `push origin :refs/tags/x` | |
| Stashes | Stash (message, *Keep staged changes*), Apply (*Delete after applying*), Delete, view stash diff | Toolbar *Stash*, sidebar STASHES | `stash push [-m] [--keep-index]`, `stash apply/pop/drop`, `stash show -p` | Reported bug: *Keep staged changes* discarded the changes (SRCTREE-3448). No "include untracked" on Windows |
| Conflicts | Banner/notice; context *Resolve Conflicts* > *Launch External Merge Tool*, *Resolve Using 'Mine'*, *Resolve Using 'Theirs'*, *Restart Merge*, *Mark Resolved*, *Mark Unresolved*; *Continue Rebase* / *Abort Rebase* | | `mergetool`, `checkout --ours/--theirs`, `checkout -m`, `add`, `rebase --continue/--abort` | Users repeatedly confused by Mine/Theirs, esp. in a rebase (SRCTREE-1670); whole file replaced, not per conflict |
| History | Log, *Log Selected…* (file history), *Annotate Selected* (blame), Search view (Commit Messages / File Changes / Authors), *Jump to:* | | `log`, `log --follow`, `blame`, `log --grep/-S/--author` | |
| Repository | Clone, Create (init), Add existing; Remotes add/edit/remove; Submodules (sidebar SUBMODULES, add, update); Subtrees; Create / Apply patch; Archive; Repository Settings | | | |

Sources: support.atlassian.com/sourcetree/kb/viewing-file-status-of-a-repository/ ;
support.atlassian.com/sourcetree/kb/reset-branch-to-a-commit/ ;
confluence.atlassian.com/sourcetreekb/refreshing-repository-according-to-file-changes-and-remote-changes-on-sourcetree-785323792.html ;
www.atlassian.com/blog/sourcetree/interactive-rebase-sourcetree ;
jira.atlassian.com/browse/SRCTREEWIN-12761, SRCTREE-2349, SRCTREEWIN-2560, SRCTREE-8122, SRCTREE-7483,
SRCTREE-969, SRCTREE-3448, SRCTREE-1670, SRCTREE-5791, SRCTREE-2606 ;
community.atlassian.com threads "How to discard changes to individual lines of a file",
"Cannot stage truncated hunk", "Does SourceTree provide a way to moving untracked files to [the
Recycle Bin]", "Switching Branches – bring back 'discard local changes'", "Resolve using theirs vs
mine", "How do I perform a forced push", "The dangerous SourceTree setting" (lostechies.com,
2015-02-18, on *Push changes immediately*). These are community reports, not official
documentation; labels may differ in the current SourceTree release.

### F2. Git semantics that decide what can be lost

From the git reference (git-scm.com/docs, git 2.51 is installed here):

1. **Reflog.** Every move of a branch tip and of `HEAD` is recorded; entries live
   `gc.reflogExpire` = 90 days (reachable) / `gc.reflogExpireUnreachable` = 30 days, unreachable
   objects survive `gc.pruneExpire` = 2 weeks (git-gc). So commit, amend, reset, rebase, merge,
   cherry-pick are **recoverable locally** — but only if the user knows the reflog.
2. **Deleting a branch deletes its reflog** (git-branch). After `branch -D` the only record of the
   tip is the line git prints ("Deleted branch x (was abc1234)") and the `HEAD` reflog *if* the
   commits were ever checked out. Same for `tag -d` and for dropped stashes (`git stash drop`
   prints "Dropped stash@{0} (sha)"; git-stash documents recovery only via `git fsck
   --unreachable | grep commit`). → The plug-in must **record** the old values itself.
3. **`reset --hard`**: "Overwrite all files and directories with the version from <commit>, and
   **may overwrite untracked files**. Tracked files not in <commit> are removed" (git-reset).
   Uncommitted changes of tracked files are **not recoverable by git** (only staged contents
   survive as dangling blobs, found with `fsck --lost-found`, no names). `reset --keep` refuses
   when a file it must change has local changes — a safe alternative for "move the branch".
4. **`merge --abort`** "will in some cases be unable to reconstruct" uncommitted changes present
   when the merge started; git recommends to "always commit or stash your changes before running
   git merge". `--autostash` exists for merge (records `MERGE_AUTOSTASH`) and rebase; "the final
   stash application … might result in non-trivial conflicts" (git-merge, git-rebase).
5. **Rebase swaps ours/theirs**: "the side reported as *ours* is the so-far rebased series,
   starting with <upstream>, and *theirs* is the working branch. In other words, the sides are
   swapped" (git-rebase). A "Use mine" button that maps to `--ours` keeps the *other* side during
   a rebase or `pull --rebase` — the SourceTree confusion (SRCTREE-1670).
6. **`push --force-with-lease`** without an expected value "interacts very badly with anything that
   implicitly runs git fetch … in the background" and "is trivially defeated if some background
   process is updating refs"; `--force-if-includes` (git ≥ 2.30) verifies that the remote-tracking
   tip "has been integrated locally" (git-push). A client **with background fetch** must pass the
   expected value explicitly (`--force-with-lease=<ref>:<sha the user saw>`) plus
   `--force-if-includes`.
7. **`pull` with divergent branches**: since git 2.33.1, without `pull.rebase` / `pull.ff` set git
   refuses ("You have divergent branches and need to specify how to reconcile them"). This repo
   has neither set (`git config --get pull.rebase` → empty). The client must decide or ask.
8. **`clean`** deletes untracked files permanently; `clean -x` also ignored ones (build output).
9. **Checkout / switch with local changes**: git carries non-conflicting changes to the new branch
   and refuses when a change would be overwritten; `switch --discard-changes` / `checkout -f`
   throws them away (irrecoverable). Leaving a **detached HEAD** with commits not on any branch:
   git warns "you are leaving N commits behind" — they are then reachable only via the `HEAD`
   reflog.
10. **`stash pop`** keeps the entry when the apply conflicts; `stash push -u` removes untracked
    files from disk (they live in the stash's third parent); `stash push --staged` exists since
    2.35; `stash create` makes a stash commit **without touching anything** (no ref, no worktree
    change) and `stash store` registers it — the basis of a safety snapshot (F2-10 is used by
    R-SAFE-3).
11. **`git apply`** honours `apply.whitespace` (a user setting of `fix` would *alter* staged
    lines, `error` would refuse them); the client must pass `--whitespace=nowarn`. A patch hunk
    with wrong counts is rejected unless `--recount`.
12. **Commit message**: with `-F file` and no editor, `--cleanup=default` means *whitespace* — lines
    starting with `#` are **kept** (unlike the editor flow). `commit.template`, `commit.cleanup`,
    `i18n.commitEncoding` (default UTF-8) apply. A UTF-8 **BOM** in the message file becomes part
    of the message.

### F3. Measurements on this repository (read-only, 2026-12-03)

| What | Result | Consequence |
|------|--------|-------------|
| git / LFS | 2.51.1.windows.1 / git-lfs 3.7.1 | all commands named here are available (`switch`/`restore` 2.23, `merge --autostash` 2.27, `--force-if-includes` 2.30, `stash --staged` 2.35, `merge-tree --write-tree` and `rebase --update-refs` 2.38) |
| Commits | 3,014 on `HEAD`, 3,053 on all refs | |
| Refs | 139 local branches, 453 remote-tracking, 15 tags, 0 stashes | branch lists need filter/search; sidebar must cope with hundreds |
| Worktrees | **10** (`git worktree list`): the primary, 8 detached review worktrees in `%TEMP%`, and `.git/tandem-backlog-app/main-worktree` | checkout of a branch checked out elsewhere is refused by git; delete too; worktrees share refs and stashes |
| `git status --porcelain=v2` | 0.07 s | refresh on every change is cheap here |
| `git for-each-ref` | 0.04 s | |
| `git log` all refs, 5 fields | 0.10 s | |
| `log -S"SalReplaceWithTempW"` whole history | **4.8 s** | content search must be asynchronous with progress and Cancel |
| `blame --porcelain src/salamdr1.cpp` (5,371 lines) | 0.24 s | blame is affordable in MVP / Phase 2 |
| `log --follow` one file | 0.15 s (52 commits) | |
| Largest commits | 1,737,314 / 276,316 / 238,361 changed lines (vendored deps) | a commit's diff must be loaded **per file, lazily**, never whole |
| Largest tracked text file | `src/common/dep/sqlite/sqlite3.c`, 222,876 lines | large-diff threshold needed |
| Line endings (`ls-files --eol`, working tree) | 11,261 CRLF, 371 LF, 329 none, 1,104 non-text; `core.autocrlf=true`, `.gitattributes` `* text=auto` + `eol=lf` / `eol=crlf` rules | partial staging and discard must survive autocrlf (index LF, worktree CRLF) |
| Encodings of tracked text files | 11,961 text files: 2,760 UTF-8 with BOM, **72 not valid UTF-8** (code-page content, e.g. `convert/centeuro/cork1250.tab`, probe logs), 0 UTF-16 | the diff view needs a code-page fallback; patches must be handled as **bytes** |
| Leftover SourceTree config (global) | `mergetool.sourcetree.cmd=''`, `difftool.sourcetree.cmd=''`, `merge.tool` unset; `credential.helper=wincred`; `.git/sourcetreeconfig.json` present | an empty tool command must be treated as "not configured"; SourceTree and the plug-in may be used side by side |
| Hooks | no active hook in `.git/hooks`, `core.hooksPath` unset | hook support must still be designed (other repos) |
| Concurrent writers | `bin/backlog-loop.sh` runs, the backlog app (`.git/tandem-backlog-app/`, feature 371 moves `main` by compare-and-swap while a run holds its lock), Claude agents commit in the primary tree | the client is **not the only writer**: it must refresh on external change, tolerate `index.lock` held by others, and never assume refs did not move between preview and action |
| Repo size | 136 MiB packed, 13,065 tracked files | |

### F4. Tandem Commander integration points (repository)

- **File Comparator** (`src/plugins/filecomp/`): a **two-way, read-only** comparator of text or
  binary files — encodings (`textio.h:23` `eEncoding`, `ForceEncoding`), EOL conversions
  (`textio.h:118`), ignore space change / all space (`worker.h:20-29`), detailed in-line
  differences (`mainwnd.h:91`). It has no merge output and no third pane. It can be driven from
  outside by `fcremote.exe [-w|--wait] <path1> <path2>` (`fcremote/fcremote.cpp:222-259`, UTF-16
  command line, channel version 2, portable-scoped channel names `fcremote.cpp:200-212`). There is
  no plug-in API entry to open it (`grep -i comparator src/plugins/shared/*.h` → nothing). → It is
  a good **side-by-side viewer** for "compare this version with that one" and for looking at
  *ours* vs *theirs*; it cannot resolve a conflict.
- **Viewer**: `CSalamanderGeneralAbstract::ViewFileInPluginViewer` (`spl_gen.h:1920`) opens a
  file in the internal viewer (`pluginSPL == NULL`) or a named viewer plug-in, optionally moving
  a temporary file into the disk cache (`useCache`) — usable for a historical version extracted
  to a temp file. Main thread only.
- **Editor**: no API to open a given file in the configured editor; `PostSalamanderCommand(SALCMD_EDIT)`
  (`spl_gen.h:610, 2307`) acts on the panel's focused item, so the route is
  `FocusNameInPanel` (`spl_gen.h:1573`) + `SALCMD_EDIT`, or a new append-only API (plug-in
  interface 110 → 111, a contract in `specs/449-*/contracts/`).
- **Show in panel**: `ChangePanelPath` / `FocusNameInPanel` (`spl_gen.h:1573-1590`).
- **Panel refresh after a worktree change**: `PostChangeOnPathNotification(path, TRUE)`
  (`spl_gen.h:1937`) — needed after checkout, discard, reset, stash, pull, merge, clean.
- **Recycle Bin**: the core's own setting `SALCFG_USERECYCLEBIN` / `SALCFG_RECYCLEBINMASKS`
  (`spl_gen.h:445-448`), readable by a plug-in; PictView deletes with `FOF_ALLOWUNDO`
  (`src/plugins/pictview/render1.cpp:3813`) — precedent for a plug-in using the Recycle Bin.
- **Replacing a user's file**: `src/common/salsafereplace.h` `SalReplaceWithTempW` (feature 105:
  "New code that replaces a user's file MUST use it") — applies if the plug-in ever writes a
  working-tree file itself (e.g. resolving a conflict in its own editor, writing `.gitignore`).
- **Clipboard**: `CopyTextToClipboardW` (`spl_gen.h:1854`).
- Standing rules (CLAUDE.md *Never lose the user's data*): a safety check **fails closed** (098);
  same-file decisions by identity (103); temp + replace (105); names never cut (097/098/101); UTF-8
  (WTF-8) paths (066).

### F5. Where SourceTree loses data or confuses — what to do better

1. Untracked files discarded/removed are deleted permanently (Recycle Bin request Won't Fix).
2. A hunk truncated in the display could not be staged; buttons switching from *lines* to *hunk*
   while scrolling staged a whole hunk by accident.
3. *Resolve using Mine/Theirs* is ambiguous and swapped in a rebase; it replaces the whole file.
4. *Push changes immediately* is easy to tick by accident and pushes without a second look.
5. *Force push* label runs `--force-with-lease` on Mac (good behaviour, misleading label); with
   background fetch the lease is defeated (F2-6).
6. *Keep staged changes* stash discarded changes (SRCTREE-3448) — a bug, but it shows stash
   options need tests.
7. Background fetch flickers modal windows — a background fetch must never show UI.
8. The old *Discard local changes* checkbox on checkout destroyed work in one click.

## Recommendations

### R-SAFE — the data-safety model (applies to every operation) — **MVP**

- **R-SAFE-1 Operation classes.** Every operation is tagged with one class, which decides its guard:
  - **C0 read-only** (log, diff, blame, search, fetch without prune): no guard.
  - **C1 local, reflog-recoverable** (commit, amend, reset soft/mixed, merge, rebase, cherry-pick,
    revert, branch create/rename, checkout without changes): no confirmation unless it rewrites
    commits already on a remote; journal entry with Undo.
  - **C2 local, recoverable only because the plug-in records it** (branch delete, tag delete,
    stash drop, stash pop after success, remote remove, fetch --prune): confirmation for unmerged/
    unique content; journal entry with the old SHA and a one-click restore.
  - **C3 local, not recoverable by git** (discard tracked changes, discard/clean untracked,
    reset --hard, checkout/restore a file from a commit over local changes, switch discarding
    changes, `stash push -u` of files then drop): confirmation with the **exact list** of what is
    lost, default button *Cancel*, and a **safety net** (R-SAFE-3) before the git command runs.
  - **C4 remote-changing** (push, push tags, delete remote branch/tag, force push): confirmation
    for anything but a plain fast-forward push of the current branch; force only with lease +
    includes; record the remote's old value for a re-push.
- **R-SAFE-2 Operation journal** (per repository, kept by the plug-in in its user-data folder, not
  in the repository): for every C1–C4 operation: time, operation, refs before/after (SHA), the
  safety-net handle. The window offers **Undo last operation** where the inverse is safe (C1/C2:
  `reset --keep` / `branch <name> <sha>` / `stash store <sha>` / `tag <name> <sha>`) and a
  **Recovery** view (journal + `HEAD` reflog) in Phase 2. Undo refuses (fails closed) when the
  ref moved since (compare-and-swap with `update-ref <ref> <new> <expected-old>`) or when the
  working tree has changes the inverse would overwrite.
- **R-SAFE-3 Safety net for C3.** Before a C3 operation the plug-in preserves what is about to be
  lost:
  - tracked changes → a snapshot commit `git stash create` (touches nothing), stored under a
    plug-in ref namespace (e.g. `refs/tandem/safety/<n>`) or as a normal stash entry — **see
    WF-Q03**; restorable with `stash apply <sha>`;
  - untracked files → moved to the **Recycle Bin** (not `git clean`); if the Recycle Bin cannot
    take a file (network drive, too large, disabled), the operation stops and asks again with
    "will be deleted permanently" (fails closed).
- **R-SAFE-4 Confirmation design.** Text names the operation, the branch/commit (short SHA +
  summary), the count and list of files or commits lost, and the way back ("can be undone from
  the journal" / "cannot be undone"). Default button *Cancel* for C3/C4-force/remote delete;
  the affirmative button carries the verb ("Discard 3 files", "Delete branch", "Force push"), not
  "OK"/"Yes". No "don't ask again" for C3/C4-force (WF-Q05).
- **R-SAFE-5 Preview-to-action consistency.** What a confirmation showed is what the operation
  does: the plug-in passes the SHAs and file list it displayed (`reset <sha>`,
  `--force-with-lease=<ref>:<sha>`, discard of exactly the listed paths, `update-ref` with the
  expected old value). If refs or status changed meanwhile (a background fetch, the backlog
  loop, another git), the operation is refused and the preview refreshed.
- **R-SAFE-6 Never delete `index.lock`** or other `*.lock` files automatically; a lock held by
  another process is reported ("another git process is working in this repository") with Retry.
  A "remove stale lock" action, if any, only after confirmation and only when no git process
  runs (WF-Q35).
- **R-SAFE-7 Published-history warning.** Operations that rewrite commits (amend, reset to an
  older commit, rebase, interactive rebase, squash) check whether any affected commit is
  contained in a remote-tracking branch (`branch -r --contains` / `rev-list --not --remotes`) and
  say so: "Commit abc1234 is already on origin/main. Rewriting it will require a force push."

### R-DAILY — the daily loop — **MVP**

- File Status view as in screenshot 2: *Staged* and *Unstaged* lists, per-row `+`/`−`, *Stage
  All / Stage Selected / Unstage All / Unstage Selected*, multi-select, keyboard (Space toggles
  stage state, Enter opens diff — keys are the UX agent's call). Untracked files are listed in
  *Unstaged* (as SourceTree) with a filter "show untracked / ignored".
- Diff of the selected file: unified, hunk headers with **Stage hunk / Unstage hunk / Discard
  hunk** buttons that never change meaning while scrolling (F5-2); line selection with **Stage
  lines / Unstage lines / Discard lines**. Line staging in **MVP** (it is the SourceTree feature
  people pick it for; the patch construction is the same as for hunks). Unstaging lines must
  work (SourceTree's gap).
- Partial staging is disabled, with a reason shown, when: whitespace is ignored in the view, the
  hunk is not fully loaded (large-diff truncation), the file is binary / LFS pointer / has a
  `textconv` or `working-tree-encoding` that makes the view differ from the bytes, the file is
  conflicted, or it is a submodule.
- Patches are built from the **raw bytes** of `git diff --no-color --no-ext-diff --no-textconv`
  output and applied with `git apply --cached [--reverse] --whitespace=nowarn --recount`; never
  decoded and re-encoded (72 non-UTF-8 files here, F3). Discard of hunks/lines = `git apply
  --reverse` on the working tree **after** the safety net.
- Commit message: one box with summary line + body (SourceTree style) or two fields (WF-Q11);
  guides at column 50 (summary) and 72 (body) in a fixed-width font; summary length counter;
  **message history** (last 20 per repository, dropdown); the draft survives closing the window,
  a failed commit (hook, error) and a switch to History; written to a temp file in UTF-8
  **without BOM** and passed with `-F`; `commit.template` pre-fills an empty box.
- Commit options: **Amend last commit** (loads the last message when the box is empty; warns per
  R-SAFE-7; message-only amend allowed with nothing staged), **Push after commit** checkbox
  (unticked by default, remembered per repository, the push it triggers is the normal guarded
  push), **Sign-off** (`--signoff`, Phase 2 or MVP — WF-Q12), **Skip hooks** (`--no-verify`,
  WF-Q13), **Author override** (Phase 2, WF-Q14). GPG/SSH signing follows the user's
  `commit.gpgsign` silently (git does it); a signing failure is shown with git's text.
- Commit with nothing staged: the button is disabled, with an offer "Stage all and commit"
  (WF-Q10). Hook output (pre-commit, commit-msg) is shown in the result panel; on failure the
  message is kept.

### R-SYNC — fetch, pull, push — **MVP**

- **Fetch**: toolbar button = `fetch --all` (all remotes) with the remembered options *Prune*
  (default per WF-Q16) and *Fetch all tags*; never `--prune-tags` (deletes local tags). Progress
  in the window, Cancel kills the process tree.
- **Background fetch**: opt-in or default-on per WF-Q15 (privacy claim: automatic network traffic
  → `PRIVACY.md` in the same change); interval default 10 min (SourceTree's), only while a Git
  window for that repository is open, never shows UI, never prompts for credentials
  (`GIT_TERMINAL_PROMPT=0`, credential helper non-interactive), backs off after failures, pauses
  while a foreground operation runs.
- **Ahead/behind** on the current branch (toolbar badges on Pull/Push as SourceTree) and for every
  local branch with an upstream in the sidebar (`for-each-ref --format=%(upstream:track)`).
- **Pull**: honour `pull.rebase` / `pull.ff` / `branch.<b>.rebase` when set; when unset and the
  branches diverged, ask once (merge / rebase / cancel) with "remember for this repository"
  (WF-Q17). Fast-forward when possible. Dirty working tree: carry if git allows, else offer
  autostash (`--autostash`) — never discard. A pull that stops in conflicts enters the conflict
  banner (R-CONFLICT).
- **Push**: toolbar = push current branch to its upstream; if it has none, the dialog proposes
  `origin/<same name>` with *Set upstream* ticked (`push -u`). Dialog (SourceTree style) for
  several branches and *Push all tags* (`--follow-tags` default / `--tags` optional, WF-Q19).
  Rejected non-fast-forward → explain and offer Pull, never auto-force.
- **Force push**: only with lease **and** includes, with the expected value the user saw:
  `push --force-with-lease=refs/heads/x:<sha> --force-if-includes`; hidden unless enabled in
  settings or offered after a rewrite (WF-Q18); refused for protected branch patterns (WF-Q20);
  confirmation lists the remote commits that will be dropped (`log <newtip>..origin/x`).

### R-BRANCH — branches, tags, stashes, remotes

- **Create** (MVP): from HEAD or from the selected commit/branch/tag; *Checkout after create*
  (default on); name validated with `check-ref-format --branch`.
- **Checkout** (MVP): local branch by double-click; remote branch → create a tracking branch of
  the same name (SourceTree dialog with editable name); if a local branch of that name exists,
  checkout it and offer a fast-forward pull, **never reset it** to the remote. Branch checked out
  in another worktree → refused with the worktree path. Tag/commit → detached HEAD with a notice
  and "Create branch here".
- **Checkout with local changes** (MVP): default = git's own behaviour (carry; when git refuses,
  show the conflicting files and offer *Stash and switch* (then optionally re-apply) or *Cancel*).
  No "discard and switch" in the first dialog (F5-8, WF-Q07).
- **Leaving a detached HEAD with orphan commits** (MVP): warn with the count and offer "Create
  branch" first.
- **Rename** (MVP local; remote rename = push new + delete old, Phase 2 — WF-Q22).
- **Delete local** (MVP): merged → simple confirmation; unmerged → state the number of commits
  that exist on no other branch or remote, confirm with *Delete anyway* (`-D`), journal records
  the tip (Undo). The current branch cannot be deleted.
- **Delete remote branch** (MVP): separate confirmation naming `origin/x`, refused for protected
  patterns; journal records the remote SHA (re-push to restore).
- **Merge** (MVP): into the current branch; options fast-forward if possible (default) / always
  create merge commit (`--no-ff`) / squash (`--squash`, Phase 2 — WF-Q24); message editable;
  dirty tree → stop and offer stash (git warns against merging with uncommitted changes, F2-4);
  preview "N commits will be merged; fast-forward possible: yes/no"; conflict prediction with
  `merge-tree --write-tree` (Phase 2).
- **Rebase** (non-interactive, MVP): "Rebase current branch onto X" — needed anyway because
  `pull --rebase` produces rebase states; R-SAFE-7 warning; dirty tree → autostash offer.
- **Interactive rebase** (Phase 2): SourceTree's "Reorder and amend" list (pick, reword, squash,
  fixup, drop, reorder by drag/keys) generated as a todo file through `GIT_SEQUENCE_EDITOR` —
  WF-Q25.
- **Cherry-pick** (MVP): one or several selected commits, oldest first; option `-x`; conflicts →
  banner with Continue/Skip/Abort.
- **Revert** (MVP): "Reverse commit" = `git revert`; merge commit → choose the mainline parent;
  option "do not commit" (`--no-commit`).
- **Reset current branch to this commit** (MVP): Soft / Mixed / Keep / Hard (WF-Q08 for *Keep*);
  dialog shows the commits that leave the branch and, for Hard, the files whose changes are lost
  and the untracked files that would be overwritten; Hard = C3 with safety net; Mixed default.
- **Tags** (MVP): lightweight / annotated (message); on selected commit; *Push tag* checkbox;
  delete local (journal) and remote (separate confirmation); push all tags.
- **Stashes** (MVP): save with message, *Include untracked* (`-u`), *Keep staged* (`--keep-index`),
  *Staged only* (`--staged`, Phase 2); list in the sidebar; select → stash diff (files + diff,
  untracked part included via the third parent); Apply (*delete after applying* = pop, kept when
  it conflicts), Drop with confirmation (journal → Undo `stash store`), Rename (Phase 2), Create
  branch from stash (Phase 2), stash individual files (`stash push -- <paths>`, Phase 2).
- **Remotes** (MVP add/edit URL/remove; journal stores the removed remote's config for Undo).
- **Clone / Init / Add existing** (MVP): clone with URL, target folder (validated, empty or
  absent), branch, *recurse submodules*, progress and Cancel (partial clone folder removed only if
  the plug-in created it); init in a folder (default branch name from `init.defaultBranch`).
- **Submodules** (Phase 2): show in sidebar, open submodule in a new tab, `submodule update
  --init --recursive`, status of submodule changes in File Status (marked, not stageable by
  lines). Adding submodules Later.
- **Git-flow** (Later; WF-Q27): needs the git-flow extension or a reimplementation.
- **Worktrees** (Phase 2): list, open in a tab, add/remove; this repo has 10 (F3).

### R-CONFLICT — conflicts — **MVP**

- Detect the in-progress state on every refresh: `MERGE_HEAD`, `rebase-merge/`, `rebase-apply/`,
  `CHERRY_PICK_HEAD`, `REVERT_HEAD`, `BISECT_LOG` via `git rev-parse --git-path` (worktree-safe).
- A **banner** across the window: "Merge of *feature-x* into *main* is in progress — 3 conflicted
  files" with **Continue** (enabled when no conflict is left; opens the commit box with git's
  prepared message), **Abort**, and for rebase/cherry-pick/revert **Skip** (confirm: "the changes
  of commit abc1234 will be left out") and the progress "commit 2 of 5".
- Conflicted files in their own group above Staged/Unstaged, with the conflict kind (both
  modified, deleted by us/them, added by both).
- Per file: **Keep version from <name>** / **Keep version from <name>** where the names are the
  branch names or "upstream main" / "your commit abc1234 'summary'", computed from the operation
  (handles the rebase swap, F2-5); delete/modify conflicts offer *Keep file* / *Delete file*.
  **Open in merge tool**: the user's `merge.tool` via `git mergetool --no-prompt --tool=<t> --
  <path>` (ignoring empty `cmd`, F3) or a tool configured in the plug-in; **Compare in File
  Comparator** (two-way view of the two sides, read-only); **Restart merge of this file**
  (`checkout -m`). **Mark resolved** = `git add`; refused with a question when the file still
  contains conflict markers (`diff --check`). Built-in three-way merge editor: Later (WF-Q29).
- Abort with uncommitted pre-existing changes: the confirmation says git may be unable to
  reconstruct them (F2-4); the plug-in prevents the case by refusing to start merge/rebase/
  cherry-pick on a dirty tree unless autostash is chosen.

### R-HISTORY — history and search

- **MVP**: log with graph (other research), branch filter *All branches / current*, *Show remote
  branches*, *Date / Ancestor order*; select commit → changed files → diff; commit details pane
  (SHA, parents as links, author, committer, dates, message); **Jump to** commit/branch/tag by
  name or SHA prefix; **Copy SHA / short SHA / summary / branch name**; **compare two commits**
  (select two rows → `diff a b`); **diff selected commit against working copy**; **file history**
  (*Log selected*, `log --follow`); search by **message** (`--grep -i`), **author**
  (`--author`), **SHA**; loading of the log incremental (3,053 commits here: trivial; 100k+
  elsewhere — paging).
- **Phase 2**: **content search** `-S` (string) and `-G` (regex) — asynchronous with Cancel
  (4.8 s measured); **blame** (*Annotate*) with jump to the commit of a line and "blame previous
  revision"; **create patch** (`format-patch` for commits, `diff --binary` for the working copy);
  **apply patch** (`apply --3way` / `am`); **archive** (`git archive --format=zip`, LFS files
  smudged only if the user asks); **save file at this revision**.
- **Later**: bisect, reflog browser beyond the Recovery view, custom actions.

### R-DIFF — the diff viewer

| Behaviour | Phase | Detail |
|-----------|-------|--------|
| Unified diff with hunk headers, line numbers old/new, +/− colours (light & dark) | MVP | SourceTree's pane is unified |
| Context lines 0–25 + "full file" | MVP | default 3 (git's); stage/discard needs ≥ 1 context unless `--unidiff-zero` |
| Ignore whitespace (`-w`) / ignore EOL (`--ignore-cr-at-eol`) | MVP | disables partial staging with a notice |
| Tab width | MVP | setting, default 4 (WF-Q31) |
| Show whitespace / EOL markers | MVP | "only line endings changed" banner when a file differs only by CR (common with autocrlf) |
| Word / character-level highlight in changed lines | Phase 2 | own intra-line diff of paired lines |
| Side-by-side view | Phase 2 built-in; MVP via *Compare in File Comparator* | |
| Syntax colouring | Later | |
| Binary files | MVP | "Binary file changed (12,345 → 12,401 bytes)"; open old/new in viewer |
| Images | Phase 2 | old/new preview side by side (WIC rendering or PictView via `ViewFileInPluginViewer`) |
| Large diff | MVP | threshold (e.g. 5,000 lines or 1 MiB per file — WF-Q32): "Large diff (N lines). Show anyway"; partial staging only on fully loaded hunks; files of a commit loaded lazily (1.7 M-line commit, F3) |
| LFS | MVP | pointer diff shown as "LFS object: oid a → b, size x → y" with *Show content* (smudged via `git lfs smudge` / `cat-file --filters`); no line staging |
| Encoding | MVP | BOM → that encoding; valid UTF-8 → UTF-8; else the code page chosen in settings (default ACP), per-file override "Show as…"; `working-tree-encoding` attribute respected; staging bytes untouched |
| Renames / copies | MVP | `-M` rename detection, "renamed from x (95 %)" |
| Submodule changes | Phase 2 | "Submodule commit a → b" |
| Mode changes | MVP | "File mode 100644 → 100755" |

### R-INTEGRATION — Tandem Commander — **MVP** unless noted

- **Open in viewer** (F3 key semantics, WF-Q33): working-tree file directly; historical version
  extracted to a temp file (name kept, read-only attribute) and opened via
  `ViewFileInPluginViewer(..., useCache=TRUE)`.
- **Open in editor** (F4): working-tree file only; needs a new API (contract) or the panel route.
- **Show in panel**: switch the source panel to the file's folder and focus it.
- **Compare in File Comparator**: two versions (working vs HEAD, commit vs parent, ours vs
  theirs) via temp files and `fcremote.exe`; temp files deleted when the comparator closes (the
  `-w` wait mode) or on plug-in unload.
- **Open terminal in repository root** (toolbar *Terminal* as SourceTree) — which terminal is
  WF-Q34; **Explorer** = open the folder in a Tandem Commander panel (the file manager *is* the
  explorer) with Windows Explorer as a secondary item.
- **Copy path**: relative to repository root, absolute, file name.
- After every operation that changed the working tree: `PostChangeOnPathNotification(root, TRUE)`.

### R-PHASES — phase decomposition

| Phase | Operations | Reasoning |
|-------|-----------|-----------|
| **MVP** (daily driver) | Open/clone/init/add repository; File Status with file/hunk/**line** stage, unstage, discard (with safety net and Recycle Bin); unified diff viewer (context, ignore whitespace, binary, LFS pointer, encodings, large-diff guard); commit with summary/body, guides, history, amend, push-after-commit; fetch (all, prune, tags), pull (merge/rebase/ff), push (current, upstream, tags, several branches), ahead/behind, background fetch (per WF-Q15); branches create/checkout (local, remote→tracking, detached)/rename/delete local & remote; merge (ff/no-ff); non-interactive rebase; cherry-pick; revert; reset soft/mixed/keep/hard; tags; stashes (save/apply/pop/drop/view); remotes add/edit/remove; conflict banner, conflicted list, keep-side, external merge tool, File Comparator view, mark resolved, continue/skip/abort; history browse, commit details, compare two commits, against working copy, file history, search by message/author/SHA, jump to, copy SHA; integration (viewer, editor, panel, File Comparator, terminal, copy path); operation journal with Undo; force-with-lease (guarded, WF-Q18) | Everything a developer does every day without opening a terminal; a client that cannot resolve a conflict or recover from a mistake is not a daily driver. Line staging is included because it is the reason people choose SourceTree. |
| **Phase 2** | Interactive rebase; squash merge; content search `-S/-G`; blame; side-by-side diff; word diff; image diff; create/apply patch; archive; stash staged-only, rename, branch-from-stash, per-file stash; remote branch rename; submodules (view/update/init); worktrees; `.gitignore` editor actions (ignore file / extension / folder), stop tracking; Clean untracked (bulk, preview, Recycle Bin); Recovery view (journal + reflog); conflict prediction before merge; sign-off / author override if not MVP | Valuable but not needed every day, or larger self-contained UIs |
| **Later** | Built-in three-way merge editor; syntax colouring; Git-flow; bisect; subtrees; custom actions; pull-request integration; submodule add/remove; LFS lock/unlock UI (LFS research decides) | Large effort or niche |

### R-JOURNEYS — user journeys with acceptance scenarios

**J1 — Review and commit part of my changes (P1, MVP).**
1. Given a repository with two modified files and one untracked file, When the Git window opens
   on File Status, Then *Unstaged files (3 files)* lists them with modified/untracked glyphs and
   *Staged files (0 files)* is empty.
2. Given file A selected, When the user clicks *Stage hunk* on its second hunk, Then only that
   hunk moves to the staged diff of A and A appears in both lists.
3. Given lines 10–12 of a hunk selected (two `+`, one `−`), When *Stage lines* is used, Then
   `git diff --cached` contains exactly those three changes and the unstaged diff the rest.
4. Given staged lines, When the user selects them in the staged diff and clicks *Unstage lines*,
   Then they return to the unstaged diff byte for byte.
5. Given a CRLF file under `core.autocrlf=true` or a file in code page 1250, When lines are
   staged and committed, Then the committed blob equals what `git add -p` would have produced
   (no EOL or encoding change in untouched lines).
6. Given a summary of 58 characters, When typing, Then the counter shows 58 and the part past
   column 50 is marked; When *Commit* is pressed, Then the commit is created with the message as
   typed (UTF-8, no BOM, `#` lines kept).
7. Given a pre-commit hook that fails, When committing, Then the hook output is shown, no commit
   exists and the message box still holds the message.

**J2 — Throw away a change safely (P1, MVP).**
1. Given a modified tracked file, When *Discard* is chosen, Then a confirmation lists the file,
   states the changes go to a recoverable snapshot, has *Cancel* as default; When confirmed, Then
   the file equals HEAD and the snapshot appears in the journal with *Restore*.
2. Given an untracked file, When it is discarded, Then it is in the Recycle Bin with its original
   path; Given the Recycle Bin cannot take it, Then the plug-in asks again saying "permanently".
3. Given a hunk selected, When *Discard hunk* is confirmed, Then only that hunk disappears from
   the working file and the journal can restore the pre-discard file.

**J3 — Sync with the team (P1, MVP).**
1. Given the branch is 2 behind and 0 ahead, When *Pull* is pressed, Then it fast-forwards without
   a question and the Pull badge clears.
2. Given 1 ahead and 3 behind and no `pull.rebase` config, When *Pull* is pressed, Then the user
   chooses Merge or Rebase (optionally remembered) and nothing changes on Cancel.
3. Given a new local branch without upstream, When *Push* is pressed, Then the dialog proposes
   `origin/<name>` with *Set upstream* ticked and after the push ahead/behind shows 0/0.
4. Given the push is rejected as non-fast-forward, Then the message explains it and offers Pull;
   no force push happens.
5. Given background fetch on, When the interval elapses, Then the badges update and no window,
   dialog or credential prompt appears.

**J4 — Switch branches with work in progress (P1, MVP).**
1. Given uncommitted changes that do not touch files differing between the branches, When
   checking out another branch, Then the switch happens and the changes are carried.
2. Given changes in a file that differs, Then the switch is refused by git and the dialog lists
   the files and offers *Stash and switch* / *Cancel*; no option discards silently.
3. Given `origin/feature` with no local branch, When it is double-clicked, Then a local
   `feature` tracking `origin/feature` is created and checked out.
4. Given branch X checked out in another worktree, When X is checked out, Then the plug-in shows
   "X is checked out in <path>" and does nothing.

**J5 — Undo a mistake (P1, MVP).**
1. Given a commit just made, When *Reset current branch to* its parent with *Mixed*, Then the
   commit is gone from the branch, the changes are unstaged, and *Undo* in the journal restores
   the commit.
2. Given uncommitted changes, When *Hard* reset is chosen, Then the dialog lists the commits and
   the files that will lose changes, default *Cancel*; after confirming, the journal holds a
   safety snapshot that restores those changes.
3. Given an unmerged branch, When deleted, Then the confirmation states "2 commits exist only on
   this branch"; after *Delete anyway*, *Undo* recreates it at the same SHA.

**J6 — Resolve a conflict (P1, MVP).**
1. Given a merge of `feature` into `main` stops in conflicts, Then a banner names the merge, the
   conflicted files are grouped, and *Continue* is disabled.
2. Given a `pull --rebase` conflict, When the user picks *Keep version from your commit*, Then
   the file holds the user's commit's version (not the upstream's), i.e. the rebase swap is
   handled.
3. Given a file still containing `<<<<<<<`, When *Mark resolved*, Then the plug-in warns and asks.
4. Given all files resolved, When *Continue*, Then the merge commit is created with git's
   prepared message (editable) / the rebase proceeds to the next commit.
5. Given *Abort*, Then the pre-operation state is restored and the banner disappears.

**J7 — Force-push after rewriting my own branch (P2 within MVP if enabled).**
1. Given an amended commit already on `origin/x`, Then the push is rejected and the plug-in offers
   *Force push (safe)* naming the remote commit(s) that will be replaced.
2. Given another person pushed to `origin/x` after the user's last fetch, When the safe force push
   runs, Then it is rejected (lease/includes) and nothing on the remote changes.
3. Given `x` matches a protected pattern, Then force push is not offered.

**J8 — Stash and come back (P2, MVP).** Save with message and untracked files → working tree
clean, untracked files gone from disk and visible in the stash diff → *Apply (delete after)* →
files back, entry removed; on conflict the entry stays and the user is told.

**J9 — Investigate history (P2, MVP).** Select a commit → files → diff; select two commits →
diff between; *Log selected* on a file → its history across renames; search "SalReplace" in
messages; *Jump to* `v0.3.0`; *Copy SHA*.

**J10 — Clone and open (P2, MVP).** URL + folder → progress → the new repository opens in a tab;
Cancel removes the folder the plug-in created and nothing else.

**J11 — Cherry-pick / revert (P3, MVP).** Pick three commits → applied oldest first; conflict on
the second → banner with Skip; revert a merge → mainline asked.

**J12 — Look at a file from another time (P3, MVP).** From a commit's file list: *View* opens it
in the viewer; *Compare with working copy* opens the File Comparator; *Show in panel* focuses the
working file.

## Candidate requirements

Safety
- **WF-R01** Every operation that changes refs, the index or the working tree MUST be recorded in a per-repository operation journal with the before/after SHAs of the refs it changed.
- **WF-R02** The Git window MUST offer *Undo* for the last journaled C1/C2 operation and MUST refuse it, with the reason, when the affected ref moved since or the working tree holds changes the undo would overwrite.
- **WF-R03** Discarding changes of tracked files (file, hunk, lines), a hard reset and restoring a file from a commit over local changes MUST first preserve the current content in a restorable snapshot; if the snapshot cannot be made, the operation MUST NOT run.
- **WF-R04** Discarding untracked files MUST move them to the Recycle Bin; when that is impossible the plug-in MUST ask again with a confirmation that says the deletion is permanent.
- **WF-R05** Every confirmation of a C3 or C4-force operation MUST list what will be lost (files, commits, remote commits), name its way back or say it has none, and MUST have *Cancel* as the default button.
- **WF-R06** The operation MUST act on exactly the SHAs and paths its confirmation displayed; if they changed meanwhile, it MUST be refused and the preview refreshed.
- **WF-R07** The plug-in MUST NOT delete any `*.lock` file in the repository without an explicit user action.
- **WF-R08** Operations that rewrite commits contained in a remote-tracking branch MUST warn before running that a force push will be needed.
- **WF-R09** The commit message draft MUST survive closing the window, switching views, and a failed commit.

Working copy and commit
- **WF-R10** The File Status view MUST show staged and unstaged (incl. untracked) files with counts, per-row stage/unstage controls and *Stage All / Stage Selected / Unstage All / Unstage Selected*.
- **WF-R11** The diff view MUST allow staging, unstaging and discarding a single hunk.
- **WF-R12** The diff view MUST allow staging, unstaging and discarding a selection of lines, and staged lines MUST be unstageable the same way.
- **WF-R13** Partial staging MUST leave every byte outside the selected lines unchanged, including line endings under `core.autocrlf` and non-UTF-8 content.
- **WF-R14** Partial staging MUST be disabled, with a visible reason, for binary, LFS, conflicted, submodule and not fully loaded content and while whitespace is ignored in the view.
- **WF-R15** Hunk and line action buttons MUST NOT change their meaning while the diff is scrolled.
- **WF-R16** The commit box MUST show guides at column 50 (summary) and 72 (body) and a summary length counter.
- **WF-R17** The commit box MUST offer the last 20 messages of the repository.
- **WF-R18** The plug-in MUST pass the commit message to git as UTF-8 without BOM, unchanged.
- **WF-R19** *Amend last commit* MUST load the last message into an empty box and allow a message-only amend.
- **WF-R20** *Push after commit* MUST be off by default and remembered per repository.
- **WF-R21** Hook output MUST be shown when a hook fails or prints, and a failed commit MUST leave the index and message as they were.

Sync
- **WF-R22** *Fetch* MUST fetch all remotes with the remembered prune and tags options and MUST NOT prune local tags.
- **WF-R23** Background fetch MUST never show a window, prompt for credentials or run while a foreground operation runs.
- **WF-R24** The window MUST show ahead/behind counts for the current branch and for each local branch with an upstream.
- **WF-R25** *Pull* MUST honour `pull.rebase` / `pull.ff` / `branch.*.rebase`; when they are unset and the branches diverged, it MUST ask merge or rebase.
- **WF-R26** *Push* of a branch without upstream MUST propose the same name on `origin` with *Set upstream* ticked.
- **WF-R27** A rejected push MUST NOT be retried with force automatically.
- **WF-R28** A force push MUST use `--force-with-lease=<ref>:<sha shown>` together with `--force-if-includes`, and MUST NOT be offered for protected branch patterns.
- **WF-R29** Long operations (fetch, pull, push, clone, content search) MUST show progress and be cancellable.

Branches, tags, stashes, remotes
- **WF-R30** The user MUST be able to create a branch from HEAD or from any selected commit, branch or tag, with *checkout after create*.
- **WF-R31** Checking out a remote branch MUST create (or reuse, never reset) a local tracking branch.
- **WF-R32** Checking out with conflicting local changes MUST list the files and offer *Stash and switch* or *Cancel*; the first dialog MUST NOT offer to discard.
- **WF-R33** Checking out a branch used by another worktree MUST be refused naming the worktree.
- **WF-R34** Leaving a detached HEAD with commits on no branch MUST warn with the count and offer to create a branch.
- **WF-R35** Deleting an unmerged local branch MUST state how many commits exist only on it and require a separate *Delete anyway*.
- **WF-R36** Deleting a remote branch or tag MUST have its own confirmation naming the remote ref.
- **WF-R37** Merge MUST offer fast-forward-if-possible and always-create-merge-commit, an editable message, and MUST NOT start on a dirty working tree without stash/autostash.
- **WF-R38** Rebasing the current branch onto another (non-interactive) MUST be available.
- **WF-R39** Cherry-pick MUST apply several selected commits oldest first.
- **WF-R40** Revert of a merge commit MUST ask for the mainline parent.
- **WF-R41** Reset MUST offer Soft, Mixed and Hard (and Keep if chosen) with a one-line explanation each, Mixed as default, and show the commits that leave the branch.
- **WF-R42** Tags MUST be creatable lightweight or annotated, pushable, and deletable locally and remotely.
- **WF-R43** Stash MUST support a message, include-untracked and keep-staged; apply, pop (entry kept on conflict), drop with confirmation, and viewing the stash diff including its untracked files.
- **WF-R44** Remotes MUST be addable, editable and removable.
- **WF-R45** Clone, init and add-existing MUST be available; a cancelled clone MUST remove only the folder the plug-in created.

Conflicts
- **WF-R46** A merge, rebase, cherry-pick or revert in progress MUST be shown by a banner with *Continue*, *Abort* and (where git allows) *Skip*, also when it was started outside the plug-in.
- **WF-R47** Conflicted files MUST be listed separately with their conflict kind.
- **WF-R48** Keep-side actions MUST be labelled with the branch or commit they keep, correctly for rebase (swapped ours/theirs).
- **WF-R49** The plug-in MUST open the user's configured merge tool for a conflicted file and MUST treat a tool with an empty command as not configured.
- **WF-R50** *Mark resolved* MUST warn when the file still contains conflict markers.
- **WF-R51** The two sides of a conflict MUST be viewable side by side in the File Comparator.

History
- **WF-R52** Selecting a commit MUST show its changed files and the diff of the selected file, loaded per file.
- **WF-R53** The user MUST be able to compare two selected commits and a commit against the working copy.
- **WF-R54** File history MUST follow renames.
- **WF-R55** History MUST be searchable by message, author and SHA; *Jump to* MUST accept a branch, tag or SHA prefix.
- **WF-R56** The user MUST be able to copy the full and short SHA of a commit.

Diff viewer
- **WF-R57** The diff view MUST support context lines, ignore-whitespace and a tab-width setting.
- **WF-R58** A file diff above the large-diff threshold MUST be replaced by a notice with *Show anyway*.
- **WF-R59** Binary changes MUST show old and new sizes; LFS pointer changes MUST show oid and size changes with an option to show content.
- **WF-R60** Text MUST be shown in its detected encoding (BOM, UTF-8, else the configured code page) with a per-file override.
- **WF-R61** A file whose only change is line endings MUST be identified as such.

Integration
- **WF-R62** A file (working or historical version) MUST be openable in Tandem Commander's viewer.
- **WF-R63** A working-tree file MUST be openable in the editor and showable focused in a panel.
- **WF-R64** Two versions of a file MUST be openable in the File Comparator.
- **WF-R65** A terminal MUST be openable in the repository root.
- **WF-R66** After an operation that changed the working tree, Tandem Commander's panels MUST be notified of the change.
- **WF-R67** The window MUST refresh when the repository is changed by another process (another git, the backlog loop, an editor).

## Risks and traps

1. **Concurrent writers** (F3): the backlog loop, the backlog app's compare-and-swap of `main`
   (feature 371) and agents commit in this repository. A preview-then-act gap, a cached status or
   an automatic lock removal can act on stale data. → R-SAFE-5, R-SAFE-6, WF-R67. A checkout or
   reset in the primary tree during a backlog run breaks the run (the loop expects its branch);
   the plug-in cannot know the project's lock unless told (WF-Q36).
2. **Background fetch + lease** (F2-6): a plain `--force-with-lease` is defeated by the plug-in's
   own background fetch. → explicit expected SHA + `--force-if-includes`.
3. **ours/theirs swap in rebase** (F2-5): wrong labels destroy the user's own commit's version.
4. **`reset --hard` overwrites untracked files** in the way (F2-3) — the preview must list them;
   the safety net must include them (Recycle Bin copy) or the reset must refuse.
5. **Branch delete removes its reflog** (F2-2) — Undo depends entirely on the journal.
6. **Partial staging byte fidelity**: autocrlf (11,261 CRLF files), 72 non-UTF-8 files, missing
   final newline (`\ No newline at end of file`), `apply.whitespace=fix` in user config, `textconv`,
   `working-tree-encoding`, `filter=lfs`. Decoding to UTF-16 for display and re-encoding to build
   a patch would corrupt files. Needs saltests on a pure patch builder (header-only under
   `src/common/` per the project's working method) and a probe on real repositories.
7. **User git config can break parsing or change behaviour**: `color.ui=always`, `diff.noprefix`,
   `diff.external`, `core.pager`, `log.showSignature`, `commit.verbose`, `diff.mnemonicPrefix`,
   `core.quotePath`; the git-driving research must pin these per command (`-c` overrides,
   `--no-ext-diff`, `--no-color`, `-z`).
8. **Huge commits** (1.7 M changed lines here): loading all diffs of a commit eagerly hangs the UI.
9. **Hooks**: Git for Windows runs hooks through its `sh`; a hook can be slow, interactive, or
   open a window; commits must run off the UI thread and be cancellable (killing the process tree).
10. **Credential prompts** in the background (wincred / GCM) — a background fetch must not pop a
    login window (WF-R23).
11. **Worktrees** (10 here): refs and stashes are shared; a stash dropped from another worktree's
    window disappears here; branch checkout/delete refused when used elsewhere; `.git` may be a
    file (`gitdir:`) in a worktree or submodule — use `rev-parse --git-path`.
12. **Merge abort data loss** (F2-4) — prevented by refusing a dirty start.
13. **Recycle Bin limits**: network/removable drives and very large files bypass it; long paths
    (> MAX_PATH) are a known `SHFileOperation` weak spot — `IFileOperation` handles them; the
    project's rule "a safe-to-delete check fails closed" (098) applies.
14. **Project rules that apply**: UTF-8/WTF-8 names everywhere (066) — git paths are UTF-8 with
    `core.quotePath=false` / `-z`; never cut a path (097/098/101); `SalReplaceWithTempW` for any
    file the plug-in itself writes in the working tree (105); `PRIVACY.md` in the same change for
    any network communication (background fetch, avatars) and anything stored (journal, message
    history, snapshots); UI strings → `.slt` refresh in the same feature; plug-in ABI append-only
    if an editor/compare API is added; WebView2 rules if any part is web-rendered.
15. **Snapshots inside the repository** (`refs/tandem/...` or stash entries) are visible to other
    tools, are pushed by `push --mirror`, and keep objects alive — they need a retention rule
    (WF-Q03, WF-Q04).
16. **SourceTree side by side**: `.git/sourcetreeconfig.json` exists here; both clients write the
    same repository — no shared state should be assumed, and the plug-in must not rewrite
    SourceTree's config entries (`mergetool.sourcetree.*`).
17. **Measured numbers are from one machine and one repository**; a 100k-commit repository or a
    network drive will be slower — thresholds should be settings.

## Open questions for the clarify phase

### WF-Q01 — Line staging in the MVP
**Question**: Must staging, unstaging and discarding of selected lines be in the first release, or only hunks?
**Why it matters**: Line staging is SourceTree's signature feature and the riskiest code (byte fidelity); it shapes the diff view's selection model.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Hunks and lines in MVP | Daily-driver parity with SourceTree; requires the pure patch builder + saltests + probes from the start |
| B | Hunks in MVP, lines in Phase 2 | Smaller first release; users fall back to a terminal for partial hunks |
| C | Whole files only in MVP | Far simpler; not a SourceTree replacement |

### WF-Q02 — Where discarded tracked changes go
**Question**: When the user discards changes of a tracked file (or a hunk/lines), how must the lost content be preserved?
**Why it matters**: Git cannot recover discarded worktree changes; the project rule is "never lose the user's data".
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Snapshot via `git stash create` kept by the plug-in (see Q03), restorable from the journal | Exact, cheap, works for hunks; invisible to Windows users outside the plug-in |
| B | Copy the current file to the Recycle Bin before restoring it | Windows-native undo; restoring a hunk discard brings back the whole file version; Recycle Bin limits |
| C | Both A and B | Belt and braces; more clutter |
| D | No preservation, confirmation only (SourceTree) | Simplest; contradicts the project's standing rule |

### WF-Q03 — Where safety snapshots live
**Question**: If snapshots are git commits (Q02 A/C), where are they kept?
**Why it matters**: Refs inside the repository are visible to other tools and keep objects from garbage collection.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Private refs `refs/tandem/safety/<n>` (not pushed by normal push, hidden from the branch list) | Survive gc while the ref exists; need a retention rule (Q04); visible to `git for-each-ref` |
| B | Normal stash entries ("Tandem: before discard of x") | Visible and restorable in any client; clutters the stash list, can be dropped by accident |
| C | Only the SHA in the plug-in's journal (dangling commit) | Nothing in the repository; gc may prune it after 2 weeks (`gc.pruneExpire`) |

### WF-Q04 — Snapshot and journal retention
**Question**: How long are safety snapshots and journal entries kept?
**Why it matters**: Unlimited retention grows the repository; too short loses the safety net.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 30 days or the last 50 per repository, whichever keeps more; setting | Matches git's unreachable-reflog horizon |
| B | Until the user clears them | Never surprising; can grow |
| C | Session only | Little value after a restart |

### WF-Q05 — "Don't ask again" on confirmations
**Question**: May the user switch off confirmations?
**Why it matters**: Frequent confirmations train users to click through; switching them off removes the guard.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Only for C1/C2 confirmations that have Undo (e.g. merged-branch delete, stash drop); never for C3 or force/remote delete | Fewer dialogs where undo exists |
| B | Never | Safest; more clicks |
| C | For every confirmation | SourceTree-like freedom; risk |

### WF-Q06 — Recycle Bin for untracked files
**Question**: Must discarded/cleaned untracked files always go to the Recycle Bin, or follow the core's *Use Recycle Bin* setting (`SALCFG_USERECYCLEBIN`, possibly off or mask-limited)?
**Why it matters**: The core setting may be off for speed; untracked files have no other copy.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always the Recycle Bin for Git discards, independent of the core setting; permanent only after a second confirmation | Strongest protection |
| B | Follow the core setting | Consistent with Delete (F8); may delete permanently |
| C | Plug-in setting, default Recycle Bin | Flexible |

### WF-Q07 — Checkout with conflicting local changes
**Question**: What does the checkout dialog offer when git refuses because of local changes?
**Why it matters**: SourceTree's old "Discard local changes" checkbox destroyed work.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | *Stash and switch* (re-apply after: optional) or *Cancel*; discard only via the normal Discard with safety net | No one-click loss |
| B | A plus *Discard and switch* behind a second confirmation (with snapshot) | Faster for experts |
| C | *Cancel* only | Simplest; annoying |

### WF-Q08 — Reset modes offered
**Question**: Which reset modes appear in "Reset current branch to this commit"?
**Why it matters**: *Keep* is a safe alternative to *Hard* that SourceTree lacks.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Soft, Mixed (default), Keep, Hard | Better safety; one more term to explain |
| B | Soft, Mixed, Hard (SourceTree) | Familiar |
| C | Soft, Mixed only; Hard hidden behind a setting | Safest; less capable |

### WF-Q09 — Hard reset guard strength
**Question**: Is a confirmation with the loss list + snapshot enough for Hard reset, or must the user also type/tick something?
**Why it matters**: Hard reset is the classic data-loss operation.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Confirmation with lists, *Cancel* default, snapshot taken | Recoverable anyway thanks to the snapshot |
| B | Additionally a checkbox "I understand uncommitted changes will be discarded" | Slower, more deliberate |
| C | Type the branch name | Strong; unusual on Windows |

### WF-Q10 — Commit with nothing staged
**Question**: What happens when the user presses Commit with nothing staged?
**Why it matters**: Common workflow difference between clients (git gui asks to stage all).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Button disabled; separate *Stage all and commit* action/shortcut | Explicit |
| B | Ask "Stage all modified files and commit?" | Convenient; may commit unintended files |
| C | Always commit all tracked changes (no staging area) | Simplest; not SourceTree-like |

### WF-Q11 — Commit message box form
**Question**: One multi-line box (SourceTree) or separate Summary field + Description box (GitHub Desktop)?
**Why it matters**: Affects the 50/72 guides, history and the layout of the File Status view.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One box, first line = summary, guides at 50 (line 1) and 72 | Closest to SourceTree |
| B | Two fields | Clearer summary rules; differs from the reference |

### WF-Q12 — Sign-off
**Question**: Is `--signoff` (Signed-off-by trailer) needed, and in which phase?
**Why it matters**: Required by some projects (DCO); SourceTree for Windows lacks it.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP checkbox in commit options, remembered per repository | Trivial to implement |
| B | Phase 2 | |
| C | Not offered | |

### WF-Q13 — Skip hooks
**Question**: Should the commit offer *Skip hooks* (`--no-verify`)?
**Why it matters**: Bypassing hooks can commit what a team's checks forbid; SourceTree offers it.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, in commit options, not remembered (off for every commit) | Parity, low risk of forgetting it on |
| B | Yes, remembered | Risk of silently skipping checks |
| C | No | |

### WF-Q14 — Author override
**Question**: Should a commit allow a different author (`--author`) and per-repository user name/e-mail?
**Why it matters**: Useful for work/personal identities; config writes to the repository.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per-repository identity in repository settings (`git config --local user.*`) in MVP; per-commit author override Phase 2 | Covers the common need |
| B | Both in MVP | |
| C | Neither (use global git config) | |

### WF-Q15 — Background fetch default
**Question**: Is background fetch on by default, and at what interval?
**Why it matters**: Automatic network traffic is a public privacy claim (`PRIVACY.md`); without it ahead/behind is stale.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Off by default; opt-in per repository or globally; interval 10 min when on | Privacy claim simple ("only when you ask or enable it") |
| B | On by default, 10 min, only while the window is open | SourceTree behaviour; `PRIVACY.md` must describe it |
| C | Never (manual fetch only) | Simplest |

### WF-Q16 — Fetch prune default
**Question**: Does *Fetch* prune deleted remote branches by default?
**Why it matters**: 453 remote-tracking refs here; pruning keeps the list sane; local branches are never touched.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Honour `fetch.prune`; if unset, prune on (setting) | Clean lists |
| B | Off unless ticked | git's default |

### WF-Q17 — Pull strategy when diverged and unconfigured
**Question**: What does Pull do when branches diverged and no `pull.rebase`/`pull.ff` config exists?
**Why it matters**: Git refuses; the client must choose.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask Merge / Rebase / Cancel, with "remember for this repository" (writes nothing to git config; plug-in setting) | Explicit, safe |
| B | Always merge (SourceTree default) | Merge commits in history |
| C | Always rebase | Linear history; rewrites local commits |
| D | Write the answer into `git config pull.rebase` | Consistent with terminal use; changes the repository config |

### WF-Q18 — Force push availability
**Question**: Is force push available in the MVP, and how is it reached?
**Why it matters**: Needed after amend/rebase of a pushed branch; the most dangerous remote operation.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, only lease + includes with the shown SHA; offered after a rejected push or in the push dialog when enabled in settings (default enabled for non-protected branches) | Usable and guarded |
| B | Hidden until a setting "Allow force push" is on (SourceTree) | Safer default |
| C | Not offered | Users need a terminal after any rewrite |

### WF-Q19 — Tags on push
**Question**: Which tags does a normal push send?
**Why it matters**: `--tags` pushes every local tag, including experiments; `--follow-tags` only annotated tags reachable from pushed commits.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Only tags explicitly selected or *Push all tags* ticked; `push.followTags` honoured | Predictable |
| B | Always `--follow-tags` | Releases tagged automatically |
| C | Always `--tags` | Risky |

### WF-Q20 — Protected branches
**Question**: Should the plug-in protect branch name patterns (e.g. `main`, `master`, `release/*`) from force push and remote delete?
**Why it matters**: Server-side protection may not exist.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, editable list per repository, default `main;master;develop;release/*` | Prevents the worst mistake |
| B | No, rely on the server | |

### WF-Q21 — Rewriting published commits
**Question**: When amend/reset/rebase would rewrite commits already on a remote, warn or refuse?
**Why it matters**: Rewriting shared history disrupts others.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn with the commit list and continue on confirmation | Flexible |
| B | Refuse for protected branches, warn otherwise | Stricter |

### WF-Q22 — Remote branch rename
**Question**: Must *Rename branch* also rename the remote branch (push new, delete old, set upstream)?
**Why it matters**: Common need; a remote delete is involved.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2, as an explicit checkbox with the remote-delete confirmation | |
| B | MVP | |
| C | Never (local only) | |

### WF-Q23 — Delete remote branch from the local delete dialog
**Question**: Should deleting a local branch offer "also delete the remote branch" (SourceTree)?
**Why it matters**: Convenience versus accidental remote deletion.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, unticked by default, with its own confirmation line | Parity |
| B | No; remote delete only from the remote branch's menu | Safer |

### WF-Q24 — Squash merge
**Question**: Is `merge --squash` in the MVP?
**Why it matters**: Some teams squash; squash leaves the branch looking unmerged (delete then needs `-D`).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2 | MVP smaller |
| B | MVP | |

### WF-Q25 — Interactive rebase scope
**Question**: Which phase and which actions for interactive rebase?
**Why it matters**: Large UI; SourceTree's version has many bug reports.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2: pick, reword, squash, fixup, drop, reorder; edit-stop Later | Covers 90 % of use |
| B | MVP with all actions | Larger MVP |
| C | Later / never | |

### WF-Q26 — Autostash
**Question**: For pull/rebase/merge on a dirty tree, should the plug-in autostash automatically or ask?
**Why it matters**: Autostash re-application can conflict (git warns).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask each time ("Stash changes, run, re-apply"), remember per repository | Transparent |
| B | Always autostash silently | Convenient; surprising conflicts |
| C | Refuse on a dirty tree | Safest; more clicks |

### WF-Q27 — Git-flow
**Question**: Is Git-flow (SourceTree toolbar button) in scope?
**Why it matters**: Requires the git-flow extension or a reimplementation; the toolbar slot exists in the reference.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Later; toolbar button omitted until then | Smaller scope |
| B | Phase 2 via installed `git flow` extension | Extra dependency |
| C | Never | |

### WF-Q28 — Submodules scope
**Question**: What submodule support is needed and when?
**Why it matters**: Submodule states complicate File Status, checkout and clone.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: show submodule changes read-only and clone with `--recurse-submodules`; Phase 2: list, open, update/init; Later: add/remove | Safe baseline |
| B | Full support in MVP | |
| C | Ignore submodules | Broken views in repos that use them |

### WF-Q29 — Merge tool
**Question**: Which tool resolves conflicts?
**Why it matters**: A built-in three-way editor is a large project; the File Comparator is two-way and read-only.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: keep-side actions + external tool (git's `merge.tool` or plug-in setting) + File Comparator view; built-in three-way editor Later | Practical |
| B | Extend the File Comparator into a three-way merge tool (separate feature) | Native experience; large |
| C | Built-in editor in the Git window in MVP | Very large MVP |

### WF-Q30 — Keep-side granularity
**Question**: Must "keep version from X" also be available per conflict block (not only per whole file)?
**Why it matters**: SourceTree replaces the whole file; per-block choice needs a conflict-aware view.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Whole file in MVP; per block with the built-in merge editor (Later) | |
| B | Per block in MVP (conflict hunks in the diff view with "use this side") | Bigger MVP |

### WF-Q31 — Diff defaults
**Question**: Defaults for context lines and tab width?
**Why it matters**: Look of every diff.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 3 context lines, tab width 4, settings per user | git's / common defaults |
| B | Tab width 8 (git's terminal) | |

### WF-Q32 — Large-diff threshold
**Question**: Above what size is a file diff replaced by "Large diff — Show anyway"?
**Why it matters**: Responsiveness vs. convenience (222,876-line file here).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 5,000 changed lines or 2 MiB of diff text, setting | |
| B | 20,000 lines | Fewer notices, slower |

### WF-Q33 — Viewer/editor keys inside the Git window
**Question**: Do F3/F4 (and Ctrl+Shift+F3 etc.) in the Git window's file lists mean View / Edit as in the panels?
**Why it matters**: Muscle memory of Tandem Commander users; keyboard map is shared with the UX research.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes: F3 view (historical version via temp file), F4 edit (working file only) | Consistent |
| B | Own keys | |

### WF-Q34 — Terminal
**Question**: What does the *Terminal* button open?
**Why it matters**: Windows has cmd, PowerShell, Windows Terminal and Git Bash.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Setting with choices Git Bash (from the git installation) / Windows Terminal / PowerShell / cmd / custom command; default Git Bash (SourceTree) | |
| B | Same as Tandem Commander's own command-shell command | Consistent |

### WF-Q35 — Stale `index.lock`
**Question**: May the plug-in offer to remove an `index.lock` left by a crashed git?
**Why it matters**: A live process may own it (backlog loop, agents); removing it corrupts the index.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Offer only when no git.exe process is running for this repository and the lock is older than N minutes, with confirmation | Practical recovery |
| B | Never; tell the user how | Safest |

### WF-Q36 — Awareness of external automation
**Question**: Should the plug-in recognise the project's backlog-loop run lock (or a generic marker) and warn before checkout/reset/rebase in the primary working tree?
**Why it matters**: A branch change during a backlog run breaks the run (feature 371); the plug-in is general-purpose.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No project-specific code; generic warning when another git process is active and on external ref moves | General |
| B | Recognise `.git/tandem-backlog-loop` state and warn | Helps the maintainer; couples the plug-in to the project |

### WF-Q37 — Operation journal and Undo in the MVP
**Question**: Is the operation journal with *Undo last operation* part of the MVP?
**Why it matters**: It is the main safety net for branch/tag/stash deletion and resets.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: journal + Undo last; Phase 2: Recovery view (journal + reflog) | Strong safety at moderate cost |
| B | Phase 2 | MVP relies on confirmations only |

### WF-Q38 — Clean (remove all untracked)
**Question**: Is a bulk *Clean* (untracked, optionally ignored) needed, and when?
**Why it matters**: Build outputs are ignored files; cleaning them can be huge and destructive.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2: untracked only, preview list, Recycle Bin; ignored files never in the plug-in | Safe |
| B | MVP | |
| C | Never | |

### WF-Q39 — Content search phase
**Question**: Is pickaxe search (`-S` string / `-G` regex) in the MVP?
**Why it matters**: 4.8 s on this repository; needs async + cancel.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2 | MVP has message/author/SHA |
| B | MVP | |

### WF-Q40 — Blame phase
**Question**: Is blame (*Annotate*) in the MVP?
**Why it matters**: 0.24 s for 5,371 lines — cheap to run, but needs its own view.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2 | |
| B | MVP | |

### WF-Q41 — Image diff
**Question**: Should image changes show a visual before/after preview, and in which phase?
**Why it matters**: Brand/icon work in this project (Fluent 2 icons, `tools/brand/`) changes images often.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2: side-by-side preview (WIC), click opens in PictView | |
| B | MVP | |
| C | Never; "binary changed" only | |

### WF-Q42 — Side-by-side diff
**Question**: Is a built-in side-by-side diff needed, or is *Compare in File Comparator* enough?
**Why it matters**: SourceTree has only unified in its pane; a second view mode is significant work.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: unified + File Comparator; built-in side-by-side Phase 2 | |
| B | Built-in side-by-side in MVP | |
| C | Unified only, ever | |

### WF-Q43 — Encoding fallback
**Question**: For a file that is neither BOM-marked nor valid UTF-8 (72 here), which code page does the diff view use?
**Why it matters**: Wrong code page shows garbage; the project has explicit code-page rules.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The system ANSI code page by default, setting for another, per-file "Show as…" override; never affects staging bytes | |
| B | Tandem Commander's viewer's auto-detection (shared code) | Consistent with F3; dependency on core code |

### WF-Q44 — Push after commit: what is pushed
**Question**: With *Push after commit* ticked, does the plug-in push immediately without a dialog?
**Why it matters**: SourceTree's checkbox pushes silently and is easy to tick by accident.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Push the current branch to its upstream without a dialog when it is a fast-forward; otherwise stop and show why | Fast, guarded |
| B | Always show the push dialog | Extra click |

### WF-Q45 — Cancelling a running operation
**Question**: May the user cancel a running pull/merge/rebase/commit (kill git)?
**Why it matters**: Killing git mid-operation can leave a lock or half-done state; network operations are safe to cancel.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Cancel for network phases (fetch/push/clone/pull's fetch) and searches; local mutating phases not cancellable (short) | Safe |
| B | Cancel everything | Risk of a broken state |

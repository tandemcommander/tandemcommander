# 449 research 01 — SourceTree for Windows: UX anatomy (prefix `UX`)

Research agent 1 of feature 449 (Git Client plug-in). Read-only research; this
document is the only file written.

## Scope of this research

A complete, precise anatomy of **SourceTree for Windows 3.4.x** (the release
the maintainer uses — 3.4.32 is installed on this machine) so that the Git
Client plug-in can copy its window layout and behaviour as closely as a Win32
plug-in window allows: the main window (tabs, menu bar with every item and
shortcut, toolbar with badges), the sidebar and its context menus, the History
view (filter bar, columns, ref badges, graph, commit context menu), the lower
panes (changed files, diff with hunk/line staging, commit details), the File
Status view (staged/unstaged split, commit box and its options), Search, Blame
and Log Selected windows, the Repository Settings and Tools → Options dialogs,
Git LFS and Git-flow UI, refresh/fetch/notification/progress behaviour, conflict
states, and SourceTree's known weaknesses where the plug-in can be better. It
ends with MVP / Phase 2 / Later recommendations, ASCII wireframes, candidate
requirements and the UX decisions the maintainer must take in *clarify*. It
does **not** cover the git process layer, plug-in API, keyboard shortcut that
opens the window, or the Fluent icon design in depth (other agents' topics),
except where UX depends on them.

## Findings

### F0. Sources and method

| Source | What it gave | How |
|---|---|---|
| `temp/git_client/git_client.png` | History view of this repository, regions annotated by the maintainer | read as image |
| `temp/git_client/git_client_file_changes.png` | File Status view, staged/unstaged split | read as image |
| **Installed SourceTree 3.4.32** — `%LOCALAPPDATA%\SourceTree\app-3.4.32\` | The authoritative menu tree, shortcuts, toolbar, dialogs, option pages, labels | **read-only** extraction of strings: `SourceTree.Localisation.dll` resources (`Labels.resources` ≈1,158 strings, `Messages.resources` ≈570 strings) enumerated with `ResourceReader` in a reflection-only load (no code executed); the compiled XAML (BAML) of `SourceTree.exe` (`mainmenu.baml`, `maintoolbar.baml`, `mainwindow.baml`, `sidebarpanel.baml`, `preferences*.baml`) and `SourceTree.Api.UI.Wpf.dll` (all dialogs, log/search/file-log/blame views) scanned in document order and label keys resolved against the resources |
| `SourceTree.UI.Theme.Wpf.dll` | Theme names (`Light`, `Dark`), icon sets `ToolBar/`, `ToolBar_Dark/`, `Sidebar/`, `Sidebar_dark/`, `FileStatus/`, `FileStatus_dark/` | string scan |
| `%LOCALAPPDATA%\Atlassian\SourceTree.exe_Url_*\3.4.32.0\user.config` | setting **names** only (values not used; they are personal) | `grep` of `<setting name=…>` |
| Release notes 3.4.0 – 3.4.30 | Feature chronology, dark-theme and staging fixes, LFS/Git versions | https://product-downloads.atlassian.com/software/sourcetree/windows/ga/ReleaseNotes_3.4.30.html (cumulative page) |
| Atlassian KB / Jira / Community | refresh/fetch settings, dark theme history, LFS locking, worktrees, performance complaints | URLs cited inline |
| This repository (read-only git) | scale numbers for performance targets | `git rev-list`, `git for-each-ref`, `git status`, `git log` with `time` |

Notes on certainty: everything marked **[binary]** was read from the installed
3.4.32 binaries and is exact (label text, menu order, shortcut text). Items
marked **[inferred]** are reconstructed from label keys whose placement could
not be read structurally (menus SourceTree builds in code, e.g. sidebar context
menus). Items marked **[web]** come from release notes or community posts.

### F1. Technology and look of SourceTree for Windows

- WPF on .NET Framework 4.8 (since 3.4.8 **[web]**), MVVM (ReactiveUI), tabs
  via `Dragablz` (draggable tabs), LibGit2Sharp **plus** the git CLI
  (option *Disable LibGit2 integration*), bundled ("Embedded") Git 2.51.0 and
  Git LFS 3.7.0 since 3.4.25 **[web]**; the user can switch to "System" git
  (setting `GitWhichOne`, Options → Git → *Git Version*: **Embedded / System /
  Update Embedded / Clear path cache**) **[binary]**.
- Two themes only: **Light** and **Dark** (`SourceTree.UI.Theme.Wpf` holds
  `Light`, `Dark` and an "ADG3 light theme" dictionary; no "follow Windows"
  option found) **[binary]**. Theme is chosen in Tools → Options → General →
  *Theme:* **[binary]**. Every toolbar, sidebar and file-status glyph has a
  separate `_Dark` bitmap (`ToolBar_Dark/commit@1x.png` …) **[binary]** — the
  same discipline Tandem Commander already applies to Fluent 2 icons (416).
- The dark theme arrived in 3.2.x (2019) and kept producing contrast bugs for
  years: context menu text invisible in dark mode (3.4.15), TextBox context
  menu (3.4.12), search control and update dialog (3.4.9), Edit Password
  dialog (3.4.8), footer colour after switching theme (3.4.6), high-contrast
  text unreadable (3.4.6) **[web: release notes]**; high-contrast Windows themes
  are ignored (https://jira.atlassian.com/browse/SRCTREEWIN-8975), the system
  dark setting is not followed (https://jira.atlassian.com/browse/SRCTREEWIN-6876).
- Status glyphs (screenshot 2): green square "+" = added, purple "?" = untracked,
  orange pencil = modified (screenshot 1, `BACKLOG.md`), red "−" = removed,
  conflicted / renamed / moved / ignored / resolved / unknown each have a glyph
  (`FileStatus/added.tiff` … `unknown.tiff`) **[binary]**.
- Date format in lists: `d MMM yyyy H:mm` (label `LogDateTimeFormat`),
  localised month (`3 pro 2026 16:25` in the Czech-locale screenshot), 24-hour
  since 3.4.24 **[binary][web]**.

### F2. Main window frame

```
[logo] File Edit View Repository Actions Tools Help            [flag] _ □ X
 tandemcommander ×   +   ▾                                               ≡
 ───────────────────────────────────────────────────────────────────────────
 toolbar …
```

- **Custom title bar** with the menu bar inside it (screenshot 1); an orange
  **notification flag** at the right (`NotificationFlag.xaml`: a toggle that
  opens a popup of notifications — "Welcome to Sourcetree / Getting started",
  NPS survey with *Dismiss forever*, update available) **[binary]**.
- **Repository tabs** under the title bar: one tab per open repository, close
  "×" on the tab, **+** opens a *New tab* page, **▾** lists the tabs. Tabs are
  draggable/reorderable. Tab context menu: **Close Tab / Close All Tabs / Close
  All But This** **[binary]**. Tooltip shows full path, name, branch, repository
  type (3.4.15) **[web]**. Optional *Show ahead and behind indications in tabs*
  (Options → General) **[binary]**. Tabs re-open at start-up (*Re-open repository
  tabs at startup*; file `opentabs.xml`) **[binary]**.
- The **≡** button at the far right of the tab row toggles the *Bookmarks*
  sidebar (local repository list; command `BookmarkSidebarCommand`, Ctrl+B,
  label "Toggle Bookmarks Sidebar") **[binary + inferred placement]**.
- **New tab page** ("Clone / Add / Create Repository"): top switch **Local /
  Remote** (Local = bookmarked local repositories with search and folders;
  Remote = repositories of connected hosting accounts), then **Clone / Add /
  Create** actions **[binary]**:
  - *Clone*: Source Path / URL, Repository Type (auto-detected), Destination
    Path, Name, Local Folder (bookmark folder), Advanced Options: Checkout
    branch, Clone depth, Recurse submodules, No hardlinks.
  - *Add* ("Add a repository — Choose a working copy repository folder"):
    Working Copy Path, Repository Type, Name, Local Folder.
  - *Create* ("Create a repository"): Destination Path, Name, optional
    "Create Repository On Account" (hosting).

### F3. Menu bar — every menu, item and shortcut (3.4.32, exact) **[binary]**

Read from `mainmenu.baml` in document order; shortcut text is the
`InputGestureText` shown in the menu; real key bindings are in `mainwindow.baml`.

**File**
| Item | Shortcut |
|---|---|
| Clone / New… | Ctrl+N |
| Open… | Ctrl+O |
| Exit Sourcetree | Alt+F4 |

**Edit** — Undo, Redo, Cut, Copy, Paste, Select All (standard application
commands; Ctrl+Z/Y/X/C/V/A).

**View**
| Item | Shortcut |
|---|---|
| Refresh | F5 |
| Next Tab | Ctrl+Tab |
| Previous Tab | Ctrl+Shift+Tab |
| File Status View | Ctrl+1 |
| History View | Ctrl+2 |
| Search View | Ctrl+3 |
| Toggle Bookmarks Sidebar | Ctrl+B |
| ☑ Show Branch Labels | — (checkable, setting `LogShowBranches`) |
| ☑ Show Tag Labels | — (checkable, `LogShowTags`) |

**Repository**
| Item | Shortcut |
|---|---|
| Repository Settings… | Ctrl+Shift+, |
| Repository Details… | — |
| Refresh Remote Status | Shift+Alt+R |
| View repository online | — |
| Commit All… | Ctrl+Shift+C |
| Commit Selected… / Commit Staged Changes… (label depends on staging mode) | Shift+Alt+C |
| Revert… (formerly *Discard*) | Ctrl+Shift+R |
| Stash Changes… | Ctrl+Shift+S |
| Push… | Ctrl+Shift+P |
| Pull… | Ctrl+Shift+L |
| Fetch… | Ctrl+Shift+F |
| Checkout… | Ctrl+Shift+U |
| Branch… | Ctrl+Shift+B |
| Merge… | Ctrl+Shift+M |
| Tag… | Ctrl+Shift+T |
| Archive… | — |
| Interactive Rebase… | — |
| Add Remote… | — (opens Repository Settings → Remotes) |
| Add Submodule… | — |
| Add/Link Subtree… | — |
| **Git LFS ▸** Initialise Repository · Track / untrack files… · Pull LFS Content · Fetch LFS Content · Checkout LFS Content · Prune LFS Content | — |
| **Git-flow ▸** Initialise Repository · Next Action… (Shift+Alt+F) · Start New Feature · Finish Feature · Start New Release · Finish Release · Start New Hotfix · Finish Hotfix | |
| Create pull request… | Shift+Alt+P |
| Benchmark Repo Performance | — |

**Actions** (mostly operate on the selection in the file list)
| Item | Shortcut |
|---|---|
| Open | Ctrl+Shift+O |
| Show in Explorer | — |
| Open in Terminal | Shift+Alt+T |
| External Diff | Ctrl+D |
| Create Patch… | — |
| Apply Patch… | — |
| Add | Ctrl+Shift+Plus |
| Track file type in Git LFS | — (visible when the repo uses LFS) |
| Remove | Ctrl+Del |
| Unstage from index | Ctrl+Shift+Minus |
| Add/Remove | Ctrl+Shift+Alt+Plus |
| Stop Tracking | — |
| Ignore… | — |
| Commit Selected… | Shift+Alt+C |
| Discard Selected… | Ctrl+Shift+R |
| Continue Rebase / Abort Rebase | — |
| **Resolve Conflicts ▸** Launch External Merge Tool (Ctrl+D since 3.4.23) · Resolve Using 'Mine' · Resolve Using 'Theirs' · Mark Resolved · Mark Unresolved · Restart Merge | |
| Abort Merge | — |
| **Custom Actions ▸** (user-defined; own shortcuts since 3.4.27) | |
| Log Selected… | Shift+Alt+L |
| Blame Selected… | Shift+Alt+B |
| Copy | — |

**Tools** — Launch SSH Agent…, Create or Import SSH Keys (PuTTY mode),
Add SSH Key… (OpenSSH mode), Process Viewer…, Options.

**Help** — About Sourcetree, Get Started With Sourcetree, Sourcetree Support
Website, Sourcetree Website, Release Notes, Get Git Right (all open web pages).

Other key bindings without a menu item: Ctrl+T new tab, Ctrl+W close tab,
Ctrl+Shift+D *Draft Commit Message*, Ctrl+Enter commit (in the commit box;
fixed in 3.4.17), Esc closes message dialogs (3.4.24) **[binary][web]**.
Shortcuts are not user-configurable (except custom actions)
(https://community.atlassian.com/t5/Sourcetree-questions/Is-there-a-way-to-change-keyboard-shortcuts-in-Sourcetree/qaq-p/128382).
One oddity: in `mainwindow.baml` the `Tab` key bindings are attached as
Ctrl+Shift+Tab → *NextTab* and Ctrl+Tab → *PrevTab*, the reverse of the menu
text — the plug-in should simply follow the menu text (Ctrl+Tab = next).

### F4. Toolbar ("control panel") **[binary + screenshot]**

Large icon-over-label buttons, light and dark bitmaps, left group and right
group; buttons overflow (`OverflowMode=AsNeeded`) when the window narrows.

| Button | What it does in 3.4 | Badge |
|---|---|---|
| **Commit** | Switches to *File Status* view (tooltip "File Status (Ctrl+1) – Pending files"); it does **not** open a dialog in 3.x | accent badge = number of modified files (`NumFilesModified`), hidden when 0 |
| **Pull** | opens *Pull* dialog | badge = incoming commits (`IncomingChangesCount`, i.e. behind count of the current branch vs. its upstream) |
| **Push** | opens *Push* dialog | badge = outgoing commits (`OutgoingChangesCount`, ahead count) |
| **Fetch** | opens *Fetch* dialog | — |
| *(separator)* | | |
| **Branch** | *Branch* dialog (New Branch / Delete Branches tabs) | — |
| **Merge** | *Merge* dialog | — |
| *(separator)* | | |
| **Stash** | *Stash Changes?* dialog | — (label changes with VCS) |
| **Discard** | *Discard Changes* dialog (Discard File Changes / Reset All) | — |
| **Tag** | *Tag* dialog (Add Tag / Remove Tag) | — |
| *(right group)* **Git-flow** | *Next Action* / *Initialise* git-flow | — |
| **Remote** | *View Remote* — opens the hosting site in the browser | — |
| **Terminal** | opens a terminal in the repo root (Git Bash if *Use Git Bash as default terminal*) | — |
| **Explorer** | opens the repo root in Windows Explorer | — |
| **Settings** | *Repository Settings* dialog | — |

In the screenshot Stash and Discard are greyed: they are disabled when the
working copy is clean (`IsEnabled` bound to pending changes).

Dialogs opened by the toolbar (fields exactly as in 3.4.32) **[binary]**:

- **Pull**: *Pull from remote:* (remote combo + *Remote details*), *Remote branch
  to pull:* (combo + *Refresh* button), *Pull into local branch:* (current
  branch, read-only), **Options**: ☐ Commit merged changes immediately · ☐
  Include messages from commits being merged in merge commit · ☐ Create a new
  commit even if fast-forward is possible · ☐ Rebase instead of merge (WARNING:
  make sure you haven't pushed your changes). PULL honours the *Fetch all tags*
  default (3.4.15) **[web]**.
- **Push**: *Push to repository:* (remote combo), table **Branches to push**
  with columns **Push? | Local branch | Remote branch | Track?**, *Select All*,
  ☐ Push all tags, ☐ Force Push (only if *Enable Force Push* is on in Options;
  safe variant `--force-with-lease` optional).
- **Fetch**: ◉ Fetch from all remotes / ◯ Fetch from remote: [combo], ☐ Prune
  tracking branches no longer present on remote(s), ☐ Fetch all tags, ☐
  Overwrite Local Tags (--force).
- **Branch** – tab *New Branch*: Current Branch (read-only), New Branch:,
  Commit: ◉ Working copy parent / ◯ Specified commit [ … pick ], ☑ Checkout New
  Branch, [Create Branch]; tab *Delete Branches*: "Select the branches you wish
  to delete" list with checkboxes and *Type* column (local/remote), ☐ Force
  delete regardless of merge status.
- **Merge**: "Pick a commit to merge into your current branch" (a log list),
  **Options**: ☐ Commit merge immediately (if no conflicts) · ☐ Include
  messages from commits being merged · ☐ Create a new commit even if
  fast-forward is possible · ☐ Rebase instead of merge · *Detect renames with
  similarity:* N%.
- **Stash** (*Stash Changes?*): Message:, ☐ Keep staged changes, ☐ include
  untracked files (3.4.15), stash only selected/staged files (3.4.24; untracked
  files must be added first — message `StashSelectedOrStagedMsg`).
- **Discard Changes**: tab *Discard File Changes* (file list with checkboxes,
  [Discard]); tab *Reset All* ("Click 'Reset All' to abandon all local changes,
  including all file changes and also all merge state…"). Option *Keep backups
  on destructive operations* (General).
- **Tag** – tab *Add Tag*: Tag Name:, Commit: ◉ Working copy parent / ◯
  Specified commit, ☐ Push tag: [remote], Advanced Options: ☐ Move existing
  tag, ☐ Lightweight tag (not recommended), Message:. Tab *Remove Tag*: Tag to
  remove:, ☐ Remove tag from all remotes.
- **Checkout** (from Repository menu / remote branch): tab *Checkout Existing*
  (pick commit/branch; ☐ Clean (discard all changes)) and tab *Checkout New
  Branch*: Checkout remote branch:, New local branch name:, ☑ Local branch
  should track remote branch.
- **Reset to Commit** ("Are you sure you want to move the branch pointer?"):
  Reset branch:, To commit:, Using mode: **Soft – keep all local changes /
  Mixed – keep working copy but reset index / Hard – discard all working copy
  changes**.
- **Uncommitted Changes** (when a checkout would collide): ◉ Nothing – try to
  keep changes in place / ◯ Stash them with description: / ◯ Clean – discard
  all changes.

### F5. Sidebar

From top (screenshot 1, `sidebarpanel.baml`) **[binary]**:

1. **WORKSPACE** group: *File Status* (tooltip "Ctrl+1", shows a pending-files
   count), *History* (Ctrl+2), *Search* (Ctrl+3). The current view is
   highlighted (blue bar on *History*).
2. **Filter box** ("Search") — filters branches, tags, remotes, submodules and
   subtrees by name (3.4.18) **[web]**.
3. Collapsible sections with icons: **BRANCHES**, **TAGS**, **REMOTES**,
   **STASHES**, **SUBMODULES**, **SUBTREES** (the last two appear only when
   present; screenshot shows the first four). Collapsed state persists;
   *Collapsed Tags/Branches of Log Row* option controls badge crowding.

Section content:
- **Branches**: local branches as a tree split on `/` (folders such as
  `feature/`), the checked-out branch marked with a "checked out" glyph
  (`Sidebar/checked_out@1x.png`) and bold; tracking ahead/behind shown as
  `2↑ 1↓` (labels `GitAheadAnnotate={0}↑`, `GitBehindAnnotate={0}↓`).
  Double-click = checkout.
- **Tags**: flat list, sorted numerically by version since 3.4.23 and
  descending since 3.4.16 **[web]**.
- **Remotes**: one node per remote (`origin`), expanding to its remote branches
  as a `/` tree; sorted since 3.4.16.
- **Stashes**: `stash@{n}` entries with their message and (since 3.4.15)
  creation date; clicking shows the stash's files and diff in the main area
  (`StashViewPanel`).
- **Submodules / Subtrees**: names; double-click opens the submodule as its
  own tab.

Context menus (built in code; item ids from `SourceTree.exe` IL strings, texts
from labels) **[binary ids + label texts; exact order inferred]**:
- *Local branch* (ids `checkout, merge, rebase, fetchbranch, pulltracked,
  pushtracked, trackremotebranch, rename, delete`): Checkout {0}… · Merge {0}
  into current branch · Rebase current changes onto {0} · Fetch {0} · Pull {0}
  (tracked) · Push to {0} (tracked) · Track remote branch ▸ (remote branches,
  *(None)*) · Rename {0}… · Delete {0}; plus Create pull request… and Custom
  Actions ▸ (hosting / custom; placement unverified).
- *Tag*: no ids found; label keys suggest Checkout {0}… · Push to ▸ (remotes)
  · Delete {0} · Details **[inferred]**.
- *Remote* (ids `fetchremote, pullremote, pushremote`): Fetch from {0} · Pull
  from {0} · Push to {0}; Edit {0} / Delete {0} via the generic labels
  **[inferred]**.
- *Remote branch* (id `pullremotebranch`): Pull {0} into current branch; and,
  by the generic labels, Checkout {0}… and Delete {0} (on the remote)
  **[inferred]**.
- *Stash* (ids `applystash, deletestash`): Apply Stash '{0}' ("Are you sure you
  want to apply the stash '{0}' to your working copy?") · Delete Stash '{0}'
  ("Are you sure you want to delete the stashed changes '{0}'?").
- *Submodule* (`opensubmodule, deletesubmodule`): Open {0} · Delete {0}.
  *Subtree* (`pullsubtree, pushsubtree, detailssubtree, editsubtree,
  deletesubtree`): Pull, Push, Details, Edit, Delete.
- Items such as *Copy branch name* or *Copy URL* were **not** found in 3.4.32;
  the plug-in may add them (cheap, useful).

### F6. History view (Log)

**Filter bar** (screenshot 1; `LogViewPanel`) **[binary]**:
`[All Branches ▾] [☑ Show Remote Branches] [Date Order ▾]` … right side
`[Author Name 🔍] Jump to: [ ]`.
- Branch selector: **All Branches / Current Branch / specific branch(es)**
  (selectable branch filtering since 3.4.27; the choice is remembered since
  3.4.0) **[web]**. Settings `LogIncludeRemoteBranches`, `LogOrdering`.
- *Show Remote Branches* — include `refs/remotes/*` heads in the graph.
- Order: **Date Order / Ancestor Order** (`--date-order` vs `--topo-order`).
- *Author Name* filter (3.4.19) — filters rows by author.
- *Jump to:* — "Enter a full or partial commit SHA to jump to in the log";
  may load many rows first ("Loading {0} commits to reach commit '{1}'…").

**Columns**: **Graph | Description | (Modified files, optional) | Date |
Author | Commit** **[binary]**. Description = ref badges + subject (first line).
Author = `Name <email>` (truncated). Commit = 7-char short SHA. Optional
*Modified files* column (Options: "may increase the time taken to load the Log
rows"). Commit size indicator (3.4.18) **[web]**. Columns are resizable;
header click does **not** re-sort (graph order is fixed).

**Ref badges** (screenshot): rounded rectangles before the subject, each with a
small icon: local branch (e.g. `main`), remote branch (`origin/main`,
`origin/448-tabs-startup-no-jump`), tag (tag icon), and a "…" badge when more
labels exist than fit (*Collapsed Tags/Branches of Log Row*). The checked-out
branch is drawn **bold** and its row's graph node is a hollow circle with a
dot; the HEAD row is bold. A `(detached head)` label appears when HEAD is
detached (`LogDetachedHead`). The working-copy pseudo-row *Uncommitted changes*
appears at the top when the working tree is dirty. Stashes are not in the graph
unless shown via the sidebar.

**Graph**: lanes coloured per branch (blue main lane, red/pink side lane in the
screenshot), dots for commits, merge lines; drawn in the first column.
Incremental loading: *Log rows to fetch per load* (0 = all) **[binary]**.

**Selection**: one commit → its changed files (bottom-left) and details
(bottom-right). Two commits (Ctrl+click) → the file list shows the combined
diff **between** the two commits ("CommitRangeDetails… working copy" label
exists for range vs working copy) **[binary][inferred]**. Merge commits: by
default diff vs. first parent; *Show file changes from all sides of a merge*
option; *Diff Vs:* First Parent / Merge Parent {n} selector (`DiffVsLabel`,
`DiffVsParent`, `DiffVsMerged`) **[binary]**.

**Commit context menu** (`logContextMenu`, exact items) **[binary]**:
Checkout… · Merge… · Rebase… · Tag… · Archive… · Branch… · Rebase children of
{0} interactively… · **Reset current branch to this commit** (opens Reset
dialog: Soft/Mixed/Hard) · Reverse commit… · Create Patch… · Cherry Pick ·
Copy SHA to Clipboard · External Diff (Ctrl+D) · Custom Actions ▸.
Checkout of a non-branch commit warns "Checking out this commit will create a
detached HEAD…" and leaving a detached HEAD with unreachable commits warns too
(`WarnCheckoutDetachedHeadMsg`, `WarnLeavingDetachedHeadMsg`).
Cherry Pick asks for confirmation; for a merge commit it asks which parent;
options *Commit immediately upon successful merge*, *Include commit IDs in the
merge commit message*.

**Interactive Rebase** dialog: list of commits with *Edit Message*, *Squash
with previous*, *Delete commit*, ↑/↓ move, *Reset*; also a commit-message
dialog during the rebase.

### F7. Lower panes (History view)

Screenshot 1 shows the History view's bottom half split left/right:

- **Bottom-left — changed files** of the selected commit. Header: `[Sorted by
  file status ▾] [≡ ▾] (6 files)` + search icon (filter by path). Rows: status
  glyph + repo-relative path. The header row of the selected file
  (`+ backlog/items/…/desc.md  [⚙ ▾] [•••]`) is the diff header.
  - **Sort** (▾): File status · Path alphabetically · Path alphabetically
    (reversed) · File name alphabetically · File name alphabetically (reversed)
    · Checked / unchecked (no-staging mode only) **[binary]**.
  - **View mode** (≡ ▾): Flat list (single column) · Flat list (multiple
    column: Filename | Path | Status) · Tree view (option *Enable Tree View as a
    file listing option*) **[binary]**.
  - File context menu (history): Open Selected Version · Open Current Version ·
    Log Selected… · Blame Selected… · Reset to Commit… (restore the file to this
    commit) · Copy Path To Clipboard · Show in Explorer · External Diff ·
    Custom Actions **[binary]**.
- **Bottom-right — commit details** ("Commit message window"):
  `Commit: <full SHA> [<short>]`, `Parents: <short SHA>` (a **link** that jumps
  to the parent row), `Author: Name <email>`, `Date: <long localized date>`,
  `Committer: Name`, `Labels:` / `Tags:` (refs on this commit), blank line, the
  **full message** (selectable text; links via *Commit text links* regex rules),
  and an **avatar** at the top right **[binary + screenshot]**. Its header in
  the screenshot carries the selected file's path with ⚙ ▾ and ••• — the same
  chrome as the diff pane (see Q about where the diff goes).
- **Avatars**: `https://www.gravatar.com/avatar/{md5(email)}?s=…&d=identicon`,
  default image `default-avatar@1x.png`, option *Load avatar images from
  gravatar.com* (Options → Commit) and per-row *Refresh avatar* **[binary]**.
  This is **network traffic that discloses a hash of every author's e-mail to a
  third party** — for Tandem Commander it is a `PRIVACY.md` matter.

**Diff pane** (`SourceTree.UI.Diff`) **[binary]**:
- Unified diff only (no side-by-side), per **hunk** blocks headed
  "Hunk {n} : Lines {a}-{b}" with buttons on the hunk header:
  - working copy, unstaged file: **Stage hunk**, **Discard hunk**
    (confirmation "Are you sure you want to discard all the changes in this
    hunk?");
  - staged file: **Unstage hunk**;
  - committed file in History: **Reverse hunk** (apply the reverse to the
    working copy).
  - selecting lines turns the buttons into **Stage lines / Unstage lines /
    Discard lines / Reverse lines** (https://community.atlassian.com/forums/Sourcetree-questions/Stage-Unstage-selected-lines/qaq-p/247477).
- File-level header buttons/••• menu: Stage File / Unstage File / Discard File
  / Reverse File, Open 'Before', Open 'After', External Diff.
- ⚙ menu: ☐ Ignore whitespace (also a global default in Options → Diff since
  3.4.23), ☐ Show whitespace, *Lines of context* ▸ 1 / 3 / 6 / 12 / 25 / 50 /
  100.
- Summary texts for non-diffable content: "New binary file", "Modified binary
  file", "Deleted file", "Untracked file", "File copied/renamed from {0}",
  "mode" change, "Diff suppressed (file size or pattern)" (Options → Diff →
  *Max File Count*, *Max Diff Line Count*, *Size Limit (Text)*, *Size Limit
  (Binary)*, *Ignore File Patterns*).
- Syntax highlighting (option), configurable font, tab width, whitespace
  symbol.

### F8. File Status view (working copy)

Screenshot 2 shows the **Split view staging** mode, the default:

```
Staged files   (1 files)                [Unstage All] [Unstage Selected]
 [+] README - Kopie (2).md                                         [−]
 …
Unstaged files (1 files)                [Stage All]   [Stage Selected]
 [?] README - Kopie.md                                             [+]
```

- Two lists stacked vertically with a splitter, each with a title and count,
  two buttons (*Selected* buttons disabled when nothing is selected), and a
  per-row **−** (unstage) / **+** (stage) button at the right edge that appears
  on hover/selection **[binary + screenshot]**. Space / double-click toggles
  staging (`ToggleStagingCommand`, `ToggleStagingMultipleCommand`).
- **Staging modes** (dropdown in the pane header) **[binary]**: *No staging*
  (one list with checkboxes; commit = checked files; *Commit mode:* Selected
  files / Staged changes), *Split view staging* (screenshot 2), *Fluid staging*
  (single list, staging state shown per row).
- **Show only** filter (header dropdown): **Pending** (default) · **Conflicts**
  · **Untracked** · **Ignored** · **Clean** · **Modified** · **All** — and the
  Sort/View options of F7. Counts of modified/staged/unstaged shown (3.4.18).
- Right side: the diff of the selected file with hunk/line buttons (F7).
- **File context menu** (working copy, exact) **[binary]**: Commit… · Log
  Selected… · Blame Selected… · Reset to Commit… · Open (Ctrl+Shift+O) · Open
  Current Version · Copy Path To Clipboard · Show in Explorer · External Diff
  (Ctrl+D) · Add (Ctrl+Shift+Plus) · Track file type in Git LFS · Remove
  (Ctrl+Del) · Discard File Changes (Ctrl+Shift+R) · Ignore… · Stop Tracking ·
  **Resolve Conflicts ▸** Launch External Merge Tool / Resolve Using 'Mine' /
  Resolve Using 'Theirs' / Restart Merge / Mark Resolved / Mark Unresolved ·
  Custom Actions ▸.
- **Ignore…** dialog: *Ignore filenames or pattern:* ◉ Ignore exact
  filename(s) / ◯ Ignore all files with this extension / ◯ Ignore everything
  beneath: [folder] / ◯ Ignore custom pattern; *Ignore for:* this repository
  only / all repositories (global ignore file).
- *Resolve Using 'Mine'/'Theirs'* asks "Resolve conflict using one side?"; for
  a rebase conflict it warns that Mine/Theirs are swapped (`ConfirmResolveRebaseMsg`).
- Large-file guard: adding files of ≥ N MB asks "Large files detected … are you
  sure?"; in an LFS repo: "…not currently tracked in Git LFS… We recommend you
  cancel and add them to Git LFS tracking first." **[binary]**.

**Commit box** (bottom of File Status view; `WorkingCopyChangeSetView`)
**[binary]**:

```
[avatar] Author Name <e-mail> ▾        (author line; click → popup)
┌──────────────────────────────────────────────────────────────────┐
│ commit message (multi-line, spell-check, column guide at N chars) │
└──────────────────────────────────────────────────────────────────┘
☐ Push changes immediately to origin/main   [Commit options… ▾]  [Commit] [Cancel]
```

- Author popup: ◉ Use default author / ◯ Use alternative author (Name:,
  Email:).
- **Commit options… ▾**: ☐ Amend latest commit (warns "Warning – changing
  history" and offers to load the previous message) · ☐ Bypass commit hooks
  (`--no-verify`) · ☐ Sign off · Create Pull Request.
- ☐ **Push changes immediately to {remote/branch}** (default from Options →
  Commit → *Push to default/origin remote when committing*; on push failure
  "Your commit succeeded but your push failed").
- **Recent messages** dropdown (history kept in setting
  `PreviousCommitMessages`), *Draft Commit Message* (Ctrl+Shift+D), Git commit
  templates honoured (3.4.20).
- Ctrl+Enter commits. Option *After committing, stay in commit dialog if there
  are still pending changes*.
- The box is collapsed to a single-line "Commit message" field until focused
  (`CommitPaneHeight` persisted).

### F9. Search view, Blame, Log Selected

- **Search view** (Ctrl+3): *Search:* [text] [Commit Messages ▾ | File Changes
  | Authors], results list with Description | Date | Author | Commit, lower
  panes as in History; context menu: Copy SHA to Clipboard · View In Full Log ·
  Custom Actions **[binary]**. *File Changes* = pickaxe-style search of diffs
  (`git log -S/-G`), *Authors* = author match.
- **Log Selected…** (Shift+Alt+L) opens a separate window "Log: {path}": list
  (Description | Date | Author | Commit), ☐ **Follow renamed files**, diff
  below; context menu: Open Selected Version · Reset to Commit… · Blame
  Selected… · View In Full Log · External Diff; [Close] **[binary]**.
- **Blame Selected…** (Shift+Alt+B) opens "Blame: {path}": columns **Line |
  Author | Commit | Content** (date shown with author), context menu: View In
  File Log Window · View In Full Log; empty state "This file doesn't have any
  history" **[binary]**.

### F10. Repository Settings dialog (toolbar *Settings*, Ctrl+Shift+,) **[binary]**

- Tab **Remotes**: "Remote repository paths" list (Name | Path) with *Add*,
  *Edit*, *Remove*. *Remote details* sub-dialog: Remote name:, ☐ Default remote,
  URL / Path:, *Optional extended integration* (Host Type, Host Root URL,
  Username — for hosting integration).
- Tab **Advanced**: *Repository-specific ignore list* [Edit] (opens
  `.gitignore` in the editor) · *User information*: ☑ Use global user settings,
  Full Name:, Email address: · *Commit text links* (regex → URL rules; Add/Edit/
  Delete; types JIRA/Other) · *Miscellaneous*: ☑ Automatically refresh (if
  disabled you must manually refresh this repository), ☑ Refresh remote status
  in the background (if enabled in global options) · [Edit Config File…] (opens
  `.git/config`).
- *Repository Details…* window (Repository menu): path, type, remotes,
  submodules — informational.

### F11. Tools → Options (all tabs, 3.4.32) **[binary]**

Tabs: **General · Commit · Diff · Git · Mercurial · Custom Actions ·
Authentication · Network · Update**. Items relevant to a Git-only client are
marked ★.

- **General**: Default user information (Full Name ★, Email address ★); SSH
  Client Configuration (SSH Key, SSH Client PuTTY/OpenSSH, auto-start SSH
  agent); Repo Settings: Project folder ★ (default clone/scan folder), Language,
  Default text encoding ★, ☐ Keep backups on destructive operations ★, ☐
  **Refresh automatically when files change** ★, ☐ Refresh when application is
  not in focus ★, ☐ **Check default remotes for updates every [N] minutes** ★
  (= periodic background fetch), ☐ Re-open repository tabs at startup ★, ☐
  Always display full console output ★, ☐ Show ahead and behind indications in
  tabs ★, ☐ Show Log Modified Files Column ★, Collapsed Tags/Branches of Log
  Row ★, Log rows to fetch per load ★, File Double Click Action (Open file in
  External Diff / Merge Tool | Open file in Editor) ★; ☐ Allow Sourcetree to
  modify your global Git and Mercurial config files; ☐ Allow bare repositories;
  ☐ Offer to create bookmarks; ☐ Enable 'Open in Sourcetree' context menu in
  Explorer; ☐ Use Roaming Profile; **Theme:** Light/Dark ★.
- **Commit**: ☐ Use fixed-width font for commit messages ★; ☐ Display a column
  guide in commit message at [N] characters ★; ☐ Spell check commit messages
  (en-US/GB, fr, de, es); ☐ Push to default/origin remote when committing ★; ☐
  After committing, stay in commit dialog if there are still pending changes ★;
  ☐ **Load avatar images from gravatar.com** ★ (privacy).
- **Diff**: Internal Diff View: font ★, Max File Count ★, Max Diff Line Count ★,
  Size Limit (Text/Binary) ★, Convert tabs to spaces width ★, syntax
  highlighting ★, show whitespace symbol ★, Ignore whitespace ★, Ignore File
  Patterns ★. External Diff / Merge: External Diff Tool ★ (list + Custom),
  Diff Command / Arguments ★, Merge Tool ★, Merge Command / Arguments ★, Trust
  Exit Code, Keep Backup ($LOCAL, $REMOTE, $BASE, $MERGED).
- **Git**: Enable Git Support; Global Ignore List [Edit File] ★; Push branches
  (`push.default`: nothing / matching / upstream / simple / current) ★; ☐ Use
  rebase instead of merge by default for tracked branches ★; ☐ Check submodules
  before commit & push; ☐ Prune tracking branches ★; ☐ Push all tags ★; ☐ Fetch
  all tags ★ (both unchecked by default since 3.4.18); ☐ Overwrite Local Tags;
  ☐ Disable SSL certificate validation; ☐ Do not fast-forward when merging ★; ☐
  Display author date instead of commit date in log ★; ☐ Use Git Bash as
  default terminal ★; ☐ Show file changes from all sides of a merge ★; ☐
  Enable verbose console output ★; ☐ Perform submodule actions recursively; ☐
  Allow Sourcetree to manage my credentials via the Git Credential Manager; ☐
  Allow external diff drivers; line-ending handling (`core.autocrlf`
  true/false/input) ★; ☐ **Enable Force Push** ★ + ☐ **Use Safe Force Push
  (--force-with-lease)** ★; **Git-LFS**: ☐ Suppress Git LFS pull ★; **Git
  Version**: Embedded / System / Update Embedded / Clear path cache (+
  "git-lfs v{x}") ★; ☐ Disable LibGit2 integration.
- **Mercurial** — not relevant (Git-only plug-in).
- **Custom Actions**: list (Menu Caption | Script Target | Parameters | Keys)
  with Add/Edit/Delete; editor: Menu caption, Shortcut, ☐ Open in a separate
  window, ☐ Show full output, ☐ Run command silently, Script to run, Parameters
  (`$REPO`, `$FILE`, `$SHA`, `$BRANCH`…).
- **Authentication**: hosting accounts (Host | Username | Authentication |
  Protocol), Set as default, Edit, Delete, Add; saved passwords.
- **Network**: proxy (system / custom server, port, auth; *Add proxy server
  configuration to Git*), security protocols.
- **Update**: check for updates (SourceTree's own updater, Squirrel).

### F12. Git LFS in SourceTree **[binary]**

- Repository → **Git LFS ▸**: *Initialise Repository* (wizard "Git LFS : storing
  your large files differently" → [Start Using Git LFS] → "choose which files
  to track" → [Track Files]); *Track / untrack files…* ("File types tracked in
  Git LFS:" list of patterns with *Remove*, "Track a new file type in Git LFS:"
  [pattern] [Add]; asks "Is this a file extension? … add it as *.ext?";
  duplicates refused); *Pull LFS Content* (`git lfs pull`), *Fetch LFS
  Content*, *Checkout LFS Content*, *Prune LFS Content*. With several remotes it
  asks which remote ("This LFS-enabled repository has more than one remote
  configured").
- Actions → *Track file type in Git LFS* on a selected file.
- Prompts: "This repository appears to use Git LFS but your local
  configuration is missing some required elements … run 'git lfs install' on
  this repo now?"; "…the binary file content hasn't been downloaded yet. Do you
  want to download the LFS files…?" (suppressible: *Suppress Git LFS pull*);
  large untracked file warning (F8).
- **No LFS file locking UI at all** — no "lock" strings in 3.4.32; confirmed by
  the long-unresolved request
  https://jira.atlassian.com/browse/SRCTREEWIN-6963 and
  https://jira.atlassian.com/browse/SRCTREE-4663. LFS pointer files are not
  visually distinguished in lists. **This is a place the plug-in can be
  better** (`git lfs locks`, lock/unlock, "locked by …" column).

### F13. Git-flow **[binary]**

Toolbar *Git-flow* / Repository → Git-flow: *Initialise Repository*
(Production branch, Development branch, prefixes for feature / release /
hotfix / version tag, *Use Defaults*); *Next Action…* (Shift+Alt+F) shows
"Current state: Feature: x" and *Recommended actions* (Start New Feature /
Release / Hotfix, Finish current); *Start* panel (Name:, Start at:, Preview);
*Finish* panel (☐ Rebase on development branch, ☐ Tag with this message, ☐
Delete branch, ☐ Force deletion, ☐ Push changes to remote, Preview). Uses the
git-flow (AVH) extension that ships with Git for Windows.

### F14. Refresh, background fetch, notifications, progress, in-progress states

- **Auto-refresh** on file-system change (global *Refresh automatically when
  files change* + per-repo *Automatically refresh*); F5 manual refresh
  (https://support.atlassian.com/sourcetree/kb/refreshing-repository-according-to-file-changes-and-remote-changes-on-sourcetree/).
  Historically flaky: refresh while unfocused fixed in 3.4.5, commit history
  not refreshing fixed in 3.4.30 **[web]**; "SourceTree automatically refreshes
  while staging" complaints (selection lost during refresh).
- **Background remote check** = a periodic `git fetch` of the default remote
  every N minutes (global) if the repo allows it (per-repo *Refresh remote
  status in the background*); *Refresh Remote Status* (Shift+Alt+R) on demand.
  This drives the Pull/Push badges and the sidebar ↑/↓.
- **Notifications**: in-app flag popup (F2); no Windows toasts observed for git
  events (a Win10 notifications library is shipped, used for update news).
- **Progress**: every git operation runs in a modal *Process* dialog with a
  progress bar, the current command, **[Show full output]** expander (raw
  stdout/stderr), [Close]/[Cancel]; option *Always display full console output*;
  *Tools → Process Viewer…* lists all executed commands (Content | Status |
  Duration | Caller Context) with Save Logs / Clear Logs / View Process Output
  **[binary]**.
- **In-progress states**: status texts *Merge:* / *Rebase:*; dialogs "Rebase In
  Progress — … choose whether to continue the rebase, or abort" with
  [Continue Rebase]/[Abort Rebase], "Merge Conflicts — You now have merge
  conflicts in your working copy… use the options under the 'Resolve
  Conflicts' menu"; Actions → Continue/Abort Rebase, Abort Merge **[binary]**.
  SourceTree has no persistent banner; the state is discovered through dialogs
  and the conflicted-file glyphs.

### F15. Known weaknesses of SourceTree for Windows (where the plug-in can be better)

| Weakness | Evidence | Plug-in opportunity |
|---|---|---|
| Freezes / "Not Responding" on large repos, big commits (1K+ files take minutes), many submodules; refresh 30–60 s where CLI git takes 1–2 s | https://jira.atlassian.com/browse/SRCTREEWIN-2093, https://community.atlassian.com/t5/Sourcetree-questions/Sourcetree-generally-slow/qaq-p/8436, https://community.atlassian.com/forums/Sourcetree-questions/SourceTree-Hangs-not-responding-on-Windows-10-Unity-Large/qaq-p/619773 | Never block the UI thread; all git work on worker threads, virtual lists, incremental log |
| Log loading slow, "stuck loading" bugs as late as 3.4.29 | release notes 3.4.19, 3.4.29 | Stream `git log` into a virtual list; graph computed incrementally |
| Dark theme late and buggy; no "follow system", ignores high contrast | F1 sources | Follow Tandem's theme exactly, painted headers (044/049/407) |
| Keyboard shortcuts not configurable, poor keyboard navigation | https://community.atlassian.com/t5/Sourcetree-questions/Couldn-t-SourceTree-be-more-keyboard-friendly/qaq-p/1695542 | Full keyboard operation; reuse Tandem's key-handling style |
| No LFS locking | F12 | `git lfs locks` UI |
| No worktree support | https://jira.atlassian.com/browse/SRCTREEWIN-8594 | Phase 2: list worktrees in sidebar |
| Bundled git (embedded) diverges from the system one; settings `GitWhichOne` | F1 | The maintainer wants system `git` only — simpler and consistent |
| Telemetry, NPS popups, hosting-account sign-in, Gravatar | F2, F11 | None of these; offline by default |
| Rewrites global git config ("Allow Sourcetree to modify your global Git…", .gitconfig overwritten bug fixed 3.4.22) | release notes 3.4.22, 3.4.23 | Never write global config implicitly |
| Selection lost on auto-refresh; off-screen files not deselected (3.4.28) | release notes | Preserve selection/scroll across refresh by path/SHA identity |
| Hundreds of log files: this machine holds **954** `*sourcetree.log` files, 16 MB, in `%LOCALAPPDATA%\Atlassian\SourceTree` (measured) | measured | No per-session log files by default |
| Modal process dialog for every operation (blocks the window) | F14 | Non-modal progress strip with "Show output" |

### F16. Scale measurements on this repository (2026-12-03, git 2.51.1, read-only)

| Measure | Value |
|---|---|
| Commits reachable from all refs | 3,053 |
| Refs | 607 (139 local heads, 453 remote-tracking, 15 tags) |
| Tracked files | 13,065 |
| `git status --porcelain=v2 -z --branch --untracked-files=all` | 0.08 s |
| `git log --all --date-order -n 500 --format=…` (6 fields) | 0.08 s |
| `git log --all --date-order --format='%H %P'` (whole graph topology) | 0.08 s |
| `git for-each-ref` with upstream tracking | 0.07 s |

Implications: 453 remote branches make *Show Remote Branches* and the REMOTES
tree large (needs folder tree + filter); 139 local branches with `NNN-name`
prefixes make the BRANCHES section long (flat; no `/` folders here); the whole
graph topology is cheap to load at once, so the graph can be computed for all
commits while row text is fetched lazily.

## Recommendations

### R1. Overall shape (MVP)

**MVP** — one top-level, resizable, non-modal **Git window** owned by the
plug-in, with SourceTree's vertical structure: menu bar → (optional) repository
tab strip → toolbar → body split into **sidebar | main area**; the main area
switches between **File Status** and **History** (and later **Search**) via the
sidebar WORKSPACE items and Ctrl+1/2/3. Use real Win32 controls (menu, rebar/
toolbar, tree-view, owner-data list-views, edit/RichEdit) painted for Dark the
way Tandem already does — not WebView2, to keep it native and fast (the binding
WebView2 contract 081/085 would also apply if it were used).

### R2. Tabs vs. windows

**MVP**: one window per repository, opened from the panel's path (repository
root resolved upward); a second open of the same repository activates the
existing window. **Phase 2**: tab strip inside the window (SourceTree style:
"×", "+", "▾", drag to reorder, close menus, re-open at start-up). Reason: the
plug-in is launched from a panel path, so the panel already is the repository
picker; tabs add the New-tab page, bookmarks and persistence work. See UX-Q01.

### R3. Toolbar (MVP)

Copy SourceTree's set and order, as Fluent 2 icons with dark variants
(`saliconset.h`, `check_iconset.py`, 416/417): **Commit · Pull · Push ·
Fetch | Branch · Merge | Stash · Discard · Tag** … right: **Terminal ·
Explorer · Settings**. Drop *Remote* (hosting web page) and *Git-flow* in MVP
(UX-Q08, UX-Q09). Badges: Commit = pending-file count, Pull = behind count,
Push = ahead count of the current branch vs upstream (computed locally from
`for-each-ref --format=%(upstream:track)` — no network needed for the badge
itself). Disabled states as SourceTree (Stash/Discard disabled on a clean
tree; Pull/Push disabled without a remote). *Explorer* could open the repo root
in the **Tandem panel** instead of Windows Explorer (UX-Q10).

### R4. Menu bar (MVP, reduced) / full (Phase 2)

MVP menu bar with SourceTree's menu names and the items that exist in MVP,
keeping SourceTree's shortcuts **inside the Git window** (they do not collide
with the panels because the window has its own accelerator table):
F5 Refresh, Ctrl+1/2/3 views, Ctrl+Shift+C commit, Ctrl+Shift+L pull,
Ctrl+Shift+P push, Ctrl+Shift+F fetch, Ctrl+Shift+B branch, Ctrl+Shift+M
merge, Ctrl+Shift+T tag, Ctrl+Shift+S stash, Ctrl+Shift+R discard selected,
Ctrl+Shift+U checkout, Ctrl+Shift+, repo settings, Shift+Alt+R refresh remote
status, Ctrl+D external diff, Ctrl+Shift+Plus / Ctrl+Shift+Minus stage /
unstage, Ctrl+Del remove, Shift+Alt+L log selected, Shift+Alt+B blame,
Shift+Alt+T terminal, Ctrl+Shift+O open, Ctrl+Enter commit, Esc close
dialog/window. Help menu items that open Atlassian pages are replaced by the
Tandem help page for the plug-in. (UX-Q11.)

### R5. Sidebar

**MVP**: WORKSPACE (File Status with pending count, History; Search in Phase 2),
filter box, BRANCHES (tree by `/`, current branch bold + glyph, ↑n ↓m per
branch), TAGS, REMOTES (remote → branch tree), STASHES. Context menus: branch
(Checkout, Merge into current, Rebase current onto, Pull (tracked), Push to
(tracked), Track remote branch ▸, Rename…, Delete…, Copy name), remote branch
(Checkout…, Pull into current, Merge, Delete on remote…), tag (Checkout…, Push
to ▸, Delete…), remote (Fetch, Edit…, Remove…), stash (Apply, Pop, Delete…,
show). **Phase 2**: SUBMODULES (open as own window/tab), worktrees (better than
SourceTree). **Later**: SUBTREES.

### R6. History view

**MVP**: filter bar (All Branches / Current Branch ▾, ☑ Show Remote Branches,
Date Order / Ancestor Order ▾, Jump to SHA), columns Graph | Description (ref
badges) | Date | Author | Commit, virtual list with streamed loading and the
full graph; single selection → files + details + diff; commit context menu:
Checkout…, Branch…, Tag…, Merge…, Rebase…, Cherry Pick, Reset current branch
to this commit (Soft/Mixed/Hard with explicit warning for Hard), Reverse commit…,
Copy SHA, Copy message. Uncommitted-changes pseudo-row at top.
**Phase 2**: two-commit selection diff, author filter, specific-branch filter,
Archive…, Create Patch…, External Diff, interactive rebase, Diff Vs parent
selector for merges, Search view. **Later**: custom actions.

### R7. Lower panes and diff

**MVP**: changed-files list with SourceTree's sort modes and flat single-column
view (+ path filter); commit details pane exactly like SourceTree (Commit,
Parents as links, Author, Date, Committer, Labels/Tags, message) **without
Gravatar** — a locally drawn initials/identicon disc instead (UX-Q07); unified
diff with hunk headers, ⚙ menu (Ignore whitespace, Show whitespace, Lines of
context 1/3/6/12/25/50/100), binary/large/suppressed summaries, **Stage hunk /
Unstage hunk / Discard hunk** buttons. **Phase 2**: line-selection staging
(Stage/Unstage/Discard lines), Reverse hunk in History, multi-column and tree
file views, syntax highlighting, side-by-side diff (better than SourceTree).

### R8. File Status view

**MVP**: Split view staging exactly as screenshot 2 (Staged files (n) [Unstage
All] [Unstage Selected] with per-row −; Unstaged files (n) [Stage All] [Stage
Selected] with per-row +), Show only filter (Pending default, Conflicts,
Untracked, Ignored, Clean, Modified, All), sort modes, diff at right, commit
box at the bottom: author line (default from git config, alternative author
popup), message with column guide, **Commit options ▾** (Amend latest commit
with history warning, Sign off, Bypass commit hooks), ☐ Push changes
immediately to <upstream>, [Commit] (Ctrl+Enter), recent messages ▾. File
context menu: Stage/Unstage, Discard…, Remove…, Ignore… (dialog as SourceTree),
Stop Tracking, Resolve Conflicts ▸ (Mine/Theirs/Launch merge tool/Mark
resolved/Mark unresolved/Restart merge), Open, Show in Tandem panel, Copy
Path, Log Selected…, Blame Selected…, Track file type in Git LFS.
**Phase 2**: No-staging and Fluid modes (UX-Q03), stash selected files.

### R9. Dialogs (MVP set)

Pull, Push, Fetch, Branch (New/Delete), Merge, Tag (Add/Remove), Stash,
Discard (File Changes / Reset All), Checkout (Existing / New branch),
Uncommitted Changes, Reset to commit, Ignore, Repository Settings (Remotes,
Advanced: identity, ignore list, Edit config file), Options (only ★ items of
F11 that survive the "system git only" decision), Process/progress output.
Fields and option texts as in F4/F10, adapted to Tandem dialog style.

### R10. Progress, refresh, background fetch

**MVP**: non-modal progress strip in the window (current command, spinner,
[Cancel] where safe, [Show output] expander with raw output kept for the last
N operations); errors shown in a dialog with the full output. Auto-refresh
from a directory change watcher on the work tree and `.git` (debounced), with
selection/scroll preserved by path and SHA. Background remote check **off by
default** (network; PRIVACY.md), opt-in interval like SourceTree's "every N
minutes" (UX-Q13). F5 manual refresh.

### R11. Conflict and in-progress states (better than SourceTree)

**MVP**: a persistent **banner** above the main area when a merge, rebase,
cherry-pick, revert or bisect is in progress ("Merge in progress – 3
conflicted files  [Continue] [Abort]"), conflicted files grouped at the top of
the list with the conflict glyph; Resolve Using Mine/Theirs with the rebase
swap warning; launch external merge tool (git `mergetool` config). SourceTree
only shows modal dialogs.

### R12. Git LFS (MVP — maintainer requirement)

**MVP**: detect LFS (`.gitattributes filter=lfs`, `git lfs env`), Repository →
Git LFS ▸ Initialise, Track / untrack patterns (dialog like SourceTree's),
Pull / Fetch / Checkout / Prune LFS content (with remote picker when several
remotes), "LFS content not downloaded – pull now?" prompt, large-file warning
on staging (threshold setting), LFS badge/column for LFS-tracked files in the
file lists. **Phase 2**: **locks** — Lock / Unlock / Force unlock on files,
"Locked by" column, lockable patterns (`--lockable`) — which SourceTree lacks
(UX-Q24).

### R13. Git-flow, Search, Blame, Log Selected, Custom actions

- Search view: **Phase 2** (commit messages / file changes / authors).
- Log Selected (file history window) and Blame: **Phase 2** (both also callable
  from the Tandem panel for the file under the cursor — strong integration
  value; UX-Q19).
- Git-flow: **Later** or never (UX-Q08).
- Custom actions: **Later**.
- Interactive rebase: **Later** (UX-Q18).
- Hosting integrations (accounts, Create pull request, View remote online,
  remote repositories browser): **out of scope**.

### R14. Wireframes

**History view** (annotated with SourceTree region names; widths not to scale):

```
┌──────────────────────────────────────────────────────────────────────────────────┐
│ File  Edit  View  Repository  Actions  Tools  Help                     [title bar]│ menu bar
├──────────────────────────────────────────────────────────────────────────────────┤
│ [ tandemcommander × ] [ + ] [▾]                                (Phase 2 tabs)     │ repository tabs
├──────────────────────────────────────────────────────────────────────────────────┤
│ (+)Commit³ (↓)Pull² (↑)Push¹ (⟳)Fetch | ⑂Branch ⤞Merge | ▤Stash ↶Discard ⌂Tag     │ "control panel"
│                                                   … >_Terminal 📁Explorer ⚙Settings│ (toolbar, badges)
├───────────────┬──────────────────────────────────────────────────────────────────┤
│ WORKSPACE     │ [All Branches ▾] [☑ Show Remote Branches] [Date Order ▾]          │ filter bar
│  File Status 3│                                 [Author name 🔍]  Jump to: [____] │
│ ▶History      ├───────┬───────────────────────────────────┬────────────┬────────┬───┤
│  Search       │ Graph │ Description                       │ Date       │ Author │Cmt│ column header
│ [filter____]  ├───────┼───────────────────────────────────┼────────────┼────────┼───┤
│ ▾ BRANCHES    │ ◉     │ [main][origin/main] backlog: …    │ 3 Dec 16:25│ P. S.  │3a6│ "Branches commits
│   ✓ main  ↑1  │ │●    │ [origin/448-…] [448] Panel tabs…  │ 3 Dec 9:53 │ P. S.  │202│  view" (virtual
│     448-tabs… │ ●╮    │ [447] review 2: per-user runs…    │ 2 Dec 7:20 │ P. S.  │4f5│  list, streamed)
│ ▸ TAGS        │ │●    │ …                                 │            │        │   │
│ ▸ REMOTES     │ ●╯    │ …                                 │            │        │   │
│ ▸ STASHES     ├───────┴───────────────────┬───────────────┴────────────┴────────┴───┤ horizontal splitter
│               │ [file status ▾][≡ ▾](6 f.)🔍│ Commit: 3a694356… [3a69435]       (◯) │ "Commit message
│               │ ✎ backlog/BACKLOG.md        │ Parents: 202f93dc  (link)              │  window" (details)
│               │ + backlog/items/…/desc.md ◀ │ Author: Name <mail>                    │
│               │ + backlog/items/…/issue.md  │ Date:   Thursday 3 Dec 2026 16:25:22   │
│               │ …                           │ Committer: Name   Labels: main, …      │
│               │ "Changed files window"      │ <full message>                         │
│               │                             ├────────────────────────────────────────┤ vertical splitter
│               │                             │ backlog/items/…/desc.md   [⚙▾] [•••]   │ diff header
│               │                             │ Hunk 1 : Lines 1-12        [Reverse hunk]
│               │                             │ +added line                            │ diff pane
│               │                             │ -removed line                          │
├───────────────┴─────────────────────────────┴────────────────────────────────────────┤
│ ⟳ git fetch origin …                                       [Show output] [Cancel]   │ progress strip (new)
└──────────────────────────────────────────────────────────────────────────────────────┘
```

**File Status view**:

```
┌──────────────────────────────────────────────────────────────────────────────────┐
│ menu bar / (tabs) / toolbar — as above                                            │
├───────────────┬──────────────────────────────────────────────────────────────────┤
│ WORKSPACE     │ ⚠ Merge in progress — 2 conflicted files   [Continue] [Abort]     │ in-progress banner (new)
│ ▶File Status 3├──────────────────────────────────────┬───────────────────────────┤
│  History      │ [Pending ▾][file status ▾][≡▾] 🔍     │ README.md        [⚙▾][•••]│ diff header
│  Search       │ Staged files (1)  [Unstage All][Unst.Sel]│ Hunk 1 : Lines 3-9        │
│ [filter____]  │  + README - Kopie (2).md         [−] │   [Stage hunk][Discard hunk]
│ ▾ BRANCHES    │                                      │  context line             │
│   ✓ main      ├──────────────────────────────────────┤ +added line               │ diff pane
│ ▸ TAGS        │ Unstaged files (2) [Stage All][Stage Sel]│ -removed line            │ (hunk/line
│ ▸ REMOTES     │  ? README - Kopie.md             [+] │                           │  staging)
│ ▸ STASHES     │  ✎ README.md                     [+] │                           │
│               ├──────────────────────────────────────┴───────────────────────────┤
│               │ (◯) Name <mail> ▾                                                │ commit box
│               │ ┌─────────────────────────────────────────────────────────────┐ │
│               │ │ Commit message…                                    |col 72  │ │
│               │ └─────────────────────────────────────────────────────────────┘ │
│               │ ☐ Push changes immediately to origin/main  [Commit options ▾]   │
│               │                                     [Recent ▾]  [Commit] [Cancel]│
└───────────────┴──────────────────────────────────────────────────────────────────┘
```

## Candidate requirements

- **UX-R01** The Git window MUST present, top to bottom: a menu bar, a toolbar,
  and a body split into a left sidebar and a main area, in SourceTree's order.
- **UX-R02** The Git window MUST offer a *File Status* view and a *History*
  view, switchable from the sidebar WORKSPACE items and with Ctrl+1 / Ctrl+2.
- **UX-R03** The toolbar MUST contain, in this order, Commit, Pull, Push, Fetch,
  Branch, Merge, Stash, Discard, Tag (left group) and Terminal, Explorer,
  Settings (right group), each with a Fluent 2 icon that has a dark variant.
- **UX-R04** The Commit button MUST show the number of pending files, the Pull
  button the number of commits the current branch is behind its upstream and
  the Push button the number it is ahead, each hidden when zero.
- **UX-R05** Stash and Discard MUST be disabled when the working tree has no
  changes; Pull, Push and Fetch MUST be disabled when the repository has no
  remote.
- **UX-R06** The sidebar MUST list local branches as a tree split on `/`, mark
  the checked-out branch (bold + glyph) and show ↑ahead ↓behind for branches
  with an upstream.
- **UX-R07** The sidebar MUST list tags, remotes (each with its remote-tracking
  branches as a `/` tree) and stashes, and a filter box MUST filter all of them
  by name.
- **UX-R08** Each sidebar item MUST have the context menu listed in R5, and
  double-clicking a local branch MUST check it out (with the uncommitted-changes
  choice when needed).
- **UX-R09** The History view MUST show the columns Graph, Description, Date,
  Author and Commit, with ref badges (local branch, remote branch, tag, HEAD)
  drawn before the subject in the Description column.
- **UX-R10** The History view MUST draw the commit graph with coloured lanes
  for all loaded commits and MUST stay responsive (scrolling, selection) while
  further commits are loaded in the background.
- **UX-R11** The History filter bar MUST offer All Branches / Current Branch,
  Show Remote Branches, Date Order / Ancestor Order and Jump to (full or partial
  SHA), and MUST remember the choices per repository.
- **UX-R12** When the working tree has changes, the History view MUST show an
  *Uncommitted changes* row at the top of the list.
- **UX-R13** Selecting one commit MUST show its changed files (bottom-left), its
  details (Commit, Parents as links that select the parent row, Author, Date,
  Committer, refs, full message) and the diff of the selected file.
- **UX-R14** The commit context menu MUST offer at least Checkout…, Branch…,
  Tag…, Merge…, Rebase…, Cherry Pick, Reset current branch to this commit
  (Soft / Mixed / Hard), Reverse commit…, Copy SHA to Clipboard.
- **UX-R15** A *Hard* reset, a discard and a force push MUST each require an
  explicit confirmation that names what will be lost; force push MUST be
  disabled unless enabled in the options, and MUST use `--force-with-lease`
  when the safe variant is chosen.
- **UX-R16** The File Status view MUST show *Staged files (n)* above *Unstaged
  files (n)* with the buttons Unstage All / Unstage Selected and Stage All /
  Stage Selected, and a per-row − / + button, as in screenshot 2.
- **UX-R17** Space or double-click on a file row MUST toggle its staged state;
  Ctrl+Shift+Plus MUST stage and Ctrl+Shift+Minus unstage the selection.
- **UX-R18** The file lists MUST offer Show only (Pending, Conflicts,
  Untracked, Ignored, Clean, Modified, All) and Sort by (file status, path,
  path reversed, file name, file name reversed), and a path filter box.
- **UX-R19** The diff pane MUST show a unified diff split into hunks with
  *Stage hunk* / *Discard hunk* on unstaged files and *Unstage hunk* on staged
  files; *Discard hunk* MUST ask for confirmation.
- **UX-R20** The diff pane MUST offer Ignore whitespace, Show whitespace and
  Lines of context (1, 3, 6, 12, 25, 50, 100), and MUST show a summary instead
  of a diff for binary files, LFS pointers, renames/mode changes and files above
  the configured size limit.
- **UX-R21** The commit box MUST offer the message field, Amend latest commit
  (warning when it rewrites a pushed commit), Sign off, Bypass commit hooks,
  Push changes immediately to <upstream>, a recent-messages list, and MUST
  commit on Ctrl+Enter.
- **UX-R22** The commit box MUST show the author identity git will use (from
  the repository / global git config) and allow an alternative author for one
  commit.
- **UX-R23** The file context menu in File Status MUST offer Stage/Unstage,
  Discard…, Remove…, Ignore…, Stop Tracking, Resolve Conflicts ▸ (Mine, Theirs,
  external merge tool, Mark resolved, Mark unresolved, Restart merge), Open,
  Copy path and Show in the Tandem panel.
- **UX-R24** While a merge, rebase, cherry-pick or revert is in progress, the
  window MUST show a persistent banner naming the operation and the number of
  conflicted files with Continue and Abort actions.
- **UX-R25** Pull, Push, Fetch, Branch, Merge, Tag, Stash, Discard, Checkout and
  Reset dialogs MUST offer the fields and options listed in F4 (minus hosting
  and Mercurial items).
- **UX-R26** Every git operation that runs longer than a moment MUST show
  progress inside the Git window without blocking it, with a way to see the
  full command output; a failed operation MUST show its full output.
- **UX-R27** The window MUST refresh automatically after file-system changes in
  the work tree or `.git` (debounced) and on F5, and MUST keep the selected
  file/commit and the scroll position across a refresh.
- **UX-R28** The plug-in MUST NOT contact any network service on its own unless
  the user enabled background remote checks; no avatars from gravatar.com, no
  telemetry, no update checks of its own.
- **UX-R29** The Git LFS menu MUST offer Initialise, Track / untrack patterns,
  Pull, Fetch, Checkout and Prune LFS content, asking for the remote when there
  are several.
- **UX-R30** When a repository uses LFS but the content is missing, the window
  MUST offer to download it; staging a file above the configured size that is
  not LFS-tracked MUST warn and offer to track its type in LFS.
- **UX-R31** LFS-tracked files MUST be marked as such in the file lists.
- **UX-R32** The Git window MUST look correct in both Tandem themes (Light and
  Dark) including menus, list headers, graph colours, ref badges, diff colours,
  dialogs and the commit box, and MUST switch with Tandem's theme without a
  restart.
- **UX-R33** All Git-window functions available from the toolbar and menus MUST
  be reachable by keyboard, with the SourceTree shortcuts listed in R4 active
  while the Git window has focus.
- **UX-R34** The Repository Settings dialog MUST let the user add, edit and
  remove remotes, set a repository-specific user name/e-mail (or use global),
  edit `.gitignore` and open `.git/config` in an editor.
- **UX-R35** Opening the Git window for a repository that already has a Git
  window MUST activate that window instead of opening a second one.
- **UX-R36** Window size, position, splitter positions, view, filter choices and
  column widths MUST be remembered (per repository where they are
  repository-specific).
- **UX-R37** Repository paths and file names with non-ASCII characters (e.g.
  `README - Kopie.md`, Czech/Asian names) MUST display and round-trip exactly
  in every list, dialog and command.
- **UX-R38** Checking out a commit that detaches HEAD, and leaving a detached
  HEAD whose commits would become unreachable, MUST warn before acting.

## Risks and traps

- **Scope explosion.** SourceTree has ~80 commands, ~35 dialogs and ~1,700 UI
  strings (measured: `Labels` ≈1,158 + `Messages` ≈570). Copying "all of it"
  is a multi-feature effort; MVP must be cut hard (R1–R12) or the item will be
  split against the "split only in the extreme case" rule.
- **UI strings and translations.** Every new string breaks `build.cmd full`
  until the two-stage `.slt` refresh runs (084, stop-rules §2.13); a plug-in of
  this size needs its own string bundles planned up front; DeepL register pins
  for de/fr/nl/es (`translations/ui-overrides.json`). Use `LoadStrW` for wide
  sinks.
- **Dark theme.** List-view headers are painted by the program
  (`ThemePaintDarkHeaderItem`, 044/049) and probes check pixels (407); custom
  controls (graph, ref badges, diff, banner) must have dark palettes; rebar
  rules (418) if a rebar hosts the toolbar; icons from the active icon set with
  dark variants, new ones in `tools/brand/fluent-icons/` (416/417). SourceTree's
  own history (F1) shows how many contrast bugs a late dark mode produces.
- **Text encoding.** Paths are WTF-8 in the core (066); git emits UTF-8 with
  `core.quotepath` quoting unless `-z` / `core.quotepath=false` is used; commit
  messages may be in other encodings (`i18n.commitEncoding`). A display layer
  that goes through a code page would mangle names (standing rules on text).
  Window titles via `SplSetWindowTitleW` (100).
- **Data loss.** Discard, Reset All, Hard reset, Remove, Clean, Restart merge,
  stash drop, branch force-delete and force push are destructive; the "safe to
  delete?" fail-closed rule (098) applies in spirit; SourceTree offers *Keep
  backups on destructive operations* and Tandem's *Send deleted files to the
  Recycle Bin* (`UseRecycleBin` label exists in SourceTree too).
- **Auto-refresh races.** A refresh while the user stages/selects caused
  SourceTree's lost-selection bugs; also index.lock contention when refresh runs
  `git status` during a write operation. Refresh must be suspended while an
  operation runs and selection kept by identity.
- **Closing for installer updates.** A plug-in window must follow the
  unattended-close contract (080/088/118) and never be destroyed inside its own
  menu/box (143, `salloopclose.h`); a running git operation (push in progress)
  must be handled at close.
- **`SalamanderBusy` / idle decisions** (421) if the window polls or refreshes
  from timers.
- **Network and PRIVACY.md.** Background fetch, avatars, "View remote online",
  help links and any URL the program opens are public-claim changes that must
  land in the same change as `PRIVACY.md` (083). Credentials: git's own
  credential helper prompts may appear (GCM windows) — the plug-in must not
  capture or store passwords itself (085: never into a history).
- **Keyboard shortcut collisions** inside the Git window are harmless, but a
  global shortcut that opens the window must not collide with panel keys
  (other agent's topic).
- **Performance claims.** This repository is small (0.08 s for status/log);
  repositories with 100k+ commits or 500k files need the same non-blocking
  design; test on a large public repo, not only here.
- **Screenshot ambiguity.** In screenshot 1 the bottom-right pane shows commit
  details under a header that carries diff controls (⚙, •••) of the selected
  file; where the diff lives in the History view must be decided (UX-Q05), not
  guessed.
- **Mine/Theirs semantics** swap during rebase; SourceTree warns
  (`ConfirmResolveRebaseMsg`) — the plug-in must too.
- **SourceTree conventions that are wrong for Tandem**: "Commit" button that
  only switches views; Discard labelled "Revert…" in the menu; Atlassian help
  links; hosting accounts — copy layout, not these quirks blindly.

## Open questions for the clarify phase

### UX-Q01 — One window per repository or tabs
**Question**: Should the Git window host one repository (one window per repository) or several repositories as SourceTree-style tabs?
**Why it matters**: Tabs add the tab strip, New-tab page, bookmarks/recent list, tab persistence and per-tab state; one window per repository is simpler and fits "open from the panel path".
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One window per repository in MVP; tabs in Phase 2 | Smallest MVP; taskbar shows one entry per repository; re-opening activates the existing window |
| B | Tabs from MVP (+ / × / ▾, drag, Close All But This) | Closest to SourceTree; more work (New-tab page, persistence) |
| C | One single Git window that switches repository on demand (no tabs) | Simplest state, but losing context when switching |

### UX-Q02 — Views in MVP
**Question**: Which main views are in the MVP: File Status, History, Search?
**Why it matters**: Search (messages / file changes / authors) is a third list view with its own queries.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | File Status + History in MVP, Search in Phase 2 | Covers daily work; sidebar shows Search greyed or hidden until then |
| B | All three in MVP | Larger MVP; pickaxe search can be slow on big repos |
| C | History only, commit via a dialog | Departs from SourceTree layout |

### UX-Q03 — Staging modes
**Question**: Which staging modes should exist: Split view (screenshot 2), No staging (checkbox list), Fluid?
**Why it matters**: Each mode changes the File Status layout, commit semantics and commands.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Split view only in MVP; No staging in Phase 2 | One layout to build and test |
| B | Split + No staging in MVP | Users who never stage get a simpler flow sooner |
| C | All three as SourceTree | Most work; Fluid is rarely used |

### UX-Q04 — Hunk and line staging
**Question**: Is hunk staging (Stage/Unstage/Discard hunk) in MVP, and line staging (select lines → Stage/Discard lines)?
**Why it matters**: Requires building patches from the diff and `git apply --cached`; line staging needs a selectable diff control.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Hunks in MVP, lines in Phase 2 | Most of the value early; line selection UI later |
| B | Both in MVP | Full SourceTree parity at start; bigger diff control effort |
| C | Neither in MVP (whole files only) | Simplest; loses a key SourceTree feature |

### UX-Q05 — Where the diff lives in History view
**Question**: In the History view, where is the diff of the selected file shown, given the screenshot puts the commit details in the bottom-right pane?
**Why it matters**: Defines the History layout; the screenshot's right pane carries diff chrome (⚙, •••) above the details.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Bottom-right split vertically: details on top (collapsible), diff below | All three visible; matches both annotations |
| B | Bottom-right shows details until a file is clicked, then the diff (toggle back via commit row) | Saves space; hides details while reading a diff |
| C | Three columns: files, diff, details | Wide windows only |

### UX-Q06 — Commit graph scope
**Question**: Is the full lane graph (coloured lanes, merges) required in MVP, or is a simplified graph acceptable at first?
**Why it matters**: The graph is the visual signature of SourceTree and one of the larger custom-drawing tasks (incl. dark palette).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Full graph in MVP | Looks like SourceTree from day one |
| B | Dots + parent lines without colours first | Faster MVP; visible gap to SourceTree |
| C | No graph in MVP | Not acceptable for "same layout" goal |

### UX-Q07 — Avatars
**Question**: What should the commit details and author line show instead of SourceTree's Gravatar avatar?
**Why it matters**: Gravatar sends an e-mail hash per author to a third party — a PRIVACY.md change and a network dependency.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Locally drawn initials disc (colour from e-mail hash), no network | Same visual slot; no privacy change |
| B | No avatar at all | Simplest |
| C | Gravatar opt-in (off by default) | Needs PRIVACY.md text, caching, offline handling |

### UX-Q08 — Git-flow
**Question**: Is Git-flow (toolbar button, init, start/finish feature/release/hotfix) in scope?
**Why it matters**: A whole menu, three dialogs and a dependency on the git-flow extension being present.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Not in scope (Later at most); toolbar slot omitted | Smaller scope; few users rely on it |
| B | Phase 2 | Needs detection of `git flow` availability |
| C | MVP | Full SourceTree parity |

### UX-Q09 — Toolbar composition
**Question**: Should the toolbar copy SourceTree exactly (incl. Git-flow and Remote) or use the reduced set Commit, Pull, Push, Fetch | Branch, Merge | Stash, Discard, Tag … Terminal, Explorer, Settings?
**Why it matters**: *Remote* opens the hosting web page (network/URL claim); Git-flow depends on UX-Q08.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Reduced set; Refresh added at right | Every button works offline |
| B | Exact SourceTree set | Two buttons need hosting/git-flow support |
| C | User-customisable toolbar | Extra settings UI |

### UX-Q10 — "Explorer" and "Terminal" buttons
**Question**: What should Explorer and Terminal open?
**Why it matters**: Tandem is itself a file manager; SourceTree opens Windows Explorer and Git Bash/cmd.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Explorer → navigate the active Tandem panel to the repository root (Shift = Windows Explorer); Terminal → the terminal Tandem uses for its command line, in the repo root | Tight integration |
| B | Exactly as SourceTree (Windows Explorer; Git Bash if found, else cmd) | Familiar to SourceTree users |
| C | Configurable both | Settings UI |

### UX-Q11 — Keyboard shortcuts inside the Git window
**Question**: Should the Git window adopt SourceTree's shortcut set (Ctrl+1/2/3, F5, Ctrl+Shift+C/L/P/F/B/M/T/S/R/U, Ctrl+D, Shift+Alt+L/B/T, Ctrl+Enter…)?
**Why it matters**: Muscle memory of SourceTree users vs. Tandem's own conventions; shortcuts are window-local.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Adopt SourceTree's set verbatim (window-local) | Zero relearning; documented in help |
| B | Tandem-style keys (e.g. F-keys like a commander) | New mapping to learn |
| C | SourceTree set + user remapping | Extra configuration work |

### UX-Q12 — Dialog before every remote operation
**Question**: Should Pull / Push / Fetch always open their dialogs (SourceTree) or run immediately with defaults, with Shift+click (or a ▾) for the dialog?
**Why it matters**: Daily friction vs. safety and discoverability of options.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Dialog by default (SourceTree), option "run without dialog" | Familiar and safe |
| B | One-click with defaults, dialog via ▾ | Faster; diverges from SourceTree |
| C | Pull/Fetch one-click, Push always dialog | Mixed |

### UX-Q13 — Background remote check
**Question**: Should the window fetch periodically in the background to update Pull/Push badges, and with which default?
**Why it matters**: Network activity without user action (PRIVACY.md), credential prompts at unexpected times, battery.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Off by default; opt-in "every N minutes" per repository | Badges show local knowledge until fetch |
| B | On by default every 10 minutes (SourceTree-like) | Up-to-date badges; PRIVACY.md change; prompts |
| C | Never; only manual Fetch | Simplest |

### UX-Q14 — Auto-refresh
**Question**: Should the window refresh automatically on file-system changes (default on, like SourceTree), and also while not focused?
**Why it matters**: Responsiveness vs. CPU/disk load on big trees; selection stability.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | On; while unfocused only mark "stale" and refresh on activation | Low load, always fresh when looked at |
| B | On always | SourceTree behaviour; more load |
| C | Manual only (F5) | Simplest; feels stale |

### UX-Q15 — Where settings live
**Question**: Should Git settings be in an Options dialog inside the Git window (SourceTree: Tools → Options) or in the plug-in's configuration dialog in Tandem (Plugins → Configure)?
**Why it matters**: Discoverability and consistency with other plug-ins.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One dialog, reachable from both (Tools → Options in the Git window and Tandem's plug-in Configure) | Consistent and discoverable |
| B | Only in the Git window | SourceTree-like |
| C | Only Tandem's plug-in configuration | Tandem-like |

### UX-Q16 — Which global options to offer
**Question**: Which SourceTree options (F11 ★) should the plug-in offer in MVP?
**Why it matters**: Each option is UI, strings, tests; some map to git config (push.default, pull.rebase, autocrlf) that the plug-in may prefer not to write.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Plug-in behaviour options only (refresh, background check, log batch, diff limits/whitespace/context, external diff/merge tool, force push enable + safe, push-after-commit default, column guide, theme follows Tandem); git config is read, not written | Small, safe; git config stays the user's |
| B | Also git-config-backed settings (identity, push.default, pull.rebase, autocrlf, fetch prune/tags) | Closer to SourceTree; writes global config |
| C | Full SourceTree list minus Mercurial/hosting | Largest |

### UX-Q17 — Destructive operations policy
**Question**: How should destructive actions behave: confirmation only, or also backups / Recycle Bin?
**Why it matters**: Discard, Reset All, Hard reset, Remove of untracked files, stash drop lose data irreversibly.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Confirmation naming the files/commits, plus discarded untracked/modified files go to the Recycle Bin (or a stash-like backup) by default | Safest; matches Tandem's "never lose data" |
| B | Confirmation only (SourceTree default) | Simpler |
| C | Confirmation + optional backups (SourceTree option) | Middle |

### UX-Q18 — Interactive rebase
**Question**: Is interactive rebase (reorder, squash, edit message, delete commits) in scope?
**Why it matters**: A complex dialog and long-running state machine with conflicts.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Later | MVP keeps plain rebase only |
| B | Phase 2 | Power-user feature sooner |
| C | MVP | Big MVP |

### UX-Q19 — Blame and file history integration with panels
**Question**: Should Log Selected (file history) and Blame be available, and also directly from a Tandem panel for the file under the cursor?
**Why it matters**: High-value integration unique to a file manager; extra windows.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2, both from the Git window and from the panel (plug-in menu) | Strong differentiation |
| B | MVP, Git window only | SourceTree parity |
| C | Later | Smaller scope |

### UX-Q20 — Submodules and worktrees
**Question**: How should submodules (and worktrees) appear?
**Why it matters**: Each submodule is its own repository; worktrees are unsupported in SourceTree.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: submodule changes shown as entries with summary; Phase 2: SUBMODULES and WORKTREES sidebar sections, "Open" opens another Git window | Correct display early, management later |
| B | Full SourceTree submodule actions in MVP (add, update, delete) | Larger MVP |
| C | Ignore both | Wrong display of submodule changes |

### UX-Q21 — Stash scope
**Question**: Which stash functions are in MVP?
**Why it matters**: Stash button, sidebar section, apply/pop/drop and stash view.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Stash (message, keep staged, include untracked), list, view, apply, pop, delete in MVP | Parity with SourceTree's daily use |
| B | Also "stash selected files" in MVP | Needs `git stash push -- paths` UI |
| C | Stash in Phase 2 | Toolbar button disabled at first |

### UX-Q22 — Conflict resolution tools
**Question**: What conflict resolution is offered: Mine/Theirs + external merge tool only, or also a built-in merge view?
**Why it matters**: A built-in 3-way merge editor is a large component.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Mine/Theirs, Mark resolved/unresolved, Restart merge, external merge tool from git's `merge.tool` config; built-in merge Later | SourceTree parity, small |
| B | Built-in simple conflict-marker editor in Phase 2 | Better than SourceTree |
| C | External tool only | Minimal |

### UX-Q23 — External diff/merge tool configuration
**Question**: Should the plug-in have its own list of diff/merge tools (SourceTree) or use git's `diff.tool` / `merge.tool` configuration?
**Why it matters**: Duplicated configuration vs. reuse of the user's git setup.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Use git's difftool/mergetool config; offer to set it in the options | One source of truth |
| B | Own list like SourceTree (Beyond Compare, KDiff3, P4Merge, Custom…) | Familiar; duplicate config |
| C | Tandem's own compare (FileComp plug-in) for diff, git mergetool for merge | Integration with existing plug-in |

### UX-Q24 — Git LFS locks
**Question**: Should the plug-in support LFS file locking (lock, unlock, force unlock, "locked by" column) — which SourceTree does not?
**Why it matters**: Locking needs network calls to the LFS server and a lockable-pattern UI; valuable for binary assets.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2 | MVP covers SourceTree's LFS parity first |
| B | MVP | Ahead of SourceTree at launch |
| C | Not in scope | Parity only |

### UX-Q25 — Large-file warning
**Question**: Should staging a large file that is not LFS-tracked warn (SourceTree), and at which default size?
**Why it matters**: Prevents bloated history; nagging if the threshold is low.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Warn at ≥ 10 MB with "Track this type in LFS" action; threshold configurable | Helpful default |
| B | Warn only in repositories that already use LFS | Less nagging |
| C | No warning | Simplest |

### UX-Q26 — Progress presentation
**Question**: Should git operations show a modal progress dialog (SourceTree) or a non-modal progress strip inside the window?
**Why it matters**: Modal dialogs block the window (a SourceTree weakness); non-modal needs rules for conflicting operations.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Non-modal strip with [Show output]/[Cancel]; one write operation at a time (others queued or refused); modal only for operations that must not be interrupted | Responsive |
| B | Modal dialog with "Show full output" (SourceTree) | Simpler concurrency |
| C | Status bar text only | Little feedback |

### UX-Q27 — Commit options
**Question**: Which commit options are in MVP: amend, sign-off, bypass hooks, push immediately, alternative author, message history, GPG signing?
**Why it matters**: Each is UI + behaviour; GPG/SSH signing depends on user setup and may prompt.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Amend, sign-off, bypass hooks, push immediately, alternative author, recent messages; signing follows `commit.gpgsign` silently | SourceTree parity |
| B | Also an explicit "Sign commit" toggle | Better than SourceTree |
| C | Amend + push immediately only | Minimal |

### UX-Q28 — History defaults
**Question**: What are the default History filters: All Branches or Current Branch; Show Remote Branches on or off; Date or Ancestor order?
**Why it matters**: With 453 remote branches (this repository) "All + remote" is noisy; SourceTree defaults to All Branches + Show Remote Branches + Date Order.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | SourceTree defaults (All Branches, remote on, Date Order), remembered per repository | Familiar |
| B | Current Branch, remote off | Quieter on big repos |
| C | All Branches, remote off | Middle |

### UX-Q29 — Log loading strategy
**Question**: Should the History load all commits (graph complete, memory heavier) or in batches like SourceTree's "Log rows to fetch per load"?
**Why it matters**: Graph correctness, Jump-to speed and memory on 100k+ commit repositories.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Load topology (SHA + parents) for all commits, details lazily per visible row | Correct graph, fast jump, bounded text memory |
| B | Batches of N rows (SourceTree) | Simpler; graph and jump limited |
| C | Fixed cap (e.g. last 10,000 commits) | Fast; incomplete history |

### UX-Q30 — File list views
**Question**: Which file-list presentations are in MVP: flat single column, flat multi-column (Filename | Path | Status), tree?
**Why it matters**: Tree view needs folder aggregation and staging of folders (a SourceTree bug area).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Flat single column in MVP; multi-column and tree in Phase 2 | Matches screenshot |
| B | All three in MVP | Parity |
| C | Tree only | Not SourceTree's default |

### UX-Q31 — Diff presentation
**Question**: Unified diff only (SourceTree) or also side-by-side?
**Why it matters**: Side-by-side is a clear improvement but doubles diff rendering work; hunk staging is simplest in unified.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Unified in MVP, side-by-side toggle in Phase 2 | SourceTree parity first |
| B | Both in MVP | Larger diff control |
| C | Unified only, forever | Simplest |

### UX-Q32 — Syntax highlighting in diffs
**Question**: Should the diff pane highlight syntax (SourceTree option)?
**Why it matters**: Needs a highlighter (Tandem's internal viewer may have one) and dark palettes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Later (reuse an existing highlighter if the viewer has one) | Smaller MVP |
| B | Phase 2 | Nicer diffs sooner |
| C | Never | Plain diffs |

### UX-Q33 — Clone / Init / Add repository
**Question**: Should the plug-in offer Clone, Create (init) and Add repository (SourceTree's New-tab page), or only open existing repositories from the panel path?
**Why it matters**: Clone needs URL input, credentials, progress, destination choice; init is trivial.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: open existing + "Initialise repository here" when the path is not a repository; Clone in Phase 2 | Fits panel-driven model |
| B | Clone + Init in MVP | Complete starter flow |
| C | Open existing only | Smallest |

### UX-Q34 — Repository list / bookmarks
**Question**: Is a SourceTree-like repository list (bookmarks, recent repositories) needed?
**Why it matters**: Tandem's panels, hot paths and history already navigate to repositories.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No bookmarks; a "Recent repositories" list in File menu | Small, useful |
| B | Full Bookmarks sidebar (Ctrl+B) | SourceTree parity, duplicate of Tandem features |
| C | Nothing | Must reopen from panel |

### UX-Q35 — Ahead/behind and branch name in window title / tab
**Question**: What should the window title show?
**Why it matters**: Multiple Git windows on the taskbar must be distinguishable.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | "<repo name> (<branch> ↑n ↓m) — Git — Tandem Commander" | Distinguishable, informative |
| B | "<repo name> — Git" | Minimal |
| C | Full path | Long titles |

### UX-Q36 — Theme behaviour
**Question**: Should the Git window simply follow Tandem's Light/Dark theme (no own theme option)?
**Why it matters**: SourceTree has its own theme switch; Tandem has one theme system.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Follow Tandem's theme, switch live | One source of truth |
| B | Own option (Follow Tandem / Light / Dark) | More testing |
| C | Light only first | Contradicts the brief |

### UX-Q37 — Hosting integration
**Question**: Is any hosting integration in scope (View remote online, Create pull request, accounts)?
**Why it matters**: Network, URLs (PRIVACY.md), credentials, provider APIs.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | None; at most "Copy remote URL" and "Open remote URL in browser" (explicit user action) in Phase 2 | No accounts, small claim change |
| B | Create pull request via web URL patterns (GitHub/GitLab/Bitbucket) | Convenience; per-provider URL rules |
| C | Full accounts like SourceTree | Large; credential storage |

### UX-Q38 — Custom actions
**Question**: Should SourceTree's Custom Actions (user scripts with $REPO/$FILE/$SHA, own shortcuts) be supported?
**Why it matters**: Power feature; Tandem has its own user menu that may cover it.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Later (or rely on Tandem's user menu) | Smaller scope |
| B | Phase 2 | SourceTree parity |
| C | Never | — |

### UX-Q39 — Commit row date and author format
**Question**: How are Date and Author shown in History (SourceTree: `d MMM yyyy H:mm`, `Name <email>`)?
**Why it matters**: Readability; relative dates ("2 hours ago") are popular in other clients.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | SourceTree format using the Windows locale, author name only (e-mail in tooltip/details), option for author date vs commit date | Familiar, compact |
| B | Relative dates with absolute in tooltip | Modern; less SourceTree-like |
| C | Configurable | More options |

### UX-Q40 — Menu bar completeness in MVP
**Question**: Should the MVP menu bar contain only implemented items, or the full SourceTree menu tree with unimplemented items hidden?
**Why it matters**: Users looking for SourceTree items; avoiding dead menu entries.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Same menu names and order as SourceTree; only implemented items present | Familiar structure, no dead items |
| B | Full tree, unimplemented items disabled | Shows roadmap; confusing |
| C | Minimal menus (File/View/Help), everything else in toolbar/context menus | Departs from SourceTree |

### UX-Q41 — Partial-path opening and nested repositories
**Question**: When the panel path is inside a submodule or nested repository, which repository opens?
**Why it matters**: The innermost `.git` is the nearest repository; users may expect the superproject.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The innermost repository; Git window offers "Open parent repository" when it is a submodule | Predictable |
| B | Ask when ambiguous | Extra prompt |
| C | Always the outermost | Surprising inside submodules |

### UX-Q42 — Remote branch deletion and tag deletion on remotes
**Question**: Are operations that change the remote (delete remote branch, remove tag from all remotes, push tag) in MVP?
**Why it matters**: They affect other people; need strong confirmations.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP with explicit confirmation naming the remote | Parity, safe |
| B | Phase 2 | Smaller MVP |
| C | Never (CLI only) | Gap vs SourceTree |

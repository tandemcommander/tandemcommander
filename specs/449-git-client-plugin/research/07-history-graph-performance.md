# 07 — History view: commit graph, ref badges, ordering, filtering, performance

Research agent 7 of feature 449 (Git Client plug-in). Prefix `GR`. Date 2026-12-03.
Read-only: nothing in the repository was changed except this file; the prototypes used for the
measurements live in the session scratchpad (`...\scratchpad\gr07\lanes.py`, `examples.py`,
`frontier.py`) and are not product code.

## Scope of this research

The History view is the central pane of SourceTree (screenshot `temp/git_client/git_client.png`, the
region annotated *Branches commits view*): a filter bar (All Branches ▾, Show Remote Branches, Date
Order ▾, Author Name, Jump to:), a virtual list with the columns Graph | Description | Date | Author |
Commit, ref badges ("chips") in the Description column, and the commit graph. This document covers
how SourceTree and comparable clients (GitKraken, Fork, TortoiseGit, gitk, `git log --graph`, VS Code
Git Graph by mhutchie, gitamine) lay out and draw the graph; specifies a concrete, incremental,
pure (testable in `saltests`) lane-layout algorithm with its data model and worked examples; the
rendering in Win32 within what the project already uses; the git commands, their cost measured on
this repository and extrapolated to 100 k and 1.3 M commits (Linux kernel), with budgets; refresh
semantics; and the Search view / file log. It does not cover the Changed-files and Commit-details
panes, the sidebar, the actions on commits (checkout, reset, cherry-pick ...) or the git-process
layer in general (other agents), except where the History view depends on them.

## Findings

### F1 — SourceTree's History view, read from the screenshot (measured pixels)

Measured on `temp/git_client/git_client.png` (1911 × 1249, 100 % scale) with PIL crops:

- **Rows** are 19 px apart (rows at y = 171, 190, 209 ...). One commit per row; no row is ever
  shared by two commits.
- **Lanes** are about 12 px apart (lane 0 centre x ≈ 413, lane 1 x ≈ 425).
- **Commit dot**: filled circle, diameter ≈ 7 px, anti-aliased, with a 1-px background-coloured
  halo that interrupts the lane line above and below the dot.
- **HEAD node** (first row, selected): a ring — blue outer circle, white centre, white halo,
  diameter ≈ 11 px; the lane line continues below it.
- **Lines**: 2 px wide, anti-aliased, vertical lines straight. A merge edge ("[446] merge main" row)
  leaves the node as a short ~45° diagonal (≈ 7 px right over ≈ 4 px down) and then runs vertically
  in the new lane — the **angular** style (not Bézier curves). The second lane converges back into
  lane 0 further down with the mirrored diagonal.
- **Colours**: lane 0 `#3572B0` (53, 114, 176), lane 1 `#F05C75` (240, 92, 117); selection
  background `#3399FF`. A lane keeps its colour for its whole length.
- **Ref chips** in the Description column, before the subject: rounded rectangle, a blue square with
  a white branch glyph on the left, the name on a light background (`main`, `origin/main`,
  `origin/448-tabs-startup-no-jump`, `447-installer-silent-simple`). Local and remote branches at the
  same commit are **separate chips** (`main`, `origin/main`). A small **"…" chip** collapses further
  refs on the first row. A black ring (○) before the first chip marks the checked-out branch.
- The **HEAD row is bold** (first row; it is also the selected one, so selection vs. HEAD cannot be
  told apart from this one image — the TortoiseGit manual documents bold for HEAD, see F3).
- **Date** column shows the user's locale short format with time: `3 pro 2026 16:25` (Czech
  locale, commit date — see F2 for the author-date option). **Author** column shows
  `Name <email>` truncated (`Pavel Stupka <pav...`). **Commit** column: 7 hex digits (`3a69435`).
- The filter bar: `All Branches ▾`, `☑ Show Remote Branches`, `Date Order ▾`; right side:
  `Author Name` search box with a magnifier, `Jump to:` button. Column header: Graph, Description,
  Date, Author, Commit.
- No *Uncommitted changes* row is visible: the working tree was clean when the screenshot was taken
  (SourceTree shows that row only when there are changes — F2).
- No stash appears in the graph (the sidebar has a STASHES section).

### F2 — SourceTree's history implementation, read from its binaries (3.4.32, installed here)

SourceTree 3.4.32 is installed on this machine
(`C:\Users\pavel\AppData\Local\SourceTree\app-3.4.32`). Strings read (read-only) from
`SourceTree.Dvcs.Git.dll`, `SourceTree.Api.UI.Wpf.dll`, `SourceTree.Localisation.dll`:

- **The log command** (method `LogRevisions`): `git log` with `--branches` / `--branches={0}`,
  `--tags`, `--remotes`, `--author={0}`, `--full-history`, `--stat` (only with the optional
  "modified files column"), `--topo-order` | `--date-order`, `--no-merges`, `--first-parent`,
  `--format=%H %h %P %ai|%ci %cn <%ce> %an <%ae> %d %s` (setting `GitLogUseAuthorDate` picks
  `%ai`/`%ci`), `--decorate=full`, `--date=iso`. **It pages with `--skip={0} --max-count={0}`**
  (`LoadNextLogBatchFrom`, setting `LogBatchSize`, UI label *"Log rows to fetch per load:"*, a
  `MoreCommitsLogRow` at the end of the list). It does **not** use `--all` (so `refs/stash`,
  `refs/notes/*` and other hidden refs never enter the graph).
- **Jump to**: *"Enter a full or partial commit SHA to jump to in the log:"*; when the target is not
  loaded yet: *"Loading {0} commits to reach commit '{1}'..."* — it keeps loading batches until it
  finds the commit. `JumpToLabelName` also exists (jump to a branch/tag name).
- **Options** (localised strings): `All Branches`, `Current Branch`, `Show Remote Branches`,
  `Date Order`, `Ancestor Order`, `First Parent`, *"Display author date instead of commit date in
  log"*, *"Show Tag Labels"*, *"Collapsed Tags/Branches of Log Row"* (the "…" chip),
  *"Show Log Modified Files Column (but be aware this may increase the time taken to load the Log
  rows)"*, *"Load avatar images from gravatar.com"* (URL template
  `https://www.gravatar.com/avatar/{0}?s={1}&d=identicon` — a network request per author e-mail
  hash).
- **Colours**: `GetBranchColor`, `_branchColors`, `ClearBranchColors`, `NewLogGraphColourNotIn` —
  SourceTree keeps a colour per branch line and picks a new colour *not in* a set (the neighbours'),
  i.e. colours are not simply the column index.
- **Uncommitted row**: `UncommittedChanges`, `IsUncommittedRowSelected`,
  `uncommittedLineIncludedInRows`, `CanExecuteSingleSelectionNotUncommitted` — a pseudo-row with
  its own line into the graph, excluded from commit actions.
- **Search view** (`GetSearchProcess`): modes *Commit Messages* (`--grep="{0}"`), *Authors*
  (`--author="{0}"`), *File Changes* (`-S {0} --pickaxe-all`); `--all --full-history`.
- **File log**: `--follow`; the shell integration opens `log -f "<file>"` (*"filelog <file> : Opens
  the repository and then opens the log for <file>"*).
- **Per-user settings** on this machine (`...\Atlassian\SourceTree.exe_Url_...\3.4.32.0\user.config`):
  `LogOrdering = 0`, `LogIncludeRemoteBranches = True`.
- Atlassian KB: *"By selecting Date Order or Ancestor Order, users can choose to display the graph
  log via commit's date order or ancestry path"*; the default graph corresponds to
  `git log --graph --all --date-order`; branch filter *All Branches* / *Current Branch*
  (https://support.atlassian.com/sourcetree/kb/viewing-log-history-of-a-repository/).
- Known SourceTree defects: the graph is drawn wrong in Date Order when commits share a timestamp;
  the workaround is Ancestor Order, *"slower ... which is why it is not the default"*
  (https://jira.atlassian.com/browse/SRCTREEWIN-7060; similar SRCTREEWIN-7527, SRCTREE-1633 "Graph
  view date order does not use the output from git log --date-order"). Lesson: **never re-sort
  git's output in the client**.

### F3 — Other clients

| Client | Layout | Colours | Loading | Notes (source) |
|--------|--------|---------|---------|----------------|
| **VS Code Git Graph** (mhutchie) | One commit per row; a *Branch* is a polyline built by `determinePath` walking from a vertex down its first parents; columns reused via `nextX` per row; parents not loaded → `nullVertex`, the line runs to the bottom | Per branch (path): `getAvailableColour` reuses a colour whose previous branch ended above | `initialLoad` 300, `loadMore` 100, `loadMoreAutomatically` true | Styles `rounded` (cubic Bézier, depth 0.8 × grid.y) / `angular` (two segments, depth 0.38 × grid.y); dot radius 4; uncommitted changes vertex drawn grey `#808080` with dashed lines; stashes as a ring with a dot; `order` date / author-date / topo; `onlyFollowFirstParent`; `showRemoteHeads`; `mute.mergeCommits` (https://raw.githubusercontent.com/mhutchie/vscode-git-graph/develop/web/graph.ts, https://github.com/mhutchie/vscode-git-graph/wiki/Extension-Settings) |
| **gitamine** (pvigier) | "Straight branches": a branch child takes over its child's column; other children's slots become `nil` (no shifting); *forbidden indices* J(c) keep a commit off columns used by its merge children's edges | — | Renders only visible rows and edges (interval tree): 0.58 ms vs 106 ms for all | Survey: SourceTree "mostly straight", GitKraken straight, gitk compact, Git Extensions/SmartGit curved (https://pvigier.github.io/2019/05/06/commit-graph-drawing-algorithms.html) |
| **GitKraken** | Straight lanes, avatars as nodes | per column | *Initial Commits in Graph* default 2000 (min 500), *Lazy Load Commits*, *Show All Commits* "can slow down on large repositories" | https://help.gitkraken.com/start-here/preferences/ |
| **TortoiseGit** Log dialog | QGit-derived lanes; circles = commits, squares = merges / branch points; hollow = collapsed | Configurable line colours | Settings: default "From" date or entry-count limit; F5 refresh | HEAD row bold; *Working tree changes* entry; labels: active branch dark red, local green, remote peach, tag yellow (annotated pointed), stash grey; *All Branches*, *Show Whole Project*, *First Parent*, *No merges*, *Follow renames*, *Compressed Graph* (≈ `--simplify-by-decoration`), *Show labeled commits only*; jump by pasting a hash (Ctrl+V); Alt+Up/Down navigation, Alt+Left/Right selection history; two commits (Ctrl-click) → compare (https://tortoisegit.org/docs/tortoisegit/tgit-dug-showlog.html) |
| **gitk** | Compact layout, diagonal moves; long edges cut into arrow stubs to save lanes | per line | Reads `git log --pretty=raw -z --parents --boundary` and lays out itself | (gitk source; not re-verified here) |
| **`git log --graph`** | Column shifting (curved/compact); `--graph` implies `--topo-order` | none / `--color` | Streams with commit-graph | ASCII; not a basis for a GUI |
| **Fork** | Straight lanes, rounded corners | per branch | fast native load | closed source; observation only, not verified |

Common ground: **one commit per row**; **straight lanes** are judged more readable (SourceTree,
GitKraken, gitamine, Fork); a commit keeps its lane from its first appearance; merges and forks are
the only diagonals; the uncommitted pseudo-row is the top row with a distinct (grey/dashed/hollow)
look; loading is **paged/lazy** in every client (300 / 2000 / batch).

### F4 — Git facts that decide the design

1. **Order guarantees.** `--topo-order` and `--date-order` guarantee *no parent before all its
   children*; the default order (reverse committer date, no flag) does **not** under clock skew,
   which breaks any lane layout. `--date-order` interleaves concurrent branches by commit date;
   `--topo-order` groups a branch's commits together. `--graph` implies `--topo-order`.
2. **commit-graph file** (`.git/objects/info/commit-graph` or `commit-graphs/commit-graph-chain`):
   stores OID, parents, commit date, root tree, generation number (v2 corrected commit date, chunk
   `GDA2`). With it, `--topo-order`/`--date-order` **stream incrementally** (Kahn's algorithm in
   generation order, computing "just enough" in-degrees); without it git must walk the whole history
   before the first line. Linux kernel, without vs with commit-graph:
   `git rev-list --topo-order -n 100 v5.19` 6.88 s vs 0.02 s; `git log --graph -n 100 v5.19`
   7.73 s vs 0.03 s
   (https://github.blog/open-source/git/gits-database-internals-ii-commit-history-queries/). A 2023
   report on a fresh Linux clone: `git log --oneline --graph | head -1` 10.6 s, after
   `git commit-graph write` 0.032 s (git mailing list, lore.kernel.org thread
   CAKazavxTXwcZFtL2XyU3MpaUR=snWY8w8Lwpco+mkbqm2nWE=w). **A fresh `git clone` does not write a
   commit-graph**; `git gc --auto`, `git maintenance` and `fetch.writeCommitGraph` do. The file is
   **not used in shallow repositories** or with grafts/replace objects
   (https://git-scm.com/docs/commit-graph).
3. **Changed-path Bloom filters** (`git commit-graph write --reachable --changed-paths`) speed up
   path-limited history: Linux `git log -- <file>` 1.03 s (no commit-graph) / 0.67 s (no filters) /
   0.18 s (filters); `--full-history` 17.8 / 11.0 / 3.81 s
   (https://github.blog/open-source/git/gits-database-internals-iii-file-history-queries/ via
   blog.github.com).
4. **Parent rewriting** (measured here, F6): a path-limited log gives the graph-consistent
   (rewritten) parents **only with `--parents`** (52 commits of `src/salamdr1.cpp`: 9 of 52 parents
   inside the result without, 51 of 51 with). `--grep` / `--author` **never rewrite** parents (711
   matches, 428 of 711 parents inside the set, with or without `--parents`). `--follow` never
   rewrites (2 commits, 0 of 2). `--simplify-by-decoration` rewrites by itself (463 of 463).
   `--first-parent` still prints all parents in `%P` (3046 parents for 3038 rows) — the layout must
   ignore non-first parents itself.
5. **`--all` is wrong for a graph**: it includes `refs/stash` (a stash commit with 2–3 parents shows
   as a weird merge), `refs/notes/*` (the notes history becomes a separate branch),
   `refs/prefetch/*` (written by `git maintenance` prefetch), `refs/original/*`, `refs/replace/*`.
   SourceTree uses `--branches --tags --remotes` (F2).
6. **User configuration leaks into output**: `log.showSignature=true` runs GPG per commit (slow,
   extra output) → `--no-show-signature`; `color.ui=always` → `--no-color`;
   `i18n.logOutputEncoding` → `--encoding=UTF-8`; `log.mailmap` (default true; `%aN/%aE` respect
   `.mailmap`, `%an/%ae` do not); `log.follow`, `log.date`, `log.abbrevCommit` do not affect an
   explicit `--format`. None of these is set on this machine (`git config` read).
7. **Lazy fetch in partial clones**: in a blobless/treeless clone, `-S`/`-G` (needs blobs) and
   path-limited logs in a treeless clone (needs trees) **download objects from the remote** on
   demand — network traffic and minutes of time from a "read-only" view. Git ≥ 2.44 honours
   `GIT_NO_LAZY_FETCH=1`.
8. **`--no-optional-locks`** (`GIT_OPTIONAL_LOCKS=0`) matters for `git status` (it would otherwise
   write a refreshed index and take `index.lock`, racing the user's own commands); `git log` takes
   no locks — measured no difference (F6).
9. **Windows pack-file locking**: a `git log` process left blocked on a full pipe keeps pack files
   open; a concurrent `git gc`/`repack` then cannot delete old packs and Git for Windows asks
   *"Unlink of file ... failed. Should I try again? (y/n)"*. A reader must not leave git suspended
   for long.

### F5 — The project's rendering stack and prior art

- **Anti-aliasing in the tree** is done with the vendored **nanosvg** rasterizer into a 32-bit DIB
  whose coverage becomes premultiplied BGRA for `AlphaBlend` — feature 404, panel tab strip:
  `src/tabwnd.cpp:631-746` (`EnsureAABitmap`, `AAShape`, `AAFillCircle`), entry
  `specs/FEATURE-HISTORY.md:6483`. Traps recorded there: locale decimal comma in `_snprintf`
  numbers (fixed by replacing `,` with `.`, `src/tabwnd.cpp:709-714`); nanosvg round caps at small
  radii look like triangles; nanosvg writes R,G,B,A (white fill makes the order irrelevant). Icons
  and the Fluent 2 set are rasterized by the same (modified) nanosvg
  (`src/svg.cpp`, `src/saltests/saltests.cpp:28556`, `:28772` arc fix of feature 416). Text stays GDI.
- **No Direct2D / DirectWrite** anywhere in `src/` (outside `dep/`); **GDI+** appears only in a
  comment of PictView (`src/plugins/pictview/wiawrap.cpp:1828`). Adding either would be a new
  technology in the tree (constitution: incremental modernization).
- **Virtual lists**: `LVS_OWNERDATA` is used only by `src/tserver/tablist.cpp`; the panels use the
  core's own list window. Plug-in theme services: `IsDarkThemeActive`, `GetThemeSysColor`,
  `GetThemeSysColorBrush`, `ThemeApplyToDialog`, `ThemeApplyToTopLevel`
  (`src/plugins/shared/spl_gen.h:3486-3545`); "theme state should be read at window creation
  time" (no live repaint push). Dark list-view headers are painted by the program
  (`src/themes.cpp:1118-1143`, `ThemePaintDarkHeaderItem` at `:1039`; header themed at `:1295`) —
  applied by `ThemeApplyToDialog` to list views inside a dialog.
- **Pure rules** live in `src/common/` headers (`.cpp` only where every consumer can compile it;
  plug-ins need header-only — CLAUDE.md *Plugins and shared engines*), tested in
  `src/saltests/saltests.cpp` (30,397 lines; e.g. `#include "saltabs.h"` at line 19, tests at
  `:2066`).
- **The maintainer's earlier Flutter prototype** on this machine
  (`D:\Projects\gitcommander\lib\features\history\models\graph_node.dart`, outside this repository)
  has a lane algorithm with a defect worth not repeating: when a commit's first parent is already
  awaited by another lane, both lanes await it, but at the parent only the *first* lane
  (`indexOf`) is consumed — the second lane is never freed and runs to the bottom of the graph. It
  also colours by column index and has no answer for paging or parents outside the loaded window.

### F6 — Measurements on this repository (read-only, warm cache, git 2.51.1.windows.1)

Repository: **3,053 commits** reachable from all refs (`git rev-list --count --all`; 3,014 from
HEAD, 2,892 on HEAD's first-parent chain); **607 refs** (139 `refs/heads`, 453 `refs/remotes`,
15 `refs/tags`, no stash, no notes); 1 root, **9 merges**, 0 octopus merges; 10 packs, 136 MB.
**commit-graph present** (`.git/objects/info/commit-graph`, 166,292 bytes, written 2026-11-12,
chunks OIDF/OIDL/CDAT/GDA2, **2,753 commits** — the 300 newest are not in it; no Bloom filters).

Times are wall-clock `time` in Git Bash, 2–3 runs each (min–max). `F` =
`--format=%H%x00%P%x00%an%x00%ae%x00%at%x00%s -z`.

| Command | Time | Output |
|---------|------|--------|
| `git --version` (process start baseline) | 30–50 ms | — |
| `git rev-parse HEAD` | 32–50 ms | — |
| `git rev-list --count --all` | 69–70 ms | 3053 |
| `git for-each-ref` (name, oid, peeled, upstream, HEAD) | 47–75 ms | 607 refs |
| `git log --all --topo-order F` | 92–117 ms | **587,863 bytes** (192.5 B/commit) |
| `git log --all --date-order F` | 91–114 ms | same bytes |
| `git log --all F` (default order) | 85–94 ms | same bytes |
| `git --no-optional-locks log --all --topo-order F` | 88–91 ms | — |
| `git log --branches --remotes --tags HEAD --topo-order F` | 90–113 ms | 3053 rows |
| first 500 rows: `... --topo-order F -n 500` | **74–75 ms** | — |
| first 500 rows: `--date-order` / default | 75–80 / 70–91 ms | — |
| `-c core.commitGraph=false`, full topo / first 500 | 93–117 / 100–143 ms | — |
| `git rev-list --topo-order --parents` (skeleton only) | 71–75 ms (79–80 without commit-graph) | 250,674 bytes (82 B/commit) |
| `git log --no-walk=unsorted --stdin` (metadata of 100 given commits) | 35–57 ms | — |
| path-limited `-- src/salamdr1.cpp` / with `--parents` | 143–215 / 143–168 ms | 52 commits |
| `--follow -- src/salamdr1.cpp` | 134–156 ms | 52 commits |
| path-limited directory `-- src/plugins` | 155–160 ms | — |
| `--grep=webview -i` / `--author=Stupka` | 91–285 / 98 ms | — |
| **pickaxe `-S<word>`** | **3.96–3.97 s** | — |
| **`-G<regex>`** | **6.49–6.63 s** | — |
| `git --no-optional-locks status --porcelain=v2 -z --branch` | 70–75 ms | — |
| `git stash list` | 34–35 ms | — |
| `git show --name-status` of one commit | 43–57 ms | — |

Prototype of the layout specified below (Python, `lanes.py`) on this repository: parse 2 ms, layout
**6 ms for 3,053 rows** (≈ 500 k rows/s in Python; C++ is one to two orders faster), **max 3 lanes,
average 1.09 active lanes** in both orders.

**Paging by frontier** (`frontier.py`): after laying out the first *k* rows, continuing with
`git rev-list <order> --parents --stdin` fed with the *frontier* (hashes awaited by open lanes +
ref tips not yet shown) produced **exactly the remaining rows in the same order, with no overlap**,
for k = 100, 500, 1000, 2500 in both `--date-order` and `--topo-order`. The frontier held 454 hashes
at k = 100 (mostly the 452 remote branch tips not yet shown) — 18.6 KB of hashes, so it must go
through `--stdin`, not the command line (32 K character limit).

Reading: on a repository of this size **everything is dominated by process start (30–50 ms)**; the
whole history costs ≈ 50 ms more than one process start. Order choice costs nothing measurable here.
Pickaxe searches are the only slow operation (seconds already at 3 k commits).

### F7 — Extrapolation to large repositories

Estimates, to be validated by a plan-phase probe (GR-R27):

| Repository | Commits | Full `log F` text | First 500 rows (commit-graph) | First rows (no commit-graph) | Full stream |
|------------|---------|-------------------|-------------------------------|------------------------------|-------------|
| this repo | 3 k | 0.59 MB | 75 ms (measured) | 100–143 ms (measured) | 90–117 ms (measured) |
| mid-size | 100 k | ≈ 19 MB | ≈ 80–150 ms | ≈ 1–2 s | ≈ 2–3 s |
| Linux kernel | ≈ 1.3 M | ≈ 250 MB | ≈ 100–300 ms (published: 0.03 s for 100 rows) | **7–11 s** (published) | ≈ 20–40 s (18 µs/commit here × 1.3 M ≈ 23 s; message inflation dominates) |

Memory per row if everything is kept: SHA 20 B + parent indices 8 B + time 8 B + author id 4 B +
subject offset 4 B + subject UTF-8 ≈ 55 B + hash-map entry ≈ 24 B + graph row ≈ 12 B + lane colours
≈ 1 B × active lanes ≈ **130–160 B/row** → 100 k rows ≈ 15 MB (fine), 1.3 M rows ≈ 200 MB (too much
to load by default). Lanes on the Linux kernel in `--date-order` are expected to reach dozens at
times (many concurrent merged topic branches); `--topo-order` keeps it lower.

## Recommendations

### R1 — Commands (MVP)

History load (one process; `--stdin` used for continuations):

```
git --no-optional-locks -c core.quotepath=off -c log.showSignature=false
    log <refs> <order> [--first-parent] [--no-merges] [--author-date-order]
    --no-color --no-show-signature --encoding=UTF-8 --no-decorate
    --format=%H%x00%P%x00%aN%x00%aE%x00%at%x00%ct%x00%s -z
```

- `<refs>`: *All Branches* = `--branches --tags HEAD` plus `--remotes` when *Show Remote Branches*
  is on (exclude the remote HEAD symrefs with `--exclude=*/HEAD` placed before `--remotes` — git
  matches `--exclude` patterns given for `--remotes` without the `refs/remotes/` prefix);
  *Current Branch* = `HEAD`; one branch = its full ref name. **Never `--all`** (F4.5).
- `<order>`: `--date-order` (Date Order) or `--topo-order` (Ancestor Order); never the default
  order; never re-sorted in the plug-in (F2, F4.1).
- Records: 7 NUL-separated fields + the `-z` record terminator; a record with a wrong field count is
  a parse error (abort the load, show an error, never guess).
- Decorations are **not** taken from `%d`: refs come from one
  `git for-each-ref --format=%(refname)%00%(objectname)%00%(*objectname)%00%(symref)%00%(upstream)%00%(upstream:track)%00%(HEAD)`
  call (peeled `%(*objectname)` for annotated tags) mapped SHA → refs. The same output is the
  **refresh fingerprint** (R7).
- `GIT_NO_LAZY_FETCH=1` in the environment of every history/search process (F4.7);
  `GIT_TERMINAL_PROMPT=0`, no console window, a job object so that a cancel kills the process tree.
- Abbreviated SHA length: one `git rev-parse --short HEAD` per load (auto length grows with the
  repository: 7 here, 12 on Linux); the Commit column shows that many digits.

### R2 — Loading model: stream, publish in chunks, continue by frontier (MVP)

- A **loader thread** per History view runs the command, parses records, interns SHAs (hash map SHA
  → row index; parents not yet seen get provisional ids), runs the layout (R3) **on the loader
  thread** and appends rows to **append-only chunked arrays** (chunks of 4096 rows, never
  reallocated, so the UI thread reads the published prefix without locks; the published count is
  written with release semantics). Every 256 rows or 50 ms the loader posts
  `WM_APP_HISTORY_ROWS(generation, count)`; the UI calls `LVM_SETITEMCOUNT` with
  `LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL`.
- **First paint** after the first chunk (≤ 256 rows), not after the whole history.
- **Cap**: the loader reads eagerly (never leaves git blocked on the pipe — F4.9) until a cap
  (proposal: 50,000 rows, GR-Q06), then lets git exit/kills it and keeps the **layout state** (open
  lanes = the frontier). Scrolling within 1000 rows of the end, *Jump to* an unloaded commit, or a
  *Load all* command **continues** with `git log <order> --stdin` fed with the frontier hashes + ref
  tips of the view not yet shown (+ the same options). Verified to reproduce the single-walk order
  exactly on this repository (F6); for `--date-order` it is equivalent by construction (a commit is
  output when all its children are, by date); for `--topo-order` any continuation is still a valid
  topological order, which is all the layout needs.
- SourceTree's `--skip=N` paging is **not** copied: each page re-walks N commits (quadratic in
  pages), and the rows of two pages can disagree when refs move between them.
- **Cancel**: each load has a generation number; a new load (refresh, filter change) or closing the
  window cancels the old one — kill the job, the loader drops everything, messages with an old
  generation are ignored. The old rows stay on screen until the new first chunk is ready (no flash
  of an empty list).
- **No commit-graph** (neither `objects/info/commit-graph` nor `objects/info/commit-graphs/`,
  checked by file existence, also in the common dir of a linked worktree): the first rows of a big
  repository can take seconds — show *"Reading history…"* with an animated indicator after 200 ms,
  keep the window responsive, and (Phase 2, GR-Q18) offer *Optimize history loading* =
  `git commit-graph write --reachable --changed-paths` as an explicit user action with its own
  progress. Never write it silently (it is a write into the user's repository).
- **Phase 2 — skeleton + lazy metadata** for *Load all* on huge repositories: load the skeleton with
  `git rev-list <order> --parents <refs>` (82 B/commit of text, served from the commit-graph
  without inflating commit objects), lay it out completely, and fetch author/date/subject only for
  windows of ±500 rows around what is visible with `git log --no-walk=unsorted --stdin --format=...`
  (35–57 ms per 100 commits here). Memory ≈ 50 B/row → Linux ≈ 65 MB.

### R3 — The lane layout algorithm (MVP; pure, `src/common/salgitgraph.h`, header-only)

**Model.** The layout keeps a vector of **lanes** (slots). A lane is either empty or holds
`{expect: commit id the lane is waiting for, colour}`. Rows are processed one at a time in git's
order (children before parents). A per-row record is produced; the layout state after any row is
small (the lanes) and is everything needed to continue — chunked input, paging and the frontier
fall out of it.

**Per row (commit `c` with parents `p0..pn`):**

1. `S` = the lanes expecting `c`, ascending. If `S` is non-empty, the node lane `L = S[0]` and the
   node colour is that lane's colour; otherwise (`c` is a tip with no loaded child) `L` = the
   **leftmost empty lane** (or a new lane appended at the right) and the colour is chosen in step 5.
2. **Top half** (from the row's top edge to its centre): for every lane active before this row,
   an edge `lane → lane` (pass) — except lanes in `S`, whose edge goes `lane → L` (*converge*; the
   lane ends here; for `lane == L` it is the straight continuation).
3. Clear every lane in `S`.
4. If `c` has parents: lane `L` now expects `p0` (keeps the colour) — **even if another lane already
   expects `p0`**: two lanes then run in parallel and converge at `p0` (a fork point, as SourceTree
   draws it). For each further parent `pi` (i ≥ 1; skipped in first-parent mode): if a lane already
   expects `pi`, add a bottom edge `L → that lane` (*join*); else open a new lane at the leftmost
   empty slot (or append) expecting `pi` with a new colour, and add a bottom edge `L → new lane`
   (*fork-out*). A parent equal to an already handled one is ignored. If `c` has no parents (root
   or shallow boundary), `L` stays empty.
5. **Colour** of a new lane: the next palette index (round robin) that differs from the colours of
   the active neighbouring lanes (left and right) — SourceTree's `NewLogGraphColourNotIn` behaviour
   (F2); the colour then stays with the lane until it ends.
6. Trim empty lanes at the right end; empty lanes in the middle are **kept** (no shifting: lines stay
   straight — "straight branches").
7. **Bottom half** (centre to bottom edge): for every lane active after the row, `lane → lane`
   (pass), `L → L` for the node's own continuation, `L → t` for each fork-out lane `t`; plus the
   join edges `L → t` (the target lane also keeps its pass edge).

**Why no "forbidden index" computation** (gitamine, F3): a merge edge reserves its lane from the
merge row down to the parent (the lane *expects* the parent), so a new commit can never be placed in
a column a merge edge passes through.

**Data model (C++20, header-only, no allocation per row in steady state):**

```cpp
// src/common/salgitgraph.h  (feature 449) - pure: no Win32, no git, no strings
enum : uint8_t { SGG_NODE_MERGE = 1, SGG_NODE_ROOT = 2, SGG_NODE_HEAD = 4, SGG_NODE_WORKTREE = 8,
                 SGG_NODE_STASH = 16, SGG_NODE_SHALLOW = 32 };
enum : uint8_t { SGG_EDGE_PASS, SGG_EDGE_CONVERGE, SGG_EDGE_DOWN, SGG_EDGE_FORKOUT, SGG_EDGE_JOIN };
struct SalGitGraphEdge { uint16_t from, to; uint8_t colour, kind; };        // 6 bytes
struct SalGitGraphRow                                                      // 16 bytes
{
    uint16_t nodeLane; uint8_t nodeColour, nodeFlags;
    uint32_t topFirst;  uint16_t topCount;     // top-half edges in the shared edge pool
    uint16_t bottomCount; uint32_t bottomFirst; // bottom-half edges in the shared edge pool
};
struct SalGitGraphCommit { uint32_t id; const uint32_t* parents; uint32_t parentCount; uint8_t flags; };
class SalGitGraphLayout
{
public:
    void Reset(int paletteSize, bool firstParentOnly);
    // appends one row; edges go to 'pool' (an append-only vector the caller owns)
    void Add(const SalGitGraphCommit& c, SalGitGraphRow& row, std::vector<SalGitGraphEdge>& pool);
    void Frontier(std::vector<uint32_t>& ids) const;   // ids awaited by open lanes (for paging)
    int Width() const;                                 // lanes in use after the last row
private:
    struct Lane { uint32_t expect; uint8_t colour; bool used; };
    std::vector<Lane> lanes;
    std::unordered_multimap<uint32_t, uint16_t> waiting; // expect -> lane (small; lanes are few)
    uint8_t nextColour; int palette; bool firstParent;
};
```

Commit ids are interned indexes (the loader maps 20-byte SHAs to `uint32_t`); the layout never sees
strings. **Complexity**: O(L) per row (L = active lanes, needed anyway to emit the pass edges), O(1)
average lookup of the lanes expecting `c`; total O(Σ L) time and edge-pool memory. On this repository
Σ L ≈ 1.09 × rows. **Phase 2 memory option** for millions of rows: store only the non-pass edges
per row plus a keyframe of lane colours every 64 rows; the pass edges of a visible row are rebuilt
by replaying ≤ 63 rows (≈ 10 bytes/row instead of 6 × L).

**Synthetic rows** are inputs like any other commit:
- *Uncommitted changes* (GR-Q07): id `WORKTREE`, one parent = HEAD's commit, flag `SGG_NODE_WORKTREE`,
  always row 0 (it has no children, so it is a legal first row in any order). Because it is first,
  HEAD's line occupies lane 0 down to HEAD (E6 below).
- *Stash* (Phase 2, GR-Q08): id of the stash commit, **one** parent (its base = first parent; the
  index/untracked parents are not graph edges), flag `SGG_NODE_STASH`; the loader merges the stash
  list into git's stream by date but always before the base commit's row (keeps the order valid).
- *Shallow boundary*: commits listed in `.git/shallow` arrive parentless from git; flag
  `SGG_NODE_SHALLOW` draws a short dashed stub below the node instead of a root end.
- *Parents outside the loaded window* (paging, cap, or a ref filter): their lanes are simply still
  open after the last row; the painter draws them to the bottom edge of the last row with a fade
  (E7).

**saltests** (pure, deterministic): golden outputs for the worked examples E1–E7 below; invariants
over random DAGs (seeded fuzz, e.g. 10,000 DAGs of 1–200 commits, random merges/octopus/roots,
ordered by a random valid topological order): (I1) every top edge starts at a lane that was active
in the previous row's bottom half and vice versa (line continuity); (I2) exactly one edge reaches
each node from above per child that was loaded; (I3) after the last row of a complete history no
lane is open; (I4) feeding the same input in chunks of any size gives byte-identical rows (state
continuity); (I5) the same input twice gives identical output (determinism); (I6) no lane ever
expects a commit that was already emitted; (I7) colours of adjacent active lanes differ whenever the
palette has ≥ 3 colours; (I8) first-parent mode produces no fork-out/join edges.

### R4 — Worked examples (output of the prototype, `examples.py`; lanes numbered from 0)

Notation: `o` commit, `M` merge, `R` root, `W` uncommitted row; `|` pass; `\` and `/` the
diagonals of fork-out and converge; edges listed as *from→to*.

**E1 — linear history**

```
o     D    node 0   top: -          bottom: 0→0
o     C    node 0   top: 0→0        bottom: 0→0
o     B    node 0   top: 0→0        bottom: 0→0
R     A    node 0   top: 0→0        bottom: -        (root: lane 0 freed)
```

**E2 — feature branch merged with `--no-ff`** (main: A–B–C; feature F1–F2 from B; M = merge(C, F2))

Date order (M, C, F2, F1, B, A):
```
M         M    node 0   top: -              bottom: 0→0 (down), 0→1 (fork-out, new lane 1)
|\
o |       C    node 0   top: 0→0, 1→1       bottom: 0→0, 1→1
| o       F2   node 1   top: 0→0, 1→1       bottom: 0→0, 1→1
| o       F1   node 1   top: 0→0, 1→1       bottom: 0→0, 1→1   (lanes 0 and 1 both expect B)
|/
o         B    node 0   top: 0→0, 1→0 (converge)   bottom: 0→0
R         A    node 0   top: 0→0            bottom: -
```
Topological order (M, F2, F1, C, B, A) gives the same lanes; only C moves below F1. The mainline
stays in lane 0 because M's **first** parent is C.

**E3 — two interleaved branches** (date order m3, f3, m2, f2, m1, f1 over base B)
```
o         m3   node 0   top: -              bottom: 0→0
| o       f3   node 1   top: 0→0            bottom: 0→0, 1→1   (new tip: leftmost empty lane = 1)
o |       m2   node 0   ...                  0→0, 1→1
| o       f2   node 1
o |       m1   node 0
| o       f1   node 1                        (both lanes now expect B)
|/
o         B    node 0   top: 0→0, 1→0       bottom: 0→0
R         A
```
In `--topo-order` git groups each branch's commits (e.g. m3, m2, m1, then f3, f2, f1; the exact
grouping is git's choice) — the same two lanes, fewer alternations; this is why Ancestor Order reads
better on busy repositories.

**E4 — octopus merge** O = merge(a2, b1, c1), all from a1
```
M         O    node 0   top: -             bottom: 0→0, 0→1 (fork-out), 0→2 (fork-out)
|\ \
o | |     a2   node 0   top: 0→0,1→1,2→2   bottom: 0→0,1→1,2→2
| o |     b1   node 1
| | o     c1   node 2
|/ /
R         a1   node 0   top: 0→0, 1→0, 2→0 (two converges)   bottom: -
```

**E5 — a branch tip that is not the newest commit** (t1 on m1 is older than m4, m3)
```
o         m4   node 0
o         m3   node 0
| o       t1   node 1   top: 0→0   bottom: 0→0, 1→1   (no lane expected t1: leftmost empty lane;
o |       m2   node 0                                    nothing is drawn above t1 in lane 1)
|/
o         m1   node 0   top: 0→0, 1→0
R         m0   node 0
```

**E6 — uncommitted changes row, HEAD not the newest commit** (HEAD = h2; x2 on another branch is newer)
```
W         WT   node 0   (synthetic; grey hollow node; dashed line down to HEAD)
| o       x2   node 1
o |       h2   node 0   (HEAD ring)
| o       x1   node 1
|/
R         h1   node 0
```

**E7 — parent outside the loaded window / shallow clone** (rows c3, c2 = merge(c1, zz), c1; zz and
c0 not loaded)
```
o         c3   node 0
M         c2   node 0   bottom: 0→0, 0→1 (fork-out to zz)
|\
o |       c1   node 0
: :            open lanes after the last row: lane 0 expects c0, lane 1 expects zz
               -> drawn to the bottom edge with a fade; frontier for the next page = {c0, zz}
```
In a shallow clone git prints the boundary commit without parents; it would be an `R` here — the
`SGG_NODE_SHALLOW` flag turns its end into a dashed stub so it is not mistaken for a root.

### R5 — Rendering (MVP unless marked)

- **Control**: a report-mode list view `LVS_REPORT | LVS_OWNERDATA | LVS_OWNERDRAWFIXED |
  LVS_SHOWSELALWAYS` (multi-select), `LVS_EX_HEADERDRAGDROP | LVS_EX_DOUBLEBUFFER |
  LVS_EX_FULLROWSELECT`. It gives the header (resize, drag-reorder, hide via the header context
  menu), keyboard navigation, multi-selection (`LVN_ODSTATECHANGED` for ranges), type-ahead hook
  (`LVN_ODFINDITEM`) and accessibility — **`LVN_GETDISPINFO` must still return the text of every
  column** so screen readers and "copy" work even though the rows are owner-drawn. Row height comes
  from a 1-px-wide small image list (`LVSIL_SMALL`) of the wanted height — re-set on a DPI change
  (WM_MEASUREITEM is asked only once). A custom list window (like the panels') is the alternative
  if the list view's owner-draw proves limiting (smooth scroll, hover) — Later.
- **Metrics at 96 DPI** (scaled by the window's DPI): row height = max(19 px, text height + 4) —
  SourceTree is 19 px; lane width 12 px; left margin 8 px; dot diameter 7 px with a 1-px halo in
  the row background colour; HEAD ring 11 px (2-px ring, background-coloured centre); line width
  2 px; angular bend depth ≈ 0.3 × row height; uncommitted node: hollow grey ring, dashed grey line;
  stash node (Phase 2): square ring. Merge commits use the same dot as SourceTree does (GR-Q23).
- **Drawing of the graph cell** per visible row from its `SalGitGraphRow` only (no neighbour rows
  needed): top-half edges from (x(from), top) to (x(to), centre), bottom-half edges from
  (x(from), centre) to (x(to), bottom); a pass edge is a vertical segment; a converge/fork-out/join
  edge is vertical then a diagonal of depth *d* that ends exactly at the node centre (angular style),
  or a cubic Bézier with control points at ±0.8 × half row (curved style, GR-Q01). Because each row
  ends exactly at the row border with the same x, adjacent rows join seamlessly.
- **Anti-aliasing**: the project's own method (F5): build one SVG fragment for the visible graph
  area per paint (paths per colour, circles), rasterize with the vendored nanosvg into a 32-bit DIB
  of the graph column's visible size, convert coverage to premultiplied BGRA and `AlphaBlend` it
  over the row backgrounds (which already carry selection/hover colours). One parse + raster per
  paint of ≈ 60 rows; a per-row path cache is unnecessary at this size. Reuse the 404 lessons:
  format numbers with the dot whatever the C runtime locale, butt caps for tiny strokes, white fill
  for coverage. GDI+ is the fallback if the measured paint budget (GR-R19) is missed; Direct2D is
  not recommended (new technology for one view).
- **Width**: the Graph column's natural width = (max lanes among the *visible* rows + 1) × lane
  width, re-evaluated on scroll with hysteresis (grow at once, shrink only when the user stops
  scrolling) and clamped by the user's column width; lanes beyond the width are clipped with a
  fading right edge (Git Graph's `maxWidth` mask) (GR-Q22).
- **Colours**: a palette of 10 colours defined in pairs for the light and the dark theme (each with
  ≥ 3:1 contrast against its list background), lane 0's first colour = SourceTree blue
  `#3572B0` light; dark variants lighter. Read the theme at window creation
  (`IsDarkThemeActive`, `GetThemeSysColor`); row backgrounds, selection and text from
  `GetThemeSysColor`. A pixel probe checks a painted dot and a line colour in both themes (CLAUDE.md
  rule 407: probe the painted pixels).
- **Description column**: chips first, then the subject. Chip order: HEAD/current branch first
  (with the ○ marker or a filled marker for a detached HEAD chip "HEAD"), other local branches,
  remote branches, tags. Chip = rounded rectangle (AA, same nanosvg path) + Fluent 2 glyph
  (branch, cloud/remote, tag, HEAD) from the icon set with its dark variant (CLAUDE.md rule 416) +
  name in GDI text. Chips take at most ~50 % of the column; what does not fit collapses into one
  "…" chip whose tooltip lists all refs (SourceTree's *Collapsed Tags/Branches of Log Row*). The
  subject is cut with an ellipsis at a whole character (CLAUDE.md *a path or name is never cut* —
  here a display subject may be shortened, but only at a grapheme/whole-character boundary, never
  inside a surrogate pair); a tooltip shows the full subject (and the full ref list over chips).
  The HEAD row's subject is bold (TortoiseGit, SourceTree screenshot).
- **Columns**: Graph | Description | Date | Author | Commit (SourceTree's set), each resizable,
  hidable (header context menu; Description cannot be hidden), reorderable (Graph stays first or is
  free, GR-Q22); widths/order/visibility saved in the plug-in configuration. Date = locale short
  date + short time (`GetDateFormatEx`/`GetTimeFormatEx`, user locale) of the **commit date** by
  default (SourceTree), author date as an option (GR-Q10, GR-Q11). Author = `Name <email>` as
  SourceTree or `Name` (GR-Q12). Commit = abbreviated SHA (R1).
- **Avatars**: none in the rows in MVP. Gravatar means a network request per author to a third
  party → `PRIVACY.md` must change in the same change (CLAUDE.md *Public claims*) (GR-Q09).

### R6 — Interaction (MVP unless marked)

- **Filter bar** like SourceTree: branch scope ▾ (All Branches / Current Branch / list of local
  branches — GR-Q05), ☑ Show Remote Branches, order ▾ (Date Order / Ancestor Order), Author filter
  box, Jump to. Options menu (Phase 2 unless GR-Q16 says MVP): First Parent, Hide merge commits
  (`--no-merges`), Show tags, Author date.
- **Author filter**: `--author=<text>` (regex-escaped, case-insensitive `-i`) in a new load. Because
  parents are **not rewritten** (F4.4), the graph shows **dots only** while a message/author filter
  is active (no lines), with a hint in the column header tooltip (GR-Q19). Path-limited history uses
  `--parents` and keeps a correct graph.
- **Jump to** (Ctrl+J or the button): accepts a SHA prefix (≥ 4 hex), a branch or tag name, or `HEAD`;
  resolved with `git rev-parse --verify --quiet <x>^{commit}`; if the row is loaded, select and
  scroll it to the middle; if not, continue loading (R2) with a progress text
  ("Loading commits to reach 3a69435…", SourceTree's wording) and a Cancel; if the history is fully
  loaded and the commit is not in the view (e.g. filtered out), say so and offer *Show all
  branches*. Clicking a branch/tag in the sidebar does the same.
- **Keyboard**: Up/Down/PgUp/PgDn/Home/End (list view); **Alt+Down = first parent**, **Alt+Up =
  child** (one child: go; several: small menu), Alt+Shift+Down = second parent of a merge;
  **Alt+Left/Alt+Right = back/forward in the selection history** (TortoiseGit); Ctrl+C = copy
  SHA (Ctrl+Shift+C copy subject line(s)); F5 = refresh; Ctrl+F = focus the author/search box
  (GR-Q20). Children are found through a child index built by the loader (parents → row list).
- **Selection**: one commit → details + changed files; **two commits** (Ctrl+click) → changed
  files = `git diff --name-status A B` in the order *older → newer* (by row), details pane shows
  both headers (GR-Q21); more than two → actions that accept ranges only. The *Uncommitted changes*
  row selected → the File Status content (staged/unstaged lists) as SourceTree.
- **Context menu** on rows and chips: the actions belong to other research documents; the History
  view only guarantees the selected SHA(s) and the ref under the mouse.

### R7 — Refresh semantics (MVP)

- **Triggers**: (a) the plug-in's own git operations (commit, checkout, merge, rebase, reset, fetch,
  pull, push, stash, tag, branch) — refresh after the operation, with the watcher's events of that
  window suppressed; (b) external changes seen by a directory watcher on the git dir
  (`ReadDirectoryChangesW`, recursive, on `HEAD`, `refs/`, `packed-refs`, `FETCH_HEAD`, `ORIG_HEAD`,
  `MERGE_HEAD`, `logs/HEAD`, `index` — for a linked worktree both its own git dir and the common
  dir), debounced 500 ms; (c) the window regaining focus (cheap fingerprint check); (d) F5.
- **What reloads**: compute the fingerprint (for-each-ref output + HEAD + `git stash list` hash).
  Unchanged → no history reload; only the *Uncommitted changes* row is re-evaluated
  (`git --no-optional-locks status --porcelain=v2 -z`). Changed → full reload in the background
  (R2), the old rows stay visible until the first chunk of the new load is ready; then swap.
  Incremental prepend is **not** attempted: with straight lanes, rows above can change the lanes of
  every row below; with streaming the full reload is as fast to first paint anyway.
- **Keeping the place**: remember the selected SHA(s) and the top visible row's SHA + pixel offset;
  after the swap select the same SHA(s) (if one vanished, e.g. amended/rebased: the row with the
  same index, else HEAD) and restore the top row; if the user was at the very top, stay at the top
  (new commits appear). If the target rows are beyond the first chunk, keep the old view until the
  loader passes them (bounded by the cap).
- The *Uncommitted changes* row appearing/disappearing shifts rows by one: adjust the scroll
  position by one row so that what the user looks at does not move unless they are at the top.

### R8 — Search view and file log

- **Search view** (MVP for messages/authors, Phase 2 for file changes): SourceTree's three modes —
  *Commit Messages* `--grep=<text> -i` (`--fixed-strings` unless a *Regex* box is ticked),
  *Authors* `--author=<text> -i`, *File Changes* `-S<text>` (`--pickaxe-regex` / `-G` with Regex) —
  over the same refs as the History view (`--branches --tags [--remotes] HEAD`, SourceTree adds
  `--all --full-history`), `--date-order`, streaming with a result count, Cancel, and no graph lines
  (dots only, F4.4). Pickaxe searches are slow (4–6.6 s at 3 k commits here, minutes on large
  repositories): always cancellable, a progress indicator, never started per keystroke (Enter or a
  Search button), never on a partial clone without the user's consent (lazy fetch, F4.7).
- **File log** (*Log Selected…* / from the panel in a later phase): `git log <order> --parents
  <refs> -- <path>` gives a correct graph (rewritten parents); `--follow` (renames) gives a **flat
  list** (no rewritten parents, F4.4) and works for a single file only — offer *Follow renames* as a
  toggle (GR-Q26). Path-limited logs on large repositories benefit greatly from Bloom filters
  (F4.3; R2 *Optimize*). Paths are UTF-8/WTF-8 in the core; git receives them as UTF-8 with
  `core.quotepath=off` and a `--` separator; a pathspec is passed literally
  (`GIT_LITERAL_PATHSPECS=1` or `:(literal)`) so `*`/`?` in a file name are not globbed.

### R9 — Budgets (MVP targets, measured on the maintainer's machine, warm cache)

| # | Situation | Budget |
|---|-----------|--------|
| B1 | Repository ≤ 100 k commits with a commit-graph: window shown → first rows painted | ≤ 300 ms (this repo: process 30–50 ms + first 500 rows 75 ms) |
| B2 | Linux-size (1.3 M) with a commit-graph: first rows painted | ≤ 500 ms; scrolling responsive while the rest loads |
| B3 | Any repository without a commit-graph | progress indicator within 200 ms; UI never blocked; first rows when git delivers (≈ 7–11 s on Linux) |
| B4 | Paint of a full list page (≈ 60 rows, ≤ 20 lanes) incl. graph and chips | ≤ 16 ms |
| B5 | Layout throughput (C++, release) | ≥ 2 M rows/s on one core |
| B6 | Memory for the loaded rows (incl. strings) | ≤ 200 B/row; cap 50,000 rows by default (≈ 10 MB) |
| B7 | Refresh with no ref change | no `git log` started; one fingerprint check ≤ 100 ms |
| B8 | Cancel (new load or window close) | old git process gone ≤ 100 ms after the request |
| B9 | Jump to a loaded commit | ≤ 50 ms to selection + scroll |

## Candidate requirements

- **GR-R01** — The History view MUST show one commit per row in the order git produced with
  `--date-order` or `--topo-order`; the plug-in MUST NOT re-sort commits itself; the default order
  MUST NOT be used.
- **GR-R02** — On the worked examples E1–E7 the layout MUST produce exactly the node lanes and edges
  given in R4 (golden tests in `saltests`).
- **GR-R03** — Every line in the graph MUST be continuous across rows: each edge leaving a row at its
  bottom border MUST be met by an edge entering the next row at the same lane (fuzz invariant I1).
- **GR-R04** — A commit with several loaded children MUST show every child line converging into it;
  no lane may remain open after a complete history is laid out (I2, I3).
- **GR-R05** — The layout MUST be a pure, deterministic function of the input sequence, and laying
  out the input in chunks of any size MUST give the same rows as one pass (I4, I5).
- **GR-R06** — A merge commit MUST draw one edge per non-first parent, an octopus merge with *n*
  parents *n − 1* such edges; in First Parent mode no merge edge is drawn.
- **GR-R07** — Lanes MUST NOT shift sideways: a branch line keeps its column from its first row to
  its last (straight branches); freed columns MAY be reused by later lines.
- **GR-R08** — Adjacent active lanes MUST have different colours whenever the palette allows; a lane
  MUST keep its colour along its whole length.
- **GR-R09** — The HEAD commit MUST be drawn with a ring node and its row in bold; when the working
  tree has changes, an *Uncommitted changes* row MUST appear at the top, connected to HEAD with a
  distinct (dashed/grey) line (subject to GR-Q07).
- **GR-R10** — A line whose parent is not loaded (paging, cap, shallow boundary) MUST run to the
  bottom of the last loaded row with a visible "continues" indication; a shallow boundary commit
  MUST be distinguishable from a root commit.
- **GR-R11** — The history MUST be built from `--branches`, `--tags`, `HEAD` and (with Show Remote
  Branches) `--remotes` — never `--all`; stash, notes, prefetch, replace and `refs/original` refs
  MUST NOT appear as graph lines.
- **GR-R12** — Ref badges MUST show local branches, remote branches, tags and a detached HEAD with
  distinct Fluent 2 glyphs, the checked-out branch first and marked; badges that do not fit MUST
  collapse into one "…" badge whose tooltip lists them all.
- **GR-R13** — Commit subjects and author names MUST be displayed from UTF-8 output
  (`--encoding=UTF-8`); invalid bytes MUST show as U+FFFD, never as code-page mojibake or a crash;
  truncation MUST cut at a whole character with an ellipsis and offer the full text in a tooltip.
- **GR-R14** — The columns Graph, Description, Date, Author, Commit MUST be resizable, reorderable
  and hidable (Description excepted) and their layout MUST persist across sessions.
- **GR-R15** — The first rows MUST be painted while the history is still loading; the window MUST
  stay responsive (input handled within 100 ms) during any load, search or refresh.
- **GR-R16** — Loading MUST stop at a configurable cap and continue on demand (scrolling near the
  end, Jump to, Load all) without reloading the rows already shown and without `--skip`.
- **GR-R17** — Starting a new load, changing a filter, refreshing or closing the window MUST cancel
  the running git process of the old load within 100 ms (B8); no git process may outlive the Git
  window.
- **GR-R18** — A refresh MUST keep the selected commit(s) and the scroll position (top row) when they
  still exist; when the user is at the top, new commits MUST become visible.
- **GR-R19** — Painting a page of 60 rows MUST take ≤ 16 ms (B4); first rows MUST appear within
  B1/B2 on repositories with a commit-graph (measured by a probe).
- **GR-R20** — Without a commit-graph the view MUST show a progress indicator within 200 ms and MUST
  NOT write a commit-graph without an explicit user action.
- **GR-R21** — Jump to MUST accept a SHA prefix, a branch or a tag; for a commit not yet loaded it
  MUST continue loading with progress and Cancel; for a commit outside the view it MUST say so.
- **GR-R22** — Alt+Down MUST select the first parent and Alt+Up a child of the selected commit;
  Alt+Left/Alt+Right MUST move through the selection history (keys subject to GR-Q20).
- **GR-R23** — Selecting exactly two commits MUST show the files changed between them.
- **GR-R24** — With an author or message filter active, the graph MUST NOT draw lines that connect
  commits which are not parent and child; path-limited history MUST draw a correct graph.
- **GR-R25** — A Search in *File Changes* mode MUST be cancellable, show progress, and never start
  on every keystroke; no search or history command may download objects (lazy fetch disabled).
- **GR-R26** — The graph, badges and rows MUST be legible in both the Default and the Dark theme
  (palette pairs, ≥ 3:1 contrast), verified by a probe on painted pixels.
- **GR-R27** — The plan MUST include a performance probe on a large repository (a generated
  ≥ 1 M-commit repository or a Linux kernel clone, with and without commit-graph) that records B1–B8.
- **GR-R28** — Every history/search git process MUST run with `--no-optional-locks`, without a
  console window, with `GIT_TERMINAL_PROMPT=0`, and with user configuration that changes output
  neutralised (`--no-color`, `--no-show-signature`, explicit `--format`).

## Risks and traps

1. **Date-order with identical timestamps** broke SourceTree's graph (F2) — because SourceTree
   sorted itself. Taking git's order verbatim avoids it; never "fix" the order in the client.
2. **Lane leak** when two lanes await the same parent and only one is consumed (the earlier Flutter
   prototype, F5): consume *all* lanes expecting the commit; fuzz invariant I3 catches it.
3. **`--all`** pulls stash/notes/prefetch refs into the graph (F4.5).
4. **Filters without parent rewriting** draw false lines (F4.4) — dots only for author/message
   filters; `--parents` for path-limited; flat list for `--follow`.
5. **No commit-graph** (fresh clones, shallow clones always): seconds to minutes before the first
   row on big repositories (F4.2). A progress UI is mandatory; writing the file is a user decision.
6. **Pipe backpressure on Windows** keeps pack files open and makes `git gc` prompt (F4.9): read
   eagerly to the cap, then end the process; continue by frontier.
7. **Command-line length**: hundreds of frontier/ref hashes exceed 32 K characters (454 hashes here
   at k = 100) — use `--stdin`.
8. **Lazy fetch** in partial clones turns `-S`/`-G`/path logs into network operations (F4.7) — also a
   **privacy** claim issue (PRIVACY.md lists network communication): `GIT_NO_LAZY_FETCH=1`.
9. **Gravatar** avatars are network requests to a third party — PRIVACY.md must change in the same
   change if adopted (CLAUDE.md *Public claims*).
10. **Encoding**: commit messages with an `encoding` header or raw Latin-1 bytes; author names with
    any Unicode — `--encoding=UTF-8`, decode with replacement, never `CP_ACP`
    (CLAUDE.md *Text and names*; `tools/check_encoding.py` will flag A-APIs in the plug-in).
11. **Owner-draw list view and accessibility**: forgetting `LVN_GETDISPINFO` text leaves screen
    readers with empty rows; owner-draw row height does not follow a DPI change without the
    image-list trick.
12. **Dark theme**: the Git window is not a dialog — `ThemeApplyToDialog` darkens list views/headers
    inside a dialog; a plain child list view needs the same treatment (header dark paint, CLAUDE.md
    rule 407: sort arrows/format flags painted, probe the pixels). Theme is read at window creation
    (`spl_gen.h:3492-3495`).
13. **nanosvg number formatting** with a foreign locale decimal comma (404 trap) — format the SVG
    with the C locale or replace `,` by `.` as `tabwnd.cpp` does.
14. **Scroll range**: 1.3 M rows × 19 px = 24.7 M px still fits an `int`, but a list view scrolls by
    rows; any custom scrolling must not multiply rows by pixels in 16-bit (`WM_VSCROLL` HIWORD is 16
    bits — use `GetScrollInfo` with `SIF_TRACKPOS`).
15. **Wide graphs** (dozens of lanes on Linux in date order) eat the Description column — clip with a
    fade and a user-set maximum; Ancestor Order keeps it narrower.
16. **Row shifts** when the *Uncommitted changes* row appears/disappears or stash rows are merged in —
    selection/scroll anchors must be by SHA, never by index.
17. **Linked worktrees and submodules**: the git dir is a file (`.git` → `gitdir:`), refs live in the
    common dir — the watcher and the commit-graph existence check must use
    `git rev-parse --git-dir --git-common-dir`.
18. **Threads and closing**: the loader thread must end before the plug-in unloads; an installer's
    unattended close (CLAUDE.md, features 080/088/118) must cancel loads without prompts; the Git
    window declares `SetWindowClosesUnattended` only when no operation is running.
19. **Standing rule — findings ≥ 6 go to the backlog Inbox**, **review by an independent agent**
    (CLAUDE.md *Working method*) — the layout and the loader are prime candidates for a refute-first
    review.

## Open questions for the clarify phase

### GR-Q01 — Graph line style
**Question**: Should graph diagonals be angular (short straight diagonal, as SourceTree draws them)
or curved (Bézier, as Git Graph/Fork)?
**Why it matters**: The look of the central view; both are the same layout, only the painter differs.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Angular, like SourceTree | Matches the screenshot; simplest to rasterize and to probe |
| B | Curved (Bézier) | Softer look; same data; slightly more AA work |
| C | Angular by default, curved as an option | Both painters to test in both themes |

### GR-Q02 — Colour assignment
**Question**: How should graph colours be assigned?
**Why it matters**: Readability and recognisability of branches across scrolling and refreshes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Per lane occupancy: a new line gets the next palette colour not used by its neighbours, kept for its length (SourceTree) | Stable within a load; neighbours always differ |
| B | Per column index (column 0 always blue, 1 always pink …) | Simplest; neighbours always differ; a branch changes colour when it reuses a column |
| C | Per branch name (hash of the ref name → colour) | Same branch same colour across reloads; neighbours may collide; lines without a ref need a fallback |

### GR-Q03 — Default commit order
**Question**: Which order should the History view use by default?
**Why it matters**: Date Order interleaves branches (busier graph), Ancestor Order groups them;
cost is equal with a commit-graph (measured), and both are correct.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Date Order (SourceTree's default), Ancestor Order selectable, choice remembered per repository | Familiar to SourceTree users |
| B | Ancestor (topological) Order by default | Narrower, calmer graph on busy repositories |
| C | Date Order, remembered globally (not per repository) | One setting for all repositories |

### GR-Q04 — Show Remote Branches default
**Question**: Should *Show Remote Branches* be on by default?
**Why it matters**: This repository has 453 remote refs; remote-only branches add lanes and chips.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | On (SourceTree's state here), remembered per repository | Shows unmerged remote work |
| B | Off | Calmer view; remote-only commits hidden |
| C | On, but `origin/HEAD` and remote branches equal to a local branch shown only as part of the local chip | Fewer chips; needs a combined chip design (see GR-Q13) |

### GR-Q05 — Branch scope choices
**Question**: Which scopes should the branch drop-down offer?
**Why it matters**: Scope changes the refs passed to git and the size of the view.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | All Branches / Current Branch (SourceTree) | Matches SourceTree exactly |
| B | A + any single local branch picked from a list | One more control state; useful for big repositories |
| C | A + a multi-select of branches (TortoiseGit-like reference browser) | Most flexible; more UI |

### GR-Q06 — How many commits load initially
**Question**: How many commits should be loaded before loading pauses (more on scroll / Jump to /
Load all)?
**Why it matters**: Memory (≈ 130–200 B/row) and time on big repositories vs. "everything at hand".
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 50,000, configurable; continue automatically when scrolling near the end | ≈ 10 MB; whole history of most repositories; big ones stay fast |
| B | 2,000 like GitKraken (min 500) | Minimal memory; frequent continuations |
| C | Everything, always | Simplest UX; Linux kernel ≈ 200 MB and tens of seconds of background load |

### GR-Q07 — "Uncommitted changes" row
**Question**: Should the History view show an *Uncommitted changes* pseudo-row at the top when the
working tree or index has changes?
**Why it matters**: SourceTree does; it costs a `git status` per refresh (70 ms here, more on huge
working trees) and shifts rows by one when it appears.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, only when there are changes; selecting it shows the staged/unstaged lists | SourceTree parity |
| B | Always, also when clean ("No changes") | Stable row positions; one useless row |
| C | No; changes only in File Status | Simpler; less SourceTree-like |

### GR-Q08 — Stashes in the graph
**Question**: Should stashes appear as rows in the graph?
**Why it matters**: SourceTree shows stashes only in the sidebar; Git Graph and TortoiseGit show
them in the log.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Not in MVP (sidebar only, as SourceTree); Phase 2 option "Show stashes in history" | Less work; SourceTree parity |
| B | Yes, as rows attached to their base commit | Extra synthetic rows, merge-by-date logic |
| C | Never | — |

### GR-Q09 — Avatars
**Question**: Should author avatars be shown (in the rows and/or the details pane), and from where?
**Why it matters**: Gravatar is a third-party network request per e-mail hash — PRIVACY.md change.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No network avatars; generated initials avatar in the details pane only | No privacy change |
| B | Gravatar, off by default, opt-in (SourceTree's *Load avatar images from gravatar.com*) | PRIVACY.md update; cache; offline handling |
| C | Avatars from the hosting provider accounts (GitHub/GitLab) | Needs accounts; network; later |

### GR-Q10 — Date format
**Question**: How should the Date column format dates?
**Why it matters**: Daily readability vs. exactness.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | User locale short date + time (`3. 12. 2026 16:25`), as the panels | Consistent with Tandem Commander |
| B | SourceTree style with month abbreviation (`3 pro 2026 16:25`) | Matches the screenshot |
| C | Relative ("2 hours ago") with the exact date in a tooltip, switchable | More code and a setting |

### GR-Q11 — Commit date or author date
**Question**: Which date should the Date column show?
**Why it matters**: After rebases/cherry-picks the two differ; order is by commit date in Date Order.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Commit date by default, author date as an option (SourceTree) | Column matches the order |
| B | Author date by default | Matches `git log`'s display |
| C | Both as separate columns | Wider view |

### GR-Q12 — Author column format
**Question**: Should the Author column show `Name <email>` (SourceTree) or the name only?
**Why it matters**: Width; e-mail is useful to distinguish namesakes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Name only, e-mail in the tooltip and the details pane; `.mailmap` respected | Narrower column |
| B | `Name <email>` as SourceTree | Parity |
| C | Name, with an optional separate E-mail column | Flexible |

### GR-Q13 — Chips for a local branch and its remote at the same commit
**Question**: Show `main` and `origin/main` as two chips (SourceTree) or one combined chip?
**Why it matters**: Chip space in the Description column.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Two chips, as SourceTree | Parity, simple |
| B | One chip `main` with a remote/cloud mark when the tracking branch points to the same commit | Saves space; needs a design |
| C | Option | Both to test |

### GR-Q14 — Chip overflow
**Question**: When chips do not fit, collapse them into a "…" chip (SourceTree), or let them take
the space and cut the subject?
**Why it matters**: Busy commits (many tags/branches) hide the subject.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Chips up to ~50 % of the column, rest in "…" with a tooltip | SourceTree parity |
| B | All chips, subject cut | Subject may vanish |
| C | A, plus an option to hide tag chips | One more setting |

### GR-Q15 — HEAD row emphasis
**Question**: Should the HEAD commit's row be bold in addition to the ring node?
**Why it matters**: Visual parity vs. calmer text.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Bold + ring | SourceTree/TortoiseGit parity |
| B | Ring only | Calmer |
| C | Ring + a tinted row background | New visual element in both themes |

### GR-Q16 — Advanced view options in MVP
**Question**: Which of First Parent, Hide merge commits, Show tags, Author date order belong in MVP?
**Why it matters**: Each is a filter-bar or menu state, a command variant and tests.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | MVP: First Parent and Show tags; Phase 2: Hide merges, Author date order | SourceTree has First Parent |
| B | All in MVP | More testing |
| C | None in MVP | Smallest MVP |

### GR-Q17 — Remote HEAD chips
**Question**: Should `origin/HEAD` be shown as a chip?
**Why it matters**: It duplicates `origin/main` in almost every repository.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Hidden | Less clutter |
| B | Shown | Complete |
| C | Option (Git Graph's `showRemoteHeads`) | One more setting |

### GR-Q18 — Missing commit-graph
**Question**: When a repository has no commit-graph (history loads slowly), what should the plug-in
do?
**Why it matters**: 7–11 s vs. 0.03 s to the first rows on the Linux kernel; writing it is a change
in the user's repository.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Show a hint with an *Optimize history loading* button (`git commit-graph write --reachable --changed-paths`), only for repositories above a size threshold | User decides; one click |
| B | Write it automatically in the background | Fast always; silent write into the repository |
| C | Do nothing; just show progress | No write; slow big repositories stay slow |

### GR-Q19 — Graph under an author/message filter
**Question**: While an author or message filter is active, how should the Graph column look?
**Why it matters**: Git does not rewrite parents for these filters — real lines would be false.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Dots only, no lines, a hint in the tooltip | Honest; simple |
| B | Hide the Graph column while filtering | Clear but the layout jumps |
| C | Highlight matching rows in the full graph instead of filtering (dim the others) | Keeps the graph; needs the full list plus a match set |

### GR-Q20 — Navigation shortcuts
**Question**: Are Alt+Down/Alt+Up (parent/child), Alt+Left/Alt+Right (selection history), Ctrl+J
(Jump to), Ctrl+C (copy SHA), F5 (refresh) acceptable in the History view?
**Why it matters**: Keyboard-centric users; the Git window's shortcut map is shared with other
agents' proposals.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | As proposed | TortoiseGit-like |
| B | Ctrl+G for Jump to instead of Ctrl+J | Editor convention |
| C | Configurable shortcuts | More UI |

### GR-Q21 — Two selected commits
**Question**: With two commits selected, what should the changed-files pane show?
**Why it matters**: SourceTree shows the combined change; TortoiseGit offers *Compare revisions*.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | `git diff A B` (older → newer) file list; diffs between the two | Clear semantics |
| B | Union of the files changed by each selected commit | Like a range of commits |
| C | Nothing until the user picks *Compare* | Explicit, slower |

### GR-Q22 — Graph column width and position
**Question**: Should the Graph column auto-size to the visible lanes (with a user maximum) and stay
first?
**Why it matters**: Wide graphs push the subjects away.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Auto-size to visible lanes, user-resizable maximum, fade at the clip; always first | SourceTree-like |
| B | Fixed user width only | Simple; clipping often |
| C | Free position like other columns | Unusual; harder painting |

### GR-Q23 — Merge commit node
**Question**: Should merge commits have the same dot as other commits?
**Why it matters**: SourceTree uses the same dot; TortoiseGit squares, Git Graph can mute merges.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Same dot (SourceTree) | Parity |
| B | Distinct shape (square/diamond) | Merges stand out |
| C | Same dot, merge rows' text dimmed (Git Graph "mute merge commits") | Busy repositories calmer |

### GR-Q24 — Keep the current branch in lane 0
**Question**: Should the current branch's first-parent line always occupy the leftmost lane, even
when another branch has newer commits?
**Why it matters**: With Date Order a newer unrelated tip takes lane 0 and the main line moves right.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes when the Uncommitted row exists (falls out of the algorithm); otherwise reserve lane 0 for HEAD's first-parent chain (Phase 2) | Stable main line |
| B | No — lanes in order of appearance (SourceTree) | Parity; simplest |
| C | Reserve lane 0 for a chosen "main" branch (`main`/`master`/`develop`) | More predictable for teams |

### GR-Q25 — Search *File Changes* semantics
**Question**: Should *File Changes* search use `-S` (change in the number of occurrences, as
SourceTree) or `-G` (any changed line matching)?
**Why it matters**: Results differ; `-G` was 6.6 s vs `-S` 4.0 s here.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | `-S` literal by default, `-G` when *Regex* is ticked | SourceTree parity + power |
| B | `-G` always | Finds more; slower |
| C | Both as separate modes | Clear; one more mode |

### GR-Q26 — File log and renames
**Question**: Should the file log follow renames by default?
**Why it matters**: `--follow` gives the history across renames but only as a flat list (no graph);
without it the graph is correct but stops at the rename.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Follow renames on (flat list), toggle to "graph, this path only" | Complete history by default |
| B | Graph without follow by default, toggle to follow | Graph first |
| C | Always follow, no graph | Simplest |

### GR-Q27 — Long-running searches
**Question**: Should pickaxe searches stop after a limit (time or commits) unless the user continues?
**Why it matters**: Minutes on big repositories; CPU and disk load.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Run until done, streaming results, always cancellable | Simple, complete |
| B | Stop after N results (e.g. 500) with *Search further* | Bounded |
| C | Ask before searching repositories above a size threshold | Extra prompt |

### GR-Q28 — Where view settings are remembered
**Question**: Should History view settings (scope, remote branches, order, columns) be remembered per
repository or globally?
**Why it matters**: SourceTree remembers per repository; columns are usually a global taste.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Filters per repository, column layout global | Natural split |
| B | Everything global | Simplest |
| C | Everything per repository | Most flexible; more stored state |

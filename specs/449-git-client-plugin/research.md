# Research (plan phase) — 449 Git Client

Implementation decisions for the plan. The product decisions are the 94 clarify answers in
`spec.md`; the evidence (SourceTree anatomy, Git measurements, plug-in API, design, safety,
settings, graph) is in `research/01`–`07`. Each decision: **Decision / Rationale /
Alternatives**. Decisions marked *(autonomous run)* were taken by the run (stop-rules §1
steps 2–4) and are also listed in `fix-log.md`.

## D1 Threads and ownership

- **Decision**: one UI thread for the Git window (all repository tabs, the diff windows and the
  plug-in's dialogs opened from it), created on first use and kept in `CThreadQueue`
  (`auxtools.h`); the thread enters per-monitor v2 DPI awareness
  (`SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`) before creating
  windows (Q082). Git processes run on short-lived worker threads (also in the queue). A worker
  never touches a window: it builds an immutable result object and posts it to the frame with
  `PostMessageW(WM_GC_RESULT, requestId, (LPARAM)result)`; the UI thread owns it from then on
  (deleted if the tab is gone or the request is stale — every request carries the tab's
  generation number). The main (core) thread is used only for the core services that require
  it, reached through `PostMenuExtCommand(id, TRUE)` with a locked request queue (codeview
  pattern), never with a shared buffer + `Sleep`.
- **Rationale**: SourceTree-style tabs share one window (Q010); one thread keeps all UI state
  single-threaded; immutable results avoid locks in painting code.
- **Alternatives**: a thread per tab (more close logic, no benefit); worker threads writing
  into shared models under locks (deadlock / repaint hazards).

## D2 Process runner

- **Decision**: `CGcProcess` starts `git.exe` by its **full path** with
  `CreateProcessW(gitPath, cmdLine, …, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT |
  CREATE_SUSPENDED, envBlock, NULL, …)`, assigns it to a **job object** before resuming
  (`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` only for cancellable reads), redirects stdin (a pipe,
  closed at once unless the command takes input, e.g. `apply`, `update-index -z --stdin`),
  stdout and stderr (separate pipes, read by two overlapped readers). Arguments are quoted by the
  Windows `CommandLineToArgvW` rules (`SalGitQuoteArg`, pure, tested). Paths are passed with
  `git -C <dir>` (never `lpCurrentDirectory`, which Windows refuses at ≥ 259 characters, 071)
  and file lists with `--pathspec-from-file=- --pathspec-file-nul` via stdin when there are
  more than 64 files or any long name (no command-line limit, FR-030). Exit code decides
  success (FR-032).
- **Cancellation classes** (S11, SC-011): *read* (log, status, diff, show) — cancellable,
  `TerminateJobObject`; *network* (fetch, pull's fetch phase, push, clone, LFS transfers) —
  cancellable by terminating the job (Git cleans its tmp packs; lock files left behind are
  reported, FR-080); *local write* (commit, checkout, merge, rebase, reset, stash, apply,
  update-ref…) — never cancelled, never killed; the *Cancel* button is disabled and closing
  waits (FR-016).
- **Rationale**: research 02 ENG-R06–R11, R24–R29; binary planting trap (FR-018).
- **Alternatives**: `_wpopen` / `system` (console windows, no cancellation); libgit2 (would
  mean shipping a Git implementation — against FR-018).

## D3 Environment and fixed options

- **Decision**: the environment block is the program's current environment minus
  `GIT_DIR, GIT_WORK_TREE, GIT_INDEX_FILE, GIT_OBJECT_DIRECTORY,
  GIT_ALTERNATE_OBJECT_DIRECTORIES, GIT_CEILING_DIRECTORIES, GIT_DISCOVERY_ACROSS_FILESYSTEM,
  GIT_COMMON_DIR, GIT_NAMESPACE, GIT_PREFIX, GIT_CONFIG_PARAMETERS, GIT_CONFIG_COUNT and
  GIT_CONFIG_KEY_*/VALUE_*` (FR-023), plus `GIT_TERMINAL_PROMPT=0`, `GIT_PAGER=`, `PAGER=`,
  `GIT_EDITOR=` *(a command that fails: `false`; editors never open, FR-022)*,
  `GIT_SEQUENCE_EDITOR=false`, `LC_ALL=C`, `LANGUAGE=C` (English messages, FR-024 /
  Assumptions), `GIT_OPTIONAL_LOCKS=0` for every background read (FR-028), `GIT_ASKPASS` /
  `SSH_ASKPASS` = Git for Windows' `git-askpass.exe` next to the detected Git **only when** the
  user has neither `GIT_ASKPASS`, `SSH_ASKPASS` nor `core.askPass` (Q048), `GCM_INTERACTIVE=never`
  for background fetch only. Every command gets `-c color.ui=false -c core.quotePath=false
  -c log.showSignature=false -c diff.noprefix=false -c diff.mnemonicPrefix=false
  -c diff.external= -c core.pager=cat --no-pager` and machine-readable formats (`-z`,
  `--porcelain=v2`, explicit `--format`) (FR-024). An untrusted repository (D17) gets
  `-c core.fsmonitor=false` on reads.
- **Rationale**: research 02 ENG-R06, R08, R13, R15; deterministic parsing.

## D4 Git detection

- **Decision**: search `git.exe` in the absolute folders of the process `PATH`, then of the
  user and system `PATH` from the registry (`HKCU\Environment\Path`,
  `HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment\Path`, expanded) (FR-019);
  relative entries and the current folder are skipped (FR-018). Version from `git --version`
  (parser `SalGitParseVersion`); refuse below 2.41, warn once per version below 2.45.1 (Q076);
  Git LFS from `git lfs version` (absent = no LFS). An installation known off PATH (Git for
  Windows `InstallPath` in the registry) is only named in the explanation (Q075). The result
  is cached for the session; *Detect again* in the options re-runs it.

## D5 Repository discovery and identity

- **Decision**: `git -C <start> rev-parse --path-format=absolute --show-toplevel --git-dir
  --git-common-dir --is-inside-work-tree --is-inside-git-dir --is-bare-repository
  --show-superproject-working-tree --is-shallow-repository` on a worker thread; parse with
  `SalGitParseRevParse`. Inside `.git` (`--is-inside-git-dir`), the work tree is found from the
  common dir's `core.worktree` / parent (Git decides, never path text, spec edge case). The tab
  identity is the **file identity** of the top level (volume serial + file index,
  `salsamefile.h`), so a SUBST / junction / case variant activates the existing tab (FR-011).
  Linked worktrees have their own top level → their own tab, labelled `name (worktree)`.
- **Start folder** (pure `SalGitStartFolder`): Windows path → itself; archive → the folder
  containing the archive; plug-in FS → refused with the message of FR-007; then FR-008's focused
  folder rule (only when the panel folder is in no repository). Read on the main thread in
  `ExecuteMenuItem` (`GetPanelPath`, `GetPanelFocusedItem`), discovery on the worker.

## D6 Readers and parsers (pure, `salgitparse.h`)

- **Refs**: `git for-each-ref --format=%(objectname)%00%(refname)%00%(objecttype)%00
  %(*objectname)%00%(upstream)%00%(HEAD)%00%(symref) refs/heads refs/remotes refs/tags
  refs/stash` → `SalGitParseRefs`; `refs/tandem/` is never listed (Q054). HEAD state from
  `git symbolic-ref -q HEAD` / `rev-parse HEAD`.
- **Ahead/behind**: one process `git for-each-ref --format=%(refname)%00%(upstream)%00
  %(ahead-behind:<upstream>)` is not possible per branch; decision: `git rev-list --left-right
  --count <branch>...<upstream>` per local branch **with** an upstream, batched in one worker
  in parallel up to 4 processes, only for branches whose tip or upstream changed since the last
  computation (cache by the two object ids). Toolbar counts are computed first for the current
  branch. *(autonomous run: conservative; ENG measured %(ahead-behind:HEAD) is relative to
  one base only.)*
- **Status**: `git status --porcelain=v2 -z --branch --untracked-files=all --renames
  --ignore-submodules=none` (+ `--ignored=matching` only when *Show only Ignored* is chosen) →
  `SalGitParseStatusV2` (ordinary, renamed/copied, unmerged, untracked, ignored entries;
  submodule state field). Untracked folders are listed as files (SourceTree lists files).
- **History**: `git log --date-order|--topo-order --format=%H%x00%P%x00%aN%x00%aE%x00%at%x00
  %cN%x00%cE%x00%ct%x00%D%x00%s%x1e --decorate=full [--branches --tags [--remotes]] [HEAD]
  [--first-parent] [--author=… --regexp-ignore-case] [--grep=…] [-n cap]` — `%aN/%aE` honour
  `.mailmap` (Q035); records split on `\x1e`, fields on `\0` (`SalGitParseLogRecord`); the
  subject only (body read on selection with `git show -s --format=%B`).
- **Commit details / changed files**: `git show -s --format=%H%x00%P%x00%aN%x00%aE%x00%aI%x00
  %cN%x00%cE%x00%cI%x00%B <sha>`; files: `git diff-tree -r -z --no-commit-id --root -M
  --name-status <parent> <sha>` (first parent; for a merge the first-parent change, as
  SourceTree) → `SalGitParseNameStatusZ`. Two commits: `git diff -z --name-status -M a b`.
  **No numstat** (Q041: no content comparison for lists, FR-049a).
- **Rationale**: machine-readable formats, NUL separated, UTF-8 bytes kept as WTF-8 strings.

## D7 History streaming and the lane layout (`salgitgraph.h`)

- **Decision**: the log is read in chunks of 64 KiB; each complete record becomes a
  `CGcCommit` (ids as 20-byte binary, strings in an arena) and is fed to
  `CSalGitGraph::Add(commit)` which assigns lanes incrementally (the classic "active lanes"
  algorithm: a commit takes the lane that expects it — the leftmost when several do — merge
  parents get new lanes at the first free slot; lanes freed at their last row; colours: a new
  lane takes the first palette index not used by the lanes adjacent at its start row — S47).
  Each row stores a compact segment list (lane in → lane out, kind: straight / fork / merge /
  continuation / boundary) so painting needs no recomputation. Rows are appended to the
  model and posted to the UI every 50 ms or 2,000 rows; the first post as soon as 200 rows
  exist (SC-001). The cap (default 50,000, setting) stops reading; scrolling to the end,
  *Jump to* a commit not yet loaded or *Load all* continue with `--skip=<n>` *(the lane state is
  kept, so continuation is seamless)*. A filter change, refresh or close cancels the reader
  (class *read*).
- **Golden tests**: hand-written histories (linear, branch + merge, octopus, criss-cross, roots,
  shallow boundary, chunk boundaries at every position) plus a randomized 100,000-commit DAG
  checked for continuity (SC-007).
- **Under an author / message filter** the graph shows dots only (FR-044).

## D8 Refresh triggers (Q094, FR-031)

- **Decision**: a `ReadDirectoryChangesW` watcher per open tab on the work tree (recursive,
  overlapped, on the worker pool) and on the `.git` (common) directory (`HEAD`, `index`, `refs`,
  `packed-refs`, `FETCH_HEAD`, `MERGE_HEAD`, `rebase-*`), debounced 300 ms; while the window is
  active a change starts a status refresh (and a refs / history refresh when something under the
  git dir changed); while inactive it only marks the tab stale and refreshes on activation. The
  window's own operations suppress the watcher events they cause (generation counter: events
  that arrive before the operation's end refresh once at its end). Shares without notifications
  (`ERROR_INVALID_FUNCTION` / no events) fall back to a 10 s poll while active only. Plus
  `AcceptChangeOnPathNotification` from the core marks a tab stale.

## D9 Diff pipeline (`salgitpatch.h`, Q041/Q042)

- **Decision**: only *Show Diff* (context menu, Ctrl+D) runs a diff, for one file and one context:
  unstaged `git diff --no-color --no-ext-diff -U<ctx> [-w] -- <path>`; staged `git diff --cached
  …`; commit `git diff <parent> <sha> -M -- <path> <oldpath>`; two commits `git diff a b`;
  stash `git stash show -p …` / untracked part `git show <stash>^3:<path>`. The raw bytes are
  parsed into `CSalGitDiff` (file header, binary marker, mode change, rename, hunks with lines
  `' ' '+' '-' '\\'` and their exact bytes incl. `\r`). Display decoding per D10. Side-by-side
  rows are derived from the hunks (removed/added runs paired line by line, the shorter side
  padded). Intra-line highlights: common prefix/suffix per paired line + a token-level LCS
  capped at 512 tokens (pure, tested). Threshold S44: more than 2 MiB of diff text or 5,000
  changed lines → a notice with *Show anyway*.
- **Partial staging**: `SalGitBuildPartialPatch(diff, selection, mode)` builds a patch with
  recounted hunk headers containing only the selected `+`/`-` lines (unselected `-` lines become
  context, unselected `+` lines are dropped; for *unstage* / *discard* the reverse rule),
  preserving every byte (CRLF, missing final newline marker). Applied through stdin:
  `git apply --cached --recount --whitespace=nowarn -` (stage),
  `git apply --cached --reverse --recount -` (unstage), `git apply --reverse --recount -`
  (discard, after a snapshot). Verified against `git add -p` results on fixture files (SC-006).
  Disabled with a reason for binary, LFS, conflicted, submodule entries, truncated content,
  ignore-whitespace view (FR-062).

## D10 Text decoding for display (Q043)

- **Decision**: per file: BOM (UTF-8 / UTF-16LE/BE) → that; valid UTF-8 → UTF-8; otherwise the
  system ANSI code page (`GetACP`) by default or the code page set in the options; *Show as…*
  per file (UTF-8, ANSI, OEM, 1250, 1252, 852, …) kept for the window's life. Decoding only for
  display; staging always uses the raw bytes. Invalid bytes show U+FFFD.

## D11 Safety snapshots (Q052, Q054, FR-096)

- **Decision**: before a discard (file / hunk / lines), a hard reset, a forced checkout path or a
  restore over local changes: for the **affected paths only**, `git hash-object -w --no-filters
  --stdin-paths` (working-tree bytes as they are; deleted files skipped) → a tree built with
  `git mktree -z` (nested trees from the path list, pure builder `SalGitBuildMktree`) → `git
  commit-tree <tree> -p HEAD -m "Tandem Git Client safety snapshot: <operation>"` → `git
  update-ref refs/tandem/safety/<UTC yyyymmddThhmmssZ>-<n> <commit>`; untracked files go to the
  Recycle Bin instead (D13). A snapshot failure stops the operation (FR-096). Retention: at the
  start of each write operation prune refs older than 30 days beyond the newest 50 (whichever
  keeps more; setting); refs are never pushed (`refs/tandem/` is outside every refspec), never
  listed (D6), hidden from history (`--branches --tags --remotes HEAD` never includes them).
  Restore: `git cat-file blob <id>` streamed into a temporary file + `SalReplaceWithTempW`
  semantics (CLAUDE.md safe replace; header-only use through the plug-in's own copy of the rule
  if the core function is not exported — *(autonomous run: the plug-in implements
  temp-file + `ReplaceFileW`/`MoveFileExW(MOVEFILE_REPLACE_EXISTING)` like `salsafereplace.h`
  does; the header is checked for plug-in usability first)*).
- **Rationale**: exact bytes, no index change, only the touched files hashed (the maintainer's
  large-file concern, Q041/Q054).

## D12 Journal and Undo (Q055, FR-098)

- **Decision**: per repository a journal file `journal.log` (UTF-8, one JSON-like line per
  operation, ≤ 500 entries kept) in the repository's user-data folder: time, operation, safety
  class, refs before/after (`refname old new`), index tree before (`git write-tree` — not for
  large repositories? *(autonomous run: recorded only for staging operations, where Undo
  restores the index with `git read-tree <tree>`; cheap because write-tree reuses the cache
  tree)*), snapshot ref, files. *Undo last operation* (Edit menu, Ctrl+Z in the window): for ref
  moves `git update-ref <ref> <old> <new>` (compare-and-swap; refused with the reason when the ref
  moved since); for staging `git read-tree <before>` only when `git write-tree` still equals the
  recorded after-tree; for discards restore from the snapshot; for branch / tag delete recreate
  at the recorded id; for stash drop `git stash store <id>`. Remote-changing operations have no
  Undo (said in their confirmation).

## D13 Recycle Bin (Q053, FR-097)

- **Decision**: `IFileOperation` with `FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_SILENT |
  FOF_NOERRORUI | FOFX_EARLYFAILURE` and a progress sink that refuses a permanent deletion
  (`PreDeleteItem` returns `S_FALSE`/error when `TSF_DELETE_RECYCLE_IF_POSSIBLE` falls back —
  checked through `IFileOperationProgressSink::PreDeleteItem`'s flags); when an item cannot be
  recycled the operation stops and the user is asked again with a "deleted permanently"
  confirmation (second confirmation, Q053). Runs on the UI thread's COM apartment (STA) in a
  worker STA thread.

## D14 Write queue and preview consistency (FR-028, FR-099, Q062)

- **Decision**: one write operation per repository at a time (a queue per tab; the toolbar and
  menus disable write commands while one runs; reads continue). Every confirmation records the
  object ids it showed (HEAD, branch tips, the index tree or the file list); the operation
  re-reads them immediately before running and refuses with "The repository changed since the
  preview" (and refreshes) when they differ. Before a write, `index.lock` present → retry 5 ×
  200 ms, then the lock rules of Q057 (offer *Remove lock* only when no `git.exe` process has
  the repository as its current or `-C` folder — checked by enumerating processes named
  `git.exe` and comparing their current directory is not possible without debugging rights, so:
  *(autonomous run: conservative)* when no `git.exe` process exists at all on the machine and the
  lock is older than 60 s; otherwise explain).

## D15 Controls per pane

- **History list, changed-files list, File Status lists**: `SysListView32` in owner-data mode
  (`LVS_OWNERDATA | LVS_REPORT`, `LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER |
  LVS_EX_HEADERDRAGDROP`), rows fully painted in `NM_CUSTOMDRAW` (`CDRF_SKIPDEFAULT` per item)
  so colours, badges, graph, glyphs and selection tints are ours; headers dark through
  `ThemeApplyToDialog` (049 / 407); scroll bars dark through `SetWindowTheme(L"DarkMode_Explorer")`
  as the core does for its own lists *(verified in implementation against `themes.cpp`)*. Column
  hide/show from the header's context menu (FR-043).
- **Sidebar**: `SysTreeView32` with custom draw (section headers, counts, ahead/behind, icons
  from the icon cache) and an Edit filter box above it.
- **Custom painted controls** (wide classes, `RegisterClassW`): tab strip, toolbar, filter bar
  container, progress strip, banners, details header (avatar, fields, parent links), ruler
  strip of the commit box, splitters, diff view.
- **Text inputs**: standard Edit / ComboBox (never subclassed to restyle, constitution VI); the
  commit message Edit is multi-line; Dark colours through `ThemeHandleCtlColor`.

## D16 Menus (Q025, Q082)

- **Decision**: a native `HMENU` bar converted to owner-drawn items (the `darkmenu` technique of
  037 / 424, an adapted copy inside the plug-in: `gcmenu.cpp`) in **both** themes (same metrics,
  Light colours from the palette) so the bar looks the same in both themes (FR-130) and scales
  per monitor; context menus use the same owner-draw. Only implemented items exist (Q025); items
  of later increments are added by the increment that implements them.

## D17 Trust scan (Q073, FR-025) and ownership (Q074)

- **Decision**: before the first command in a repository not opened before, read
  `git config --local --list -z --show-origin --includes` *(reads only)* and the hooks folder
  (`core.hooksPath` or `.git/hooks/*` without `.sample`); the pure rule
  `SalGitTrustFindings(configPairs, hookNames)` lists program-running keys (`core.fsmonitor`,
  `core.sshCommand`, `core.editor`, `core.pager`, `core.askPass`, `credential.helper`,
  `diff.*.textconv`, `diff.*.command`, `diff.external`, `filter.*.clean|smudge|process` except
  the LFS filter values, `merge.*.driver`, `gpg.program`, `gpg.*.program`, `sequence.editor`,
  `uploadpack.packObjectsHook`, `alias.*` starting with `!`, `include.path`/`includeIf.*`
  pointing outside the repository) and active hooks. Findings → a dialog listing them,
  *Open* / *Cancel*; the answer is stored with the recent entry (keyed by identity + a hash of
  the findings, so new findings ask again). Until trusted, reads run with
  `-c core.fsmonitor=false`. "Dubious ownership" (exit 128 + the message) → the ownership
  dialog: *Trust this folder* (`git config --global --add safe.directory <exact path with
  forward slashes>` after a confirmation naming `~/.gitconfig`), *Open this time only*
  (`-c safe.directory=<path>` for the session), *Cancel*.

## D18 Icons (Q080, Q081, FR-132)

- **Decision**: every glyph of the window is a Fluent 2 SVG from `@fluentui/svg-icons` (the
  set's pinned source, 416/417) with a dark variant made by the project's generator rule
  (`tools/brand/fluent-icons/`), committed under `src/plugins/gitclient/res/icons/` and
  embedded as `RCDATA`; rasterized at the needed pixel size per DPI with the vendored nanosvg
  (the 416 arc fix included) into 32-bit premultiplied DIBs, cached per (icon, size, theme).
  Status glyphs (added, modified, deleted, renamed, copied, untracked, ignored, conflicted, type
  change, LFS, locked) are distinct shapes with letters, readable without colour (FR-133). The
  plug-in identity icon `gitclient.svg` + `gitclient_dark.svg` (Fluent `branch_fork`, blue
  duotone, 417 style) in `src/res/iconsets/fluent/plugins/`, id added to `SalIconSetPluginIdAt`.
  *(autonomous run: when a needed glyph is not available offline in the repository's Fluent
  sources, the run draws it in the Fluent 2 stroke style on the 20 × 20 grid and records it in
  `fix-log.md`; no network fetch except what the build already allows.)*

## D19 Graph and badge drawing (Q083, Q085, FR-131)

- **Decision**: rows are painted with GDI into a memory DC; the graph cell and badges are drawn
  with GDI+ (`Graphics` on the memory DC, `SmoothingModeAntiAlias`, pen width 2 px × DPI scale,
  node radius 4 px × scale, HEAD ring), lane palette of 8 colours per theme chosen for ≥ 3:1
  against the row backgrounds incl. hover and the unfocused-selection tint (contrast computed
  by a pure check in saltests). The selection fill starts after the graph column; the graph
  cell gets the unfocused-selection tint (Q085). GDI+ started once per process by the plug-in
  (`GdiplusStartup` in the UI thread's start, `GdiplusShutdown` in `Release`).

## D20 Palette and fonts

- **Decision**: `CGcPalette` built from `GetThemeSysColor` (window, text, highlight…) plus the
  design tokens of `contracts/ui-layout.md` per theme (Light / Dark / High Contrast = system
  colours, FR-127); rebuilt on `PLUGINEVENT_COLORSCHANGED` broadcast to the UI thread
  (`WM_GC_THEMECHANGED`) — every window repaints, dialogs re-apply `ThemeApplyToDialog`
  (FR-128). Fonts: the UI font from `SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS)`
  (message font, as the core's dialogs), bold variant, monospace `Consolas` (setting) for the
  diff and SHAs, created per DPI.

## D21 Dialogs

- **Decision**: all plug-in dialogs are `DIALOGEX` templates in `lang/lang.rc` (translated),
  `DS_SHELLFONT`, `MS Shell Dlg 8`, standard controls, created on the Git window's thread (so
  per-monitor v2 dialog scaling applies) with `ThemeApplyToDialog` in `WM_INITDIALOG` and
  `ThemeHandleCtlColor`; confirmations of destructive operations are dialogs (not message boxes)
  with a list of what is lost, *Cancel* default and a verb button (FR-095). Message boxes through
  `SalamanderGeneral->SalMessageBox` (themed by the core).

## D22 Closing and unloading (Q011, FR-016)

- **Decision**: `Release(parent, force)`: no window → TRUE. Unattended: refuse when a write runs
  or a draft is unsaved (drafts are saved on every pause, so only "typing within the last
  second" is unsaved — the draft is flushed first, then the window counts as idle);
  otherwise close declared windows `CloseAllWindows(FALSE, 5000)`. Attended with a write running:
  ask *Wait for it* / *Cancel closing* (a dialog that closes itself when the write ends);
  never `TerminateProcess` a writing git. `SetWindowClosesUnattended` is updated whenever the
  write queue becomes busy / idle; menus, boxes and shell context menus of the window count
  loops (`salloopclose.h`, 143) and defer a close.

## D23 Core: interface 111 (Q003)

- **Decision**: five methods appended at the end of `CSalamanderGeneralAbstract` (after
  `SetViewerFindStateW`), all callable from any thread, wide-character, refusing (FALSE) rather
  than cutting a path:
  `BOOL ViewFileW(const WCHAR* fullName)` (the user's F3 viewer associations, as Find's View),
  `BOOL EditFileW(const WCHAR* fullName)` (the F4 editor association),
  `BOOL OpenCommandShellW(const WCHAR* folder)` (071's preset in that folder),
  `BOOL CompareFilesW(const WCHAR* first, const WCHAR* second)` (File Comparator, loaded on
  demand), `int GetIconSet()` (`SAL_ICONSET_FLUENT` 1 / `SAL_ICONSET_CLASSIC` 0).
  Cross-thread calls are marshalled by the core to the main thread with a posted message and a
  copied request (no waiting on the main thread from the caller). Contract in
  `contracts/plugin-api-111.md`; `spl_vers.h` history line; `architecture/06` table.
  The exact core entry points are taken from the 071 (Command Shell), Find's view/edit route and
  File Comparator's command handling during implementation (measured first).

## D24 Keys (Q009)

- **Decision**: `saltabs.cpp` key table row `{'G', CTRL|SHIFT, stkaNone, stkaGoToShortcut}` →
  `{'L', …}`; `IsSalHotKey` reserves Ctrl+Shift+L instead of Ctrl+Shift+G;
  `IsSalHotKeyKeptAtLoad` keeps its Ctrl+Shift+G exception (bindings made before 312) — now
  also the Git Client's default; the contract `tab-keys.md` of 312, the keyboard help page and
  the saltests of 312 are updated; Ctrl+Shift+L is checked free in every plug-in. The plug-in's
  default `SALHOTKEY('G', HOTKEYF_CONTROL | HOTKEYF_SHIFT)` on *Open Repository*.

## D25 Settings and stored state (FR-122–FR-124)

- **Decision**: registry values under the plug-in key: `Version` (DWORD, 1), options, toolbar
  hidden mask, window placement per monitor configuration (key = hash of the monitor layout),
  recent repositories `Recent\<n>` (path, identity, last use, trust hash, view state blob),
  per-repository options (pull mode answer, stash-before-pull answer, sign-off, push after
  commit, protected patterns, large-file exclusions, filters, column layout). Unknown values and
  a newer `Version` are left untouched (FR-124). History rules: `SALCFG_SAVEHISTORY` off → the
  recent list is not saved; `ClearHistory` empties it everywhere (FR-119). Files in the user
  data folder: `Git Client\repos\<identity hash>\draft.txt`, `messages.txt`, `journal.log`.

## D26 Probes and fixtures

- **Decision**: probes in PowerShell on the hidden desktop (`tools/run_on_hidden_desktop.ps1`),
  registry backup / restore (`fix_probe_lib.ps1`), fixture repositories built by
  `probe/make_fixtures.ps1` under `%TEMP%\tc449\` (local bare "remote" for I3 — no network),
  UI driven through `WM_COMMAND` / accessibility where possible; screenshots with `PrintWindow`
  into PNG for the visual review (`probe/shots/<theme>-<view>-<width>.png`). Rows needing a real
  keyboard / clipboard / credential prompt / real network are NOT DRIVEN and go to the release
  checklist (stop-rules rule 9). A test-only command line seam is **not** added to the product;
  the probe drives the window through its menu command ids posted as `WM_COMMAND` and reads
  state through a probe-only named shared-memory snapshot? *(autonomous run: no — the probe
  reads the window through UI Automation / control texts and the command log saved with *Save
  as*; nothing probe-specific in the product)*.

## D27 Visual review

- **Decision**: one dedicated agent (Agent, general-purpose) reviews the window visually after I1
  and again before closing: it gets the screenshots of both themes at 100 % / 150 % and the
  four collapse widths, `contracts/ui-layout.md`, research 04 and the SourceTree screenshots,
  and reports MUST / SHOULD findings (consistency with Tandem Commander, Fluent 2, Dark without
  light chrome, contrast, alignment, spacing, UX of each flow). Findings ≤ 5 are fixed in the
  feature (rule 11).

## D28 Translations (Q089–Q091)

- **Decision**: texts in `lang/lang.rc` (English); command names stay English in every language
  (pinned in `translations/ui-overrides.json` under `gitclient`), the glossary of descriptive
  nouns per language is proposed in `contracts/ui-layout.md` §Glossary and pinned; the
  maintainer's confirmation of the glossary (Q090) is owed as a release-checklist line (the
  maintainer is AFK; the run pins the proposal). **Timing** *(autonomous run, deviation from the
  letter of Q091 recorded in fix-log)*: while `gitclient=off` the language module is not built
  by `build.cmd full`, so the increment commits cannot break it; the module's `.slt` files are
  created once by the closing change that turns the plug-in on (Q002), which is when the
  module first enters `build.cmd full` — the purpose of Q091 (a green full build at every
  commit) holds. Core texts (`salamand`) changed by an increment are refreshed in that increment.
  `tools/translate/uicontext.py` gets the `gitclient` domain.

## D29 Development build switch

- **Decision** *(autonomous run)*: `plugins.cfg` commits `gitclient=off` until the closing change
  (Q002, and the PRIVACY "same change" rule 083 for every commit that lands on `main`); during
  development the working tree carries `gitclient=on` **unstaged** so `build.cmd` builds and
  ships the plug-in into the local build; commits stage files by name and never stage
  `plugins.cfg` before the closing change. Reviewers are told to set the line in their copy.

## D30 Help and documentation (Q092, FR-141)

- **Decision**: `help/src/hh/salamand/plugins_gitclient.htm` (overview: opening, start-folder
  rules, views, operations, safety net, shortcuts) and `configuration_gitclient.htm` (options,
  Git detection, trust, storage); `shortcuts_keyboard.htm` updated (Ctrl+Shift+G, Ctrl+Shift+L);
  the Help menu links to `https://git-scm.com/doc` and `https://git-lfs.com` (named in
  `PRIVACY.md`'s links section).

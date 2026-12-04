# Tasks: Git Client plug-in (449)

**Input**: `spec.md` (94 clarify answers), `plan.md`, `research.md` (D1–D30), `data-model.md`,
`contracts/` (plugin-api-111, tab-keys-312-change, git-invocation, gitclient-storage,
ui-layout), `quickstart.md`.

**Tests**: required by the project's rules — every pure rule gets `saltests` checks
(`src/saltests/git449_tests.inc`), every increment a hidden-desktop probe
(`specs/449-git-client-plugin/probe/`) and an independent refute-first review; the visual side
gets a dedicated visual-review agent (D27).

**Organization**: phases follow the delivery increments of `spec.md` *Scope and delivery*
(I1 → I2 → I3 → I4 → closing change). Inside each increment the tasks are grouped by the user
story they serve (`[USn]`). US12 (Search, file history, blame) is Phase 2 — it becomes backlog
items in the closing change and has no implementation tasks here.

**Run rules** (autonomous run): the item is never blocked; questions are answered by
stop-rules §1 steps 2–4 and logged in `fix-log.md`; `plugins.cfg` is committed with
`gitclient=off` until T190 (D29); after each task group update `fix-log.md` *Resume state*.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run in parallel (different files, no dependency on an unfinished task)
- **[USn]**: the user story of `spec.md` the task serves

---

## Phase 1: Setup (project skeleton)

**Purpose**: an empty plug-in that builds, loads and shows its menu.

- [X] T001 Measure before building (CLAUDE.md "Measure first"): record in `specs/449-git-client-plugin/fix-log.md` *Measurements* the installed Git / Git LFS versions, `git log` / `git status` times on this repository, the current Ctrl+Shift+G / Ctrl+Shift+L use in `src/keyboard.cpp` (`IsSalHotKey`, `IsSalHotKeyKeptAtLoad`) and every plug-in (`grep -rn "SALHOTKEY('L'\|SALHOTKEY('G'" src/plugins`), and the plug-in count in `plugins.cfg` / `salamand.sln`
- [X] T002 Create the plug-in skeleton by the codeview template in `src/plugins/gitclient/`: `precomp.h`, `precomp.cpp`, `gitclient.h`, `gitclient.cpp` (DllMain, `SalamanderPluginGetReqVer`, `SalamanderPluginEntry` with version check, `LoadLanguageModule`, `SetBasicPluginData("Git Client", FUNCTION_LOADSAVECONFIGURATION | FUNCTION_CONFIGURATION | FUNCTION_DYNAMICMENUEXT, …, "GITCLIENT", …)`), `gitclient.def`, `gitclient.rc`, `gitclient.rc2`, `gitclient.rh`, `gitclient.rh2`, `versinfo.rh2`
- [X] T003 Create the language module sources `src/plugins/gitclient/lang/lang.rc`, `lang.rc2`, `lang.rh` (English texts: plug-in name, description, menu items), UTF-8-BOM
- [X] T004 Create the projects `src/plugins/gitclient/vcxproj/gitclient.vcxproj`, `gitclient.props` (WINVER 0x0A00, `gdiplus.lib`, `shlwapi.lib`, `comctl32.lib`, `uxtheme.lib`, `dwmapi.lib`, `ole32.lib`, `shell32.lib`), `lang_gitclient.vcxproj`, `lang_gitclient.props` (`ShortProjectName`), following `src/plugins/codeview/vcxproj/`
- [X] T005 Add both projects to `src/vcxproj/salamand.sln` (79 → 81 projects, all configurations), the base addresses to `src/plugins/shared/baseaddr_x64.txt` and `baseaddr_x86.txt`, the line `gitclient=off` to `plugins.cfg` (committed), and set `gitclient=on` in the working tree only (D29)
- [X] T006 Add the plug-in to the solution-filter generator's expectations if needed (`src/vcxproj/gen_plugins_filter.ps1` reads `plugins.cfg`; verify `build.cmd` builds and stages `plugins\gitclient\gitclient.spl` + `lang\english.slg`) and run `build.cmd`; record the result in `fix-log.md`
- [X] T007 [P] Add the domain `gitclient` to `tools/translate/uicontext.py` `_DOMAINS` (Git client UI; command names stay English) and the area `git-client` to the *Areas* legend table of `backlog/BACKLOG.md` through `bin/backlog.sh` rules (one table row, Q008); run `python tools/backlog/test_backlog.py`

**Checkpoint**: the plug-in builds and loads (Plugins Manager lists "Git Client").

---

## Phase 2: Foundational (blocking prerequisites)

**Purpose**: core changes, pure rules with tests, the Git engine and the window shell that
every story uses.

### Core: interface 111 (contract `contracts/plugin-api-111.md`)

- [X] T010 Find the core entry points for View (Find window's view route, `ViewFileInPluginViewer` / `CMainWindow` viewer association code), Edit (F4 editor association), Command Shell (feature 071, `cmdshell.cpp`), File Comparator start (the core's compare command) and the icon-set state (`saliconset.h`, configuration); record them in `fix-log.md`
- [X] T011 Append `ViewFileW`, `EditFileW`, `OpenCommandShellW`, `CompareFilesW`, `GetIconSet` at the end of `CSalamanderGeneralAbstract` in `src/plugins/shared/spl_gen.h` with the documentation of the contract, and `SAL_ICONSET_CLASSIC` / `SAL_ICONSET_FLUENT`
- [X] T012 Implement the five methods in the core's `CSalamanderGeneral` (`src/salamdr*.cpp` / `src/plugins*.cpp` where `SetViewerFindStateW` is implemented): copy the request, post it to the main window (`WM_USER_…` message handled in the idle part of the main loop, rule 421), refuse empty / relative / non-existent paths without cutting
- [X] T013 Put the pure request rule (validation + queue order) in a header `src/common/salplugreq111.h` and add `saltests` checks (`TestPluginApi111` in `src/saltests/git449_tests.inc`)
- [X] T014 Raise `LAST_VERSION_OF_SALAMANDER` to 111 with the history line and the `REQUIRE_` text in `src/plugins/shared/spl_vers.h`; add the row to `architecture/06-plugin-architecture.md`

### Core: keys (contract `contracts/tab-keys-312-change.md`)

- [X] T015 Move browser-like *Go to Shortcut* to Ctrl+Shift+L in `src/common/saltabs.cpp` (key table row), reserve Ctrl+Shift+L and free Ctrl+Shift+G in `IsSalHotKey` (`src/keyboard.cpp`) — checking first that Ctrl+Shift+L is free in the core and all plug-ins (T001); keep `IsSalHotKeyKeptAtLoad` semantics
- [X] T016 Update the 312 saltests for the key table and reservation (`src/saltests/`), the 312 contract `specs/312-*/contracts/tab-keys.md` note pointing to 449, and `help/src/hh/salamand/shortcuts_keyboard.htm`

### Core: identity icon (417)

- [X] T017 [P] Create `gitclient.svg` and `gitclient_dark.svg` (Fluent `branch_fork`, 417 duotone style) in the plug-in icon folder used by `tools/brand/fluent-icons/gen_fluent_plugins.py`, add `gitclient` to `SalIconSetPluginIdAt` in `src/common/saliconset.h` (count 31 → 32), regenerate, run `check_iconset.py` and update `TestPluginIcons417` in `src/saltests/saltests.cpp`

### Pure rules with saltests (headers in `src/common/`, tests in `src/saltests/git449_tests.inc`, included from `src/saltests/saltests.cpp`)

- [X] T020 [P] `src/common/salgitparse.h`: `SalGitQuoteArg`, `SalGitParseVersion`, `SalGitParseLfsVersion`, `SalGitParseRevParse`, `SalGitParseConfigZ`, `SalGitParseRefs`, `SalGitParseStatusV2`, `SalGitParseLeftRight`, `SalGitParseLogRecord`, `SalGitParseShowRecord`, `SalGitParseNameStatusZ`, `SalGitParseProgress`, `SalGitRedact` (URL user:password), `SalGitUrlHasPassword`, decoration parsing into badges (Q033/Q034 merge rule, remote HEAD hidden); with checks incl. Unicode names, names with `*[?`, leading `-`, renames, unmerged kinds, submodule fields, truncated input
- [X] T021 [P] `src/common/salgitgraph.h`: `CSalGitGraph` incremental lane layout + colour assignment (D7) and row segments; checks: linear, branch+merge, octopus, criss-cross, multiple roots, shallow boundary / missing parent (`continues`), chunk boundaries at every position, randomized 100,000-commit DAG continuity and colour invariants (SC-007), cap continuation with `--skip`
- [X] T022 [P] `src/common/salgitpatch.h`: unified-diff parser (`SalGitParseUnifiedDiff`, binary / mode / rename / LFS pointer / `\ No newline`), side-by-side row alignment, intra-line change ranges (prefix/suffix + token LCS ≤ 512), `SalGitBuildPartialPatch` (stage / unstage / discard) preserving bytes (CRLF, no final newline), text decoding choice (BOM / UTF-8 / code page, D10); checks against expected patches
- [X] T023 [P] `src/common/salgitrules.h`: start folder (D5: Windows path, archive → containing folder, plug-in FS refused, focused folder rule FR-008), trust findings (D17 key list, LFS filter values allowed, include paths outside), protected-branch patterns (Q047), large-file threshold (Q070), snapshot retention (30 days / 50), safety classes per operation (FR-094), collapse steps per width (ui-layout), badge kinds, mktree path-list builder (`SalGitBuildMktree`), journal line format / parse, recent-list rules (20, history semantics), palette contrast check (≥ 3:1 lanes, 4.5:1 text, D19)
- [X] T024 Wire `git449_tests.inc` into `src/saltests/saltests.cpp` (include + calls from `main()`), build, run `saltests.exe`; all checks pass; record the count in `fix-log.md`

### Git engine (plug-in)

- [X] T030 `src/plugins/gitclient/gcprocess.cpp/.h`: `CGcProcess` (D2/D3: full path, environment scrub and fixed variables, global options, job object, suspended start, stdin / stdout / stderr pipes with overlapped readers, `--pathspec-from-file` stdin, cancel by class, 30 s read watchdog, exit code), `CGcCommandLog` entries (redacted)
- [X] T031 `src/plugins/gitclient/gcgit.cpp/.h`: Git detection (D4: process PATH, user and system PATH from the registry, absolute folders only, version refuse / warn, LFS, askpass of Git for Windows, off-PATH install named in the message), cached; *Detect again*
- [X] T032 `src/plugins/gitclient/gcgit.cpp`: discovery (rev-parse → `CGcRepoPaths`), identity (`salsamefile.h` volume + file id), repository state files (`SalGitRepoState`), trust scan (`config --local --list -z --includes` + hooks listing → `SalGitTrustFindings`), dubious-ownership detection
- [X] T033 `src/plugins/gitclient/gcrepo.cpp/.h`: `CGcRepo` model (data-model.md), generation counter, readers for refs, HEAD, status, ahead/behind (cached by ids), history streaming (64 KiB chunks → `CGcCommit` arena → `CSalGitGraph`, post every 50 ms / 2,000 rows, first at 200 rows, cap, continue), commit details, changed files; results posted to the UI thread (D1)
- [X] T034 `src/plugins/gitclient/gcconfig.cpp/.h`: settings model and registry load / save (contract `gitclient-storage.md`, `Version`=1, unknown values kept, `SALCFG_SAVEHISTORY`, `ClearHistory`), recent repositories (20), per-repository settings, user-data folder paths (`GetUserDataFolderW(SALUSERDATA_LOCAL)\Git Client\repos\<identity>`)
- [X] T035 `src/plugins/gitclient/gcwatch.cpp/.h`: automatic refresh (FR-031, D8): `ReadDirectoryChangesW` watchers per tab on the work tree and the git (common) dir, 300 ms debounce, refresh while active / stale-mark while inactive, own-operation suppression by generation, 10 s poll fallback while active on shares without notifications, `AcceptChangeOnPathNotification` marks stale

### Window shell (plug-in)

- [X] T040 `src/plugins/gitclient/gcui.cpp/.h`: palette (contract ui-layout + research 04 Rec2 tokens, Light / Dark / High Contrast from `GetThemeSysColor`), fonts per DPI (message font, bold, Consolas), DPI helpers, GDI+ start / stop, icon cache (Fluent SVG in `RCDATA` → nanosvg raster per size / theme, Classic fallback never used inside the window, Q080)
- [X] T041 [P] Fluent 2 glyph set of the window in `src/plugins/gitclient/res/icons/` (+ `_dark`): toolbar (commit, pull, push, fetch, branch, merge, stash, discard, tag, refresh, terminal, show in panel, settings), sidebar (file status, history, branch, tag, remote, stash, cloud, folder), status tiles (added, modified, deleted, renamed, copied, untracked, ignored, conflicted, type change, LFS, locked), misc (search, close, overflow, gear, warning, error, info, copy, link, undo); embedded via `gitclient.rc2`; D18 provenance recorded in `fix-log.md`
- [X] T042 `src/plugins/gitclient/gcmenu.cpp/.h`: owner-drawn menu bar and popup menus in both themes (darkmenu technique of 037 / 424), per-monitor scaling, mnemonic handling, `salloopclose.h` loop counting for menus and boxes
- [X] T043 `src/plugins/gitclient/gcframe.cpp/.h`: the Git window thread (`CThread`, per-monitor v2 DPI, D1), top-level window (DWM dark title bar via `ThemeApplyToTopLevel`), placement per monitor layout, layout engine with splitters (5 DIP hit, 1 px line, ratios persisted), collapse steps, `WM_DPICHANGED`, `WM_GC_THEMECHANGED`, accelerator table (ui-layout keys), F6 pane cycling, `SetWindowClosesUnattended` bookkeeping, close rules (D22); kernel-object / window-class names scoped by `GetInstanceScopeSuffix()` so two portable copies never share a Git window (FR-125); title says *(Administrator)* when elevated (FR-126)
- [X] T044 [P] `src/plugins/gitclient/gctabs.cpp`: repository tab strip (29 DIP, Square style, close buttons, `+`, middle-click close, drag reorder not required) painted with the palette
- [X] T045 [P] `src/plugins/gitclient/gctoolbar.cpp`: large toolbar (56 DIP, icon + label, groups, hot / pressed / disabled states, labels hidden < 1000 DIP, right group overflow `»` < 920, context menu to hide / show buttons, Q021), tooltips; count badges on Commit (pending files), Pull (behind) and Push (ahead) from local data, hidden at zero (FR-035)
- [X] T046 [P] `src/plugins/gitclient/gcprogress.cpp/.h`: progress strip (operation, percent, *Cancel* per class), error panel (summary + Git's message + *Details* + *Copy*), banners (detached HEAD, operation in progress, LFS missing, read-only, shallow), status bar (branch ↑↓, commits loaded, Git / LFS versions, idle), command log window (Q088, *Copy*, *Save as*, *Clear*)
- [X] T047 Plug-in integration in `src/plugins/gitclient/gitclient.cpp`: menu extension items (Open Repository Ctrl+Shift+G default hot key, Recent ▸ dynamic, Clone… (enabled from I3), Initialize…, Configuration), `ExecuteMenuItem` reads the panel path / focused item on the main thread, main-thread request queue + `PostMenuExtCommand`, `Event(PLUGINEVENT_COLORSCHANGED)` broadcast, `AcceptChangeOnPathNotification`, `ClearHistory`, `Release` (D22), `LoadConfiguration` / `SaveConfiguration`, `Configuration` → options dialog, `Connect` identity icon

**Checkpoint**: the plug-in opens an empty themed window with tabs, toolbar, menus, status bar; saltests green.

---

## Phase 3: Increment I1 — window and history

### User Story 1 — Open the Git window for the project I am in (P1)

**Goal**: Ctrl+Shift+G opens the repository of the panel's folder. **Independent test**:
quickstart rows 1–3.

- [X] T050 [US1] Start-folder flow in `gitclient.cpp` / `gcframe.cpp`: panel path → `SalGitStartFolder` → discovery on a worker → existing tab by identity activates (FR-011) or a new tab opens; worktree tabs labelled; FR-008 focused-folder rule; inside a submodule / nested repository the innermost opens with a banner link *Open containing repository* (FR-010)
- [X] T051 [US1] Not-in-a-repository chooser dialog `src/plugins/gitclient/gcdialogs.cpp` (`IDD_GC_NOREPO`: Recent list, *Browse…* via `SplBrowseForFolderU8`, *Initialize here…*, *Clone…* from I3; Q015) and plug-in-FS message (FR-007)
- [X] T052 [US1] Git-missing / too-old / off-PATH explanation dialog with *Detect again* and the Git for Windows link text (no network), security-floor warning once per version (Q076); the "path too long" failure explained with *Enable long paths for this repository* (`git config core.longpaths true` after a confirmation naming `.git/config`, FR-026a, Q077)
- [X] T053 [US1] Trust dialog (`IDD_GC_TRUST`: findings list, *Open*, *Cancel*, stored hash) and ownership dialog (`IDD_GC_OWNERSHIP`: *Trust this folder* with the `~/.gitconfig` confirmation, *Open this time only*, *Cancel*) (D17)
- [X] T054 [US1] Open Repository… (Ctrl+Shift+O), Recent Repositories menu (File menu + plug-in menu), tabs restore at next open (FR-013), New / Close tab keys, window title `<repo> — Git Client`
- [X] T055 [US1] Initialize Repository… dialog (`git init` in a chosen folder, confirmation, opens the tab)
- [X] T056 [US1] Bare repository: opens History only with the File Status item disabled and a banner; unborn branch: empty history with a hint row

### User Story 2 — Browse the history with the commit graph (P1)

**Goal**: SourceTree-like History. **Independent test**: quickstart rows 4–6, 15.

- [X] T060 [US2] `src/plugins/gitclient/gcsidebar.cpp/.h`: WORKSPACE (File Status *n*, History), filter box, BRANCHES (tree by `/`, current bold + glyph, ↑n ↓m), TAGS, REMOTES (remote → branches), STASHES; counts; selection navigates (branch → its tip in History); collapsed state persisted
- [X] T061 [US2] `src/plugins/gitclient/gchistory.cpp/.h`: filter bar (All Branches / Current Branch, Show Remote Branches, Date Order / Ancestor Order, First Parent Only, Show Tags, Author filter, message filter, *Jump to*), owner-data ListView with columns Graph | Description | Date | Author | Commit (hide / show / reorder / widths persisted), uncommitted-changes pseudo row, loading row, cap row (*Load more* / *Load all*)
- [X] T062 [US2] Row painting: graph cell with GDI+ (lanes, nodes, HEAD ring, merge dots, boundary ends, fade at clipped width, dots only under author / message filter), badges (Q033/Q034 kinds, `+N` overflow with tooltip), selection rules (Q084/Q085), hover, dates (locale, commit date default, Q035), `.mailmap` names
- [X] T063 [US2] `src/plugins/gitclient/gcdetails.cpp/.h`: commit details pane (initials avatar Q086, SHA with *Copy*, Parents as links, Author, Committer when different, Date, refs, full message with selectable text) and changed-files list (status tiles, path, rename `old → new`, sort modes, path filter), no diff (Q041); two selected commits list the files changed between them, the uncommitted pseudo row compared with a selected commit lists commit ↔ working copy (FR-050)
- [X] T064 [US2] History navigation: Alt+Down / Alt+Up parent / child, Alt+Left / Alt+Right selection history, Ctrl+J *Jump to* (SHA prefix / ref name; loads more when needed), Ctrl+C copy SHA, context menu (I1 has only the read items: Copy SHA, Copy message, Show Diff of the commit's file; the write items come with I4, T135)
- [X] T065 [US2] Commit-graph hint banner when `objects/info/commit-graph` is missing on a large history (Q030) with *Optimize history loading* (`git commit-graph write --reachable --changed-paths`, confirmation)
- [X] T066 [US2] `src/plugins/gitclient/gcdiffwnd.cpp/.h`: the on-request diff window (ui-layout §Diff window) — read-only in I1: unified and side-by-side, hunk headers, gutters, tints, intra-line highlights, ⚙ menu (context, whitespace, tab width, *Show as…*), large-diff notice (S44), binary / LFS / mode / rename summaries, *Open in File Comparator* (`CompareFilesW` with files extracted by `git cat-file` to a temp folder), placement persisted; opened by *Show Diff* / Ctrl+D from the changed-files list (commit or two-commit context)

### User Story 9 — Move between the Git window and Tandem Commander (P2, I1 part)

- [X] T070 [US9] *Show in Panel* (toolbar, Repository menu, file context menus: focus the file in the active panel via the main-thread queue, `ChangePanelPathToDisk` + focus), *Open in Explorer*, *Terminal* (`OpenCommandShellW`), View F3 / Edit F4 (`ViewFileW` / `EditFileW`; for a commit's file a temp copy read-only), refresh of panels after operations (`PostChangeOnPathNotification`)

### User Story 10 — The window fits Tandem Commander in Light and Dark (P1, I1 part)

- [X] T075 [US10] Live theme switch (Dark ↔ Light ↔ High Contrast): palette rebuild, all windows and dialogs repaint, menus re-measure, icons re-rasterized; no light chrome in Dark (FR-129); DPI change between monitors re-lays out everything
- [X] T076 [US10] Options dialog `IDD_GC_OPTIONS` (tabs: General, History, Diff, Commit, Remotes (from I3), Advanced) per contract storage; `DIALOGEX` + `DS_SHELLFONT`; `ThemeApplyToDialog`

### I1 verification

- [X] T080 [P] Fixture builder `specs/449-git-client-plugin/probe/make_fixtures.ps1` (quickstart list; `big` generated with `git fast-import`)
- [X] T081 Probe I1 `specs/449-git-client-plugin/probe/probe_i1.ps1` on the hidden desktop (registry backup / restore): open from panel, SUBST tab identity, archive / FS refusal, history rows and timing, no `git diff` in the command log without *Show Diff* (SC-015), diff window open, theme switch pixel check, collapse widths 1280 / 1000 / 860 / 720 screenshots (Light / Dark, 100 % / 150 %), Ctrl+Shift+G / Ctrl+Shift+L keys (NOT DRIVEN if they need the real keyboard), interface 111 services; no `git.exe` started while panels browse folders and menus open (FR-014); results in `fix-log.md` *Probes*
- [X] T082 Encoding guard, `build.cmd`, saltests, `check_iconset.py`, `check_portable_regsites.py` green
- [X] T083 Visual review round 1 (dedicated agent, D27) on the I1 screenshots; fix MUST findings and SHOULD findings ≤ severity 5; record in `fix-log.md` *Review*
- [X] T084 Independent refute-first review of I1 (one agent; code + contracts, not my conclusions); fix confirmed findings; commit `[449] I1: …`

**Checkpoint**: I1 usable read-only; committed.

---

## Phase 4: Increment I2 — working copy and commit

### User Story 3 — Review my changes and commit exactly what I want (P1)

**Independent test**: quickstart row 7 (byte fidelity, SC-006).

- [X] T090 [US3] `src/plugins/gitclient/gcstatus.cpp/.h`: File Status view (Ctrl+1): *Staged files (n)* [Unstage All] [Unstage Selected] above *Unstaged files (n)* [Stage All] [Stage Selected], per-row + / − buttons, status tiles, sort / path filter, *Show only* (Pending default, Conflicts, Untracked, Ignored, Clean, Modified, All), sorting (status default, path, file name, reverses), flat list (default) or tree, path filter (FR-058; split view only, Q037), multi-select, keyboard (Space, Ctrl+Shift+Plus / Minus, Enter = Show Diff)
- [X] T091 [US3] `src/plugins/gitclient/gcops.cpp/.h`: write queue per repository (D14: one write at a time, preview ids re-checked, lock retries and Q057 rules), stage / unstage files (`add -A` / `restore --staged`, unborn: `rm --cached`), large-file warning on staging (Q070), refresh after each operation, journal entries
- [X] T092 [US3] Diff window staging: *Stage hunk* / *Unstage hunk* / *Discard hunk*, line selection and *Stage / Unstage / Discard lines (n)* via `SalGitBuildPartialPatch` + `git apply --cached [--reverse] --recount`; disabled with a reason for binary / LFS / conflicted / submodule / truncated / ignore-whitespace (FR-062); window refreshes after apply
- [X] T093 [US3] Commit box (`gcstatus.cpp`): avatar + identity line (local identity default, Q038; identity dialog `IDD_GC_IDENTITY` writing `user.name` / `user.email` after a confirmation naming the file), summary ruler strip (50 / 72) and counter, body, *Amend last commit* (loads the message, warns if pushed), *Commit options ▾* (sign-off, skip hooks `--no-verify`, commit date, Q040), *Push changes immediately* (enabled in I3, fast-forward only Q051), recent messages ▾ (20), draft autosave (Q016), Ctrl+Enter commit, Ctrl+Shift+Enter *Stage all and commit* (Q039), commit via `-F <temp UTF-8 file>`, hook output shown in the error panel; a signing failure explained with the program Git ran and its message (FR-068)
- [X] T094 [US3] Unborn branch first commit, empty-commit refusal unless *Allow empty* in options, merge commit message prefilled during a merge state
- [X] T095 [US3] File context menu of the File Status and diff contexts (FR-069): Show Diff, Stage / Unstage, Discard…, Remove…, *Ignore…* (dialog: this file / all `*.ext` / this folder, into `.gitignore` or `.git/info/exclude`, Ignore of a tracked file offers *Stop Tracking*), *Stop Tracking* (`rm --cached`), View, Edit, Show in Panel, Copy Path (Resolve ▸ from I4, Track in Git LFS from I3)

### User Story 4 — Throw changes away or undo a mistake without losing work (P1)

**Independent test**: quickstart rows 8–9.

- [X] T100 [US4] `src/plugins/gitclient/gcsafety.cpp/.h`: snapshots (D11: `hash-object -w --no-filters --stdin-paths`, `mktree -z` via `SalGitBuildMktree`, `commit-tree`, `update-ref refs/tandem/safety/…`), pruning (30 days / 50), restore from a snapshot into a temp file + replace (safe-replace rule)
- [X] T101 [US4] Recycle Bin for untracked files (D13, `IFileOperation`, refuse permanent deletion without a second confirmation, Q053)
- [X] T102 [US4] Discard (file / hunk / lines) with the confirmation dialog listing what is lost (`IDD_GC_CONFIRM`, Cancel default, FR-095), Ctrl+Shift+R; *Remove* (git rm, Ctrl+Del)
- [X] T103 [US4] Journal file (`journal.log`, data-model format, 500 entries) and *Undo last operation* (Ctrl+Z, Edit menu): ref moves by CAS, staging by `read-tree` when unchanged, discards from snapshots, with the reason when refused (D12)

### I2 verification

- [X] T105 Probe I2 `probe/probe_i2.ps1`: staging fidelity on fixtures (CRLF, CP1250, no final newline, Unicode names, names with `*[`) compared with `git add -p` reference results; discard + Undo restores bytes; untracked discard lands in the Recycle Bin (NOT DRIVEN if the shell refuses on the hidden desktop); commit / amend / sign-off; draft survives a window close
- [X] T106 saltests, build, guard green; independent review of I2; fix; commit `[449] I2: …`

---

## Phase 5: Increment I3 — remotes and LFS

### User Story 5 — Sync with the team: fetch, pull and push (P1)

**Independent test**: quickstart row 10 (local bare remote, no network).

- [X] T110 [US5] Fetch / Pull / Push dialogs (`IDD_GC_FETCH`, `IDD_GC_PULL`, `IDD_GC_PUSH`; *Run without dialog* option Q050), runs with progress strip and *Cancel* (network class), output in the error panel / command log, panel refresh
- [X] T111 [US5] Pull mode from Git configuration with the first-time question when unset (Q049), stash-before-pull answer stored per repository, fast-forward-only push after commit (Q051, enables T093's checkbox)
- [X] T112 [US5] Push: upstream setting (`-u`), tags, force push only with lease + `--force-if-includes` and *Allow force push* option (Q046), protected branch patterns refuse force push / deletion (Q047)
- [X] T113 [US5] Credentials: askpass rule (Q048), `GIT_TERMINAL_PROMPT=0`, authentication failure explained with the helper name, URL password rule in every dialog (Q087, `SalGitUrlHasPassword` warning, never stored)
- [X] T114 [US5] Ahead / behind in the toolbar badges, sidebar and status bar; *Refresh remote status* (Shift+Alt+R) = `fetch --all --prune` quietly; background fetch option (off by default, Q045; `GCM_INTERACTIVE=never`, never asks for credentials)

### User Story 6 — Work with Git LFS repositories (P1)

- [X] T120 [US6] LFS detection per repository (`.gitattributes` filters, `lfs` config), LFS missing → banner + read-only mode for writes that would break pointers (Q068), LFS markers in file lists (`check-attr filter`), large-file warning suggesting LFS tracking (Q070)
- [X] T121 [US6] Git LFS menu ▸ (Track pattern…, Untrack…, Fetch, Pull, Checkout, Prune, Install for this repository / for this user with confirmations, Q069); LFS pointer summary in the diff window (Q071)
- [X] T122 [US6] Clone dialog (`IDD_GC_CLONE`: URL with the password rule, target folder, *Recurse submodules*, LFS content; progress, cancel removes only the folder it created), enabled in the plug-in menu and the no-repository chooser (US11 scenario 1–2)

### I3 verification

- [X] T125 Probe I3 `probe/probe_i3.ps1` against `%TEMP%\tc449\remote.git`: fetch / pull (merge, rebase, ff-only) / push / force-with-lease refusal on a protected branch / clone + cancel / ahead-behind counts; LFS rows when Git LFS exists (else NOT DRIVEN); credential prompt rows NOT DRIVEN → release checklist
- [X] T126 Build, saltests, guard; independent review of I3; fix; commit `[449] I3: …`

---

## Phase 6: Increment I4 — branches and repair

### User Story 7 — Branch, merge, rebase, tag and stash (P2)

- [X] T130 [US7] Branch dialog (`IDD_GC_BRANCH`: new branch at HEAD / selected commit, checkout after create, track) and branch operations from the sidebar / history context menus: checkout (dirty-tree rules Q059/Q060), rename, delete (unmerged warning, protected patterns), track remote branch, checkout remote branch as a new local branch; Ctrl+Shift+B, Ctrl+Shift+U
- [X] T131 [US7] Merge dialog (`IDD_GC_MERGE`: no-ff, fast-forward only, message), Rebase current onto… (non-interactive, confirmation of rewritten commits, pushed-commit warning), Cherry-pick (several selected commits applied oldest first, FR-089), Revert (*Reverse commit*), with continue / abort / skip; merge and rebase on a dirty tree ask to stash, run and re-apply (remembered per repository, FR-077a, Q060)
- [X] T132 [US7] Reset current branch to this commit (`IDD_GC_RESET`: Soft / Mixed / Keep / Hard, Hard snapshot first, Q058), detached-HEAD leave warning with the count and *Create branch*
- [X] T133 [US7] Tags (`IDD_GC_TAG`: lightweight / annotated, at commit, push tag; delete local / remote with confirmation), Ctrl+Shift+T
- [X] T134 [US7] Stashes (`IDD_GC_STASH`: message, keep index, include untracked; apply, pop, drop with Undo via `stash store`, show changed files and *Show Diff*; Q063), Ctrl+Shift+S
- [X] T135 [US7] History commit context menu write items (Checkout…, Branch…, Tag…, Merge…, Rebase…, Cherry Pick, Reset…, Reverse commit…) and the toolbar's Branch / Merge / Stash / Tag buttons enabled

### User Story 8 — Resolve a conflict (P2)

- [X] T140 [US8] Operation-in-progress banner (merge / rebase / cherry-pick / revert, started inside or outside) with *Continue* / *Abort* / *Skip*; conflicted files group in File Status with conflict kinds
- [X] T141 [US8] Resolve ▸ *Use Mine* / *Use Theirs* (`checkout --ours/--theirs` + add; snapshot first), *Open in merge tool* (`git mergetool --tool=<configured>` only when configured, Q066), *Open in File Comparator* (base / ours / theirs extracted), *Mark resolved* / *Mark unresolved*; refuse continue while conflicts remain

### User Story 11 — Set up and configure repositories (P3, I4 part)

- [X] T145 [US11] Repository settings dialog (`IDD_GC_REPOSETTINGS`, Ctrl+Shift+,: remotes add / edit / remove with the URL password rule, local identity, `core.longpaths` offer Q077, *Edit .gitignore* via `EditFileW`, *Open .git/config* read-only View), Q079; every write confirmed naming the file

### I4 verification

- [X] T148 Probe I4 `probe/probe_i4.ps1`: branch create / checkout / rename / delete, merge with conflict → Mine / Theirs → continue, rebase, cherry-pick, revert, reset modes + Undo, tags, stashes, repository settings remote edit
- [X] T149 Build, saltests, guard; independent review of I4; fix; commit `[449] I4: …`

---

**Implementation notes (2026-12-04).** T050-T149 are done in the files `fix-log.md` *Source
layout* lists (the views live in `gcviews.cpp`, the status / commit box in `gcviews.cpp` +
`gccommands.cpp`, snapshots and the journal in `gcops.cpp`, dialogs in `gcdialogs.cpp` /
`gcform.cpp`), not in the per-view files the tasks named. Deviations: T094 offers no *Allow
empty* option (the spec has none: an empty commit is refused, Q039); T113's own askpass dialog
is Phase 2 (Q048: Git's credential helper answers, `GIT_TERMINAL_PROMPT=0`, review I2-I4 #15).
Verification: probes I1-I4 and the two refute-first reviews (fix-log *Probes*, *Review*).

## Phase 7: Closing change (polish, documentation, enablement)

- [X] T180 [P] Help pages `help/src/hh/salamand/plugins_gitclient.htm` and `configuration_gitclient.htm` (+ the help index / TOC entries the help build needs), Help menu links (Q092)
- [X] T181 [P] `PRIVACY.md`: the Git Client section (runs the user's Git, network only through Git on the user's actions or the opt-in background fetch, what is stored per `contracts/gitclient-storage.md`, links git-scm.com / git-lfs.com opened on request)
- [X] T182 [P] `CHANGELOG.md` unreleased entries (Git Client; Ctrl+Shift+L for browser-like Go to Shortcut; interface 111)
- [X] T183 [P] Catalogue and counts: `architecture/06` (111), `architecture/09` plug-in catalogue row, `architecture/02` solution count, `CLAUDE.md` counts (plug-ins 32, 21 on; 81 projects; interface 111 line), `src/plugins/README` if it lists plug-ins
- [X] T184 Translations: two-stage `.slt` refresh for `gitclient` (new module) and `salamand` (core texts changed), glossary pins in `translations/ui-overrides.json` (command names English, ui-layout glossary), register-pinning for de / fr / nl / es; `build.cmd full` green
- [X] T185 Final visual review round 2 (the dedicated agent) on screenshots of all views, dialogs and the diff window in Light / Dark / High Contrast at 100 % / 150 %; fix findings
- [X] T186 Final whole-feature independent review (refute-first) across I1–I4 + core changes; fix confirmed findings (≤ 5 in the feature, ≥ 6 to the Inbox with `review:449`)
- [X] T187 Backlog: Phase 2 and Later items as backlog items in area `git-client` with source `leftover:449` and the clarify answers as their `## Decisions`; person checks (glossary confirmation Q090, credential prompts, real network remotes, real keyboard keys) as lines of the *Manual checks owed before the next release* item
- [X] T188 `specs/FEATURE-HISTORY.md` entry for 449 (index by area), `specs/449-git-client-plugin/closing-report.md`, final `fix-log.md`
- [X] T190 Enablement: `plugins.cfg` `gitclient=on` committed together with T181 (PRIVACY same change, 083) — `build.cmd full` and `build.cmd full release` green, saltests green; commit `[449] closing: Git Client enabled …`
- [ ] T191 Run end: `bin/backlog-loop.sh returning` per the implement skill step 9, fast-forward `main` locally to the branch (no push), release the run lock, delete the session cron job `371187b8`

---

## Dependencies & Execution Order

- Phase 1 → Phase 2 → I1 (US1, US2, US9, US10) → I2 (US3, US4) → I3 (US5, US6, US11 clone) →
  I4 (US7, US8, US11 settings) → Closing.
- Inside Phase 2: T010 → T011 → T012 → T013 / T014; T015 → T016; T020–T023 parallel → T024;
  T030 → T031 → T032 → T033; T034 independent; T040 → T042 / T043 → T044 / T045 / T046 → T047.
- US2's T066 (diff window) depends on T022; I2's T092 extends T066.
- T190 depends on T180–T189.

## Parallel opportunities

- T020, T021, T022, T023 (four independent headers).
- T017, T041 (icons) alongside engine work.
- T044, T045, T046 (separate controls) after T043.
- T180–T183 (documents) in the closing phase.
- Agents are used sparingly (usage limit): one reviewer per increment, one visual reviewer;
  code is written in this session.

## Implementation Strategy

MVP = Phase 1 + 2 + I1 (open a repository and browse its history read-only). Each increment
is committed only when its probe and review pass; the plug-in is enabled for users only by the
closing change.

# Fix log - 449 Git Client plug-in

## Resume state (read this first after any interruption)

Autonomous implementation ordered by the maintainer on 2026-12-03 (session message): run the
whole Spec Kit flow (plan, tasks, analyze, implement) by the rules of
`.claude/skills/tandem-backlog-implement/` **except that the item is never blocked** - the Git
Client must be implemented. The maintainer is AFK: no questions; decide by stop-rules §1 steps
2-4. Avoid many parallel agents (usage limit). One dedicated agent validates the visual side of
the window. Nothing is pushed. A session cron job wakes the session to resume after a usage
limit.

- Cron job of this session: `371187b8` (17,47 * * * *), delete it at the end.
- Run lock: acquired by this session (`bin/backlog.sh lock status` → item `-`, host PC-Doma).
- Branch: `449-git-client-plugin`.
- Current phase: **implement** (next: the first unchecked task of tasks.md).
- Committed `[449] foundation` (Phases 1-2; the plug-in sources also carry most of the I1-I4
  commands, written in one pass - see *Source layout*). Next: smoke probe of the window on the
  hidden desktop, then the I1 verification rows (T080-T084).

## Phases

| Phase | State |
|---|---|
| specify | done |
| clarify | done (94 answers) |
| plan | done (plan.md, research.md D1-D30, data-model.md, contracts/ x5, quickstart.md) |
| tasks | done (98 tasks) |
| analyze | done (0 critical, 2 high, 7 medium, 2 low - all fixed in tasks.md) |
| implement I1 | - |
| implement I2 | - |
| implement I3 | - |
| implement I4 | - |
| translations, help, PRIVACY, changelog | - |
| visual review | - |
| independent reviews | - |
| close (FEATURE-HISTORY, closing report, ff main) | - |

## Measurements

T001 (2026-12-03, this machine):

- Git `2.51.1.windows.1` (`C:\Program Files\Git\cmd\git.exe` first on PATH, also
  `mingw64\bin`), Git LFS `3.7.1`.
- This repository: `git log --oneline` 3,018 commits in 0.14 s; `git status --porcelain=v2 -z`
  0.10 s (1,461 bytes).
- Keys: before the change Ctrl+Shift+G was the browser-like *Go to Shortcut* (312, `saltabs.cpp`
  key table, reserved in `IsSalHotKey` and kept at load by `IsSalHotKeyKeptAtLoad`);
  Ctrl+Shift+L was unused by the core; `grep -rn "SALHOTKEY('L'\|SALHOTKEY('G'" src/plugins`
  finds no plug-in using either.
- `plugins.cfg`: 22 on / 11 off before the change (CLAUDE.md says 20/11 - stale count, fixed by
  the closing change); `salamand.sln` 82 `Project(` lines (79 projects + solution folders).

## Decisions taken autonomously

- D6 ahead/behind: `rev-list --left-right --count` per changed branch, cached by the two ids.
- D11 safe replace: the plug-in implements temp file + replace like `salsafereplace.h` if the header is not usable from a plug-in.
- D12 journal: index trees recorded only for staging operations.
- D14 lock removal offered only when no `git.exe` runs at all and the lock is older than 60 s.
- D18 a Fluent glyph not available offline is drawn in the Fluent 2 stroke style and recorded here.
- D26 no probe-only seam in the product; probes drive menu command ids and read UI Automation / control texts.
- D28 `gitclient` `.slt` files are created by the closing change that turns the plug-in on (the module is outside `build.cmd full` before that; Q091's purpose - a green full build at every commit - holds).
- D29 `plugins.cfg` is committed `gitclient=off` until the closing change; the working tree carries `on` unstaged.
- (implement) D6 refined: ahead/behind come from `for-each-ref %(upstream:track,nobracket)` in the
  same single process that lists the refs; `rev-list --left-right --count` stays for HEAD vs. a
  chosen commit only.
- (implement) Discovery is two `rev-parse` calls: the first without `--show-toplevel` (that option
  fails in a bare repository and inside the git dir), the second (`--show-toplevel
  --show-superproject-working-tree`) only inside a work tree. Started inside a `.git` folder, the
  plug-in opens the work tree that owns it (the parent of `.git`, or a linked worktree's
  `gitdir` file).
- (implement) An untracked file's diff is `git diff --no-index -- /dev/null <file>`; partial
  (line) staging is not offered for untracked files (whole-file stage only).
- (implement) No debug base addresses for `gitclient` / `lang_gitclient`: codeview and mdview
  (the newest plug-ins) have none either, the address table is legacy.
- (implement) Interface 111: `SAL_ICONSET_*` take the core's values (Fluent 0, Classic 1), the
  contract was amended; `ViewFileW` etc. also refuse a missing file / folder at the call (and
  check again when the request runs). File Comparator is reached by loading its plug-in and
  starting its `fcremote.exe` with the two names (the route of the user's compare commands).
- (implement) Dialogs are built at run time by one form engine (`CGcForm`: an in-memory
  `DLGTEMPLATEEX` with `DS_SHELLFONT`, labelled fields, sections, radio groups, tab pages,
  `ThemeApplyToDialog`, per-monitor DPI) instead of one `DIALOGEX` resource per dialog. Reason:
  ~25 dialogs in one consistent layout (label above field, 8 DIP grid, buttons right) without
  hand-placed coordinates, and no dialog resources for the translators to lay out (the texts are
  string-table entries and reach the `.slt` the usual way). `lang.rc2` therefore has no
  `dialogs.rc2`.
- (implement) Clone runs before its tab exists: the window keeps one clone cancel token
  (`CGcFrame::CloneCancel`), the progress strip shows *Cancel* for it, closing the window
  cancels it too. A cancelled clone removes the target folder only when the clone created it
  (it did not exist before; an existing empty folder stays).
- (implement) The detached-HEAD leave question with the count of commits that would be left
  (`IDS_Q_DETACHEDLEAVE`) is not asked: checking out from a detached HEAD only warns through
  Git's own message; Undo (one level) restores the previous HEAD. Leftover for the backlog.
- (implement) Watcher debounce is 250 ms (spec D8: 300 ms) plus a 500 ms grace after the
  plug-in's own operations; the 10 s poll fallback for shares without notifications is not
  implemented (F5 refreshes; a watcher that fails to start leaves the tab manual). Leftover.
- (implement) The undo journal keeps one level: Undo of an Undo is refused; `branch-rename`
  is not undoable (renaming back is one dialog).
- (implement) Snapshots of discarded files use the identity
  `Tandem Commander <git-client@tandemcommander.invalid>` so a snapshot commit never carries the
  user's identity and never fails on a repository without `user.name`.
- (implement) A file appended to (`.gitignore`, `info/exclude`) is rewritten through a temporary
  file + `MoveFileExW(REPLACE_EXISTING | WRITE_THROUGH)` (plug-ins cannot link the core's
  `salsafereplace.h`); a file that exists but cannot be read, or is over 16 MiB, is refused - it
  is never replaced by the new line alone.
- (implement) saltests needs `/bigobj` now (saltests.cpp exceeded the section limit with the 449
  tests) - added to `saltests.vcxproj`.

## Source layout (implement)

The plug-in was written in fewer, larger files than tasks.md names; the mapping:

| tasks.md | file(s) |
|---|---|
| T030 process | `gcprocess.cpp/.h` |
| T031-T033 detection, discovery, trust, model readers | `gcgit.cpp/.h` (readers) + `gcframe.cpp` (`CGcTabRepo`, refresh, history streaming) |
| T034 settings | `gcconfig.cpp/.h` |
| T035 watcher | `gcwatch.cpp/.h` |
| T040 palette, fonts, icons | `gcui.cpp/.h`, `gcicons.h` |
| T042 menus | `gcdarkmenu.cpp/.h` (owner-drawn menu bar and popups) |
| T043-T046 frame, tabs, toolbar, progress, banners, status bar | `gcframe.cpp/.h`, `gcchrome.cpp`, `gcwidgets.cpp/.h` |
| T060-T063 sidebar, history, details, changed files, File Status | `gcviews.cpp` |
| T066, T092 diff window | `gcdiffwnd.cpp/.h` |
| T091, T100, T103 write queue, snapshots, journal, Undo, command log | `gcops.cpp/.h` |
| dialogs (T051-T055, T076, T110, T122, T130-T134, T145) | `gcdialogs.cpp/.h` on `gcform.cpp/.h` |
| command handlers of every menu / toolbar / context item | `gccommands.cpp`, ids in `gccmds.h` |

## Findings fixed on the way

## Translations

### salamand (core), 2026-12-03 (stop-rules §2.13)

- Step 0: one new entry, `IDS_PLUGREQ111_NOFILECOMP` (14172, interface 111 `CompareFilesW`
  when File Comparator is not installed); no changed English.
- `build_langs.cmd --export-templates --module salamand`; dry run: 1 unique gap, ~70 chars per
  language (8 languages); real merge `--formality prefer_more --budget 3200`: 560 DeepL
  characters, 0 validation failures.
- Read back in all 8 languages: formal / neutral register everywhere. Pins
  (`ui-overrides.json`, `salamand` / `_feature_449`): slovak and dutch keep the module's
  established "plugin" (DeepL wrote "doplnok" / "de plug-in"); hungarian "bővítmény" matches the
  module's newer texts (10203, 10214, 10219) and stays.
- Merge again with the pins; `translate.slt --verify` round-trip byte-exact (298 files); no
  layout drift in the diff (16 lines: one row per `.slt` / `.origin`).
- `build.cmd full` (Debug): BUILD SUCCEEDED, 190 language modules; `gitclient` "skipped (no .slt
  yet)" by D28 (its `.slt` come with the closing change).

## Probes

## Review

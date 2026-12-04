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
  commands, written in one pass - see *Source layout*) and the salamand `.slt` refresh.
- I1 verification: `probe/probe_i1.ps1` green in Light and Dark (see *Probes*); visual review
  round 1 (T083) done and fixed (see *Review*); I2 probe `probe/probe_i2.ps1` green too.
- The refute-first review of I1 (T084) is done and its findings fixed (see *Review*); probe I3
  (`probe/probe_i3.ps1`, remotes) and I4 (`probe/probe_i4.ps1`) written and green; the
  refute-first review of I2-I4 done and its findings fixed (see *Review*).
- 2026-12-04: visual review round 2 (T185) done and all 19 findings fixed; the gitclient
  translations made (`.slt` of 8 languages, overrides in `ui-overrides.json`); probes I1-I4 rerun
  green after it. Next: the commit of I1-I4 (`plugins.cfg` with `gitclient=off` in it, `=on`
  restored after), then the closing change (T186 final review, T188 FEATURE-HISTORY and closing
  report, T190 closing commit with `gitclient=on`, T191 ff `main`, lock, cron).
- 2026-12-04: T186 done (final review R1-R9 and the review of its fixes F1-F8, all fixed; probes
  rerun), T188 done (FEATURE-HISTORY entry, `closing-report.md`); I1-I4 committed (`d90dc5b2`);
  `build.cmd full release` green; the closing commit turns the plug-in on. Last: T191 (ff `main`,
  lock release, cron deleted).

## Phases

| Phase | State |
|---|---|
| specify | done |
| clarify | done (94 answers) |
| plan | done (plan.md, research.md D1-D30, data-model.md, contracts/ x5, quickstart.md) |
| tasks | done (98 tasks) |
| analyze | done (0 critical, 2 high, 7 medium, 2 low - all fixed in tasks.md) |
| implement I1 | done (probe I1 green) |
| implement I2 | done (probe I2 green) |
| implement I3 | done (probe I3 green) |
| implement I4 | done (probe I4 green) |
| translations, help, PRIVACY, changelog | done (gitclient `.slt` 2026-12-04) |
| visual review | rounds 1 and 2 done |
| independent reviews | I1, I2-I4, the final one (T186) and the review of its fixes done |
| close (FEATURE-HISTORY, closing report, ff main) | done 2026-12-04 |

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
- (implement) ~~The detached-HEAD leave question is not asked~~ - superseded: the review of
  I2-I4 made it a finding and it is asked now (see *Findings*, T132).
- (implement) Watcher debounce is 250 ms (spec D8: 300 ms) plus a 500 ms grace after the
  plug-in's own operations. The 10 s check for shares without change notifications (Q094) was
  missing until the closing change: a watcher whose first read fails with
  `ERROR_INVALID_FUNCTION` / `ERROR_NOT_SUPPORTED` / `ERROR_INVALID_PARAMETER` now posts a
  change every 10 s while the window is in front (`CGcWatcher::Poll`). Not driven by a probe
  (the hidden desktop has no such share) - a line of the manual checks.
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

Found by the I1 probe on the build (2026-12-03), all severity <= 5, fixed in the feature:

- **Debug /RTCc stops in painting** (sev 5): `GetGValue` / `GetBValue` cast a COLORREF to WORD,
  and two FILETIME splits cast a 64-bit value to DWORD; the debug build's smaller-type check
  (`plugin_debug.props`, on for every plug-in) showed a run-time-check box from WM_PAINT and the
  window hung behind it. `GcRv/GcGv/GcBv` (masked) replace the macros; the splits are masked.
  The probe found both in turn (stack of the hung process with cdb).
- **History filter edits away from their frames** (sev 4): the filter bar's band is moved with
  `DeferWindowPos`, and the edits were placed over `ItemRect` of the band's *old* layout (the
  frames drawn at the new place, the edits elsewhere, overlapping at 720 DIP).
  `CGcBand::Relayout(width, height)` lays the band out for the size it is about to get.
- **Literal '&' on the commit bar** (sev 3): the band items are not dialog controls; resource
  labels with a mnemonic (`&Commit`, `Commit &options`, ...) are shown through `GcNoMnemonic`
  (only resource texts - a branch or file name may contain '&'). The keys of the bar are the
  window's own (Ctrl+Enter commits).
- **Options dialog in Dark: white tab page** (sev 5): the common tab control paints its page and
  tabs light and the core's dialog theming does not reach it (the core has no tab control in a
  dark dialog). The form's tabs are painted flat (Fluent "pivot": names on the dialog
  background, the selected one with an accent bar, a line under the row) in both themes.
- **A merge commit showed "0 files"** (sev 5): `diff-tree` lists nothing for a merge without a
  merge-diff mode. The changed files and the diff of a commit are against its first parent
  (`--diff-merges=first-parent`, Git >= 2.31; the floor is 2.41) - SourceTree's behaviour.
- **Memory leaks at the exit** (sev 4, debug heap box "Detected memory leaks!" kept the program
  from exiting): lazily allocated globals never freed (string cache, watcher map), the
  per-thread diff window list, callbacks posted to windows destroyed before the message was
  read (left in the thread queue after WM_QUIT), and the dark paint data of the *Recent* menu's
  items when the menu was refilled (and applied twice). Fixed: unload-time frees, the diff
  objects wait in a per-thread list freed by a message or at the thread's end, the frame
  thread frees a `WM_GC_ASYNC` / `WM_GC_OPENPATH` of a dead window (without running it), the
  Recent menu releases its dark data before deleting items, and applying the dark menu twice
  allocates nothing new. The probe captures the program's debug output (DBWIN) at the exit and
  checks for the box.

Found by the I2 probe and the I1 rerun (2026-12-03), fixed in the feature:

- **Undo of a discard changed line endings** (sev 5): the snapshot was restored with
  `git restore --source`, which applies `core.autocrlf` / filters - a file committed with LF
  came back CRLF on this machine (`core.autocrlf=true`). The snapshot is stored with
  `hash-object --no-filters`; it is now restored raw: `ls-tree -r -z` of the snapshot,
  `cat-file -s` + `cat-file blob` (size checked, mismatch refused), written through a temp file
  next to the target + `SalReplaceWithTempW` (`GcWriteFileExact`, long paths `\\?\`). A temp
  file the replace could not swap in is kept and named in the error.
- **Discard / Undo asked with Yes / No** (sev 3): a destructive action names its button
  (*Discard*, *Undo*) with Cancel as the default (`GcAskAction`, Fluent / FR-095 wording).
- **A crash in a worker after a tab closed** (found by the I1 rerun's ARCHIVE row: a bug report
  `access violation ... CGcCommandLog::Add` in "Git Client Worker"; the feature's own code under
  construction, fixed here): a job's `CGcRepoCtx` held raw pointers to its tab's command log and
  cancel flag; closing the tab (the program's exit) freed them while a Refresh still ran Git.
  The tab's log is a `shared_ptr`, and every context keeps the log and the cancel flag alive
  (`KeepLog` / `KeepCancel`) until the job ends; other worker lambdas use `this` only inside
  callbacks posted to the window (dropped with it).
- **The probe passed a run with a bug report** (the probe's own flaw): the exit code was 0
  because the crash was in a worker thread at the exit. Both probes now record the bug reports
  present at the start and fail a `BUGREPORTS` row on any new one.

Found by probe I3 (remotes, 2026-12-03), fixed in the feature (the product's own code under
construction; each is a spec requirement the code did not meet yet):

- **Force push could never be offered** (FR-079): *Allow force push* defaulted to off; the
  spec's default is on (with lease). `GcForcePush` checks the option and the protected list.
- **Protected branches refused too much** (Q047): pull with rebase, Rebase, Rename, Delete
  (local) and Reset refused a protected branch; the protected list blocks only force push and
  deleting the remote branch. Rewriting commits that are already pushed (Rebase, Reset) now
  warns with the list of those commits (`GcPushedRewriteOk`, `IDS_Q_PUSHEDREWRITE`, up to 10
  listed) - for every branch, not only protected ones.
- **Pull mode** (Q049, FR-077): the repository's effective `pull.rebase` / `pull.ff` decide
  (`SalGitPullModeFromConfig`, saltests); with nothing configured a fast-forward runs without a
  question and diverged branches ask Merge / Rebase / Cancel (`SalGitPullDiverged`), the answer
  remembered per repository; the Pull dialog's choice applies to that pull only.
  Repository Settings shows what the Git configuration chooses.
- **Force push with lease** (FR-079): `--force-with-lease=refs/heads/<b>:<seen oid>`
  (`SalGitLeaseArg`) + `--force-if-includes`, after a confirmation naming the commits the remote
  branch loses (`git log seen ^local`, up to 20). A remote changed after the window read it is
  refused by Git (probe row FORCE-STALE).
- **A rejected push** (FR-078): recognised (`SalGitPushRejectedBehind`) and explained with
  *Pull*, *Force Push* (only when allowed and not protected) and *Cancel*.
- The probe itself: native Git's stderr under `$ErrorActionPreference = 'Stop'` threw - the
  helpers use `Continue`; Git for Windows' system configuration (`pull.rebase=false`) answered
  the pull question for the probe - the probe runs Git with `GIT_CONFIG_NOSYSTEM=1` and its own
  global file.

Found while finishing I3 / I4 (2026-12-03), all fixed in the feature:

- **The trust question's *Trust and Open* acted as Cancel** (sev 5): the button had the id 2
  (= IDCANCEL). Ids IDOK / 100 / IDCANCEL; the untrusted band offers *Trust...* (the same
  findings, `CM_B_TRUST`), which stores the trust hash and refreshes the tab without
  neutralisation.
- **Merge named the branch `refs/heads/x`** (sev 3): the merge commit said "Merge branch
  'refs/heads/x'". The short name is used when it is not ambiguous (no tag or remote branch of
  the same short name).
- **Leaving a detached HEAD lost commits from sight without a word** (sev 5, T132): a checkout
  from a detached HEAD with commits on no branch / tag / remote asks first, naming the count,
  with *Create Branch...*.
- **Recent commit messages were missing** (sev 4, Q040, storage contract `messages.txt`): the
  last 20 messages of a repository (after each successful commit, only with *Save history* on;
  *Clear History* deletes them) under *Commit options ▾ > Recent Messages*.
- **Counts in messages** (sev 2): "1 files" - the plural forms of the core (`{!}...{s|0||1|s}`,
  `ExpandPluralString`) in `GcFormatStr`, the count being the first argument.
- **Background fetch** (Q045, opt-in, off by default): *Options > Remotes*, every N minutes
  (1-1440) for each open, trusted repository with remotes, never while an operation runs, never
  asking for credentials (`GIT_TERMINAL_PROMPT=0`, no askpass), refs only.
- **F2 in the sidebar** renames the selected local branch.
- **`.gitattributes` read without FILE_SHARE_DELETE** could make `git lfs track` fail its rename
  while a refresh read it; shared for delete now.
- **Undo after a partial Discard refused itself** (sev 5, probe I2 rerun after review fix #2): the
  "unchanged since" check compared the work tree with the index through `status` - a file whose
  hunk was discarded still differs from the index, so Undo always said "changed since". The
  journal now records the snapshot files as the operation left them (`FilesAfter`, a tree of
  `hash-object --no-filters` ids, `mktree --missing`, nothing else written; `snapshot=<ref>:<tree>`,
  older lines still parse, saltests) and Undo compares the files with it byte for byte.
- **A leak at exit** (sev 3, probe I2 LEAKS): a worker's completion posted just before the window
  closed stayed in the queue (`std::function` never freed). `GcDropQueuedAsync` frees the queued
  `WM_GC_ASYNC` messages at `WM_DESTROY` of the Git and diff windows.
- **The exit leak again** (sev 3, probe I2 rerun): draining the window's own queue at
  `WM_DESTROY` was not enough - a completion posted after the drain (a worker finishing during
  the close) still leaked. Every `WM_GC_ASYNC` completion is now registered in one set
  (`GcPostAsync`); a handler takes it out (`GcTakeAsync`, a message whose completion is no
  longer registered is ignored), and whatever is still registered when the plug-in is released is
  freed there (`GcFreePendingAsync`, after `GcWorkersStop`). I1 x2, I2, I4: no leak box, no
  debug output.
- **A text the program put into the commit box left the counter and Commit stale** (sev 4,
  visual round 2 screenshot): a multi-line edit sends no `EN_CHANGE` for `WM_SETTEXT`, so after a
  tab switch (the draft restored), a recent message or a Clear the counter said `0 / 50` and
  *Commit* stayed disabled. `SetCommitText` sets the text and runs the change handling.
- **"1 lines"** (sev 2): the diff window's context menu; `IDS_DF_LINES` is a plural text now.
- Probe I4 answered one question of Reset where Reset now asks two (FR-090: the commits leaving
  the branch) - fixed in the probe.
- The I3 probe's own errors (the sharing violation of its command-log read; the PULL-REMEMBERED
  check expected one rebased commit where two are rebased; the `.gitattributes` read's share
  flags parenthesised wrongly in PowerShell) - fixed in the probe, the plug-in was right.

## Translations

### gitclient, 2026-12-04 (D28, stop-rules §2.13)

- Template exported (`build_langs.cmd --export-templates --module gitclient`, 607 entries); the
  first merge (`--formality prefer_more`) translated the new texts but kept the old translation
  of every text whose English changed in the reviews (the merge keys by id) - so the module was
  translated again with `--redo-machine` (all its entries are machine text, none reviewed yet):
  152,976 DeepL characters, 150,346 left.
- DeepL broke every plural text (`{s|0||1|s}` copied or half-translated, the count's group lost)
  and put accelerators on `%s` (`Zrušit %&s`, `Ascunde „%&s”`); it left `Force push...` and a few
  menu texts in English and wrapped some texts in stray quotes. All of them are written by hand
  in `translations/ui-overrides.json` (`gitclient`, 34-40 per language, provenance `human`):
  - plural texts with indexed groups (the plug-in passes one parameter, the count):
    cs `{1:ů|0||1|y|4|ů}`, sk `{1:ov|0||1|y|4|ov}`, de / nl / es `{1:en|0||1|en}` style, fr
    `{1:|1|s}` (0 and 1 singular), ro `{1:pl|0|sg|1|pl|19|de pl}`, hu no plural (`{}` takes the
    count); agreement of verbs and pronouns in the same groups;
  - the context menus' `%s` texts with the accelerator on a word;
  - `IDS_Q_FORCEPUSH`, `IDS_Q_REVERT`, `IDS_Q_UNDO`, `IDS_Q_MERGE`, hu `IDS_PLUGINNAME` /
    `IDS_E_GITOFFPATH` / `IDS_BTN_DETECT`, nl `IDS_M_IGNORE`, the checkout menu items.
- **Git command names stay English** (clarify Q089, D28, the glossary of
  `contracts/ui-layout.md`): DeepL ignored the module context that says so - Czech alone had
  *Commit* as "Potvrdit", "Odeslat" and "Zaznamenat" in three places, French *Fetch* and *Pull*
  both "Récupérer". Pinned: every lone command label (toolbar, buttons, menu items that are only
  the command - 53 texts, the English text in every language) and the hand-written texts above
  name the command in English (*&Checkout %s*, *&Push %s...*, *Force push*). A first attempt
  that followed DeepL's own terms instead (de "Zweig", nl "tak", es "confirmación") was reverted:
  it contradicted the glossary.
- **The window's most visible labels by the glossary**: the File Status headings (DeepL: cs
  "Soubory mimo pracovní strom" for *Unstaged files*), the four stage / unstage buttons, the
  sidebar sections (hu "TÁROLÓK" for STASHES, cs "REZPOZITÁŘE"), *Discard* (cs "Zrušit" = Cancel,
  fr "Supprimer" = Delete), *Commit Options*, *Amend*, *Signed-off-by* (de / nl / ro / es were
  imperatives addressed to the user), the status bar's detached / unborn / count texts.
  The rest of the machine text keeps DeepL's descriptive terms (de "Zweig" in sentences, nl
  "tak", es "confirmación" in some) - for the translator's review with the glossary
  confirmation (Q090), a line of the manual checks item.
- Overrides in the end: 103-106 per language (provenance `human`), 0 English fallback.
- Checks: placeholders, `\n` / `\t`, accelerators, ellipsis and quote pairing against the
  template - 0 findings left (one: ro `IDS_DF_LINES` has `&` in each plural form - one is used);
  no English fallback; the duplicate accelerators the merge reports (8, one table per language)
  are the template's own (*Checkout* / *Delete* of a local and a remote branch, separate menus);
  one real clash fixed (es *R&ebase* and *&Eliminar* in the branch menu → *E&liminar*).
  `ExpandPluralString` read for the forms used: an indexed group does not use up the parameter,
  `{}` does and writes nothing.
- `translate.slt --verify`: round-trip byte-exact (306 files); `build.cmd full` (Debug): BUILD
  SUCCEEDED, 198 language modules (+8 gitclient).
- Left for a translator (provenance `machine`, as every module's first machine translation): the
  wording of the other ~565 texts per language; the Czech and Slovak ones read in part - a few
  mistranslations of Git terms were replaced by the hand-written texts above.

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

### I1 - `probe/probe_i1.ps1` (2026-12-03, Debug x64, 100 % DPI, hidden desktop)

Fixture `%TEMP%\tc449\small` built by the probe (9 commits, merged `feature/graph`, tags
`v1.0` / `v1.1`, a Unicode file name, staged / unstaged / untracked files, an ignored
`docs.zip`); a SUBST drive of the fixture root for the right panel. Registry key exported first
and restored (hash identical). Result `probe/result_i1.txt`: 0 FAIL in Light and Dark.

| Row | Result |
|---|---|
| NOGIT-PROC | no git.exe while the panel shows a repository (FR-014) |
| OPEN | Ctrl+Shift+G on the panel opens the window titled `small - Git Client` in ~220 ms |
| HISTORY-TIME | 9 rows in 700-820 ms after the key (Debug build; limit 1 s) |
| NODIFF | selecting a commit and a changed file ran no `git diff`/`show` with a patch (SC-015; command log read through its list box) |
| DIFF-COMMIT / DIFF | Show Diff opens the diff window for a commit file and for an unstaged file (hunk buttons) |
| DIALOG-* | Options, New Branch, New Tag, Stash, Repository Settings, Clone, Initialize, About open and close with Cancel |
| CMDLOG | the command log opens |
| SUBST | the same repository through `Q:\small` (SUBST) from the other panel: one tab, one window |
| ARCHIVE | panel inside `docs.zip\inner`: the window opens the repository holding the archive |
| CLOSE / LEAKS / EXIT | the window closes, the program exits with 0, no leak box, no debug output |

Screenshots for the visual review: `probe/shots/` (History at 1280 / 1000 / 860 / 720, a merge
commit selected, File Status, both diff windows, the dialogs, the command log; Light and Dark).
NOT DRIVEN: 150 % DPI (the hidden desktop has one DPI) - a person check.
The probe reads the window's state through window properties `TcGit.*` (tab count, history rows,
File Status counts, busy operation) - a test seam set with the status bar, nothing leaves the
process.

### I2 - `probe/probe_i2.ps1` (2026-12-03, Debug x64, hidden desktop)

Fixture `%TEMP%\tc449\stage` (CRLF, CP1250, no final newline, a Unicode name, `[x] name.txt`,
an untracked `trash me.txt`) and its copy `stage_ref` for the reference results. Result
`probe/result_i2.txt`: 0 FAIL, no bug report, registry restored identical.

| Row | Result |
|---|---|
| HUNK-* | *Stage hunk* in the diff window gives the index blob of `git add -p` (`y`, `q`) byte for byte, per fixture file |
| LINE-PLUS / LINE-MINUS | staging one added / one removed line gives the reference index |
| UNSTAGE-HUNK | the staged hunk goes back; index = HEAD |
| DISCARD-HUNK | the work-tree file = `git checkout -p` (`n`, `y`) of the reference (CRLF under `core.autocrlf=true`, as Git writes it) |
| UNDO | *Undo last operation* restores the discarded file byte for byte |
| RECYCLE | Discard of an untracked file puts it into the Recycle Bin |
| COMMIT / AMEND / SIGNOFF | commit, amend and sign-off trailer as Git records them |
| DRAFT | the commit message draft survives closing and reopening the window |
| LEAKS / EXIT / BUGREPORTS | no leak box, exit 0, no bug report |

### I3 - `probe/probe_i3.ps1` (2026-12-03, Debug x64, hidden desktop)

Two local bare remotes; fixture e-mail `fixture@example.invalid`. Result `probe/result_i3.txt`:
0 FAIL: fetch, pull (fast-forward, the question, the remembered answer, the configuration's
answer, pull then push), push (upstream, rejected, force with lease, stale lease refused,
protected branch refused), clone and clone cancel (the folder removed only when the clone made
it), LFS track.

### I4 - `probe/probe_i4.ps1` (2026-12-03, Debug x64, hidden desktop)

17 rows: merge (clean, conflict, Use Mine / Use Theirs, Continue, Abort), rebase, cherry-pick,
revert, stash (push, apply, pop, drop and its undo), tags, reset (soft / mixed / hard and the
snapshot), safety snapshots list. Result `probe/result_i4.txt`: 0 FAIL, no leak, exit 0, no bug
report.

### Rerun after visual review round 2 (2026-12-04, Debug x64, hidden desktop)

I1, I2, I3, I4: 0 FAIL each; no leak box, no debug output, no bug report, registry restored
identical. New rows: COMMITBOX (the commit box with a summary over 72 characters, the counter's
colours; the probe sends the `EN_CHANGE` typing would), the Options dialog's geometry (every
control of the General page and the buttons inside the window) and a second picture of it drawn
through `WM_PRINT` (`dlg_options_screen_*.png`): the `PW_RENDERFULLCONTENT` picture of that one
dialog on the hidden desktop shows its tab strip only - a capture fault (the geometry and the
`WM_PRINT` picture show the page), recorded so a reviewer does not read it as an empty page.
`Snap` invalidates and repaints a window before its picture.

### Rerun after the final review (2026-12-04)

I1, I3, I4: 0 FAIL. I2: new row DISCARD-RENAME (R1) - PASS (after Discard the source holds HEAD's
text, Undo brings the person's text back); **negative control**: the same probe on a build
without the R1 line fails the row (after Undo still HEAD's text, `probe/result_i2_control_r1.txt`).
One I2 run hit a probe race (hashing `nofinal.txt` while Undo replaced it); `Sha` retries now.

## Review

### Visual review round 1 (T083, dedicated agent, D27) - 2026-12-03

One agent compared the I1 screenshots (Light / Dark, 1280-720) with SourceTree's screenshots,
the Tandem Commander main window and Fluent 2; 42 findings. Disposition:

- **Fixed** (menu and chrome): F01 the light line under the dark menu bar (painted in the
  menu bar colour after non-client painting), F25 the light menu bar background = the chrome
  colour, F26 menu bar items as wide as the core's.
- **Fixed** (fields and text): F02-F05, F16, F39 - fields drawn the Fluent way (1 px border,
  2 px accent line when focused, a placeholder that a disabled-looking grey does not hide in
  Dark: `GcStyleField`), the commit box framed like a field with its hint as placeholder, the
  dialog texts in the palette's colours.
- **Fixed** (layout and toolbar): F06, F07, F24, F27 - the band's items drop as a group from
  the left when the window narrows, no scroll bar reserved when nothing scrolls, stacked History
  sizes its files list to the rows; F09 toolbar right group Refresh, Terminal, Show in Panel,
  Settings.
- **Fixed** (sidebar): F08 the branch filter as a row of the list (scrolls with it), F10
  empty sections collapsed, STASHES always shown; F41 accent count pill, default width 240 DIP
  (section icons not added - the core's tree has none).
- **Fixed** (buttons and state): F12 the 50 / 72 ruler as ticks under the summary line, F13
  *Selected* buttons and *Commit* enabled only when they act, F14 dialogs' default button waits
  for their required fields, F15 / F19 one-colour (tinted) icons for disabled buttons and chip
  glyphs, F18 secondary dialog buttons on the left, F37 *All* before *Selected*.
- **Fixed** (history and details): F20 dotted line from the uncommitted row to HEAD, F28
  author column shows the name (e-mail in the tooltip), narrower graph / author columns, F29 the
  SHA in full when it fits (12 characters otherwise, never ellipsized), F30 the change count as
  an accent pill, F34 a merge commit's files header says "compared with the first parent".
- **Fixed** (diff window): F31 22 px rows, hunk buttons 20 px high and Discard set apart.
- **Fixed** (command log, wording and titles): F21-F23 the log names its folder, its output
  field is labelled and read-only, Copy / Clear / Close; F33, F35, F42 strings ("Based on: ...",
  "optional; creates an annotated tag", " - " titles with an em dash); F32 About is a form
  titled *About Git Client* with the Git / LFS versions and the licence line.
- **Fixed**: F11 with the sidebar hidden (narrow window) History's filter bar starts with
  *File Status (n)* and File Status's header with *History*.
- **Declined**: F17 dark radio buttons - drawn by the core's dark dialog theming
  (`ThemeRadioGlyphSubclassProc`), the same as every core dialog.
- **Left (COULD)**: F36, F38, F40 - cosmetic polish below severity 5; round 2 at the closing
  change looks again. (Their wording was not written down here and did not survive the session's
  context; round 2 below looked at the whole window again and supersedes them.)

The probes ran again after the fixes: I1 and I2 0 FAIL (with the new BUGREPORTS row).

### Refute-first review of I1 (T084, one agent) - 2026-12-03

One agent read the plug-in's sources against spec, contracts and the standing rules, trying to
refute that I1 is safe and correct; 17 findings. It confirmed as sound: the core part of
interface 111, the process runner's handles and lifetimes, argument injection (`--end-of-options`
everywhere a name or revision comes from the user or the repository) and the configuration
storage. Disposition (all fixed in the feature, the pure rules with saltests checks):

| # | Sev | Finding | Fix |
|---|-----|---------|-----|
| 1 | 9 | A Git path with `\` (a valid character in a Git name) let View / Compare write a temporary copy outside its folder (`..\..\Startup\x.bat`). | `SalGitTempLeafName`: the last component after `/` or `\`, forbidden characters `_`, trailing dots / spaces dropped, device names prefixed; the tag too. |
| 2 | 8 | *Open Safely* switched off hooks and fsmonitor only: a repository's `filter.*`, `diff.*.textconv`, `core.sshCommand` ... still ran in `status` / `diff`. | `SalGitNeutralizeArgs`: every trust finding is passed as `-c <key>=` (a filter also `required=false`) on each run of an untrusted tab. |
| 3 | 8 | Show Diff ran a repository's `textconv` program. | `--no-textconv` (with `--no-ext-diff`) on every `diff` / `show` the window runs. |
| 4 | 8 | The Git LFS exemption accepted any value starting with `git-lfs ` (`git-lfs filter-process & calc`). | Only the exact values `git lfs install` writes are exempt. |
| 5 | 7 | The trust scan read `.git/config` only. | Also `config.worktree` and every submodule's `.git/modules/**/config` (depth 8, 200 files). |
| 6 | 7 | A read in a partial clone could fetch through a transport the repository names. | Reads run with `GIT_NO_LAZY_FETCH=1` and `-c protocol.allow=never`. |
| 7 | 6 | *Show in Panel* was delivered without waiting for the main window to be idle. | `PostMenuExtCommand(..., TRUE)` for every request. |
| 8 | 5 | Refreshes piled up during a build (a new Git run per change); an inactive window refreshed too. | One refresh per tab at a time, one more queued after it; a change while the window is not in front marks the tab stale (refreshed on activation, research D8). |
| 9 | 5 | A blob past the 256 MiB output limit was silently cut; a side that could not be read was compared as an empty file. | `CGcResult::OutCut`; `GcCatFile` fails on it; the extract reports an error. |
| 10 | 5 | Closing the program asked "close the windows?" when idle and cancelled a running write (FR-016). | Idle: closes without a question; a running operation: *Wait for It* / *Cancel Closing* with a wait window, the operation never stopped; an installer's update is declined while one runs. |
| 11 | 4 | A second View of the same file failed (the first copy is read-only). | The attribute is reset before the copy is written again. |
| 12 | 4 | A name or message that is not UTF-8 showed as empty. | Converted with U+FFFD for each bad byte (FR-053). |
| 13 | 4 | The diff window's *External Compare* took the path from the active tab, not its own repository. | `AbsPathIn(repo, ...)`. |
| 14 | 4 | A large diff was parsed on the window's thread. | Parsed on the worker. |
| 15 | 3 | The 30 s no-output watchdog of reads (contracts/git-invocation.md) was missing. | Reads count as stalled after 30 s without output; the band *Git does not answer* offers Cancel (stops the reads of every tab, never a write). |
| 16 | 3 | The command log kept up to 256 KiB + 1 MiB per entry, 500 entries per tab. | 16 KiB of output and 64 KiB of errors per entry, 300 entries. |
| 17 | 2-3 | The window classes' icons were created for every window and never freed; `%USERPROFILE%` paths in `MAX_PATH` buffers. | Classes registered once and unregistered (icons destroyed) at unload; `GcExpandEnv` of any length. The ownership dialog's two discoveries stay synchronous (a click, two short Git runs). |

### Refute-first review of I2-I4 (T110 / T130 / T149, one agent) - 2026-12-03

One agent, refute-first, over the write operations; two findings confirmed by running Git 2.51 in
a scratch folder. It confirmed as sound: `--end-of-options` and `--literal-pathspecs`, the
snapshot mechanics (blobs `--no-filters`, restored byte for byte through `SalReplaceWithTempW`),
the force-push lease, cherry-pick order, the ours / theirs swap in a rebase, clone cancel,
passwords in URLs, one write per tab, partial patches. Disposition (fixed in the feature unless
said otherwise):

| # | Sev | Finding | Fix |
|---|-----|---------|-----|
| 1 | 7 | Untracked files on a volume without a Recycle Bin (network share, bin off) were deleted for good with no second question: the shell reports success. | `SHQueryRecycleBinW` per volume (and remote drives) first - none: the *Delete permanently?* question; `FOF_WANTNUKEWARNING` for a file too large for the bin. |
| 2 | 6 | Undo wrote the snapshot over files edited after the operation; operations outside the journal left Undo enabled. | Before anything is written: the index must be the one the operation left and every snapshot file unchanged since (`status`; for *Remove* no file in its place) - else "changed since"; any job outside the journal disables Undo. |
| 3 | 6 | The snapshot treated any `GetFileAttributes` failure (access denied, a long path) as "no file": the discard went on unkept. | Only *file / path not found* means nothing to keep; a long path gets `\\?\`; anything else stops the operation. |
| 4 | 6 | Force push checked the local branch name against the protected list, not the remote branch it rewrites. | Both names are checked (the push dialog lets the remote branch differ). |
| 5 | 5 | Reset Hard's snapshot came from the last refresh and left out untracked files the target overwrites; the dialog listed neither the files nor the commits leaving the branch. | The paths are found on the worker right before the reset (`diff HEAD` + untracked files the target has); a question lists them and the number of commits leaving the branch (FR-090). |
| 6 | 5 | Undo of a commit (merge, cherry-pick, revert) on a detached HEAD checked the old commit out: the new one became unreachable. | A HEAD move of anything but a checkout goes back with `reset --soft` (a commit) / `--keep`. |
| 7 | 5 | Merge / rebase started over local changes without a question; Skip threw away hand-made resolutions without a question or snapshot. | The *stash first?* question, then Git's `--autostash` (kept through a conflict until the operation ends); Skip asks; Skip and Abort take a snapshot of the changed files. |
| 8 | 4 | The pull's / checkout's `stash pop` could pop an older, unrelated stash when nothing was stashed; a failed pull left the stash silently. | The plug-in's stash carries a token in its message and only that stash is popped; a failure with it still there says so. |
| 9 | 4 | Undo of a Soft / Mixed reset failed (`reset --keep`), of a Hard one failed in its index check after the work was done. | The mode is journaled; soft / mixed go back with `reset --soft` + the index, keep / hard with `reset --keep` + the index + the snapshot; the index check runs first. |
| 10 | 4 | Undo of *Use Mine / Use Theirs / Mark Resolved* left the file resolved with conflict markers staged. | `update-index --unresolve` after the file comes back (Git's resolve-undo record). |
| 11 | 4 | Stash Apply / Pop / Drop acted by position from the cached list. | The step runs only when `stash@{n}` still names the oid shown (FR-099). |
| 12 | 4 | `branch.<name>.rebase` ignored; `pull.rebase=merges` flattened merges. | Read before `pull.rebase`; when the configuration decides, no mode flag is passed and Git applies it. |
| 13 | 4 | Reverting a merge always used parent 1. | A dialog to choose the mainline parent (FR-089). |
| 14 | 3 | Undo of a pushed commit gave no warning; the amend warning looked only at the upstream. | Both check whether any remote-tracking ref contains the commit. |
| 15 | 3 | No askpass for an SSH passphrase or an unknown host key (PLAUSIBLE). | Not fixed: Git for Windows' own helpers (Credential Manager, OpenSSH's prompt) answer in the maintainer's setup; recorded for a person check (an SSH key with a passphrase). |
| 16 | 2 | Discard recycled untracked files when its snapshot failed; `.gitignore` was replaced with `MoveFileEx`; the unmerged-branch question had no count. | Recycled only after success; `GcWriteFileExact` (`SalReplaceWithTempW`); the question names the commits only that branch has. |

### Visual review round 2 (T185, dedicated agent) - 2026-12-03 / 2026-12-04

One agent looked at the screenshots of all four probes (Light and Dark, I2-I4 Light) against the
round-1 fixes, Tandem Commander's main window and Fluent 2; 19 findings, none blocking. All fixed
in the feature:

| # | Sev | Finding | Fix |
|---|-----|---------|-----|
| V2-01 | 5 | About showed a broken `©`. | The notice built from `VERSINFO_COPYRIGHT` as a wide literal (also the plug-in's About in the core's list). |
| V2-02 | 5 | *Push failed* showed Git's first line (`To <url>`), not why. | `SalGitFailureHeadline` (saltests): stale lease, behind, refused by the remote get their own sentence; otherwise the first line that says something. |
| V2-03 | 5 | At 720 DIP (stacked layout) the commit message was gone. | The lower part keeps at least 300 DIP; the files list takes at most a third of it. |
| V2-04 | 5 | Force push (and other destructive questions) had the risky button as default and a question icon. | `GcAskAction(..., safeDefault)`: warning icon, *Cancel* default - force push, delete branch / unmerged / remote, delete permanently, LFS prune. |
| V2-05 | 3 | Dark: a disabled dialog button's label almost as bright as an enabled one (the system's dark button theme). | The form draws a disabled push button's label in the disabled colour (custom draw, Dark only). |
| V2-06 | 4 | Conflict states shown as Git codes (`UU`, `AA`). | `SalGitConflictWords` (saltests, you / them swapped during a rebase): "both changed", "added by you", ... |
| V2-07 | 3 | Vague *OK* / *Continue* buttons and questions without the subject. | Buttons name the action (*Cherry-pick*, *Revert*, *Use Mine*, *Use Theirs*, *Stop Tracking*, *Merge*, *Checkout*, *Rebase*); Revert names the commit's subject; Undo says what goes back. |
| V2-08 | 3 | Names read as words in questions. | Branch and tag names quoted. |
| V2-09 | 3 | Pull mode jargon (`pull.rebase`) and radios that the configuration overrides. | Plain wording; the radios are disabled when the configuration decides. |
| V2-10 | 3 | Two rows looked selected in the sidebar (the view row and the clicked one). | A section click keeps the selection; the current view has a 3 px accent mark, not the selection fill. |
| V2-11 | 3 | The diff gutter line cut through hunk headings. | Drawn per line row, not over heading rows. |
| V2-12 | 3 | Band icons in the wrong colours. | Tinted with the band's icon colour. |
| V2-13 | 3 | During a merge the commit box was empty though *Continue* commits Git's message. | The placeholder shows that message (`MERGE_MSG`'s first line). |
| V2-14 | 2 | Light: the menu bar white, not the chrome colour (`MIM_BACKGROUND` does nothing under the themed bar). | The bar's items drawn by the plug-in on the chrome colour (`GcLightMenuBarApply`); the popups stay the system's. |
| V2-15 | 2 | Inconsistent capitalisation, titles and button names. | Operation names Title Case, *Commit Options*, *Stage / Unstage / Discard Hunk*. |
| V2-16 | 2 | Command Log: Enter copied (Copy was the default). | Close is the default (`CGcForm::DefaultIndex`). |
| V2-17 | 1 | Uneven gaps between the Options tabs. | No minimum tab width. |
| V2-18 | 2 | New Tag's *Push* disabled without a reason; the status bar "↑0 ↓2". | The check box says "(the repository has no remote)"; only the non-zero side is shown. |
| V2-19 | 1 | The overflow glyph. | Kept the Fluent "More" icon (the contract said `»`; it now names the *More* button). |

The probes ran again after the fixes (see *Probes*); the new screenshots show V2-05, V2-14 and
V2-18 fixed.
### Final refute-first review (T186, one agent, code only) - 2026-12-04

Nine findings; the agent changed nothing. They are defects of the feature's own new code, not
findings on the way in other code, so all of them are fixed here (the rule-11 split does not
apply to the feature under review; the earlier reviews were handled the same way):

| # | Sev | Finding | Fix |
|---|-----|---------|-----|
| R1 | 7 | Discard of a **staged rename** restores the rename's source from HEAD (`restore --source=HEAD --staged --worktree b a`), but only `b` was snapshotted: a file the person had made at `a` since was overwritten for good (reproduced with Git by the reviewer). | The rename sources go into the safety snapshot too (a missing path is skipped) and the question lists `a → b`. New probe row I2 DISCARD-RENAME: Discard, then Undo brings the person's text back. |
| R2 | 6 | Drop Stash kept a pointer into `repo->Stashes` across its question; a refresh finishing while the box was open (watcher, background fetch) replaced the array - use after free. | The stash is copied before the question. The other questions read their pointers before the box (checked: Push, Force Push, Revert, Reset). |
| R3 | 5 | Discard, Reset (files lost / commits left), Remove, Use Mine / Use Theirs, Abort, Skip, Drop Stash, rewriting pushed commits and the diff window's Discard lines / hunk had the risky button as default (FR-095, Q052, Q058). | `safeDefault` (Cancel default, warning icon) on every one of them. |
| R4 | 5 | `WM_GC_CLOSEALL` (plug-in unload, the installer's unattended close) destroyed the window even inside its own menu or box - rule 143. | Inside a loop: the menu is ended, the window's own forms get `IDCANCEL` (marked `TcGit.Form`), the close is tried again on a 100 ms timer; core message boxes and the shell's Recycle Bin call (now inside `CGcModalScope`) are waited for, never answered. |
| R5 | 4 | `journal.log` was never trimmed although the storage contract and `PRIVACY.md` say "the last 500 operations". | `SalGitJournalKeepLast` (saltests, 9 checks); after an append past ~120 KB the file is rewritten with its last 500 lines through a temporary file (`GcWriteFileExact`). |
| R6 | 4 | Light: the menu bar's items are owner-drawn since V2-14, but `WM_MENUCHAR` was answered only in Dark - Alt+F / Alt+E would not open the menus. | `GcDarkMenuHandleMenuChar` answers whenever an owner-drawn item matches, else the system's answer. |
| R7 | 2 | Dark: the Undo item never named the operation (the item draws its own text). | `GcDarkMenuSetItemText` sets the paint data and has the menu measure the item again; the item goes back to *Undo Last Operation* when nothing can be undone (Light too). |
| R8 | 2 | The `FilesAfter` tree (Undo's check) is unreachable: a `git gc --prune=now` could remove it and Undo would then refuse. | Not changed (recorded): it fails safe, `git gc` keeps unreachable objects two weeks by default and Undo takes back only the last operation; keeping the tree reachable needs its blobs written (a second copy of the files). |
| R9 | 2 | `switch`, `branch -d/-D/-m`, `tag -d` took names without `--end-of-options`. | Added (Git accepts it in each form; checked with Git 2.51). |

saltests 288,698 -> 288,707. Probes I1-I4 rerun after the fixes: see *Probes*.
### Review of the T186 fixes (one agent, code only + Git in scratch folders) - 2026-12-04

Eight findings (severity 5 or less), all fixed in the feature:

| # | Sev | Finding | Fix |
|---|-----|---------|-----|
| F1 | 5 | R1 incomplete: a **folder** at a restored path, or a **file where a parent folder** should be, was skipped by the snapshot - Git deletes it to restore the path (reproduced: a folder `a\` made after a staged rename `a→b`; a file `d` in place of a deleted `d/x`). | `GcMakeSnapshot` refuses: a folder at the path (not a submodule - a folder with `.git` is left alone by the restore) or a file in place of a parent folder; the operation stops before anything is thrown away and names the path. Probe I2 row DISCARD-BLOCKED. |
| F2 | 5 | Ctrl+Shift+G in the main window while a question of the Git window is open opened a new tab, which became active: the confirmed operation then ran in the other repository (`GcRunJob` uses the active tab). | A path posted while the window is inside a box waits (`HeldPaths`, timer 10) until the box is gone. The diff window already activates its own tab and refuses otherwise. |
| F3 | 4 | `WM_CLOSE` inside a box re-posted itself without pause (100 % CPU, painting starved) - reachable with the diff window's question open and the frame's X clicked. | The close is tried again on a 100 ms timer (11). |
| F4 | 4 | A refused unload (a core message box, a file dialog or the Recycle Bin call open) had already cancelled the tabs' reads and the open forms, and the window closed itself later while the plug-in stayed loaded. | `GcModalThreads` (threads inside a menu, box or shell call); `Release` refuses before anything is cancelled while one is (rule 088). |
| F5 | 3 | Undo of a staged-rename (or staged-deletion) Discard left the restored source as an untracked file. | Undo deletes the files the operation created that nobody touched since (in `FilesAfter`, not in the snapshot; the "changed since" check has run). |
| F6 | 3 | Delete Tag (with *also on the remote*, which cannot be undone) kept Delete as the default. | `DefaultIndex = 1` (Cancel). |
| F7 | 2 | The Undo item's new text would not re-measure (feature 424: only `MIIM_BITMAP` set again does). | `GcDarkMenuSetItemText` sets the bitmap again, as `RemeasureMenu` does. |
| F8 | 2 | The menu bar's own menu loop did not count as a loop: `WM_GC_CLOSEALL` could destroy the window inside it. | `WM_ENTERMENULOOP` / `WM_EXITMENULOOP` count it. |

Noted, not changed: two program instances trimming the same journal at the same moment can drop
one line (severity 1).

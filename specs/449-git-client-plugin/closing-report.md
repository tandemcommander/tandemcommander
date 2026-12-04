# Closing report - 449-git-client-plugin

Request: the maintainer's feature request in this session (not a backlog item) - a new plug-in, a
graphical Git client in its own window with SourceTree's layout, Fluent 2 icons, Light and Dark,
the system's Git (and Git LFS), a key to open it at the repository root. Specify and a mandatory
clarify (94 answers) with the maintainer; plan, tasks, analyze and implement run autonomously by
the maintainer's order of 2026-12-03 (AFK, the item never blocked, decisions in `fix-log.md`
marked *(implement)*).
Outcome: closed

## What changed

- **New plug-in `src/plugins/gitclient`** (33 sources, ~21,000 lines; `gitclient.spl` +
  `lang_gitclient`, on in `plugins.cfg`): one window per thread with repository tabs, owner-drawn
  menu bar and popups (Dark), toolbar of Fluent 2 icons with an overflow *More* button, sidebar
  (Workspace, branches, remotes, tags, stashes, submodules, filter), *History* (graph lanes,
  streamed in pages, filters, search, details, changed files), *File Status* (staged / unstaged,
  view modes, commit box with counter, amend, sign-off, recent messages, a saved draft), a diff
  window (unified / side by side, stage / unstage / discard of a hunk or of lines), progress strip
  with *Cancel*, banners (trust, operation in progress, stale), command log, ~25 dialogs from one
  run-time form engine (`gcform.cpp`), status bar.
- **Git engine**: `git.exe` of the system (detected, version floor 2.41, a path in the options),
  run without a console, arguments with `--end-of-options`, untrusted repositories opened with
  hooks / filters / fsmonitor / external programs off until trusted, credential manager asked by
  Git itself; a worker per tab, one write queue per repository; a refresh watcher (debounced,
  suppressed during the window's own operations, a 10 s check on shares without notifications).
- **Operations**: stage / unstage / discard (files, hunks, lines), commit, branches, tags, fetch,
  pull (merge / rebase / fast-forward-only, the question remembered per repository), push (upstream,
  force only with lease and never to a protected branch), clone (cancel removes only a folder it
  made), merge, rebase, cherry-pick, revert with a conflict view, stash, reset in each mode, Git
  LFS (track, untrack, fetch, pull, checkout, prune), *Ignore* / *Stop Tracking*, identity,
  repository settings. Every operation that throws work away keeps a safety snapshot
  (`refs/tandem/safety/`) and a journal; *Undo* takes back the last operation and refuses when
  anything changed since (content trees compared byte for byte).
- **Pure rules** in `src/common/salgitrules.h`, `salgitparse.h`, `salgitpatch.h` (porcelain v2,
  refs, log records, patches and partial-staging patches, journal, pull mode, failure headlines,
  conflict words, ...) with checks in `src/saltests/git449_tests.inc`.
- **Core**: plug-in interface **111** (`salplugreq111.h`, `plugreq111.cpp`: `ViewFileW`, `EditFileW`,
  `OpenCommandShellW`, `CompareFilesW` - queued and run by the main loop when idle - and
  `GetIconSet`); the key
  **Ctrl+Shift+G** opens the Git window in every setting, *Go to Shortcut* of the browser-like tab
  keys moves to **Ctrl+Shift+L** (`keyboard.cpp`, `saltabs.cpp`); the plug-in's Fluent icon
  (`SalIconSetPluginId`).
- **Translations**: the core's string `IDS_PLUGREQ111_NOFILECOMP` (salamand `.slt`); the
  `gitclient` module in 8 languages (607 entries, machine text + 103-106 hand-written per
  language in `translations/ui-overrides.json`: plural texts, menu accelerators, the glossary
  labels; Git command names stay English, Q089).
- **Documents**: `PRIVACY.md` (*Git Client*: what is stored where, the opt-in background fetch,
  what Git itself contacts), `CHANGELOG.md` (*Unreleased*), help (the window, keys, the options),
  `architecture/02`, `06`, `09`, `12`, `CLAUDE.md` counts; 13 backlog items `leftover:449` for the
  parts the clarify left for later.

## Measurements (commands, before / after)

- Git 2.51.1 / LFS 3.7.1 on this machine; this repository (3,018 commits): `git log` 0.14 s,
  `git status --porcelain=v2 -z` 0.10 s.
- Before: Ctrl+Shift+G was *Go to Shortcut* of the browser-like tab keys (312); Ctrl+Shift+L unused.
- Probes on the hidden desktop (fixtures built by the probes, identity `fixture@example.invalid`,
  registry exported and restored identical each run), final run after every fix:

| Probe | Rows | Result |
|---|---|---|
| `probe/probe_i1.ps1` (open, SUBST, archive, history timing, no diff without *Show Diff*, dialogs, widths 1280-720, Light / Dark, exit) | 39 PASS | `result_i1.txt`: FAIL rows 0 |
| `probe/probe_i2.ps1` (hunks and lines vs. `git add -p` / `checkout -p` byte for byte, Undo, Recycle Bin, commit / amend / sign-off, draft) | 20 PASS | `result_i2.txt`: FAIL rows 0 |
| `probe/probe_i3.ps1` (fetch, pull modes, push incl. lease and protected branch, clone + cancel, LFS) | 18 PASS | `result_i3.txt`: FAIL rows 0 |
| `probe/probe_i4.ps1` (merge with conflicts, rebase, cherry-pick, revert, stash, tags, reset, snapshots) | 20 PASS | `result_i4.txt`: FAIL rows 0 |

  Every probe also checks: no leak box, no debug output, exit code 0, no bug report.
- History of 9 rows shown 700-820 ms after the key (Debug); the large-repository budgets (Q093)
  were not measured on a generated 100,000-commit repository - see *Owed to a person*.

## Checks

- `build.cmd full` (Debug x64): BUILD SUCCEEDED, 21 plug-ins in `plugins.ver`, 198 language
  modules. `build.cmd full release`: BUILD SUCCEEDED (21 plug-ins, 198 language modules, runtime closure OK).
- `saltests`: 288,707 checks, 0 failed (288,226 at 448).
- `python tools/check_encoding.py --strict`: TOTAL 0.
- `python -m translate.slt --verify`: 306 files round-trip byte-exact.
- `bin/backlog.sh check`: TOTAL 0.

## Reviews

- Visual review round 1 (dedicated agent, D27): 42 findings on the screenshots - fixed or
  recorded (fix-log *Review*).
- Refute-first review of I1 (one agent): findings fixed (fix-log).
- Refute-first review of I2-I4 (one agent): findings fixed (fix-log).
- Visual review round 2 (dedicated agent): 19 findings, all fixed (V2-01..V2-19).
- Final refute-first review of the whole feature (T186, one agent): 9 findings - R1 (sev 7) Discard
  of a staged rename overwrote a file the person had made at the rename's source (reproduced with
  Git), R2 (sev 6) use after free in Drop Stash, R3-R9 (sev 5-2: Cancel defaults, closing inside a
  loop, the journal never trimmed, Alt+letter in the Light menu bar, Undo's name in Dark,
  `--end-of-options`). All fixed in the feature except R8 (fails safe, recorded) - they are
  defects of the feature's own code, so the Inbox split of rule 11 does not apply.
- Review of those fixes (one agent): 8 findings (sev 5-2: a folder or a file in the way of a
  restored path, the active tab changing under a question, a busy close loop, a refused unload
  with side effects, Undo leaving the restored rename source, ...), all fixed. Probe rows
  DISCARD-RENAME and DISCARD-BLOCKED; **negative control**: DISCARD-RENAME fails on a build
  without the R1 fix (`probe/result_i2_control_r1.txt`).

## Owed to a person (the lines added to the release checklist)

Seven lines in `manual-checks-owed-before-the-next-release`: the window at 150 % and on a monitor of
another scaling (Light / Dark); a real HTTPS remote with Git Credential Manager; an SSH key with a
passphrase; Clone of a large repository and *Cancel*; Discard on a network share (and the 10 s
check where the share has no notifications); Windows High Contrast; the glossary (Q090) and the
machine translations.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

41 entries in `fix-log.md` *Findings fixed on the way* (painting under `/RTCc`, leaks at the exit,
Undo of a discard with `core.autocrlf`, the detached-HEAD question, the merge commit's file list,
plural texts, ...), plus the review findings above.

## New Inbox items

The 13 `leftover:449` items (the parts the clarify left out of this version: interactive rebase,
file history and blame, LFS locks, submodule / worktree management, ...). The reviews added none
(every finding was fixed in the feature).

## Person step

None for the code. The maintainer's glossary confirmation (Q090) is a line of the release
checklist.

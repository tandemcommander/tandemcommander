# Implementation Plan: Git Client plug-in (449)

**Branch**: `449-git-client-plugin` | **Date**: 2026-12-03 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/449-git-client-plugin/spec.md` (94 clarify answers)

**Run mode**: autonomous (the maintainer is AFK, session order of 2026-12-03): the whole Spec
Kit flow by the rules of `/tandem-backlog-implement` (`stop-rules.md`), except that the item is
never blocked. Questions met while planning or implementing are answered by stop-rules §1
steps 2–4 and recorded in `spec.md` *Clarifications* / *Assumptions* and in `fix-log.md`.

## Summary

A new plug-in **Git Client** (`src/plugins/gitclient`, `gitclient.spl` + `.slg`) opens one
non-modal top-level window per program instance with SourceTree's layout: a menu bar, a
repository tab strip, a large labelled toolbar, a sidebar (WORKSPACE, BRANCHES, TAGS, REMOTES,
STASHES) and a main area with the **History** view (commit graph, badges, Date / Author /
Commit columns, changed files, commit details) and the **File Status** view (staged / unstaged
lists, commit box). A diff is computed **only on request** and shown in its own window
(unified and side-by-side, hunk and line staging). The window runs the user's own `git` (found
on `PATH`, never shipped) as child processes with a scrubbed environment; all reads run on
worker threads; writes are serialized per repository, journaled and protected by safety
snapshots (private refs) and the Recycle Bin.

The core gains **plug-in interface 111** (five services appended to
`CSalamanderGeneralAbstract`: `ViewFileW`, `EditFileW`, `OpenCommandShellW`,
`CompareFilesW`, `GetIconSet`), moves the browser-like tab mode's *Go to Shortcut* from
Ctrl+Shift+G to Ctrl+Shift+L (feature 312's key table, reserved keys, help, tests) so that
**Ctrl+Shift+G** opens the Git window, registers the plug-in's Fluent 2 identity icon (417),
and the backlog tool gets the area `git-client`.

Delivery follows the spec's increments, each a `[449]` commit with its checks, probes and an
independent review: **I1** window and history (+ interface 111, shortcut, on-request diff
window read-only) → **I2** File Status, staging, commit, journal, safety net → **I3** remotes,
progress, credentials, clone, LFS → **I4** branches, merge, rebase, cherry-pick, revert, reset,
tags, stashes, remotes, conflicts, repository settings → **closing change**: `plugins.cfg`
`gitclient=on`, `PRIVACY.md`, help pages, translations of all enabled languages, catalogue,
changelog, feature history, Phase 2 / Later backlog items.

**Decisions followed** (all answers of `spec.md` *Clarifications*, the binding ones for the
plan in short): scope I1–I4 (Q001), enabled only by the closing change (Q002), interface 111
with five services (Q003), no hosting integration (Q004), names "Git Client" / `gitclient`
(Q007), backlog area `git-client` (Q008), Ctrl+Shift+G + 312's key to Ctrl+Shift+L (Q009),
repository tabs in one window (Q010), close-while-writing asks and never kills Git (Q011),
start-folder rules (Q012–Q014), not-in-a-repository chooser (Q015), drafts in the user-data
folder (Q016), 20 recent repositories with history semantics (Q017), no Search view (Q018),
large toolbar with hide/show (Q020, Q021), Terminal = Command Shell (Q022), Show in Panel
(Q023), progress strip + error panel + command log (Q024, Q088), menu bar with only
implemented items (Q025), SourceTree key map (Q026), progressive collapse to 720 × 480 (Q027),
full lane graph (Q028), streamed history capped at 50,000 (Q029), commit-graph hint (Q030),
filters (Q031), typed badges with in-sync merge (Q033, Q034), locale dates, commit date,
`.mailmap` (Q035), hunk + line staging (Q036), split File Status only (Q037), local identity by
default (Q038), *Stage all and commit* (Q039), commit options (Q040), **diff only on request in
its own window** (Q041), side-by-side in 449 (Q042), ANSI code page fallback (Q043), background
fetch option off (Q045), lease-only force push + protected branches (Q046, Q047), Git for
Windows' askpass (Q048), pull mode from Git configuration (Q049), dialogs by default (Q050),
push after commit only on fast-forward (Q051), safety snapshots of only the touched files kept
as private refs (Q052, Q054), Recycle Bin always for untracked (Q053), journal + Undo (Q055),
confirmation rules (Q056), lock files (Q057), reset modes incl. Keep (Q058), checkout / dirty
tree (Q059, Q060), remote-changing operations (Q061), no project-specific coupling (Q062),
stash set (Q063), submodules shown read-only (Q065), conflict tools (Q066, Q067), LFS rules
(Q068–Q072), trust scan (Q073), dubious ownership (Q074), PATH-only Git, minimum 2.41,
security floor 2.45.1 (Q075, Q076), long paths offer (Q077), no Git-config writes from the
options (Q078), repository settings (Q079), always Fluent 2 inside the window and the
`branch_fork` identity icon (Q080, Q081), per-monitor v2 thread with own owner-drawn menus
(Q082), GDI+ for the graph (Q083), Windows-blue selection and graph-cell tint (Q084, Q085),
local initials avatar (Q086), clone URL password rule (Q087), translation glossary rules
(Q089–Q091), help pages and Help menu links (Q092), performance budgets (Q093), automatic
refresh without per-repository switch (Q094).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143 (VS2022), WinAPI only.
**Primary Dependencies**: the plug-in SDK (`src/plugins/shared/spl_*.h`, interface 111),
`winliblt` / `auxtools` (thread and window queues), the vendored header-only `nanosvg`
(`src/common/dep/nanosvg`) for the Fluent 2 icons, GDI+ (system `gdiplus.dll`, no vendoring,
Q083), comctl32 v6 controls that the core already uses (ListView owner-data, TreeView, Edit,
Button, ComboBox — no `ICC_STANDARD_CLASSES`, constitution VI). External at run time: the
user's **Git for Windows ≥ 2.41** and optionally **Git LFS** (detected, never shipped).
**Storage**: the plug-in's registry key through `CSalamanderRegistryAbstract` (portable edition
served by its private hive) for settings, recent repositories and per-repository view state;
files under `GetUserDataFolderW(SALUSERDATA_LOCAL)\Git Client\` for commit-message drafts,
message history and the operation journal (one folder per repository identity); safety
snapshots as private refs `refs/tandem/safety/<n>` inside the repository (Q054, the only thing
written into a repository by the plug-in on its own, and only before a destructive operation).
**Testing**: `saltests` for every pure rule (headers `src/common/salgit*.h`, test file
`src/saltests/git449_tests.inc`); GUI probes on the hidden desktop
(`specs/449-git-client-plugin/probe/`, style of 241) with fixture repositories built by script
under `%TEMP%`; screenshot capture (`PrintWindow`) for the visual review in both themes;
`check_encoding.py --strict`, `check_iconset.py`, `check_portable_regsites.py`,
`tools/test_bin_help.py`, `build.cmd full`.
**Target Platform**: Windows 11+, x64 (x86 builds compile).
**Project Type**: desktop plug-in DLL + core changes.
**Performance Goals** (Q093, SC-001–SC-003): first history rows ≤ 0.3 s after the window is
shown on this repository, ≤ 500 ms on 100,000 commits with a commit-graph; full graph of
100,000 commits ≤ 3 s in the background; UI thread never blocked > 100 ms; a page of 60 rows
painted ≤ 16 ms; 50,000 loaded commits ≤ ~10 MB; status ≤ Git's own time + 200 ms.
**Constraints**: no network by the plug-in itself (FR-138); no diff computed without *Show Diff*
(Q041, SC-015); no Git configuration written without a confirmation naming it (FR-027); Git
never killed during a write (S11, FR-016); UTF-8/WTF-8 names, never cut a path (CLAUDE.md);
plug-in ABI append-only; Dark without light chrome (FR-129).
**Scale/Scope**: about 25–35 k lines of new C++ in the plug-in, ~1.5 k lines of pure headers
with tests, ~400 lines of core changes; ~900 UI strings, ~30 dialogs, ~45 icons.

## Constitution Check

*GATE: checked before Phase 0, re-checked after Phase 1.*

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | New projects `gitclient` / `lang_gitclient` in `salamand.sln`, `plugins.cfg` line, built by `build.cmd`; no NuGet, no network in the build; icons are committed SVG files embedded as resources | PASS |
| II Backward compatibility | Interface 111 is a pure vtable append (plug-ins built for 104–110 load unchanged); Ctrl+Shift+L replaces Ctrl+Shift+G only in the opt-in browser-like tab mode (classic mode unchanged), a decided, documented change (Q009) with help and changelog; nothing else of the existing program changes | PASS (documented change) |
| III Incremental modernization | Four increments, each a reviewable commit leaving a working plug-in; core touched only where a service or key is added | PASS |
| IV Windows platform | WinAPI + GDI/GDI+; Git for Windows is the user's tool, not a bundled dependency | PASS |
| V Plug-in architecture | Self-contained functionality as a plug-in (as V asks); interface documented first in `contracts/plugin-api-111.md` | PASS |
| VI UI consistency | Dialogs `DIALOGEX` + `DS_SHELLFONT` + `MS Shell Dlg`, standard controls, `ThemeApplyToDialog`; no `ICC_STANDARD_CLASSES`, no manifest. **Edit controls are not subclassed to restyle them**: the commit box's 50/72 guides are drawn in a ruler strip above the edit (custom window), not inside the edit. Per-monitor v2 DPI on the plug-in's own thread follows the 424 precedent and is the maintainer's decision Q082. Owner-drawn menus of the plug-in window only (037 / 424 precedent) | PASS |

No violation needs a *Complexity Tracking* entry.

## Project Structure

### Documentation (this feature)

```text
specs/449-git-client-plugin/
├── spec.md, clarify-questions.md, research/ (specify phase)
├── plan.md               # this file
├── research.md           # Phase 0: implementation decisions D1..Dn
├── data-model.md         # Phase 1: entities, stored state, journal format
├── quickstart.md         # Phase 1: how to build, run and validate
├── contracts/
│   ├── plugin-api-111.md       # the five services (core ↔ plug-ins)
│   ├── tab-keys-312-change.md  # Ctrl+Shift+G → Ctrl+Shift+L in the browser-like mode
│   ├── git-invocation.md       # how every Git command is started, parsed, cancelled
│   ├── gitclient-storage.md    # registry values, user-data files, private refs
│   └── ui-layout.md            # window anatomy, sizes, colours, collapse steps, key map
├── checklists/requirements.md
├── tasks.md              # /speckit-tasks
├── fix-log.md            # running log (resume state on top)
├── probe/                # hidden-desktop probes, fixture scripts, screenshots
└── closing-report.md
```

### Source Code (repository root)

```text
src/plugins/gitclient/
├── gitclient.cpp / .h        # entry, CPluginInterface, menu extension, events, Release, 111 use
├── gitclient.def, .rc, .rc2, .rh, .rh2, versinfo.rh2, precomp.cpp/.h
├── lang/lang.rc, lang.rc2, lang.rh   # all texts, menus and dialogs (translated module)
├── res/plugico.bmp, res/icons/*.svg  # Classic 16 px bitmap; Fluent 2 glyphs (+ _dark)
├── gcconfig.cpp / .h         # settings model, registry load/save (versioned), recent list
├── gcprocess.cpp / .h        # git process runner: env scrub, pipes, job objects, cancel
├── gcgit.cpp / .h            # git detection, repository discovery, readers (status/log/refs)
├── gcrepo.cpp / .h           # repository model per tab (refs, status, history store, state)
├── gcops.cpp / .h            # write operations (stage, commit, fetch, …), the write queue
├── gcsafety.cpp / .h         # snapshots, Recycle Bin, journal, Undo, lock handling
├── gcui.cpp / .h             # palette, fonts, DPI, icon cache (nanosvg), GDI+ helpers
├── gcmenu.cpp / .h           # owner-drawn menu bar and popups (dark and light)
├── gcframe.cpp / .h          # the Git window: tabs, toolbar, layout, splitters, collapse
├── gctoolbar.cpp, gctabs.cpp # toolbar and tab strip controls
├── gcsidebar.cpp / .h        # WORKSPACE / BRANCHES / TAGS / REMOTES / STASHES tree
├── gchistory.cpp / .h        # History view: filter bar, virtual list, graph painting
├── gcdetails.cpp / .h        # commit details pane and changed-files list
├── gcstatus.cpp / .h         # File Status view: staged / unstaged lists, commit box
├── gcdiffwnd.cpp / .h        # on-request diff window (unified / side-by-side, staging)
├── gcprogress.cpp / .h       # progress strip, error panel, banners, command log window
├── gcdialogs*.cpp / .h       # options, trust, ownership, identity, push/pull/fetch,
│                             #   branch, merge, rebase, tag, stash, reset, clone, init,
│                             #   repository settings, confirmations
└── vcxproj/gitclient.vcxproj, gitclient.props, lang_gitclient.vcxproj, lang_gitclient.props

src/common/                    # pure, header-only rules (plug-ins compile no src/common .cpp)
├── salgitparse.h             # status v2 -z, log records, refs, rev-parse, version, quoting,
│                             #   credential redaction, URL password rule
├── salgitgraph.h             # incremental lane layout + colours (Q028, S46, S47)
├── salgitpatch.h             # unified diff model, partial patch builder, side-by-side
│                             #   alignment, intra-line changes
└── salgitrules.h             # start folder, trust scan, protected patterns, large files,
                              #   snapshot retention, safety classes, collapse steps, badges

src/saltests/git449_tests.inc # saltests for the four headers (included by saltests.cpp)

core (interface 111 and keys):
src/plugins/shared/spl_gen.h, spl_vers.h     # five methods appended, version 111
src/salamdr*.cpp / plugins*.cpp / fileswn*.cpp / cmdshell.cpp  # their implementation
src/common/saltabs.cpp, src/keyboard.cpp     # Ctrl+Shift+G → Ctrl+Shift+L (312)
src/common/saliconset.h, src/res/iconsets/fluent/plugins/gitclient(.svg|_dark.svg)
tools/brand/fluent-icons/gen_fluent_plugins.py, tools/checks …   # 417 icon rules
tools/backlog/…                               # area git-client (Q008)
help/src/hh/salamand/plugins_gitclient.htm, configuration_gitclient.htm, shortcuts_keyboard.htm
translations/<lang>/gitclient.slt|.origin, translations/ui-overrides.json, tools/translate/uicontext.py
plugins.cfg, src/vcxproj/salamand.sln, src/plugins/shared/baseaddr_*.txt
PRIVACY.md, CHANGELOG.md, architecture/06, 09, 02, CLAUDE.md counts, specs/FEATURE-HISTORY.md
```

**Structure Decision**: one plug-in project pair plus four pure headers shared with `saltests`;
the UI is split by pane so each file stays reviewable (< ~2,500 lines).

## Phase 0 — Research (resolved)

All technical unknowns are resolved in [research.md](research.md) (decisions D1–D30): thread
model, process runner, environment and option set for Git, readers and their parsers, history
streaming and lane layout, ahead/behind, status refresh triggers, diff pipeline and partial
staging, snapshot construction, journal and Undo, Recycle Bin, controls per pane (owner-data
ListView, TreeView, custom painted panes), owner-drawn menus, icons from SVG, GDI+, DPI,
dialogs, interface 111 implementation in the core, shortcut change, translations, probes and
the visual review. No *NEEDS CLARIFICATION* remains.

## Phase 1 — Design

- [data-model.md](data-model.md): entities of the spec mapped to C++ structures and stored
  state (registry layout, user-data files, journal records, private refs).
- [contracts/plugin-api-111.md](contracts/plugin-api-111.md): the new core services.
- [contracts/tab-keys-312-change.md](contracts/tab-keys-312-change.md): the key change.
- [contracts/git-invocation.md](contracts/git-invocation.md): every Git command line the
  plug-in runs, with its options, input, output format, parser and cancellation class.
- [contracts/gitclient-storage.md](contracts/gitclient-storage.md): what is stored where.
- [contracts/ui-layout.md](contracts/ui-layout.md): the window anatomy, metrics, palette,
  collapse steps, keyboard map.
- [quickstart.md](quickstart.md): build, run, fixture repositories, probes, visual review.

**Post-design Constitution Check**: unchanged — PASS (the ruler strip keeps VI; GDI+ and
nanosvg add no shipped DLL; interface 111 is append-only).

## Implementation order and verification (input for /speckit-tasks)

1. **Foundation (I1a)** — project skeleton, solution, `plugins.cfg` (`gitclient=off`),
   resources, entry, menu (Open Repository Ctrl+Shift+G, Recent ▸, Clone…, Initialize…,
   Configuration), core key change (312 → Ctrl+Shift+L), interface 111 in the core and its
   contract, identity icon (417), backlog area (Q008). Pure headers with saltests first
   (parse, graph, patch, rules).
2. **Git engine (I1b)** — detection (PATH, registry PATH, version, LFS), process runner,
   discovery and trust / ownership flows, readers: refs, status, log streaming, commit details,
   changed files, mailmap-aware authors.
3. **Window (I1c)** — frame with menu bar, tab strip, toolbar, sidebar, History view (graph,
   badges, filter bar, details, changed files), progress strip, error panel, command log,
   banners, theme / DPI / collapse, options dialog, recent list, placement, close rules,
   Show in Panel / View / Edit / Terminal, the read-only diff window (unified + side-by-side).
   **Probe I1** (open from panel, history rows, graph golden fixtures, Dark/Light screenshots,
   collapse widths, no Git process while browsing, shortcut, 111 services) → review I1 →
   visual review round 1 → commit.
4. **I2** — File Status view, staging per file / hunk / line (diff window actions), commit box
   (identity, amend, sign-off, recent messages, draft, push-after-commit stub until I3),
   discard with snapshots and Recycle Bin, journal and Undo, panel refresh. Probe I2 (byte
   fidelity fixtures: CRLF, CP1250, no final newline, Unicode names; snapshot restore) → review
   → commit.
5. **I3** — fetch / pull / push dialogs and runs with progress and cancel, credentials and
   askpass, ahead/behind, background fetch option, force push with lease, protected branches,
   clone with LFS, LFS detection / read-only mode / menu / markers / large-file warning.
   Probe I3 with local bare remotes (no network) → review → commit.
6. **I4** — branches (create / checkout / rename / delete, tracking), merge, rebase, cherry-pick,
   revert, reset (Soft / Mixed / Keep / Hard), tags, stashes, remotes, conflicts (banner, list,
   Mine / Theirs, merge tool, File Comparator, mark resolved, abort / continue), repository
   settings, sidebar context menus, commit context menu. Probe I4 → review → commit.
7. **Closing change** — `gitclient=on`, `PRIVACY.md`, help pages, catalogue and counts,
   translations of all enabled languages (glossary pins), changelog, FEATURE-HISTORY, Phase 2 /
   Later backlog items with the clarify answers as *Decisions*, final whole-feature review and
   final visual review, closing report, fast-forward of `main`.

Translations (Q091, research D28): core texts (`salamand`) changed by an increment are
refreshed in that increment; the `gitclient` module's `.slt` files are created by the closing
change that turns the plug-in on - before that the module is not part of `build.cmd full`, so
every commit keeps the full build green (the purpose of Q091). `plugins.cfg` stays committed
`off` until then (D29).

# Implementation Plan: Git Client — the *New tab* page and a Help menu that offers only what exists

**Branch**: `452-git-client-new-tab-panel` | **Date**: 2026-12-05 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/452-git-client-new-tab-panel/spec.md`

## Summary

"+" (Ctrl+T, *File > New Tab*) adds a **New tab page**: a tab of its own showing the existing
start panel (open / clone / create / recent). A repository chosen on the page takes its place;
menu and key routes add their own tab (maintainer's answer). Every place that today shows the
"<folder> is not inside a Git repository." box shows the page for that folder instead, with a
folder line and the folder as the start of its dialogs (maintainer's answers). A recent entry
can be removed from the panel (context menu, Delete) - it is also the repository's saved
settings, so removal is refused for a repository open in a tab. *Git Client Help* / F1 / the
plug-in's help file go away; an inventory checks that every other offered item works.

The maintainer's decisions it follows (spec *Clarifications*, 2026-12-05): the page is a tab
of its own (Q1); menu / key routes open another tab (Q2); Ctrl+Shift+G outside a repository
shows the page (added with Q2); the page names the folder and starts its dialogs there (Q3);
the box is replaced everywhere (Q4); a recent entry can be removed, no *Clear List* (Q5).

Technical approach (research.md): the page is a **frame state** (`CGcNewTabPage`), not a tab
object - while it is active `Repo() == nullptr`, so every repository command and view behaves
as in the empty window. Requests carry the **page serial** so a choice made on the page (also an
asynchronous one: discovery, trust question, clone) lands on that page and nowhere else. The
strip mapping, the placement, the close target, the tab cycling and the focus after a removal
are pure rules in `src/common/salgitpage.h` with `saltests` checks.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI only; the plug-in's own widget layer (`gcwidgets`, `gcchrome`)
**Storage**: the plug-in's configuration (`CGcConfig::Recent`, saved through the core's plug-in
configuration, unchanged layout); removal only deletes an entry
**Testing**: `saltests` (`src/saltests/git452_tests.inc`); GUI probe on the hidden desktop
(`specs/452-git-client-new-tab-panel/probe/probe452.ps1`, both themes, negative control on the
before tree); source inventory `probe/inventory.py`; 449 / 451 probes as regression
**Target Platform**: Windows 11, x64
**Project Type**: desktop application plug-in (`src/plugins/gitclient`)
**Performance Goals**: opening the page is immediate (no Git call); removing an entry updates
the panel at once
**Constraints**: UTF-8 / WTF-8 names, a path is never cut (the folder line shortens only its
display; dialogs get the whole path); the plug-in ABI unchanged; nothing leaves the machine
**Scale/Scope**: ~8 source files of one plug-in, one new common header, ~8 new / ~4 removed UI
strings, translations for 8 languages

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | no new dependency; new header is header-only | pass |
| II Backward compatibility | the Git Client is unreleased (449/451 under `## [Unreleased]`); config layout unchanged; plug-in ABI unchanged (`SetHelpFileName` no longer called, `HelpForMenuItem` returns FALSE - both existing contract behaviours) | pass |
| III Incremental modernization | changes limited to the plug-in's tab / panel / open paths; command ids appended, none renumbered | pass |
| IV Windows commitment | WinAPI only | pass |
| V Plugin architecture | no interface change | pass |
| VI UI consistency | the page reuses the existing panel and the strip; the context menu uses `GcTrackMenu` (themed, Dark owner-drawn); no new dialog template | pass |

Post-design re-check: unchanged (no violation, no complexity table).

## Project Structure

### Documentation (this feature)

```text
specs/452-git-client-new-tab-panel/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/ui-behaviour.md     # states, routes, commands of the page (the UI contract)
├── contracts/page-rules.md       # salgitpage.h: the pure rules and their cases
├── research/                     # screenshots of today's state
├── probe/                        # probe452.ps1, inventory.py, results, shots
├── checklists/requirements.md
├── fix-log.md, closing-report.md
```

### Source Code (repository root)

```text
src/common/salgitpage.h                 # NEW pure rules (strip mapping, placement, close target, cycling, focus after removal)
src/saltests/git452_tests.inc           # NEW saltests of salgitpage.h; included by saltests.cpp
src/saltests/saltests.cpp               # include + run
src/plugins/gitclient/
├── gccmds.h        # CM_W_RECENT0 range, CM_W_REMOVERECENT; CM_HELP / CM_HELPF1 reserved
├── gcframe.h       # CGcNewTabPage Page; ShowPage / ClosePage / PageActive / ContextRepo; OpenPath(.., pageSerial)
├── gcframe.cpp     # tabs <-> strip, ActivateTab / CloseTab / OnTabsCommand, OpenPath (not a repo -> page), title, props, F1 accelerator gone
├── gccommands.cpp  # CM_NEWTAB -> page; panel commands; CM_CLOSETAB / CM_ESCAPE / CM_NEXTTAB on the page; help cases gone; recent removal
├── gcchrome.cpp    # CGcWelcome: heading, folder line, tooltip, context menu, Delete, own command ids, window text; Help menu; CmdEnabled
├── gcwidgets.h/.cpp# CGcTabItem.Page (icon); strip unchanged otherwise
├── gcdialogs.h/.cpp# GcNoRepoDialog removed; GcAddRepoTab / GcOpenWithSafeDir / GcCloneDialog / GcInitDialog carry the serial and start folder
├── gcconfig.h/.cpp # GcRepoForget
├── gitclient.cpp   # SetHelpFileName removed; HelpForMenuItem returns FALSE
├── gitclient.rh2, lang/lang.rc2   # strings added / removed
translations/<8 languages>/gitclient.slt (+ .origin), translations/ui-overrides.json (pins if needed)
CHANGELOG.md (Unreleased), specs/FEATURE-HISTORY.md
```

**Structure Decision**: one plug-in plus one header-only rule file under `src/common/` (rule:
pure decisions in a header with saltests).

## Design

### The page (data-model.md)

`CGcNewTabPage { bool Exists; int Pos; unsigned Serial; std::wstring Folder; int PrevTabId; }`
in `CGcFrame`; `PageActive()` = `Exists && Active < 0`; strip index = tab index shifted by the
page (`SalGitTabToStrip`). `NextPageSerial` counts from 1; 0 means "not from a page".

- **ShowPage(folder, serial)** (`+`, Ctrl+T, *New Tab*, a not-a-repository result): reuse the
  page that exists (any serial - FR-003 / FR-023) or create one at the end with a new serial;
  set or keep its folder (a "+" keeps the folder, a not-a-repository result sets it); remember
  `PrevTabId` (the repository tab active before, when the page was not active); leave the active
  repository tab like `ActivateTab` does (draft, amend saved); `Active = -1`; `ApplyView`; focus
  the panel; title "New Tab - Git Client".
- **ClosePage()** (Esc, ×, Ctrl+W, middle click, the tab menu): `SalGitPageCloseTarget` - the
  `PrevTabId` tab if it still exists, else the tab now at the page's position, else the last,
  else the empty window.
- **Leaving the page by selecting another tab**: the page stays, `Active` = that tab.
- **Choice on the page**: panel commands pass `Page.Serial`; `OpenPath(.., serial)`;
  `GcAddRepoTab` asks `SalGitPagePlace`: replace (insert at `Page.Pos`, remove the page,
  activate) / activate the open tab (and close the page when the serial matches) / append.
- **Restore** (`?restore`, interactive false): appended; activated only when nothing is active
  (`Active < 0 && !Page.Exists`), so the page opened by Ctrl+Shift+G stays active (edge case).

### The panel (`CGcWelcome`)

- Items carry their own commands: `CM_B_WELCOME_OPEN` / `CLONE` / `INIT`, `CM_W_RECENT0 + n`
  (n < 8) - each recent item stores the entry's path and identity at `Rebuild`.
- Heading: `IDS_L_WELCOME` when no repository tab exists, else `IDS_L_NEWTAB_HEADING`. Hint
  unchanged. The folder line above the actions when the page has a folder (icon +
  `IDS_E_NOTREPO`), tooltip with the whole path; recent items also get the whole path as tooltip.
- Window text = heading (+ newline + folder line): screen readers and the probe.
- Context menu (right click on a recent item, `WM_CONTEXTMENU` keyboard form on the focused
  recent item): *Remove from List* (`IDS_W_REMOVERECENT`), disabled for a repository open in a
  tab; Delete = the same; refused -> `MessageBeep`.
- Dialog starts: `CM_B_WELCOME_OPEN` -> picker start = page folder, else the parent of
  `ContextRepo()` (the active repository or the page's `PrevTabId` tab - where the "+" picker
  started before); `CM_B_WELCOME_INIT` -> `GcInitDialog(f, pageFolder, serial)`;
  `CM_B_WELCOME_CLONE` -> `GcCloneDialog(f, pageFolder, serial)` (parent field).
- The empty window's panel (no page) uses the same commands with serial 0 (another route): a
  repository is appended; a non-repository creates the page with the folder.

### Removed

- `GcNoRepoDialog` and its strings `IDS_G_INITHERE`, `IDS_G_OPENOTHER`.
- *Help > Git Client Help*, F1, `IDS_M_HELPCONTENTS`, `IDS_L_HELPMISSING`,
  `SetHelpFileName("gitclient.chm")`; `HelpForMenuItem` returns FALSE.

### New strings (English; translations by the two-stage refresh)

`IDS_L_NEWTAB_HEADING` "Open another repository", `IDS_W_REMOVERECENT` "&Remove from List",
`IDS_W_NOTREPO_TIP` (none needed: the tooltip is the path itself). Final list in fix-log
*Translations*.

### Probe seams (window properties of the frame)

`TcGit.Page` (0 none / 1 exists / 2 active), `TcGit.PagePos`, `TcGit.StripActive`,
`TcGit.WelcomeItems`, `TcGit.RecentCount`; the panel's window text; the frame's title.

## Risks and how the plan meets them

| Risk | Answer |
|---|---|
| A late result (clone, trust question) replaces a newer page | serial (R2), pure rule cases |
| A restored tab steals the page opened by Ctrl+Shift+G | restore activates only when nothing is active - page counts (pure rule case + probe row) |
| Removing the settings of an open repository, which writes them back | refused while open (FR-032), probe row |
| Removing the wrong entry after the list changed | the item keeps path + identity, not an index |
| A probe drives the maintainer's real repositories (451 trap) | neutralise `OpenTabs` and the recent list in the probe's registry backup / restore |
| Renumbered command ids break the negative control | ids appended only; `CM_HELP` / `CM_HELPF1` reserved |
| Esc closes the page while the user meant the error panel | error panel first, then the page |

## Complexity Tracking

None.

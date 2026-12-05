# Fix log - 452 Git Client: the *New tab* page, no not-a-repository box, recent removal, Help only what exists

Feature started by the maintainer in a session (not a backlog item): specify + clarify with the
maintainer (5 answers, spec *Clarifications*), then the rest autonomous by the rules of
`/tandem-backlog-implement` (run lock held by the session with branch
`452-git-client-new-tab-panel`, no backlog item to start / remove).

## Measurements before the change (HEAD `ae59d889` + spec commits, 2026-12-05)

Read in the code (the consumers enumerated with Grep):

| What | Where | Finding |
|---|---|---|
| "+" | `gcwidgets.cpp` `CGcTabs` WM_LBUTTONUP -> `GCN_TAB_NEW` -> `gcframe.cpp` `OnTabsCommand` -> `OnCommand(CM_NEWTAB)` | `gccommands.cpp` handles `CM_NEWTAB`, `CM_OPENREPO`, `CM_B_WELCOME_OPEN` alike: `GcPickFolder`, then `OpenPath` |
| Ctrl+T / *File > New Tab* | accelerator `CM_NEWTAB`, menu `IDS_M_NEWTAB` | same command as "+" |
| the start panel | `gcchrome.cpp` `CGcWelcome` (child `IDW_WELCOME`), shown by `ApplyView` when `Repo() == nullptr` | only the empty window; items `CM_OPENREPO` / `CM_CLONE` / `CM_INIT` / `CM_RECENT0+n` (n < 8) - the same command ids as the menu, so no route knows it came from the panel |
| not a repository | `gcframe.cpp` `OpenPath` completion `gdrNotRepo` -> `GcNoRepoDialog` (`gcdialogs.cpp`): `IDS_E_NOTREPO` + `IDS_G_INITHERE` / `IDS_G_OPENOTHER` / `IDS_P_CLOSE`; skipped for `?restore` | reached from Ctrl+Shift+G (`gitclient.cpp` `GC_MENUCMD_OPEN` -> `GcOpenWindow` -> `WM_GC_OPENPATH`), the folder picker, *Recent*, the panel |
| a recent entry | `gcconfig.h` `CGcConfig::Recent` = `std::vector<CGcRepoSettings>`; `GcRepoSettingsGet` reads a repository's settings from it; `GcRepoTouch` moves / inserts, cut to `Options.RecentSize` | the entry *is* the repository's settings (view, scope, pull mode, trust hash, ...); no code removes one |
| Help | `gcchrome.cpp` `BuildMenu`: `CM_HELP` *Git Client Help\tF1*; accelerator `VK_F1` -> `CM_HELPF1`; `gccommands.cpp`: `OpenHtmlHelp(HHCDisplayTOC)` else `IDS_L_HELPMISSING`; `gitclient.cpp`: `SetHelpFileName("gitclient.chm")`, `HelpForMenuItem` -> `OpenHtmlHelp(HHCDisplayContext, 0)` | no `.chm` anywhere in `build\` (find: none), none in `setup/` -> always "The help file is not installed." The core (`mainwnd3.cpp` WM_COMMAND in help mode) shows its own *Using Plugins* help when `HelpForMenuItem` returns FALSE |
| other commands | every `CM_*` of `gcchrome.cpp` / `gcframe.cpp` / `gcviews.cpp` / `gcwidgets.cpp` checked for a `case` (script in the session) | all handled except ranges / local menus handled by value (`CM_RECENT0+n`, `CM_TB_HIDE`, `CM_TB_SHOWALL`, `CM_B_FIRST..`) - to be confirmed by the inventory probe (US5) |

Build: `build.cmd` (incremental) at `d558631b` -> BUILD SUCCEEDED; the before tree copied to
`%TEMP%\tc452_before\Debug_x64` (no pdb / Intermediate) for the negative control of the probe.

## Analyze

Run 1: HIGH I1 - US1 scenario 7 / SC-007 asked the left tab to keep "selection, scroll", which
a switch between two repository tabs does not keep today (`ActivateTab` clears them, keeps the
draft, amend, view and focused commit): reworded to "as after switching between two repository
tabs". MEDIUM C1 - no probe row for FR-011 (the page never restored): RESTART added to T027.
LOW T1 (start panel / page - distinct terms, kept), LOW U1 (clone "page still exists" = the same
page instance, the plan's serial). Run 2: no CRITICAL / HIGH; the two LOW accepted.

## Decisions (implement)

## Findings fixed on the way

## Translations

## Probes

## Review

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

- **The page is a frame state, not a tab object** (`CGcNewTabPage` in `gcframe.h`: `Exists`, `Pos` =
  it sits before `Tabs[Pos]`, `Serial`, `Folder`, `PrevTabId`). While it is active `Active == -1`, so
  every `Repo()` consumer behaves as in the empty window (no repository command runs on the page);
  the strip shows it at `SalGitPageStrip(Pos)`; all index arithmetic is in the pure header
  `src/common/salgitpage.h` (saltests `git452_tests.inc`).
- **"A choice made on the page" is carried by a serial** (`Page.Serial`, a new one each time a page
  is created): the panel's own items carry `ActiveSerial()`, menu / key routes carry 0. The serial
  travels through `OpenPath` -> async discovery -> `GcAddRepoTab` / `GcOpenWithSafeDir` / the clone's
  and init's completions; only a result whose serial is still the page's replaces it
  (`SalGitPagePlace`). A late result of a page closed meanwhile appends a tab like a menu route.
- **The panel's items got their own commands** (`CM_B_WELCOME_OPEN` / `CLONE` / `INIT`, already in
  `gccmds.h`; new `CM_W_RECENT0` .. +19 = 40120, `CM_W_REMOVERECENT` after `CM_PROGRESS_SHOW`), so the
  menu's `CM_OPENREPO` / `CM_RECENT0+n` keep meaning "another tab". No id was renumbered;
  `CM_HELP` / `CM_HELPF1` stay as reserved values.
- **Where the placement is decided**: after the trust question (a modal box) - `GcAddRepoTab`
  re-reads the page and re-checks "already open" then.
- **Not a repository** (`gdrNotRepo`): `SalGitNotRepoAction` - a restore stays silent; a request of
  the page that is still shown gives that page the folder; any other route shows the page (the one
  that exists takes the folder, else a new one at the end of the strip). A result that arrives
  while a box or a menu is open is held until it ends (`HeldNotRepo`, like `HeldPaths`).
- **Recent removal** is refused (beep) for a repository open in a tab of this window; the menu's
  item is disabled then (`CmdEnabled(CM_W_REMOVERECENT)` = `CanRemoveFocused`, because
  `TrackPopupMenu` sends `WM_INITMENUPOPUP` to the frame, whose `UpdateMenu` sets every item's state).
  Limit (recorded, not a defect of this window): an entry of a repository open in *another* Git
  window comes back when that window closes (its `GcRepoTouch` at close) - the spec scopes the
  refusal to "this window".
- **Help**: `HelpForMenuItem` returns FALSE (the core shows its *Using Plugins* help in the help
  mode), `SetHelpFileName` removed; strings `IDS_M_HELPCONTENTS`, `IDS_L_HELPMISSING`,
  `IDS_G_INITHERE`, `IDS_G_OPENOTHER` removed (slots left free); new `IDS_L_NEWTAB_HEADING` 2412,
  `IDS_W_REMOVERECENT` 2414 in free slots of existing bundles.

## Findings fixed on the way

- **sev 4 - the progress strip could not be closed in a window without a repository** (pre-existing,
  449/451): the strip's commands (`CM_B_DETAILS`, `CM_B_COPYERROR`, `CM_B_CANCEL`, `CM_B_SHOWMSG`,
  `CM_PROGRESS_SHOW`, `CM_B_CLOSEPANEL` / `CM_ESCAPE`) and `CM_NEXTTAB` / `CM_PREVTAB` sat after
  `if (repo == nullptr) return;` in `OnCommand`: a failed clone in the empty window left its error
  strip up for good. Moved into the first switch; probe row EMPTY-STRIP (strip 4 -> 0). Found because
  Ctrl+Tab and Esc did nothing on the page (rows CTRL-TAB, ESC).
- **sev 3 - the context menu's *Remove from List* was enabled for an open repository** (new code,
  first probe run): the frame's `WM_INITMENUPOPUP` reset the state the panel had set; fixed in
  `CmdEnabled` (row RECENT-REFUSED: state 1 = grayed).
- **sev 2 - focus left on the hidden start panel** after a page was replaced by a repository:
  `ActivateTab` moves the focus to the view's list when it sits on a hidden child.
- **Environment (not the product): the user profile folder is itself a Git working tree**
  (`%USERPROFILE%\.git`): every fixture under `%TEMP%` is inside it, so "not a repository" could
  not be reproduced there (Git found the profile's repository; `GIT_CEILING_DIRECTORIES` is filtered
  out of the plug-in's Git environment by design, `gcprocess.cpp`; a `subst` drive resolves back).
  The probe takes its fixture `C:\tc452_probe` (the first of `%TEMP%`, the system drive, the
  repository's drive that lies outside every repository) and removes it afterwards. Reported to the
  maintainer; the profile's repository is theirs and was not touched.

## Inventory (US5, T025 / T026)

`probe/inventory.py` (static, from the sources) -> `probe/inventory.md`: 141 offered commands (menu
bar, Recent menu, toolbar and its menu, bands, list headers, message-banner buttons, context menus,
the start panel and its menu, accelerators) each have a handler; 54 shortcuts shown in item texts
each are the command's accelerator (documented exceptions: *Alt+F4* = Windows, *Ctrl+A* = the
lists' own key, *Ctrl+Shift+C* = `CM_FOCUSCOMMIT` by the 449 contract `ui-layout.md` keys table
"Commit (focus the commit box)", *Ctrl+C* on *Copy SHA* = `CM_COPY` forwarding in History); the
start panel's hint names Ctrl+Shift+O (accelerator), *File > Recent Repositories* (menu) and
Ctrl+Shift+G (the main window's hot key of *Plugins > Git Client > Open Git Window*); no string or
code of the module mentions a help file or F1; `HelpForMenuItem` returns FALSE; the three
*Plugins > Git Client* items have handlers. **0 failures.** Negative control: the same script on
the HEAD sources (`probe/inventory_before.md`) - 17 failures (the F1 item without an accelerator,
the two help strings, 13 help code references, `HelpForMenuItem`). Ids defined but offered nowhere
(pre-existing, harmless): `CM_COPYFILES`, `CM_B_SORT`, `CM_B_LFSINSTALL`, `CM_B_RELOAD`,
`CM_TB_SETTINGS`, the reserved `CM_HELP` / `CM_HELPF1`. The page's hint (`IDS_L_NEWTAB_HINT`, added
after the UX review) is checked the same way (Ctrl+Shift+G = the main window's hot key).

## Translations (module `gitclient`, stop-rules §2.13)

- Entries: 7 new strings (`IDS_L_NEWTAB_HEADING`, `IDS_L_NEWTAB_HINT`, `IDS_W_REMOVERECENT`,
  `IDS_W_OPENINTAB`, `IDS_W_OPENSUB_HERE`, `IDS_W_CLONESUB_HERE`, `IDS_W_INITSUB_HERE`); 4 removed
  (`IDS_M_HELPCONTENTS` 1110, `IDS_L_HELPMISSING` 2411, `IDS_G_INITHERE` 2658, `IDS_G_OPENOTHER`
  2659 - gone from all eight `.slt` files). No existing English text changed.
- Template exported with `src\vcxproj\build_langs.cmd --export-templates --module gitclient`; dry
  run: 7 unique gaps, ~375 chars per language; real merge `--formality prefer_more --budget 4000`:
  **3,032 DeepL characters**, 0 validation failures, 0 controls re-laid out (no dialog changed).
- Read back in all eight languages. **31 pins** (29 first, then six shortened or added after review round 2) (`translations/ui-overrides.json`, `gitclient`,
  `_feature_452` notes): "open in a tab" is a state, every engine wrote the imperative ("open in a
  tab!"); the panel's subtitles keep the style and terms of the existing ones (de *Registerkarte*,
  hu *lerakat* / *lap*, sk *zložka*), the formal register (hu *Kezdje*, ro *Alegeți* / *Începeți*);
  de "into a new folder inside this one" read "inside this repository".
- `python -m translate.slt --verify`: round-trip byte-exact for every file (306 files);
  `build.cmd full`: BUILD SUCCEEDED (22 modules x 8 languages).

## Probes

All through `toolsun_on_hidden_desktop.ps1`, fixture `C:	c452_probe`, the program's
configuration backed up and restored by the probe, the saved Git Client tabs neutralised.

- `probe/probe452.ps1` on the final build: **Light 35 PASS, 0 FAIL, 4 NOT DRIVEN**
  (`result_light.txt`), **Dark the same** (`result_dark.txt`). Earlier runs of this session:
  `result_light_r1..r3.txt` (the defects the rows found are in *Findings fixed on the way*).
- Negative controls: the build of `main` (`%TEMP%	c452_before`) - 30 FAIL of the 34 rows it had
  then (`result_before_light.txt`), F1 alone 1 FAIL - the "help file is not installed" box
  (`result_before_f1.txt`); RECENT-EMPTY-MENU fails on the build with round 2's Recent fix taken
  out (`result_neg_recentmenu.txt`); the inventory 17 failures on the HEAD sources.
- NOT DRIVEN (person checks, the release checklist): MOUSE-PAINT (the real mouse), HELP-MODE
  (Shift+F1 in the main window), NARRATOR, DPI-HC.
- Regression on the final build: 449 I1 39 PASS, I2 20, I3 18 (+2 NOT DRIVEN), I4 20, 451 Light
  26 PASS (+5 NOT DRIVEN) - 0 FAIL each (`regress_*.txt`). I1's HISTORY-TIME (Debug, limit
  1000 ms) read 1011 / 1101 ms in an early run and 1008 ms once later; the build of `main` reads
  876 / 937 ms and the final build 916 / 837 ms on the same machine (`timing_449_i1_*.txt`) - a
  cold cache in a Debug build, not this feature (451 recorded the same).
- Two runs refused at first ("tandemcommander.exe already runs" - an instance outside the run);
  the run script now waits for no instance before each probe. One rerun was invalid: a restored
  source kept its old time stamp and the incremental build did not compile it - found by the
  probe (RECENT-EMPTY-MENU failed), the file touched and the set run again.

## Regression checks

- `saltests`: 289,012 checks, 0 failed (451: 288,958).
- `python tools/check_encoding.py --strict`: TOTAL 0; `build.cmd full`: BUILD SUCCEEDED, 0
  compiler warnings; `python -m translate.slt --verify`: round-trip byte-exact (306 files);
  `tools/test_bin_help.py`: OK.

## Review

### Round 1 - refute-first code review (independent agent, read-only)

No crash, no null dereference. Findings and what was done:

1. **sev 5 - Remove from List could remove another entry**: the item index was taken before
   `GcTrackMenu`; a restore ending under the menu (`GcRepoTouch` -> `UpdateTabs` -> `Rebuild`)
   moved the entries. Fixed: the entry's path is kept and found again after the menu.
2. **sev 5 (pre-existing, easier to hit with the page) - a middle / right click on the strip could
   act on two tabs**: the loops went on after the notification re-laid the strip out. Fixed: one
   tab, then return.
3. **sev 4 - the keyboard context menu on x64**: `lParam == -1` misses `MAKELPARAM(-1, -1)`
   zero-extended. Fixed with `GET_X_LPARAM` / `GET_Y_LPARAM`; probe row RECENT-CONTEXT-X64 posts
   `0x00000000FFFFFFFF`.
4. **sev 3 - a "not a repository" result under a box or a menu replaced the tab the question was
   about**: held in `HeldNotRepo` until the box ends (timer 10, like `HeldPaths`); the page's strip
   menu closes the page only when its serial is unchanged.
5. **sev 3 - closing the last repository tab into the page left the keyboard on a hidden list**:
   the panel gets the focus.
6. **sev 2 - "already open" after the trust question left the page open** and **7. sev 2 - an
   active tab was activated again** (filters / selection cleared): one helper
   `GcActivateOpenTab` for both checks; an active tab is not activated again.
8. **sev 2 - *File > Initialize* of the page's folder left the folder line**: cleared when the
   initialized folder is the page's (`SalNameOrderEqualCI`).
9. **sev 1 - documentation drift**: the fix-log said "after the active tab" (the code and the
   contract: at the end); `page-rules.md` lacked `sgplNone`; the header's parameter name.
10. Translations owed - done (above).

### Round 1 - UX / UI review with screenshots (independent agent, read-only)

Nothing blocking (highest 5). Findings and what was done:

1. **sev 5 - the page's items were not read by a screen reader** (the panel is painted by the
   program; the old box was fully accessible): the panel's window text is now the focused item
   ("Create a repository..., Start tracking the files of this folder with Git"), then the heading
   and the folder line, and a focus move raises `EVENT_OBJECT_NAMECHANGE`. A full list
   `IAccessible` stays out of scope; Narrator itself is a person check (NARRATOR row).
2. **sev 4 - the empty window's hint did not fit the page** (it sent the user to routes that add
   another tab): the page has its own hint `IDS_L_NEWTAB_HINT`.
3. **sev 4 - the folder line came too late and Enter no longer created the repository**: the line
   sits right under the heading in place of the hint; on a page for a folder *Create* has the
   focus (the old box's default) and the three subtitles say they start from the folder.
4. **sev 4 - Remove from List forgets the repository's settings without a question**: kept as the
   spec decided (no question, like other recent lists); the spec's *Assumptions* line that named
   only "view settings and trust" corrected to the full list.
5. **sev 3 - open repositories were not marked**: "open in a tab" on their row (and in the text a
   screen reader reads) - why *Remove from List* is off.
6. **sev 3 - three "+" side by side**: the page's tab has no icon.
7. **sev 3 - the rows jumped half a row after a removal and a click could hit the row that was
   hot before**: the rows keep their place until a resize; a click hit-tests its own point; `Hot`
   is reset when the items change.
8. **sev 2 - two headings, one with a period**: the page always says "Choose a repository for
   this tab"; "No repository is open." only in the empty window.
9. **sev 2 - the folder line had its own alignment**: icon centred on the rows' icons, text where
   theirs starts.
10. **sev 2 - tooltips repeated visible paths**: only for a shortened path.
11. **sev 2 - Home / End**: added.
12. sev 2 - closing a lone page leaves the empty window: no change (as designed).
13. **sev 2 (pre-existing) - *Repository > Git LFS* and *Actions > Resolve Conflicts* led to lists
    of grayed items**: a submenu whose items are all disabled is grayed (MENU-STATE checks the LFS
    submenu). The duplicate *Command Log* / *Options* entries in two menus stay (449 design).
14. Translations owed - done.

### Round 2 - refute-first review of the round-1 fixes (independent agent, read-only)

Nothing blocking; it could not refute: the window text (nothing else reads `IDW_WELCOME`'s text,
the 449 / 451 probes match only buttons), the dark menus, `HeldNotRepo` vs `HeldPaths` order and a
window closing with held items, `KeepTop` after a resize / DPI change, the fonts of the badge and
the cut flags, `GcActivateOpenTab`'s strip refresh, the index arithmetic of a removal, the strings
(exactly the module's ids in every `.slt`, one accelerator in the menu). Findings and what was done:

1. **sev 3 - *File > Recent Repositories* could be grayed for good**: it is filled only when it
   opens, so after another window added the first entry its stale "(empty)" item grayed it and it
   could never open again. The submenu is never grayed by the walk (it shows "(empty)" itself).
2. **sev 3 - a row ran its command on a release without a press** (a double click on the title
   bar that maximizes the window, a drag from another row): a row runs only when the left button
   went down and up on it (`Pressed` + capture, cleared on `WM_CAPTURECHANGED`).
3. **sev 2 - the toolbar's context menu was grayed on the page and in the empty window**
   (`CM_TB_HIDE` / `CM_TB_SHOWALL` went through the repository part of `CmdEnabled`): both have
   their own state. **The same walk re-enabled a context menu's own items** (ids 1, 2, 100 + i are
   not the frame's commands - the commit options' *skip hooks* came back for an untrusted
   repository, pre-existing): items below `CM_NEWTAB` keep the state their menu's code set.
4. **sev 2 - creating a repository in a parent folder left the page saying its folder is not in
   a repository**: the folder line goes when the page's folder is the new repository's folder or
   lies inside it (`GcFolderIsWithin`: component by component, `SalNameOrderEqualCI`, never a byte
   prefix).
5. **sev 2 - long subtitles were cut on the panel (de, fr, hu, es) with no way to read them**: a
   shortened action row shows its whole subtitle in a tooltip too; six pins shortened to the
   length of the module's existing subtitles.
6. **sev 1 - the hover vanished whenever the strip was laid out again** (a background tab
   finished): `Rebuild` keeps `Hot` / `Pressed` when the rows are unchanged.
7. **sev 1 - focus**: going back to a page keeps the row the user was on (only a new page or a new
   folder starts at the top / at *Create*); the last repository tab closing into the page keeps
   the page's focus; a removal on a hidden panel keeps no top.

### Round 3 - refute-first review of the round-2 fixes (independent agent, read-only)

Nothing blocking; it could not refute: no menu depended on the frame for its small ids
(`CmdChecked` returned -1 for them, their code sets the same state; the diff window's menus are
owned by another window), the toolbar menu's ids reach no other path, capture is released before
the command runs (modal dialogs fine), a double click no longer runs a row twice (`CS_DBLCLKS`: the
second press is `WM_LBUTTONDBLCLK`), kept `Hot` / `Pressed` with unchanged rows, the focus rows of
the probe, the tooltips, the translations' register and length. Findings and what was done:

1. **sev 4 (pre-existing, more common with the page) - the window menu (Alt+Space) was grayed**:
   the frame's `WM_INITMENUPOPUP` walked the system menu too and `CmdEnabled(SC_CLOSE ...)` is
   false without a repository - Close, Move, Size grayed on the page and in the empty window. The
   window menu (`HIWORD(lParam)`) is not walked, and the walk leaves ids from 0xF000 alone.
2. **sev 2 - the probe's Recent check passed on the round-1 code** (the list was not empty):
   new row RECENT-EMPTY-MENU - every tab closed, every entry removed on the panel, the submenu
   enabled with "(empty)" inside; negative control: the build with the walk recursing into it again
   (`result_neg_recentmenu.txt`).
3. **sev 1 - a press held while the page closed by the keyboard** could run a row of the hidden
   panel on release: `WM_SHOWWINDOW(FALSE)` drops the press and the capture; a release on a
   hidden panel runs nothing.
4. **sev 1 - `GcFolderIsWithin` compared the folders as typed** ("c:/a", a relative path): both
   are made full with `GetFullPathNameW` first.
5. **sev 1 - the `_feature_452` note named a pin that was changed** (hu): corrected.


# Research - 452 Git Client: the *New tab* page

All findings are read at `d558631b` (main + this feature's spec). Code references by function
name (line numbers move).

## R1. How the *New tab* page is represented

- **Decision**: a state of the frame, not a tab object. `CGcFrame` gets one `CGcNewTabPage Page`
  (exists, position among the repository tabs, serial, folder, the tab that was active before).
  While the page is the active tab, `Active == -1` and `Repo()` returns `nullptr`, exactly as in
  the empty window.
- **Rationale**: every repository code path (refresh, watchers, background fetch, runs, drafts,
  `SaveOpenTabs`, `AnyBusy`, `TabById`, the 451 progress windows) iterates `Tabs` and uses
  `Repo()`; a fake `CGcTabRepo` would have to be skipped in each of them. With `Repo() ==
  nullptr` every repository command is already disabled and every view hidden (`CmdEnabled`,
  `ApplyView`, `UpdateToolbar`, `UpdateStatusBar`, `UpdateBanner`) - FR-012 for free.
- **What must learn the difference** between "the page is active" and "the empty window": the
  tab strip (one more item, its position), `ActivateTab` (leaving the page), `CloseTab` (the
  page's neighbour), `CM_NEXTTAB` / `CM_PREVTAB`, `CM_CLOSETAB`, `CM_ESCAPE`, `UpdateTitle`,
  `CGcWelcome` (heading, folder line), and `GcAddRepoTab`'s rule "a restored tab becomes active
  only in an empty window" (`f->Active < 0` today - with the page active it must stay the page).
- **Alternatives**: a `CGcTabRepo` with an `IsPage` flag (rejected: ~40 iteration sites); a
  separate child window per page (rejected: one panel design, FR-004).

## R2. Where a repository opens: the origin of the request

- **Decision**: the request carries the page's **serial** (0 = not from the page). The panel's
  items get their own command ids (`CM_B_WELCOME_OPEN` / `CLONE` / `INIT` exist and are unused
  today; new `CM_W_RECENT0..+19`), so a menu or key route never looks like the page.
  `OpenPath(request, interactive, pageSerial)`; the serial travels through the asynchronous
  discovery, the ownership dialog (`GcOpenWithSafeDir`), the trust question (`GcAddRepoTab`),
  the clone (its completion) and the create dialog (`GcInitDialog`).
- **Placement** (pure rule `SalGitPagePlace`, R7): a repository already open → activate its tab,
  and when the request came from the page that still exists with the same serial, close the
  page; else from the page (same serial) → insert at the page's position and remove the page;
  else → append (interactive: activate it; a restore: activate only when nothing is active - the
  page counts as active).
- **Why a serial and not a flag**: discovery, a clone and the trust question take time; the page
  may be closed and a new one opened meanwhile. A repository asked for on one page never
  replaces a later page.
- **Alternatives**: "whatever the active tab is when the result comes" (rejected: a clone that
  finishes after the user moved to another tab would replace nothing or the wrong thing).

## R3. A folder that is not inside a repository

- **Decision**: `GcNoRepoDialog` is removed. `OpenPath`'s `gdrNotRepo` result calls
  `ShowPageFor(folder, pageSerial)`: the page of that serial still exists → it gets the folder
  and is activated; otherwise (a menu, a key, the main window, the empty window's panel) → the
  page is created at the end (or the existing one reused) with the folder, activated. A
  `?restore` request stays silent (unchanged).
- The folder line reuses `IDS_E_NOTREPO` ("%s is not inside a Git repository.") - the same
  words as the removed box. `IDS_G_INITHERE` and `IDS_G_OPENOTHER` are used only by the box
  (Grep) and are removed; `IDS_P_CLOSE` stays (progress window).
- The page with a folder starts its dialogs there: *Open* -> `GcPickFolder(start = folder)`,
  *Create* -> `GcInitDialog(folder)`, *Clone* -> the parent field = folder.
- The empty window's own panel (no tab at all) is "another route": a not-a-repository choice on
  it creates the page (the window then has one tab, the page with the folder line).

## R4. Removing a recent entry

- **Decision**: `GcRepoForget(identity, path)` in `gcconfig.cpp` removes the entry under the
  config lock (same matching as `GcRepoTouch`: `GcSameRepo`), then the frame posts
  `gmrSaveConfig`, rebuilds the panel and the *Recent* menu. Refused (beep) when a tab of the
  window holds that repository (`GcSameRepo` against each tab's identity / top level) - an open
  tab writes its settings back on its next change (`GcRepoTouch` when a setting of the tab changes, `GcSaveRepoSettings`, and for every tab at the window's close - the entry would reappear).
- The panel item remembers the entry's path and identity at `Rebuild`, and the command acts on
  that, never on an index into a list that may have changed.
- Context menu: right click on a recent item, the Menu key / Shift+F10 on the focused one
  (`WM_CONTEXTMENU` with `lParam == -1`); Delete on the focused recent item. The three actions
  have no menu (FR-033).
- Focus after removal: pure rule `SalGitFocusAfterRemove(index, countBefore, actions)`.

## R5. Help

- **Decision**: remove *Help > Git Client Help* and its separator handling, the F1 accelerator,
  the `CM_HELP` / `CM_HELPF1` cases, `SetHelpFileName("gitclient.chm")`, and make
  `HelpForMenuItem` return FALSE (the core then shows its own *Using Plugins* help, its usual
  behaviour for a plug-in without help - `mainwnd3.cpp`). Strings `IDS_M_HELPCONTENTS` and
  `IDS_L_HELPMISSING` are removed (no other user, Grep).
- **The enumerators `CM_HELP` and `CM_HELPF1` stay as reserved values** (commented): removing
  them would renumber every command after them, and the probe library reads the ids from the
  current `gccmds.h` - a negative control against the old binary would then send wrong
  commands (one of them could be a push). New ids are appended only.
- The Help menu then reads *Git Documentation*, *Git LFS Documentation*, separator, *About Git
  Client* (FR-040).

## R6. Heading, hint, tab label, title

- Empty window (no repository tab): heading "No repository is open." (unchanged) - also when the
  page is the only tab (still true).
- Page while repository tabs are open: a new heading `IDS_L_NEWTAB_HEADING`
  "Open another repository" (no "none is open" claim); the hint `IDS_L_WELCOMEHINT` stays
  (every part of it is true in both states).
- The tab label and the window title use the existing `IDS_L_TAB_NEW` "New Tab" (the "+"
  tooltip's text, *File > New Tab*): title "New Tab - Git Client".
- The page's tab icon: `IDR_GCI_ADD` (the "+" icon), so it never looks like a repository.
- The folder line: an information icon and `IDS_E_NOTREPO` with the folder, shortened by
  `DT_PATH_ELLIPSIS` when it does not fit (the recent items already do so), the whole path in a
  tooltip; the dialogs receive the whole path (never the shortened text).
- The page's child window text (`CGcWelcome`) is set to the heading plus the folder line: what
  a screen reader reads for the window, and the probe's way to read the line.

## R7. Pure rules (src/common/salgitpage.h + saltests)

- `SalGitStripItems(tabs, pageExists, pagePos)` / `SalGitStripToTab` / `SalGitTabToStrip`: the
  strip's items with the page inserted at its position; mapping both ways.
- `SalGitPagePosAfterClose(pagePos, closedIndex)` / `...AfterInsert`.
- `SalGitPagePlace(...)`: the placement decision of R2 (inputs: already-open index, origin
  serial, page exists, page serial, interactive / restore, something active).
- `SalGitPageCloseTarget(...)`: the tab shown after the page closes - the tab that was active
  before it if it still exists, else the tab now at the page's position, else the last, else the
  empty window.
- `SalGitStripCycle(...)`: Ctrl+Tab / Ctrl+Shift+Tab over the strip, the page included.
- `SalGitFocusAfterRemove(...)`: the recent item focused after a removal.

## R8. The probe

- The existing seams (window properties `TcGit.*`, the frame's title, the child ids,
  `WM_COMMAND` with the command ids parsed from `gccmds.h`, Ctrl+Shift+G through `Tc449`'s key
  state technique to the main window's panel) drive almost everything. New properties:
  `TcGit.Page` (0 none, 1 exists, 2 active), `TcGit.PagePos`, `TcGit.ActiveStrip` (the active
  strip index), `TcGit.WelcomeItems` (panel items), `TcGit.RecentCount`.
- The folder picker (`GcPick`, IFileOpenDialog) is driven by typing the folder into its *Folder*
  edit and pressing *Select Folder*; if the hidden desktop refuses it, the row is NOT DRIVEN and
  the same route is driven through `?open` with the folder posted by `WM_GC_OPENPATH`.
- The Help menu and the menu-bar inventory are read across the process with `GetMenu` /
  `GetMenuItemCount` / `GetMenuStringW` / `GetMenuItemID` (menu handles are global USER
  objects).
- The inventory (FR-050..053) combines a source check (every command id of every menu, toolbar,
  band and context menu has a handler; every shortcut shown in a string matches an accelerator)
  done by `probe/inventory.py`, with the probe's live dump of the menu bar and running the
  non-destructive items (dialogs opened and cancelled, view toggles, links not followed - the
  probe never opens a browser: `CM_GITDOCS` / `CM_LFSDOCS` are checked by their handler and
  URL string).
- NOT DRIVEN (no input desktop): a real right click / Menu key on the panel (driven by
  `WM_CONTEXTMENU` messages instead), Narrator, 150 % DPI, High Contrast, Ctrl+Shift+G on the
  maintainer's desktop.

## R9. Compatibility and public claims

- The Git Client is not released yet (449 / 451 are under `## [Unreleased]`): the change of the
  "+" behaviour needs no opt-in (constitution II, baseline 0.1.0).
- No network change, no new stored data (an entry of the recent list can now be removed - less
  data): `PRIVACY.md` unchanged. No plug-in interface change (the plug-in stops calling
  `SetHelpFileName`; `HelpForMenuItem` returns FALSE - both are existing behaviours of the
  interface).

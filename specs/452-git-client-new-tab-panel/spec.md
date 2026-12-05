# Feature Specification: Git Client — the *New tab* page ("+", a folder outside a repository) and a Help menu that offers only what exists

**Feature Branch**: `452-git-client-new-tab-panel`
**Created**: 2026-12-05
**Status**: Draft — specify Q1 and clarify Q2–Q5 answered by the maintainer (2026-12-05); ready for `/speckit-plan`
**Input**: User description: "Podivej se do ./temp/gc/ jsou tam dva obrazky: new.png - toto je panel, ktery je zobrazeny, kdyz neni otevren zadny repozitar. CHci prepracovat funkci pridani repozitare/tabu. Nyni kdyz kliknu na tlacitko + (plus), tak se otevre vyber adresare pro pridani repozitare, chci, aby se pri kliknuti na + otevrel prave tento panel, ze ktereho muzu vybrat novy repozitar, ale i klonovat, vytvorit novy uplne nebo otevrit historicky ze seznamu. Dale obrazek help.png. Napoveda neexistuje, tato polozka v menu tedy nedava smysl, odstranit. A provest kontrolu, aby byly pouze polozky, ktere existuji." — extended in clarify: "a navic se podivej do ./temp/gc/new_popup.png - kdyz otevru Git Client CTRL+SHIFT+G v adresari, kde neni repozitar, tak toto nezobrazuj - ale misto toho zobraz prave zase tento panel s novou kartou, ze ktereho muzu otevrit nove, klonovat, vytvorit, atd.."

## How to read this specification

- **What it is.** Changes to the Git Client window (feature 449):
  1. **"+" opens a *New tab* page.** The "+" button of the repository tab strip (and *File >
     New Tab*, Ctrl+T) adds a tab of its own showing the **start panel** — the panel the window
     shows today when no repository is open (`research/start-panel-today.png`): open a
     repository from a folder, clone one, create one, or reopen a recent one. Today "+" goes
     straight to a folder picker, so cloning, creating and the recent list cannot be reached
     from it.
  2. **A folder outside a repository leads to the *New tab* page, not to a message box.**
     Ctrl+Shift+G in such a folder (and every other route that finds a folder is not a
     repository) shows the *New tab* page naming that folder and starting its dialogs there,
     instead of the message "<folder> is not inside a Git repository."
     (`research/no-repo-dialog-today.png`).
  3. **A recent entry can be removed** from the panel's list.
  4. **The Help menu loses *Git Client Help*** (F1) (`research/help-menu-today.png`), because
     no help file exists; every other item, shortcut, button and hint of the Git Client is
     checked to lead to something that exists.
- **What was measured in the tree (2026-12-05, commit `ae59d889`).**
  - "+", *File > New Tab* and Ctrl+T run the same command as *File > Open Repository...*
    (Ctrl+Shift+O): a folder picker, then the repository opens in a new tab (or its open tab is
    activated).
  - The start panel exists only as the window's empty state (no tab at all). Its heading is
    "No repository is open."; it offers *Open a repository...*, *Clone a repository...*,
    *Create a repository...* and up to 8 recent repositories (the configuration keeps up to
    20).
  - Every route that opens a folder (Ctrl+Shift+G / *Plugins > Git Client > Open* from a panel,
    the folder picker of *Open Repository*, *File > Recent Repositories*, the panel's recent
    items) ends, for a folder that is not inside a repository, in one message box: "<folder> is
    not inside a Git repository." with *Create a Repository Here...* (the create dialog with the
    folder), *Open Another Folder...* (the folder picker) and *Close*. Tabs restored at the start
    skip such a folder silently.
  - A recent entry is not just a path: it holds the repository's saved settings (view, branch
    scope, remote branches and tags shown, order, pull mode, stash before pull, sign-off, push
    after commit, protected branches, large-file exceptions, and the hash of the untrusted
    configuration the user accepted). Nothing can remove an entry today; a new one pushes the
    oldest out beyond the configured size.
  - *Help > Git Client Help* and F1 ask the program to open `gitclient.chm`. No such file is
    built, installed or shipped (no `.chm` at all in the build output, none in the installer),
    so the user always gets "The help file is not installed." The same file is asked for by
    the help of the plug-in's own items in the main window's *Plugins > Git Client* menu.
  - Every other command of the menu bar, the toolbar and its menu, the tab menu and the lists'
    menus has a working handler; *Git Documentation* and *Git LFS Documentation* open public
    pages (`git-scm.com/doc`, `git-lfs.com`); *About Git Client* opens the About dialog. The
    check owed by this feature (User Story 5) confirms this on the build and covers the
    shortcuts shown in menus and the hint text, not only the handlers.

## Clarifications

### Session 2026-12-05

- Q: Where does the start panel appear after "+"? → A: **As a tab of its own, a *New tab* page**
  (like a browser's new-tab page): "+" adds a tab labelled *New tab* showing the start panel;
  choosing a repository on it turns that tab into the repository's tab; Esc or the tab's ×
  closes it and the previously active tab is shown again. (Not chosen: the panel over the
  active tab's content without a tab; a drop-down under "+".) *(asked in specify)*
- Q: When the *New tab* page is active and the user opens a repository another way (*File > Open
  Repository...*, *File > Recent Repositories*, the menu's *Clone* / *Create*, Ctrl+Shift+O),
  does it take the page's place or open in another tab? → A: **Another tab**: only a choice made
  on the page itself takes its place; menu and key routes add their own tab and the *New tab*
  page stays in the strip.
- Added by the maintainer with that answer: **Ctrl+Shift+G in a folder that is not inside a
  repository shows the *New tab* page instead of the message "<folder> is not inside a Git
  repository."** with *Create a Repository Here...* / *Open Another Folder...* / *Close*.
- Q: Does the *New tab* page shown by Ctrl+Shift+G outside a repository name that folder and use
  it? → A: **Yes**: a line above the actions says the folder is not inside a Git repository;
  *Create a repository...* has the folder filled in, *Open a repository...* starts its picker in
  it, *Clone a repository...* offers it as the parent folder; the folder belongs to that *New
  tab* page only and is gone when the page is closed or used.
- Q: Should every other place that shows the "<folder> is not inside a Git repository." message
  (a folder picked in *Open a repository...* from the menu, Ctrl+Shift+O or the page; a recent
  repository whose folder is no longer a repository) show the *New tab* page with the folder
  line instead? → A: **Yes, everywhere**: the message box is removed from the Git Client; a
  choice made on the page stays on that page, which gains the folder line; a menu or key route
  activates the existing *New tab* page or creates one.
- Q: Can the user remove one entry from the recent repositories on the panel? → A: **Yes**: the
  item's context menu (right click, the Menu key, Shift+F10) offers *Remove from List*, and
  Delete on the focused item does the same; only the entry goes, never the folder; *File >
  Recent Repositories* shows the shortened list. (Not chosen: also *Clear List*; not at all.)
  Consequence measured in the tree: the entry **is** the repository's saved settings, so
  removing it forgets them, the accepted untrusted configuration included — FR-030 says so and
  keeps it out of reach for a repository open in a tab.

## User Scenarios & Testing *(mandatory)*

### User Story 1 — "+" offers every way to add a repository (Priority: P1)

A user has one or more repositories open in the Git window and wants another one. They click
"+" at the end of the tab strip. A *New tab* page appears with the start panel: open a
repository from a folder, clone a repository, create a repository, or pick one of the recent
repositories. They pick one, and the *New tab* page becomes that repository's tab.

**Why this priority**: it is the request; today cloning, creating and the recent list cannot be
reached from "+" at all.

**Independent Test**: with two repositories open, click "+": a *New tab* tab appears at the end
of the strip with the three actions and the recent list; click a recent repository that is not
open: the *New tab* tab becomes that repository's tab, at the same position, active; the two
earlier tabs are unchanged.

**Acceptance Scenarios**:

1. **Given** the window has open repository tabs, **When** the user clicks "+", **Then** a tab
   labelled *New tab* is added at the end of the strip and is active, showing *Open a
   repository...*, *Clone a repository...*, *Create a repository...* and the recent
   repositories; no folder picker opens.
2. **Given** the *New tab* page is active, **When** the user picks a recent repository that is
   not open, **Then** the repository opens in that tab's place (same position) and is active.
3. **Given** the *New tab* page is active, **When** the user picks a recent repository that is
   already open in another tab, **Then** that tab becomes active, the *New tab* page closes,
   and no second tab of the same repository is created.
4. **Given** the *New tab* page is active, **When** the user chooses *Open a repository...* and
   picks a folder of a repository, **Then** it opens in the page's place (or its open tab is
   activated and the page closes).
5. **Given** the *New tab* page is active, **When** the user chooses *Clone a repository...* or
   *Create a repository...* and finishes the dialog, **Then** the new repository opens in the
   page's place.
6. **Given** the *New tab* page is active, **When** the user cancels the folder picker, the clone
   dialog or the create dialog, **Then** the page is still shown and nothing else changed.
7. **Given** the *New tab* page is active, **When** the user closes it without choosing (Esc,
   the tab's ×, Ctrl+W), **Then** the tab closes and the window shows the tab that was active
   before, with its state as after switching between two repository tabs (view, commit message
   and amend, the focused commit, a running operation).
8. **Given** the window has repository tabs, **When** the user presses Ctrl+T or chooses *File >
   New Tab*, **Then** the same happens as for "+".
9. **Given** a *New tab* page exists, **When** the user clicks "+" (or Ctrl+T) again, **Then**
   the existing *New tab* page is activated; the strip never holds two.
10. **Given** a *New tab* page exists, **When** the user clicks another tab, **Then** that tab is
    shown and the *New tab* page stays in the strip, unchanged, until it is closed or used.
11. **Given** the window has repository tabs, **When** the user presses Ctrl+Shift+O or chooses
    *File > Open Repository...*, **Then** the folder picker opens directly, as today.
12. **Given** the *New tab* page is active, **When** the user opens a repository through *File >
    Recent Repositories*, *File > Open Repository...* (Ctrl+Shift+O), the menu's *Clone* or
    *Initialize*, **Then** the repository opens in an additional tab and the *New tab* page
    stays in the strip.

---

### User Story 2 — a folder outside a repository leads to the *New tab* page (Priority: P1)

A user is in a folder of the main window that is not a Git repository and presses
Ctrl+Shift+G. Instead of a message box saying the folder is not a repository, the Git window
shows the *New tab* page; a line names the folder, and *Create a repository...* would create
the repository right there, *Open a repository...* starts browsing there, *Clone a
repository...* clones into it. The same page, with the same line, appears wherever the Git
Client finds that a folder the user asked to open is not a repository.

**Why this priority**: added by the maintainer in clarify; the message box is a dead end that
duplicates what the page offers.

**Independent Test**: point a panel of the main window at `C:\Users` and press Ctrl+Shift+G: the
Git window shows the *New tab* page with the line about `C:\Users`, and no message box;
*Create a repository...* shows `C:\Users` as the folder.

**Acceptance Scenarios**:

1. **Given** a panel of the main window shows a folder that is not inside a Git repository and
   no Git window is open, **When** the user presses Ctrl+Shift+G, **Then** the Git window opens
   with the *New tab* page active and no message "... is not inside a Git repository." appears.
2. **Given** the Git window is open (with or without a *New tab* page), **When** the user presses
   Ctrl+Shift+G in the main window at a folder outside a repository, **Then** the Git window
   comes to the front with the *New tab* page for that folder active (the existing page reused;
   never a second).
3. **Given** the *New tab* page was shown for `C:\Users`, **Then** it says that `C:\Users` is not
   inside a Git repository; **When** the user chooses *Create a repository...*, **Then** the
   dialog has `C:\Users` filled in as the folder; *Open a repository...* starts its picker in
   `C:\Users`; *Clone a repository...* has `C:\Users` as the parent folder.
4. **Given** the *New tab* page was opened by "+", **Then** it shows no folder line and its
   dialogs start where they start today.
5. **Given** the *New tab* page is active, **When** the user chooses *Open a repository...* on it
   and picks a folder that is not inside a repository, **Then** the same page stays active and
   shows the folder line for that folder; no message box appears.
6. **Given** repository tabs are open, **When** the user picks, through *File > Open
   Repository...* (Ctrl+Shift+O) or *File > Recent Repositories*, a folder that is not inside a
   repository, **Then** the *New tab* page with that folder's line is shown (the existing one
   activated, or a new one) and no message box appears.
7. **Given** the *New tab* page shows a folder line, **When** a repository takes the page's place
   or the page is closed, **Then** the folder is forgotten; a later "+" shows the page without
   the line.

---

### User Story 3 — removing a recent repository from the list (Priority: P2)

The recent list on the panel holds a repository the user no longer wants there (moved, deleted,
a one-off clone). They right-click it (or press Delete on it) and choose *Remove from List*; it
disappears from the panel and from *File > Recent Repositories*. The folder is not touched.

**Why this priority**: answered in clarify; the panel becomes the main way to reach recent
repositories, and the list can otherwise only grow.

**Independent Test**: with three recent repositories, none open, focus the second on the panel
and press Delete: the list shows two, focus is on the next one, *File > Recent Repositories*
shows two, the folder still exists; open that folder again: it is back at the top of the list
with default settings.

**Acceptance Scenarios**:

1. **Given** the panel lists recent repositories, **When** the user right-clicks one (or presses
   the Menu key / Shift+F10 on the focused one), **Then** a context menu offers *Remove from
   List*.
2. **Given** a recent repository is focused on the panel and not open in a tab, **When** the user
   chooses *Remove from List* or presses Delete, **Then** the entry disappears at once from the
   panel and from *File > Recent Repositories*, focus moves to the next item (or the previous
   one at the end), and the folder is unchanged on disk.
3. **Given** a recent repository is open in a tab of this window, **When** the user opens its
   context menu, **Then** *Remove from List* is disabled; Delete on it beeps and changes nothing.
4. **Given** an entry was removed, **When** the user opens that repository again, **Then** it
   opens with default settings, and a repository with untrusted configuration asks again as at
   its first open.

---

### User Story 4 — the Help menu offers no help that does not exist (Priority: P1)

A user opens the *Help* menu. They see only items that work: *Git Documentation*, *Git LFS
Documentation* and *About Git Client*. *Git Client Help* is gone, F1 no longer reports a
missing help file, and no other place of the Git Client promises it.

**Why this priority**: an item that always fails ("The help file is not installed.") looks like
a broken installation; it is part of the request.

**Independent Test**: open the *Help* menu: three items, no *Git Client Help*, no stray
separator at its top or bottom; press F1 in the Git window: no message about a help file.

**Acceptance Scenarios**:

1. **Given** the Git window is open, **When** the user opens *Help*, **Then** it lists *Git
   Documentation*, *Git LFS Documentation*, a separator, and *About Git Client* — no *Git
   Client Help* and no empty or doubled separator.
2. **Given** the Git window is active, **When** the user presses F1, **Then** no message about a
   missing help file appears, and nothing else happens.
3. **Given** the main window's *Plugins > Git Client* menu, **When** the user asks for help on
   one of its items, **Then** the Git Client does not try to open a help file of its own.

---

### User Story 5 — every offered item leads to something that exists (Priority: P2)

The maintainer wants the Git Client to offer nothing dead: every menu item, toolbar button,
context-menu item, keyboard shortcut shown next to an item, and every hint naming a place or a
key, leads to a function that exists and works on the build.

**Why this priority**: the request's last part ("provést kontrolu, aby byly pouze položky,
které existují"); the measurement found one dead item (help), so the rest is a check with a
recorded result.

**Independent Test**: the recorded check lists every item of the menu bar (all submenus), the
toolbar and its menu, the tab menu (repository tab and *New tab* page), the lists' menus, the
start panel and its context menu, the *Plugins > Git Client* menu of the main window and the
keys named in menus and hints, each with its result on the build; none fails.

**Acceptance Scenarios**:

1. **Given** the build of this feature, **When** each item of the inventory is invoked in a
   state where it is enabled, **Then** it starts a function (a dialog, a view change, an
   operation, a page) and never a "not installed / not available" message.
2. **Given** an item shows a keyboard shortcut, **When** the user presses that shortcut where
   the item is enabled, **Then** the same function starts.
3. **Given** a hint text names a menu path or a key (for example the start panel's "pick one
   from File > Recent Repositories", "Ctrl+Shift+O", "Ctrl+Shift+G in a panel"), **When** the
   user follows it, **Then** the named item or key exists and does what the hint says.
4. **Given** the check finds a dead item other than help, **Then** the item is removed (or fixed
   when the fix is severity ≤ 5 and inside this feature) and recorded in the fix-log; a larger
   finding goes to the backlog's *Inbox*.

---

### Edge Cases

- **No recent repositories** (fresh configuration or all removed): the panel shows the three
  actions without the *Recent repositories* section, as the empty window does today.
- **The last recent repository is removed**: the *Recent repositories* section disappears and
  focus goes to the last action.
- **A recent repository whose folder no longer exists** (deleted, drive gone): choosing it gives
  the same error as today's *File > Recent Repositories*, and the page stays. A recent folder
  that still exists but is no longer a repository shows the folder line (FR-024).
- **A recent repository already open in a tab**: listed like the others; choosing it activates
  its tab and closes the *New tab* page.
- **A long operation runs in the active tab** (451) while the user clicks "+": the page opens;
  the running operation and its progress window are unaffected; the progress window is shown
  only while its tab is active (451's rule).
- **A clone started from the page** runs with its progress (451) and, when finished, opens its
  repository in the page's place if the page still exists, else in a new tab; switching to
  another tab while the clone runs does not cancel it.
- **The last repository tab is closed** (no *New tab* page): the window shows the start panel as
  its empty state, as today; the heading "No repository is open." stays true there.
- **The *New tab* page is the only tab and the user closes it**: the window shows the empty
  state (the start panel without a tab, heading "No repository is open.").
- **The panel on a *New tab* page while repositories are open**: its heading must not say "No
  repository is open." — it is false then. The heading and the hint fit each use (the wording is
  the plan's).
- **Saved open tabs**: a *New tab* page is not a repository and is not saved or restored; a saved
  tab whose folder is no longer a repository is skipped silently at the start, as today.
- **Ctrl+Shift+G in a folder outside a repository when no Git window is open yet**: the window
  opens with the *New tab* page; the saved repository tabs (option *Restore tabs*) are restored
  next to it as at any start, and the *New tab* page stays the active tab while they load.
- **Opening a repository from outside** (Ctrl+Shift+G in a repository's folder, *Plugins > Git
  Client*) while a *New tab* page exists: the repository opens in a new tab as today; the *New
  tab* page stays.
- **Repository commands while the *New tab* page is active** (menu bar, toolbar, keys): behave
  as in the empty window — disabled, no action on a repository of another tab.
- **Ctrl+Tab / Ctrl+Shift+Tab** cycle through the *New tab* page like any tab.
- **Keyboard only**: "+" is reachable as today; the page takes focus when it opens; arrow keys,
  Enter and Space work as in the empty window; Esc closes the page; Delete and the Menu key work
  on a recent item.
- **Light, Dark and High Contrast; 100 % and 150 % DPI**: the page, its folder line and its
  context menu look like the rest of the Git window in each theme and scale.
- **Many open tabs**: "+" stays reachable and the page opens the same way.
- **A path that is long or contains unusual characters** in the folder line or a recent item:
  shown whole or shortened at a whole character with the full path available (tooltip), never
  cut into a different path; the dialogs receive the full path.

## Requirements *(mandatory)*

### Functional Requirements

**The *New tab* page**

- **FR-001**: Clicking "+" in the tab strip MUST add a tab of its own, labelled *New tab*, at the
  end of the strip, active, showing the start panel — whether or not repositories are open — and
  MUST NOT open a folder picker.
- **FR-002**: *File > New Tab* and Ctrl+T MUST do the same as "+".
- **FR-003**: At most one *New tab* page exists; "+" (or Ctrl+T) with one present MUST activate
  it.
- **FR-004**: The start panel MUST offer *Open a repository...*, *Clone a repository...*,
  *Create a repository...* and the recent repositories, with the same texts, icons, order and
  limit as the empty window's panel; there MUST be one panel design for the empty window and
  the *New tab* page.
- **FR-005**: A repository chosen on the *New tab* page (any of the four ways) MUST take the
  page's place and position and be active; a repository already open in another tab MUST
  activate that tab and close the page; a repository MUST never get a second tab.
- **FR-006**: Cancelling the folder picker, the clone dialog or the create dialog started from
  the page MUST leave the page shown and change nothing else.
- **FR-007**: Closing the *New tab* page without a choice (Esc, ×, Ctrl+W) MUST return to the
  previously active tab with its state unchanged; closing it when it is the only tab MUST show
  the empty window.
- **FR-008**: A repository opened while the *New tab* page is active by a route other than the
  page itself (menu bar, keys, the main window) MUST open in its own new tab (or activate its
  open tab); the *New tab* page MUST stay in the strip unchanged.
- **FR-009**: *File > Open Repository...* and Ctrl+Shift+O MUST keep opening the folder picker
  directly.
- **FR-010**: The panel's heading and hint MUST be true in each state they are shown in: "No
  repository is open." only when none is open.
- **FR-011**: A *New tab* page MUST NOT be saved among the open tabs restored at the next start.
- **FR-012**: The tab menu of a *New tab* page MUST offer only what applies to it (closing it),
  never repository commands; while it is active, repository commands of the menu bar, toolbar
  and keys MUST be disabled as in the empty window.
- **FR-013**: The page MUST be fully usable by keyboard (focus on open, arrows, Enter / Space,
  Esc to close, Delete and the Menu key on a recent item) and expose its items to screen readers
  at least as the empty window's panel does today.

**A folder outside a repository**

- **FR-020**: Opening the Git Client from a panel of the main window (Ctrl+Shift+G, *Plugins >
  Git Client > Open*) at a folder that is not inside a Git repository MUST show the *New tab*
  page for that folder — in a newly opened Git window as its active tab, in an open Git window
  as its *New tab* page (the existing one reused, never a second) — and bring the window to the
  front.
- **FR-021**: A *New tab* page shown for a folder MUST name the folder in one line above the
  actions (it is not inside a Git repository) and MUST use it as the starting folder: *Create a
  repository...* has it filled in as the folder to create in, *Open a repository...* starts its
  folder picker in it, *Clone a repository...* has it as the parent folder.
- **FR-022**: A *New tab* page opened by "+" MUST show no folder line, and its dialogs start
  where they start today.
- **FR-023**: A later route that shows the page for another folder MUST replace the folder of the
  one *New tab* page; the folder MUST be forgotten when the page is closed or a repository takes
  its place, and MUST never be saved.
- **FR-024**: Wherever the Git Client finds that a folder the user asked to open is not inside a
  Git repository (the main window, the folder picker of *Open a repository...* from the menu,
  Ctrl+Shift+O or the page, *File > Recent Repositories*, the page's recent items), it MUST show
  the *New tab* page for that folder instead of a message box: a choice made on a *New tab*
  page keeps that page and gives it the folder line; any other route activates the existing
  *New tab* page with that folder, or creates one.
- **FR-025**: The message box "<folder> is not inside a Git repository." with *Create a
  Repository Here...* / *Open Another Folder...* / *Close* MUST no longer exist; its strings
  that nothing else uses MUST be removed. Tabs restored at the start stay silent: a saved tab
  whose folder is no longer a repository is skipped without a page.
- **FR-026**: Other outcomes of opening a folder keep their current handling (a folder that does
  not exist, Git not found, a repository owned by another user, untrusted configuration).

**Recent repositories**

- **FR-030**: Each recent repository on the panel MUST offer *Remove from List* in its context
  menu (right click, the Menu key, Shift+F10), and Delete on the focused recent item MUST do the
  same, without a question. It removes the entry and the repository's settings saved with it
  (the next open uses the defaults and asks about untrusted configuration again); it never
  touches the folder.
- **FR-031**: After a removal the panel (in every place it is shown) and *File > Recent
  Repositories* MUST show the list without the entry at once, and focus MUST move to the next
  recent item, else the previous one, else the last action.
- **FR-032**: For a repository open in a tab of this window, *Remove from List* MUST be disabled
  and Delete MUST beep and change nothing, because the open tab keeps and saves its settings.
- **FR-033**: The three actions (*Open*, *Clone*, *Create*) MUST offer no context menu command.

**Help**

- **FR-040**: The *Help* menu MUST NOT contain *Git Client Help*; its remaining items are *Git
  Documentation*, *Git LFS Documentation* and *About Git Client*, with no leading, trailing or
  doubled separator.
- **FR-041**: F1 in the Git window MUST NOT report a missing help file (the key does nothing in
  the Git window).
- **FR-042**: The Git Client MUST NOT ask the program to open a help file of its own anywhere,
  including help on its items in the main window's *Plugins* menu.
- **FR-043**: No user-visible string, hint or tooltip of the Git Client MUST mention a Git
  Client help file or F1 help; strings that only served the removed item MUST be removed
  (translations refreshed in the same change).

**Only items that exist**

- **FR-050**: Every item of the Git Client's menu bar, toolbar and toolbar menu, tab menus, the
  lists' and panes' context menus, the start panel and its context menu, and the main window's
  *Plugins > Git Client* menu MUST lead to a function that exists and works on the build when
  the item is enabled.
- **FR-051**: Every keyboard shortcut shown next to an item MUST start that item's function.
- **FR-052**: Every hint text naming a menu path or a key MUST name one that exists.
- **FR-053**: The inventory of the check (every item, its route, its result) MUST be recorded in
  the feature's folder.

### Key Entities

- **Start panel**: the list of ways to add a repository — three actions and up to 8 recent
  repositories (name + path) — with a heading, a hint and, on a page shown for a folder, the
  folder line.
- **New tab page**: a tab without a repository showing the start panel; at most one; never
  saved; optionally carries the folder it was shown for, forgotten when the page is closed or
  used.
- **Recent repository**: a repository the user opened before, kept in the Git Client's
  configuration (up to 20; the panel shows the first 8) together with that repository's
  settings; removing the entry removes both.
- **Repository tab**: one open repository in the Git window; saved and restored at the next start.
- **Offered item**: anything the Git Client offers to click or press — menu item, button, key,
  hint — with the function it leads to.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: From a window with open repositories, every one of the four ways (open a folder,
  clone, create, recent) is reachable from "+" in at most 2 clicks; today only the folder is.
- **SC-002**: Reopening a recent repository from "+" takes 2 clicks ("+", the repository); today
  it takes 3 through *File > Recent Repositories*.
- **SC-003**: Creating a repository in a folder outside one, starting from Ctrl+Shift+G in that
  folder, takes the same number of steps as today (one choice, then the create dialog with the
  folder filled in), with no message box on the way.
- **SC-004**: 0 routes of the Git Client show the "<folder> is not inside a Git repository."
  message box; today 4 do.
- **SC-005**: 0 items of the Git Client lead to a "not installed" or "not available" message on
  the build; today 2 do (*Git Client Help*, F1), plus help for the *Plugins* menu items.
- **SC-006**: 100 % of the inventory of offered items is checked and recorded with a result; 0
  fail.
- **SC-007**: Opening the *New tab* page and closing it without a choice leaves the tab active
  before it as a switch between two repository tabs does: the same view, commit message, amend,
  focused commit and running operation.
- **SC-008**: Removing a recent entry takes 1 key (Delete) or 2 clicks (right click, *Remove
  from List*) and never changes anything on disk.

## Assumptions

- The start panel's actions, texts, icons, order and the 8-item recent limit stay as today;
  added are the folder line, the recent items' context menu, and a heading / hint that fit the
  *New tab* page.
- *File > Open Repository...* (Ctrl+Shift+O) stays a direct folder picker for users who know
  where the repository is; only the "new tab" routes ("+", Ctrl+T, *File > New Tab*) change, and
  the outcome "not a repository" now leads to the page.
- Clone and create keep their dialogs and their progress (451); the feature changes where they
  start from and which folder they start with.
- Removing a recent entry asks nothing, like removing an item from a recent list elsewhere in
  Windows; what is lost are the repository's saved settings (view, scope, order, pull mode, stash
  before pull, sign-off, push after commit, protected branches, large-file exceptions) and its
  accepted trust, which return to their safe defaults when the repository is opened again; no
  file changes (corrected after the UX review of the implementation).
- F1 is left without a function in the Git window; the main program's own F1 and its help are
  out of scope.
- The main program's help source has a page about the Git Client
  (`help/src/hh/salamand/plugins_gitclient.htm`); it is not built or shipped today and is not
  changed by this feature.
- No new network communication and no new stored data (the recent list only shrinks):
  `PRIVACY.md` needs no change.
- New and removed UI strings go through the two-stage `.slt` refresh in the same change
  (project rule 084); the Czech wording of the new heading / hint / folder line / *Remove from
  List* follows the style of the panel's existing Czech texts.
- The check of offered items (User Story 5) and the scenarios use the hidden-desktop probes of
  449 / 451 (with the saved tabs neutralised, 451's trap); rows that need a real keyboard or
  Ctrl+Shift+G in the main window on the maintainer's desktop are recorded as NOT DRIVEN and
  owed to a person.

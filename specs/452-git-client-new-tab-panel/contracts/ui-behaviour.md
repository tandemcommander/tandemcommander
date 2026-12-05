# UI contract - the *New tab* page (452)

Binding for the implementation, the probe and the review. FR numbers from spec.md.

## Routes and where they lead

| Route | Page exists? | Result |
|---|---|---|
| "+", Ctrl+T, *File > New Tab* | no | page created at the end, active (FR-001/002) |
| same | yes | that page activated, its folder kept (FR-003) |
| panel item on the page: recent / Open / Clone / Create -> a repository | - | replaces the page at its position, active (FR-005); already open elsewhere -> that tab active, page closed |
| panel item on the page -> folder not inside a repository | - | same page stays / becomes active, folder line for that folder (FR-024) |
| panel item -> cancelled dialog / picker | - | nothing changes (FR-006) |
| menu / keys (*Open Repository*, Ctrl+Shift+O, *Recent*, *Clone*, *Initialize*) -> a repository | any | appended new tab (or its open tab), page untouched (FR-008) |
| menu / keys / main window / empty window's panel -> not a repository | no | page created at the end with the folder, active (FR-020/024) |
| same | yes | that page gets the folder, active (FR-023) |
| Ctrl+Shift+G / *Plugins > Git Client > Open* in a repository folder | any | as today: its tab appended or activated |
| restore of saved tabs at start | any | appended; activated only when nothing is active (the page counts as active) |
| a saved tab no longer a repository | - | skipped silently (FR-025) |
| Esc on the page | - | error panel shown -> it closes; else the page closes (FR-007) |
| ×, middle click, Ctrl+W, tab menu *Close Tab* on the page | - | the page closes; target: the tab active before it, else the tab at its position, else the last, else the empty window |
| Ctrl+Tab / Ctrl+Shift+Tab | - | cycle over the strip, the page included |

## The page's look

- Strip: label `IDS_L_TAB_NEW` ("New Tab"), icon `IDR_GCI_ADD`, tooltip the same label.
- Title: "New Tab — Git Client".
- Panel heading: `IDS_L_WELCOME` when no repository tab exists, else `IDS_L_NEWTAB_HEADING`.
- Folder line (page with a folder): information icon + `IDS_E_NOTREPO` with the folder,
  `DT_PATH_ELLIPSIS`, tooltip with the whole path. No line on a page opened by "+".
- Window text of the panel: heading, and the folder line on a second line.

## Recent entries

- Right click on a recent item, Menu key / Shift+F10 on the focused one: menu *Remove from
  List*; disabled when the repository is open in a tab of this window.
- Delete on the focused recent item: the same; refused -> beep.
- After removal: panel and *File > Recent Repositories* rebuilt; focus -> next recent item, else
  previous, else the last action; configuration saved.

## Commands while the page is active

Repository commands disabled as in the empty window; enabled: *New Tab*, *Open Repository*,
*Recent*, *Clone*, *Initialize*, *Close Tab* (closes the page), *Close Window*, *Options*,
*Sidebar*, *Toolbar labels*, *Detect Git*, *Command Log*, *Git / LFS Documentation*, *About*.

## Help

*Help* menu = *Git Documentation*, *Git LFS Documentation*, separator, *About Git Client*. F1
does nothing in the Git window. `HelpForMenuItem` returns FALSE. No `SetHelpFileName`.

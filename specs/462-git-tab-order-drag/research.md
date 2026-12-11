# Research: 462 Git Client tab order, *New Tab* last, drag and drop

## R1 — Why *New Tab* ends up leftmost (code reading; measured in the fix-log)

- **Finding**: `CreateFrame` calls `ShowPage(nullptr)` before any request (459), so the page is
  created with `Page.Pos = Tabs.size() = 0`. Opened for a folder outside a repository, the page
  gets the folder and stays (`SalGitPagePlace`: a restore never replaces a page with a folder);
  every restored tab is `push_back`ed (`sgplAppendQuiet`) - after the page. `Page.Pos` stays 0.
- **Decision**: the page's position is not stored any more; it is always `Tabs.size()`
  (`CGcFrame::PagePos()`). The 452 mapping functions keep their signatures (pagePos = tabs).
- **Alternatives**: move the page to the end after each insertion (keeps a mutable position that
  every route must fix - rejected, the defect class stays).

## R2 — Is the last session's set of tabs kept? (verification asked by the maintainer)

- **Finding**: `SaveOpenTabs` writes the strip's tabs into the in-memory configuration at every
  open and close and at `WM_DESTROY`; 459 keeps tabs still being restored (`PendingRestores`).
  The configuration reaches the registry when the program saves it: `CPluginData::Unload` saves
  the plug-in's configuration before it unloads when *Save configuration on exit* is on
  (`plugins1.cpp`), and the program's own save. `gmrSaveConfig` is a no-op (the save request is
  only a marker). So within one program run the set is kept; across a restart it is kept when
  the configuration is saved - the program's general rule (spec *Assumptions*).
- **Finding (defect)**: the restores are posted all at once and run on workers (`GcAsync`); each
  tab is added when its lookup ends - **the order after a restart is the order of the lookups'
  ends**, not the saved order. With drag and drop the user would see it at once.
- **Decision**: ranks (R3). Verified by the probe with the 455 slow-git wrapper making the first
  repository's lookup the slowest (before: FAIL expected; after: PASS).

## R3 — Ordered restore

- **Decision**: the frame keeps the saved list of the start (`SessionOrder`); a tab added while
  restores are pending and named in it gets `Rank` = its index (restore requests always; other
  routes only during the restore - the panel's repository takes its saved place). Insertion index
  = `SalGitRestoreInsertAt(ranks, n, rank)`: before the first tab whose rank is higher or absent;
  a tab without a rank is appended. `SaveOpenTabs` merges the pending restores by the same rule.
- **Rationale**: deterministic, independent of timing; a tab opened during the start by the user
  (no rank) stays after the restored ones, like a new tab.
- **Alternatives**: serialize the restores (one lookup at a time - slower start, one slow network
  repository delays all); restore placeholders first (a tab without a repository - a new state
  every command would have to handle; rejected).

## R4 — The active tab after a restore (maintainer: the last active)

- **Decision**: `OpenTabsActive` (DWORD) saved with `OpenTabs`: the active repository tab's index;
  with the page active, the tab the page was opened from (`Page.PrevTabId`), else 0. At the start
  without a route of the window's own (no `openPaths`), the wanted tab is `SessionOrder[active]`.
  Placement override `SalGitRestorePlace`: while waiting for the wanted tab, other restores are
  quiet (inserted before the page, the page stays); the wanted tab replaces the start page only if
  that very page (serial) is still active and has no folder; if the wanted tab's restore ends
  without a tab, the leftmost restored tab is activated and the start page dropped (same
  condition). Any user action that changes the active tab or page ends the waiting implicitly
  (the start page is no longer active).
- **Alternatives**: activate the first arrival then switch (flicker, FR-009); wait for all
  restores (a slow repository delays everything).

## R5 — Drag mechanics

- **Decision**: `SetCapture` at the press on a repository tab (outside its close box); drag starts
  when |dx| > `SM_CXDRAG` or |dy| > `SM_CYDRAG` with `MK_LBUTTON`; only with ≥ 2 repository tabs.
  The strip keeps `DragFrom` (item index) and `DragSlot` (visual slot); `Relayout` places the items
  in visual order. Slot rule `SalGitDragSlot(widths in visual order, slot, maxSlot, x)`: move left
  while the pointer is left of the left neighbour's middle, right while right of the right
  neighbour's middle - after a move the passed neighbour's middle shifts away from the pointer, so
  it cannot oscillate. `maxSlot` = last repository item (the page is the last item and is
  excluded). Release: `WM_GC_TABMOVE(from, to)` posted to the frame (WM_COMMAND carries one index).
  Cancel: Esc (the frame's `CM_ESCAPE` asks the strip first - the keyboard focus is not on the
  strip), `WM_CAPTURECHANGED`, `WM_CANCELMODE`, or `Relayout` with another item count.
- **Rationale**: the standard Win32 drag pattern; no OLE drag and drop (in-strip only, spec).
- **Alternatives**: an insertion marker only (less clear feedback); a floating image of the tab
  (more code, no added value at this size).

## R6 — Probe observability

- **Decision**: the strip's window text = the items' titles joined by `" | "` (a screen reader's
  name of the painted control - the 452 approach of the start panel); a message
  `GC_TABS_ITEMRECT` (WM_USER + 1 on the strip) returns `MAKELRESULT(left, right)` of a strip
  item, `-1` outside; `TcGit.TabActiveIdx` is the existing `TcGit.StripActive`. The probe drives the
  drag by posting `WM_LBUTTONDOWN` / `WM_MOUSEMOVE(MK_LBUTTON)` / `WM_LBUTTONUP` to the strip.
- **Limits**: a real pointer (hover, cursor, a real capture loss to another program) is a
  person's check.

# Research: Git Client — the window always has a tab

## R1. Where the tab-less state comes from (measured at a479276a, by reading the code)

- `CGcFrame::CreateFrame` shows the window, starts `OpenPath` for each requested folder
  (asynchronous discovery) and posts the restores of the last session; until one ends, `Active ==
  -1` and no page exists: the empty window.
- `CGcFrame::ClosePage`: `SalGitPageCloseTarget(prev, pos, 0) == -1` → `ShowNoRepoView()`.
- `CGcFrame::CloseTab`, `wasActive && Tabs.empty()` without a page → `ShowNoRepoView()`.
- No other place removes the last tab or the page (`Tabs.erase` only in `CloseTab`; `DropPage` in
  `ClosePage` and in `GcAddRepoTab` / `GcActivateOpenTab`, which then add or activate a tab).

**Decision**: create the page in `CreateFrame` before any request; `ClosePage` posts `WM_CLOSE`
when no tab would remain; `CloseTab` calls `ShowPage(nullptr)` for the last tab.
**Alternatives**: create the page only when a request ends without a tab — needs a count of the
requests under way and every failure route (Git missing, ownership refused, discovery error,
dialog cancelled); rejected: the always-present page holds the invariant by construction.

## R2. A repository arriving while the page is the only tab

Today `SalGitPagePlace` makes a request of another route `sgplAppendActivate` (a new tab, the page
stays, 452 FR-008) and a restore `sgplAppendQuiet` (behind the page). With the page as the
start state, Ctrl+Shift+G in a repository would leave "New Tab" beside it, and a start with saved
tabs would show the page in front of them.

**Decision**: the page that is the only tab is the window's empty state: an interactive request
of any route takes its place (`sgplReplacePage`); a restore takes it only when the page has no
folder line (the page shown for a folder stays active while the restores come behind it, 452's
edge case). With repository tabs open nothing changes.
**Alternatives**: give the start's requests the page's serial — misses the menu routes after the
last tab closed and the restores.

## R3. Closing the window from the page

`WM_CLOSE` runs `CanClose(true)` (the question about running operations) and waits for a menu or a
box (rule of 143). `ClosePage` posts it and leaves the page: a refused close keeps the page.
The tab menu's *Close Tab* already re-checks the page's serial after the menu.

## R4. "+" off

`CGcTabs` paints "+" with `GcDrawIcon(dc, IDR_GCI_ADD, ...)`; the toolbar paints a disabled button
with the same function's `disabled` argument. A `PlusOff` member: no hover, the click ignored, the
icon drawn disabled, the tooltip `IDS_L_TAB_NEW_OPEN`. `UpdateTabs` (run on every change of the
active tab or the page) sets it and calls `Relayout`, which sets the tooltips. `CmdEnabled
(CM_NEWTAB)` returns `!PageActive()`; the menu walk grays *File > New Tab*; Ctrl+T reaches
`OnCommand`, which returns for a disabled command without a repository.

## R5. The heading of the lone page

452 used "No repository is open." + `IDS_L_WELCOMEHINT` only in the empty window and the page's
heading / hint everywhere else. With the empty window gone, the page shows its own heading and
hint everywhere (spec clarification); `IDS_L_WELCOME` and `IDS_L_WELCOMEHINT` are no longer shown
and are removed (2421 and 2422 sit in a bundle 2416–2431 that keeps other strings: no re-key).

## R6. The saved open tabs during the start (finding of the measurement)

`SaveOpenTabs` writes the top levels of `Tabs`; `WM_DESTROY` calls it. The restores run
asynchronously (`WM_GC_OPENPATH` `?restore`, `OpenPath`, `OpenPathDone`), so a close before they
end saved only the tabs restored so far — the others were lost from the next start. Reachable
before through Alt+F4; now one Esc on the page for a folder closes the window during the restore.
Severity 4 (a session's tab list lost, the repositories untouched; reachable in a second) → fixed
in this feature (stop-rules rule 11).

**Decision**: `PendingRestores` (the folders posted by `CreateFrame`); `OpenPathDone` removes a
restore's folder whatever its outcome; `SaveOpenTabs` writes the tabs and then the pending folders
not already among them (compared by the file system's rule, `SalNameOrderEqualCI` on UTF-8, as
`TabOfRepo` does).

---
title: Git Client: the window always has a tab; closing a lone New Tab page closes it
type: improvement
status: in-progress
severity: 4
area: git-client
source: manual
who: agent
created: 2026-12-09
updated: 2026-12-09
verified: 2026-12-09 a479276a
effort: M
feature: 459
related: []
depends-on: []
reason: -
---

# Git Client: the window always has a tab; closing a lone New Tab page closes it

## Problem

Feature 452 left the Git Client with two almost identical states without a repository: the
*New Tab* page (a tab in the strip, the start panel) and the "empty window" (no tab, the same
start panel, only another heading and hint). Ctrl+Shift+G in a folder outside a repository
shows the page; closing it (Esc, ×, Ctrl+W) leaves the empty window, which looks the same - the
close seems to do nothing and the user has to close the window separately. And "+" while the
page is active does visibly nothing (at most one page, FR-003), with no feedback; "+" on a page
that was shown for a folder keeps the folder line (against FR-022's "a page opened by + shows no
folder line").

## Evidence

At commit `e43c615c`:

- `src/plugins/gitclient/gcframe.cpp` `CGcFrame::ClosePage` - `SalGitPageCloseTarget(prev, pos,
  Tabs.size())` returns -1 with no repository tab, then `ShowNoRepoView()` shows the empty
  window ("the empty window").
- `gcframe.cpp` `CGcFrame::CloseTab`, branch `wasActive && Tabs.empty()` - the last repository
  tab closed without a page: the empty window.
- `src/plugins/gitclient/gccommands.cpp` `case CM_NEWTAB` -> `ShowPage(nullptr)`; `ShowPage`
  reuses an existing page and keeps `Page.Folder` (comment "the one that exists keeps its
  folder").
- `specs/452-git-client-new-tab-panel/spec.md` FR-003, FR-007, FR-022; `fix-log.md` review
  round 1, finding 12 (sev 2, "closing a lone page leaves the empty window: no change (as
  designed)").

## Expected

- The window has no tab-less state: with no repository tab it always shows the *New Tab* page
  (start without restored tabs, after the last repository tab closes, Ctrl+Shift+G outside a
  repository).
- Closing the *New Tab* page when it is the only tab (Esc, ×, Ctrl+W, its tab menu) closes the
  Git Client window.
- Closing the last repository tab keeps the window and shows the *New Tab* page.
- At most one *New Tab* page; while it is active "+" (and *File > New Tab*, Ctrl+T) is grayed,
  the "+" tooltip says a New Tab is already open; when the page exists elsewhere in the strip,
  "+" activates it as today.
- "+" always shows the page without the folder line; the folder line stays only for the routes
  that found a folder outside a repository (Ctrl+Shift+G, a picked or recent folder).

## Decisions

- No "empty window without a tab": with no repository open the window always shows the New Tab page (start without restored tabs, after the last repository tab closes, Ctrl+Shift+G outside a repository) - two near-identical states made closing the page look like doing nothing (2026-12-09)
- Closing the New Tab page when it is the only tab (Esc, ×, Ctrl+W) closes the Git Client window - the convention of tabbed windows (Explorer, Windows Terminal, browsers) (2026-12-09)
- Closing the last repository tab does not close the window; it shows the New Tab page - a user closing a repository often wants another one (2026-12-09)
- At most one New Tab page stays; while it is active "+" (and File > New Tab / Ctrl+T) is grayed with the tooltip "A New Tab is already open"; when it exists elsewhere in the strip "+" activates it as today - "+" must never do visibly nothing (2026-12-09)
- "+" always shows the page without the folder line; the folder line stays only for Ctrl+Shift+G / a non-repository folder chosen by a route (FR-022) (2026-12-09)

## Notes

Amends the maintainer decisions of feature 452 (FR-003 feedback, FR-007, FR-022); the 452 probe
(`specs/452-git-client-new-tab-panel/probe/probe452.ps1`) and the pure rule
`SalGitPageCloseTarget` (`src/common/salgitpage.h`, saltests) change with it. The new tooltip
string needs the `.slt` refresh. Decided by the maintainer in conversation on 2026-12-09.

## Log

- 2026-12-09 — created (source manual)
- 2026-12-09 — moved to Next position 1
- 2026-12-09 — verified at a479276a: still present at a479276a: ClosePage -> SalGitPageCloseTarget -1 -> empty window; CloseTab last tab -> empty window; CM_NEWTAB keeps Page.Folder and is always enabled (code read; GUI probe refused: installed program running)
- 2026-12-09 — run started, feature 459

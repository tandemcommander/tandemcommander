---
title: Tree view: leftovers of the empty-folder look after review round 48
type: improvement
status: open
severity: 2
area: panels-ui
source: review:454
who: agent
created: 2026-12-06
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [tree-view-refresh-only-the-expanded-folder-that-changed]
depends-on: []
reason: -
---

# Tree view: leftovers of the empty-folder look after review round 48

## Problem

Three low-severity findings of review round 48 of feature 454 (the look into collapsed folders that
hides the expander of an empty one), left unfixed by the maintainer rule of 2026-12-06 (a review round
with only severity 1-3 findings closes the run, the rest goes to the Inbox):

1. Severity 1: `TreeNoteListed` does not erase the folder's key from `ProbeRetried` - a folder answered
   "cannot tell" twice (two slow reads), then expanded and collapsed while empty, keeps its chevron
   until the next refresh of the panel.
2. Severity 1: a `ProbeUnsure` set holding only retried keys keeps the 1 s recheck timer running (a
   scan of the screen rows, no disk reads) until a listing, which an idle tree may never get.
3. Severity 2 (since review round 45): on a drive reported as fixed that reads slowly every time (an
   rclone / WinFsp mount), each refresh reads the on-screen "cannot tell" heavy folders again (a capped
   read, then a whole one) - a bounded hiccup per refresh.

All three err towards showing a chevron, never a false "empty".

## Evidence

- `specs/454-panel-tree-view/fix-log.md`, sections *Review round 47* and *Review round 48 - clean*.
- `src/fileswnt.cpp` on branch `454-panel-tree-view`: `TreeNoteListed` (the erase of `ProbedEmpty` /
  `RecheckHeavy` / `ProbeCapped` / `ProbeUnsure` of a listed folder); `TreeProbeRecheck` and
  `TreeProbeFolders` (the arming condition `!ProbeUnsure.empty()`); `TreeReadExpanded` (the listing
  erases every `ProbeUnsure` key from `Probed`).

## Expected

1. `TreeNoteListed` also erases `ProbeRetried`.
2. The recheck is armed for `ProbeUnsure` only while it holds a key not yet retried.
3. A folder answered "cannot tell" for a slow read is looked at again at a listing at most once per
   a growing interval (for example 1, 2, 4 ... minutes), not at every refresh.

Each with a saltests check of the rule or a probe row.

## Log

- 2026-12-06 — created (source review:454)
- 2026-12-13 — moved to Next

---
title: Tree view: refresh only the expanded folder that changed
type: improvement
status: open
severity: 6
area: panels-ui
source: review:454
who: agent
created: 2026-12-05
updated: 2026-12-13
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Tree view: refresh only the expanded folder that changed

## Problem

A Tree panel (feature 454) watches its whole subtree, and Windows does not say where a change was, so any write anywhere below the root - also in collapsed folders or in folders the exclusion masks hide (.git, node_modules, build output) - makes the panel re-read every expanded folder, sort and lay out the whole tree again. On a share with thousands of expanded folders (a refresh of about 15 s) or over a VPN, the panel spends most of its time reading while a build or git writes below the root.

## Evidence

Review round 17 (reviewer B) of feature 454, at commit 0a6e6cb5 plus that feature's uncommitted fixes: src/snooper.cpp (the subtree watch, FindFirstChangeNotification with the subtree flag), src/fileswnb.cpp (the tree's refresh pause, SalTreeRefreshPause), src/fileswnt.cpp TreeReadExpanded (re-reads every expanded folder). Estimates by the reviewer, not measured: local NTFS with 100,000 rows / 5,000 expanded folders, a refresh of 1.5-2 s; SMB on a LAN about 15 s; a VPN about 45 s for 500 expanded folders. Probe R70 of 454 measured one expand of a 20-item folder in a 40,000-row tree at 521 ms (Debug build). Within 454 the pause after a tree refresh is twice the refresh's duration up to 2 minutes (REFRESH_PAUSE_TREE_MAX, review 17), so the panel reads at most a third of the time.

## Expected

A change below the root re-reads only what it touches: the watch reports the changed paths (ReadDirectoryChangesW with the subtree flag, or one watch per expanded folder), the panel ignores changes in collapsed and excluded folders, and re-reads only the changed expanded folder (removes its rows, lists it again, merges them in). Measure first on a large tree on a share.

## Log

- 2026-12-05 — created (source review:454)
- 2026-12-13 — moved to Next

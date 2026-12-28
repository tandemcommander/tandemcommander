---
title: The note about the Tree view can stay on the wrong side of a change of tabs in a place without items
type: bug
status: new
severity: 2
area: panels-ui
source: review:565
who: agent
created: 2026-12-28
updated: 2026-12-28
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The note about the Tree view can stay on the wrong side of a change of tabs in a place without items

## Problem

When a panel that shows a tree goes to an archive or to a file system of a plug-in, its information line says that the Tree view is not supported there and that the Detailed view is shown (feature 565). In a place without any item (Portable Devices without a device) a new tab made from that panel shows the note too, although nothing is to be said on a change of tabs, and after another view is chosen there the line still says that the Detailed view is shown, until the next refresh. A second, smaller case: when the place with the note disappears and the refresh moves the panel to the place above it, the note stays although the panel is elsewhere.

## Evidence

Review 2 of feature 565, measured on its Debug build. Case 1: `TreeLoadMemory()` in `src/fileswnt.cpp` sets `TreeGoneNote = tgnNone` but nobody writes the information line of an empty listing again; `SelectViewTemplate()` in `src/fileswn2.cpp` then finds no note to end and does not call `ShowEmptyInfoLine()`. Steps: a tree on a disk, Change Directory to `pd:` with no device connected, New Tab (command 2861), Alt+2 - the panel is in Brief and the line says that the Detailed view is shown. Case 2: `TreeSyncTemplate()` keeps the note over a listing that counts as a refresh; steps: the note in a key of the Registry plug-in, another program deletes the key.

## Expected

After a change of tabs the information line of an empty place holds its usual text, and no text there names a view that is not shown. When a refresh ends in another place than the one the note began in, the note ends. Rows for both in `specs/565-tree-not-supported-note/probe/notree565_probe.ps1`; the 53 rows there still pass.

## Log

- 2026-12-28 — created (source review:565)

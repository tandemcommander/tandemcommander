---
title: Drag and drop and the shell context menu act on twin when twin. is selected
type: bug
status: new
severity: 6
area: file-ops
source: review:523
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: [copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space]
depends-on: []
reason: -
---

# Drag and drop and the shell context menu act on twin when twin. is selected

## Problem

When a folder holds both `twin.` (a name ending with a dot, from another system or an archive) and `twin`, dragging `twin.` out of a panel, or using Copy / Cut / Properties of the shell context menu on it, gives the receiver `twin` - the other item. A drag with Shift or a Cut followed by a paste moves the wrong file. The same holds for a name ending with a space (`gap ` beside `gap`) and for a folder with such a name on the way.

## Evidence

- Review 3 of feature 523 (specs/523-regression-suite/fix-log.md, section Review, round 3, NOTE 1), measured on Windows 11 build 26300: `SHParseDisplayName` of `...\tw\twin.` returns `...\tw\twin`, of `...\tw\twin.\inside` returns `...\tw\twin\inside`, when both folders exist.
- Drag and drop builds its data object through the shell from the panel's plain path: `CreateIDataObject(shellPath, ...)` (src/shellsup.cpp, the drag route), the context menu through `CreateIContextMenu2` - both parse the plain path with the shell.
- Feature 523 fixed only Ctrl+C / Ctrl+X: a selection with such a name never goes through the shell's parser there; the program's own CF_HDROP carries the `\\?\` form (src/common/salexactpath.h, `ClipboardSelectionNeedsExactPaths` in src/shellsup.cpp). Older than 523.

## Expected

Dragging, and the shell context menu's Copy / Cut / Properties, act on exactly the selected item: a selection with a name Win32 would read as another item either goes as an exact path (the program's own data object with the `\\?\` form, as Ctrl+C does since 523) or the action is refused with a clear message - never on the other item.

## Notes

Severity 6: a move can act on another file than the one selected (the rare case of two names that differ
only by a trailing dot or space). Not verified by driving a real drag or the context menu (the reviewer
measured the shell's parser and read the routes); the program's own copy and move (F5 / F6) and the
Recycle Bin route (`ShellDeletePathIsExact`, 518) are not affected.

## Log

- 2026-12-22 — created (source review:523)

# Implementation Plan: The user is told where the Tree view is not supported

**Branch**: `565-tree-not-supported-note` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

Two texts at two places of the core. Follows the item's decisions: no tree for plug-ins, told everywhere the tree is not supported, a simple message, and something is shown
also when a panel with a tree goes there.

1. **The choice.** `CFilesWindow::ChooseViewTemplate(index)`: valid view -> `SelectViewTemplate(index, TRUE, FALSE)` -> for Tree and a panel not on a disk one `SalMessageBox`
   (`MB_ICONINFORMATION`). The five calls of the user's choice use it: `OnSysKeyDown` (panel), the command line, `CM_ACTIVEMODE_*`, `CM_LEFTMODE_*`, `CM_RIGHTMODE_*`. The two key
   handlers set their "skip the next WM_SYSCHAR" flag **before** the call: the box runs a message loop in which that WM_SYSCHAR arrives. Nothing touches the panel after the box.
2. **The panel leaves a tree.** `TreeSyncTemplate(isRefresh)` - the one place where a shown tree becomes *Detailed* - sets `TreeGoneNote`. `ItemFocused()` shows the text instead of
   the item's own content, beside `TreeRowNoteText()`.

## Technical Context

C++20, WinAPI, core only (`src/fileswnt.cpp`, `fileswn0/2/3/b.cpp`, `fileswnd.h`, `editwnd.cpp`, `mainwnd3.cpp`), strings `texts.rh2` / `lang/texts.rc2`, 11 `.slt`. No unknowns.

## The life of the note (`TreeGoneNote`)

| State | Set by | Meaning |
|---|---|---|
| `tgnNone` | a disk in `TreeSyncTemplate`; another place; the user (below); another tab (`TreeLoadMemory`) | the usual content |
| `tgnNew` | `TreeSyncTemplate`, not at the start (`CanClose` is FALSE) and not in `SwitchToTab` | the change of place still runs; nothing ends the note (the listing and its callers set the focus, a failed listing is followed by another one) |
| `tgnShown` | `WM_USER_SELCHANGED` with items in the panel (posted by the listing, so handled after the change ended) | the first move ends it |

It ends when `ItemFocused()` meets another item while `LastFocus` holds the last one (a new listing and a refresh reset `LastFocus` to `INT_MAX`, a move of the user does not),
when items are selected, in quick search, when Tree is not chosen any more, or when a listing that is no refresh is read. `ChangeSortType` resets `LastFocus`: the focused item is
the same, only its index is another.

## Constitution Check

Build reproducibility, plug-in interface, compatibility, configuration: untouched. UI consistency: `SalMessageBox` and the information line as in feature 454. PASS.

## Project Structure

`specs/565-tree-not-supported-note/`: spec, plan, tasks, fix-log, closing-report, `probe/notree565_probe.ps1`. No data model, contract or quickstart: nothing is stored or exposed; the
probe's `.EXAMPLE` says how to run it.

## Rejected

- The box in `SelectViewTemplate()`: start, tabs, configuration and plug-ins call it too.
- The note kept by the focused item's name: needs a stored text and does not tell two items of one name apart (a phone has them).

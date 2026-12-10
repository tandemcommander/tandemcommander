// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcdiffwnd.h - the diff window (contracts/ui-layout.md "Diff window", Q041 / Q042): a non-modal
// window owned by the Git window, opened on request (Show Diff, Ctrl+D, Enter / double-click of a
// file). Unified or side by side, hunk headers, line numbers, tints and word highlights; in
// working-tree contexts hunks and selected lines are staged, unstaged or discarded (FR-062).
// Never part of the History view: no diff is computed unless the user asks for one (SC-015).

#pragma once

class CGcFrame;
struct CGcFileItem;

// opens a diff window: 'kind' 0 = a commit / between commits (a..b, b "" = the working tree),
// 1 = staged (index vs HEAD), 2 = unstaged (working tree vs index)
void GcShowDiffWindow(CGcFrame* f, const CGcFileItem& file, int kind, const std::string& a, const std::string& b);
// the theme changed: repaint all diff windows of this thread
void GcDiffWindowsThemeChanged();
// the tab's repository changed (an operation ended): diff windows of the tab reload
void GcDiffWindowsRepoChanged(int tabId);
// deletes the objects of the closed diff windows of this thread (also called when the thread ends)
void GcDiffWindowsFlushClosed();
// 461 (FR-023): the tab's repository is locked (its operation runs or its result is shown): its diff
// windows take no input but move / minimise / close; 'veil' covers their content
void GcDiffWindowsLock(int tabId, bool locked, bool veil);
// is 'top' a diff window of a locked repository?
bool GcDiffWindowLocked(HWND top);

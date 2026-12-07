// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcwatch.h - the refresh watcher of a repository tab (FR-034, research D12): ReadDirectoryChangesW
// on the working tree and on the Git directory; a change outside the window's own operations
// posts WM_GC_FSCHANGE(tab id) to the window, which refreshes the active tab (debounced) or marks
// another tab stale. Changes Git makes to its object store and lock files are ignored.

#pragma once

void GcWatchStart(HWND target, int tabId, const std::wstring& workTree, const std::wstring& gitDir);
void GcWatchStop(int tabId);
// while the window's own operation runs its changes are not reported
void GcWatchSuppress(int tabId, bool on);
// Release: stops every watcher and waits for them
BOOL GcWatchStopAll(BOOL force); // FALSE: a watcher thread still runs (not forced)
// pure: does a change of 'rel' (relative to the watched folder, '\\') matter? 'inGitDir' when the
// watched folder is the Git directory
bool GcWatchRelevant(const std::wstring& rel, bool inGitDir);

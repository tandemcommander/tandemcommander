// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// feature 563: next / previous in a viewer opened from a plug-in's file system (the phone panel). The panel answers a
// viewer only with the name of the file (WM_USER_ENUMFILENAMES); the temporary copy is made by the file system's own
// ViewFile in the idle part of the main loop (viewnext.cpp)

class CFilesWindow;
class CSalamanderForViewFileOnFS;

// TRUE = viewers opened from this panel can go to its other files; main thread
BOOL ViewNextFromPanel(CFilesWindow* panel);

// the temporary copy 'copy' is the file 'item' of the panel with the number 'srcUID'; main thread
void ViewNextAddCopy(int srcUID, const char* copy, const char* item);
// the file of the copy, NULL = not known; main thread, valid until the next ViewNextAddCopy
const char* ViewNextItemOfCopy(int srcUID, const char* copy);

// The thread of a viewer: the file 'item' (at 'index' in the panel) is copied and its path returned in 'copy'
// (SAL_MAX_PATH_UTF8 bytes); the thread waits and draws its windows. FALSE = cancelled, failed (the user was told) or the
// program is busy. The copy exists until the thread has got several newer ones or ends.
BOOL ViewNextGetCopy(int srcUID, int index, const char* item, char* copy);

// the thread of a viewer: its window is about to be closed, no other file is wanted
BOOL ViewNextClosing();

// the idle part of the main loop
BOOL ViewNextPending();
void ViewNextRunOne();

// the window of the viewer a file is being copied for, NULL = none; the wait window is shown in front of it
HWND ViewNextViewer();

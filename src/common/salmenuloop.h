// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salmenuloop.h
//
// The end of a menu loop whose window is being closed - the pure part
// (feature 540). Header-only, no globals; saltests checks it, the program's
// menus (menu1.cpp, menu2.cpp, menubar.cpp) use it.
//
// A menu loop dispatches the messages of its thread. A close request carried
// out there destroyed the window, and the window's WM_DESTROY deleted the menu
// objects whose loops were still on the stack. So:
//
//   a posted close request   - ends the menu without a command and is put back
//                              into the queue: the window closes outside the menu
//   a menu deleted in a loop - its window goes at once, the object only when no
//                              menu code of the thread is on the stack any more
//
// Contract: specs/540-menu-bar-close-crash/contracts/menu-loop-close.md
//
//*****************************************************************************

#include <windows.h>

// TRUE for a posted message that must not be dispatched inside a menu loop
inline BOOL SalMenuLoopEndsFor(UINT message, WPARAM wParam)
{
    return message == WM_CLOSE || message == WM_QUIT ||
           message == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_CLOSE;
}

// part of each menu object, so waiting for the deletion needs no memory
struct CSalMenuDeferred
{
    void* Object = NULL;
    void (*DeleteFn)(void* object) = NULL; // not NULL = waits for the deletion
    CSalMenuDeferred* Next = NULL;
};

struct CSalMenuLoopState // one per thread
{
    int Depth = 0;             // menu code on the stack
    BOOL EndRequested = FALSE; // all loops of the thread are to end
    CSalMenuDeferred* First = NULL;
};

inline void SalMenuLoopEnter(CSalMenuLoopState* s)
{
    s->Depth++;
}

// the last one out deletes what waits, in the order it was asked for; a node is part
// of the object it deletes, so it is taken out of the list first
inline void SalMenuLoopLeave(CSalMenuLoopState* s)
{
    if (s->Depth <= 0 || --s->Depth > 0)
        return;
    s->EndRequested = FALSE;
    while (s->Depth == 0 && s->First != NULL)
    {
        CSalMenuDeferred* node = s->First;
        s->First = node->Next;
        node->Next = NULL;
        node->DeleteFn(node->Object);
    }
}

// asks all loops of the thread to end; FALSE = there is none
inline BOOL SalMenuLoopRequestEnd(CSalMenuLoopState* s)
{
    if (s->Depth <= 0)
        return FALSE;
    s->EndRequested = TRUE;
    return TRUE;
}

// FALSE = no menu code is on the stack, the caller deletes the object itself;
// TRUE = SalMenuLoopLeave will (a second request for the same object changes nothing)
inline BOOL SalMenuLoopDefer(CSalMenuLoopState* s, CSalMenuDeferred* node, void* object, void (*deleteFn)(void* object))
{
    if (node->DeleteFn != NULL)
        return TRUE;
    if (s->Depth <= 0)
        return FALSE;
    node->Object = object;
    node->DeleteFn = deleteFn;
    CSalMenuDeferred** last = &s->First;
    while (*last != NULL)
        last = &(*last)->Next;
    *last = node;
    return TRUE;
}

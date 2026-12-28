// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// feature 563: the press of the Close button of the safe wait window. The window has a thread of its own; the operation
// asks for the press now and then in another one. What shows or hides the window (also every activation of the main
// window) clears the press, so that an operation that asked "really cancel?" and goes on does not see it again - but only a
// press the operation has read. Before, a click activated the wait window, the main window got the activation back and
// cleared the press nobody had read yet.
class CSalWaitPress
{
public:
    // a new window
    void Reset() { InterlockedExchange(&State, spNone); }

    // the user clicked; one that was read and not cleared yet is the same press
    void Press() { InterlockedCompareExchange(&State, spPressed, spNone); }

    // the operation asks
    BOOL Read()
    {
        InterlockedCompareExchange(&State, spRead, spPressed);
        return InterlockedCompareExchange(&State, spNone, spNone) == spRead;
    }

    // the window is to be shown or hidden; FALSE = a press waits to be read, the window is not shown again
    BOOL ShowOrHide()
    {
        InterlockedCompareExchange(&State, spNone, spRead);
        return InterlockedCompareExchange(&State, spNone, spNone) != spPressed;
    }

private:
    enum
    {
        spNone,
        spPressed,
        spRead
    };
    volatile LONG State = spNone;
};

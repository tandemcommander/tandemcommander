// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salshdelete.h
//
// Feature 518: the pure rules of a delete through the shell (src/salshdelete.cpp, CShellDelete)
// - what became of each item after one shell operation, where the next operation starts, what
// the user is told. Header-only, no globals, no COM; saltests checks it.
//
// The shell's own Recycle Bin delete destroys (deletes permanently) an item it cannot recycle -
// silently with FOF_NOCONFIRMATION - and once it destroyed one item it destroys every later item
// of the same operation (measured, specs/518-path-length-recycle-bin/fix-log.md). The program's
// progress sink therefore stops the operation (an error from PreDeleteItem) before any item the
// shell would not recycle: that item is set aside, the items before it are done, the items after
// it are untouched and go into the next operation.
//
//*****************************************************************************

#include <windows.h>

// the state of one item of a delete
#define SALSHDEL_PENDING 0   // not yet in an operation, or after a set-aside item of its operation
#define SALSHDEL_DONE 1      // gone after the operation (recycled or deleted)
#define SALSHDEL_SETASIDE 2  // the shell would not recycle it; the sink stopped the operation before it
#define SALSHDEL_TOOLONG 3   // longer than the shell parses - never handed to the shell
#define SALSHDEL_FAILED 4    // still there after an operation that touched it, or the shell refused it
#define SALSHDEL_CANCELLED 5 // left by the user's Cancel
#define SALSHDEL_DECLINED 6  // set aside, and the user answered No to "delete permanently?"

// the code the sink returns from PreDeleteItem to stop the operation before an item the shell
// would not recycle (the shell reports it back as the operation's result and in PostDeleteItem)
#define SALSHDEL_VETO_HR HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE)

// the shell's "the user cancelled" (COPYENGINE_E_USER_CANCELLED of sherrors.h)
#define SALSHDEL_E_USER_CANCELLED ((HRESULT)0x80270000L)

// at most this many names in a question or a report; the rest is "... and N more"
#define SALSHDEL_MAX_LISTED 20

// what the program saw of one item during one shell operation
struct CSalShDelSeen
{
    BOOL InOperation;   // the item was handed to this operation
    BOOL Vetoed;        // the sink stopped the operation at it (or at an item of its subtree)
    HRESULT FirstError; // the first failing PostDeleteItem result of its subtree that is neither
                        // the veto nor a cancel (S_OK = none)
    BOOL StillExists;   // the item exists after the operation
};

// TRUE when 'hr' (an operation's or an item's result) means the user cancelled
inline BOOL SalShDelIsCancelCode(HRESULT hr)
{
    return hr == SALSHDEL_E_USER_CANCELLED || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

// TRUE when an operation ended by the user's Cancel: its result is a cancel code. The shell's
// "any operation aborted" is no sign of it - it is set also when the user skipped one item (a file in
// use) and the rest went on (measured, probe row LOCKED-SKIP); such an item is reported as failed.
inline BOOL SalShDelOperationCancelled(HRESULT performHr)
{
    return SalShDelIsCancelCode(performHr);
}

// The states after one operation over the items [0, count) of which those with InOperation were in
// it. 'vetoIndex' = the item at which the sink stopped the operation (-1 = none), 'cancelled' = the
// user cancelled it. 'states' are updated for the items in the operation; 'errors' (may be NULL)
// get the reason of a failed item. Returns TRUE when another operation is to run (the items after a
// set-aside one are pending again), FALSE when the run is over.
inline BOOL SalShDelAfterOperation(int* states, HRESULT* errors, const CSalShDelSeen* seen, int count,
                                   int vetoIndex, BOOL cancelled)
{
    BOOL pendingLeft = FALSE;
    for (int i = 0; i < count; i++)
    {
        if (!seen[i].InOperation)
            continue;
        int st;
        if (!seen[i].StillExists)
            st = SALSHDEL_DONE;
        else if (vetoIndex >= 0 && i == vetoIndex)
            st = SALSHDEL_SETASIDE;
        else if (vetoIndex >= 0 && i > vetoIndex)
        {
            st = SALSHDEL_PENDING; // the operation ended before it - the next one takes it
            pendingLeft = TRUE;
        }
        else if (FAILED(seen[i].FirstError))
            st = SALSHDEL_FAILED;
        else if (cancelled)
            st = SALSHDEL_CANCELLED; // not reached, or the item the user cancelled at
        else
            st = SALSHDEL_FAILED; // the shell said done, the item is still there
        states[i] = st;
        if (errors != NULL)
            errors[i] = st == SALSHDEL_FAILED ? seen[i].FirstError : S_OK;
    }
    return pendingLeft && !cancelled;
}

// TRUE when an item in 'state' is named in the report after the delete (the user did not decline
// it and did not cancel it, and it is still there)
inline BOOL SalShDelIsReported(int state)
{
    return state == SALSHDEL_TOOLONG || state == SALSHDEL_FAILED;
}

// how many of 'total' items a question or a report names (the rest is "... and N more")
inline int SalShDelListedCount(int total)
{
    return total < 0 ? 0 : (total > SALSHDEL_MAX_LISTED ? SALSHDEL_MAX_LISTED : total);
}

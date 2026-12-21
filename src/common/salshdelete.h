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

#include "salpathfits.h"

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
    BOOL SawPre;        // the shell called PreDeleteItem for it (or an item of its subtree)
    BOOL Vetoed;        // the sink stopped the operation at it (or at an item of its subtree)
    BOOL CancelPoint;   // the shell was at this item when the user cancelled (a cancel result in its
                        // PostDeleteItem, or the last PreDeleteItem of the operation)
    HRESULT FirstError; // the first failing PostDeleteItem result of its subtree that is neither the
                        // program's own veto nor a cancel (S_OK = none)
    BOOL StillExists;   // the item exists after the operation
};

// TRUE when 'hr' (an operation's or an item's result) means the user cancelled
inline BOOL SalShDelIsCancelCode(HRESULT hr)
{
    return hr == SALSHDEL_E_USER_CANCELLED || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

// TRUE when an operation ended by the user's Cancel: its result is a cancel code, or an item of it
// ended with one ('anyItemCancelled' - PerformOperations may return success after a Cancel, and an
// item skipped before must not hide it). The shell's "any operation aborted" alone is no proof of it
// - it is set also when the user skipped one item (a file in use) and the rest went on (measured,
// probe row LOCKED-SKIP); see SalShDelOperationStopped.
inline BOOL SalShDelOperationCancelled(HRESULT performHr, BOOL anyItemCancelled)
{
    return SalShDelIsCancelCode(performHr) || anyItemCancelled;
}

// TRUE when no further operation may start after this one: the shell says an operation was aborted
// and neither the program's veto, nor a cancel code, nor an item the user skipped explains it.
// PerformOperations may return success after the user cancelled (Microsoft's documentation) - nothing
// more is then deleted; the items not reached are reported as not deleted. 'anySkipped' = an item the
// shell took (PreDeleteItem) and ended (PostDeleteItem) with a result that is no cancel code, and that
// is still there: the user skipped it (a file in use) and the rest went on (probe rows LOCKED-SKIP,
// LOCKED-SKIPLONG; review 2 of 518: a skip stopped the longer items from being tried).
inline BOOL SalShDelOperationStopped(HRESULT performHr, BOOL anyAborted, BOOL anyVeto, BOOL anySkipped)
{
    return !SalShDelIsCancelCode(performHr) && anyAborted && !anyVeto && !anySkipped;
}

// the smallest Recycle Bin Windows can be given is 1 MB (its size is set in whole megabytes; 0 = it
// takes nothing)
#define SALSHDEL_SMALL_BYTES (1024 * 1024)

// TRUE when one refusal shows that the item's volume takes nothing into the Recycle Bin (a SUBST
// drive, a drive set to "Don't move files to the Recycle Bin"): the shell refused the item itself
// (its own PreDeleteItem, not something inside it), alone in its operation (no other item can be the
// cause), its path is of a classic length (the length is not the cause) and it is smaller than any
// Recycle Bin (the size is not the cause). Then the other items of that volume are set aside without
// an operation each (review 2 of 518: 200 files of a SUBST drive took 71 s, the time growing with
// the square of the count).
inline BOOL SalShDelVolumeRefuses(BOOL refusedSelf, BOOL alone, BOOL classicLength, BOOL smallerThanAnyBin)
{
    return refusedSelf && alone && classicLength && smallerThanAnyBin;
}

// TRUE when a file of 'size' bytes is refused by a volume that refused a file of 'limit' bytes itself,
// alone, at a classic length: the causes left are "no Recycle Bin" and "larger than the bin" - both
// refuse every file at least as large (review 6 of 518: a SUBST drive of files of 1 MB and more cost
// two operations per file). A folder (its size is not known) never.
inline BOOL SalShDelSizeRefused(BOOL isFile, unsigned __int64 size, unsigned __int64 limit)
{
    return isFile && size >= limit;
}

// A folder the shell refused because of something inside it (not the folder itself), whose whole tree
// was walked: its deepest path ('deepestUnits', UTF-16 units) is the depth limit its volume learns -
// only when that path is longer than the classic limit (else the length was not the cause: nothing
// is learnt, returns 0). Another folder of that volume holding a path at least that long is refused
// too (SalShDelDepthRefused): the shell refuses by length (review 7 of 518: 60 such folders cost 119
// operations, the rest of the batch handed over again each time).
inline int SalShDelDepthLimit(int deepestUnits, int classicMaxUnits)
{
    return deepestUnits > classicMaxUnits ? deepestUnits : 0;
}
inline BOOL SalShDelDepthRefused(int reachedUnits, int limit)
{
    return limit > 0 && reachedUnits >= limit;
}

// The states after one operation over the items [0, count) of which those with InOperation were in
// it; 'cancelled' = the user cancelled it. 'states' are updated for the items in the operation;
// 'errors' (may be NULL) get the reason of a failed item. An item the shell never reached because
// the sink stopped the operation at another item is pending again (the shell does not always take
// the items in the order they were given). Returns TRUE when another operation is to run.
inline BOOL SalShDelAfterOperation(int* states, HRESULT* errors, const CSalShDelSeen* seen, int count,
                                   BOOL cancelled)
{
    BOOL anyVeto = FALSE;
    for (int i = 0; i < count; i++)
        if (seen[i].InOperation && seen[i].Vetoed)
            anyVeto = TRUE;
    BOOL pendingLeft = FALSE;
    for (int i = 0; i < count; i++)
    {
        if (!seen[i].InOperation)
            continue;
        int st;
        if (!seen[i].StillExists)
            st = SALSHDEL_DONE;
        else if (seen[i].Vetoed)
            st = SALSHDEL_SETASIDE;
        else if (FAILED(seen[i].FirstError))
            st = SALSHDEL_FAILED;
        else if (cancelled)
            // the item the user cancelled at, and the items not reached, are left by the Cancel; an
            // item the shell had taken before (skipped, still there) failed
            st = seen[i].SawPre && !seen[i].CancelPoint ? SALSHDEL_FAILED : SALSHDEL_CANCELLED;
        else if (anyVeto && !seen[i].SawPre)
        {
            st = SALSHDEL_PENDING; // the operation ended before it - the next one takes it
            pendingLeft = TRUE;
        }
        else
            st = SALSHDEL_FAILED; // the shell took it (or ended without it), and it is still there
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

// a path shown in a question or a report: one of more than 'maxUnits' UTF-16 units is shown as its
// first 'headUnits' and last 'tailUnits' units (cut at whole characters) with "..." between, so that
// twenty paths of thousands of characters still leave the box on the screen. Returns FALSE when the
// path is shown whole; else TRUE with the bytes of the head and the byte where the tail starts.
inline BOOL SalShDelDisplayCut(const char* path, int maxUnits, int headUnits, int tailUnits,
                               int* headBytes, int* tailStart)
{
    int units = SalUtf16UnitsU8(path);
    if (units <= maxUnits || headUnits + tailUnits >= units)
        return FALSE;
    int u = 0;
    int pos = 0;
    *headBytes = -1;
    *tailStart = -1;
    while (path[pos] != 0)
    {
        int len = SalPathFitsDetail::CharLen(path + pos);
        int cu = len == 4 ? 2 : 1;
        if (*headBytes < 0 && u + cu > headUnits)
            *headBytes = pos;
        if (*tailStart < 0 && units - u <= tailUnits)
            *tailStart = pos;
        u += cu;
        pos += len;
    }
    if (*headBytes < 0)
        *headBytes = pos;
    if (*tailStart < 0)
        *tailStart = pos;
    return TRUE;
}

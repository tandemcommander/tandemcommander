// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salelbtext.h
//
// Feature 469: the text of an edit list box (CEditListBox, src/edtlbwnd.*)
// whose owner keeps it longer than the list's text buffer
// (EDTLB_DISPINFO::Buffer, MAX_PATH bytes shared by every owner). The Find
// ignore list copied such a path with strcpy and overwrote the list box's
// members; a cut copy handed back by the in-place edit would replace the
// user's text by a shorter one.
//
// - SalElbDisplayCopyU8: the text whole when it fits, else as many whole
//   letters as fit - for display only, never stored;
// - SalElbEditKeepsStored: the in-place edit handed back exactly the cut
//   display copy - the owner keeps its whole text.
//
// Contract: specs/469-find-ignore-long-path/contracts/elb-long-text.md.
// Header-only on salunicode.h, covered by saltests (elb469_tests.inc).
//
//*****************************************************************************

#include <stdlib.h>
#include <string.h>
#include "salunicode.h"

// copies 'text' into 'buf' of 'bufSize' bytes (terminator included); TRUE when
// the copy is whole, FALSE when it was cut at a whole letter (or buf is unusable)
inline BOOL SalElbDisplayCopyU8(char* buf, int bufSize, const char* text)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    if (text == NULL)
    {
        buf[0] = 0;
        return TRUE;
    }
    size_t len = strlen(text);
    if (len < (size_t)bufSize)
    {
        memcpy(buf, text, len + 1);
        return TRUE;
    }
    memcpy(buf, text, (size_t)bufSize - 1);
    buf[bufSize - 1] = 0;
    SalU8TrimIncompleteTail(buf); // a letter is never cut in half (feature 069)
    return FALSE;
}

// TRUE when 'stored' does not fit 'bufSize' and 'edited' is exactly its display
// copy (SalElbDisplayCopyU8): the edit was handed back unchanged and the owner
// keeps 'stored' whole; FALSE otherwise (the edit is stored as typed)
inline BOOL SalElbEditKeepsStored(const char* stored, const char* edited, int bufSize)
{
    if (stored == NULL || edited == NULL || bufSize <= 0)
        return FALSE;
    if (strlen(stored) < (size_t)bufSize)
        return FALSE; // shown whole: nothing to keep
    char local[1024];
    char* shown = bufSize <= (int)sizeof(local) ? local : (char*)malloc((size_t)bufSize);
    if (shown == NULL)
        return TRUE; // out of memory: keep the user's whole text rather than store a cut one
    SalElbDisplayCopyU8(shown, bufSize, stored);
    BOOL same = strcmp(shown, edited) == 0;
    if (shown != local)
        free(shown);
    return same;
}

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
// members; a cut copy in the in-place edit, changed and stored, would
// replace the user's text by a shorter one.
//
// SalElbDisplayCopyU8: the text whole when it fits, else as many whole
// letters as fit - for display only, never stored; the owner reports the cut
// (EDTLB_DISPINFO::Cut) and CEditListBox opens such an item's edit empty.
//
// Contract: specs/469-find-ignore-long-path/contracts/elb-long-text.md.
// Header-only on salunicode.h, covered by saltests (elb469_tests.inc).
//
//*****************************************************************************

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

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salbottombar.h
//
// Feature 431: a label of the bottom toolbar (the F1-F12 bar, one comma-separated row of
// twelve labels per modifier layer, IDS_BTBTEXTS*) holds at most BOTTOMTB_TEXT_MAX bytes of
// UTF-8. A longer label was cut at that byte count - in the shipped Spanish row "Cargar
// selecciÃ³n" inside the letter o-acute, leaving invalid UTF-8 that the wide draw cannot
// convert (the code-page fallback draws a wrong character). A label is shortened at a whole
// character instead (CLAUDE.md: text is cut only at a whole character).
//
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

#include "salu8letter.h"

// the length to keep of the label 'text' ('len' bytes, no terminator needed) in at most
// 'maxBytes' bytes: 'len' when it fits, else the longest prefix that ends on a whole character
// (a valid UTF-8 character, a WTF-8 lone surrogate or a stray byte - SalU8IsUnitBoundary);
// 0 for an empty label or a limit of 0 or less
inline int SalBottomBarLabelLen(const char* text, int len, int maxBytes)
{
    if (text == NULL || len <= 0 || maxBytes <= 0)
        return 0;
    if (len <= maxBytes)
        return len;
    int n = maxBytes;
    while (n > 0 && !SalU8IsUnitBoundary(text, text + len, text + n))
        n--;
    return n;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldpiscale.h
//
// Pure rules of the per-monitor scaling (feature 536): the icon step of a DPI,
// lengths and font heights moved from one DPI to another. Header-only, no
// globals; saltests checks it (TestDpiRules536). The part with windows and
// threads is src/saldpi.h.
//
//*****************************************************************************

#include "saldpirect.h"

// The icon scale (percent) of a DPI: icons exist in these steps only.
inline int SalDpiIconScale(int dpi)
{
    static const int limit[] = {96, 120, 144, 192, 240, 288, 384};
    static const int scale[] = {100, 125, 150, 200, 250, 300, 400};
    for (int i = 0; i < 7; i++)
    {
        if (dpi <= limit[i])
            return scale[i];
    }
    return 500;
}

// A length in pixels of 'from' DPI in pixels of 'to' DPI, rounded to the nearest pixel. An unknown
// DPI (<= 0) or an equal one gives the length itself.
inline int SalDpiScaleLength(int length, int from, int to)
{
    if (from <= 0 || to <= 0 || from == to)
        return length;
    return (int)SalDpiScaleRound(length, to, from);
}

// A stored width kept in pixels of 'base' DPI and shown as 'length' in pixels of 'dpi': the stored form.
// 'known' (the one 'length' was made from) while 'length' is still what it gives, so that a width the user
// did not touch never drifts, whatever scalings it was shown in; else the user's new width converted.
inline int SalDpiKnownBase(int length, int dpi, int base, int known)
{
    return SalDpiScaleLength(known, base, dpi) == length ? known : SalDpiScaleLength(length, dpi, base);
}

// A LOGFONT height (negative = character height, positive = cell height): the sign stays, a height
// other than 0 never becomes 0 (0 would select the default size).
inline int SalDpiScaleFontHeight(int height, int from, int to)
{
    int h = SalDpiScaleLength(height, from, to);
    if (h == 0 && height != 0)
        h = height < 0 ? -1 : 1;
    return h;
}

// A rectangle in the client area of a window: the size is scaled on its own, so equal controls stay equal.
inline RECT SalDpiScaleRect(const RECT& r, int from, int to)
{
    RECT o;
    o.left = SalDpiScaleLength(r.left, from, to);
    o.top = SalDpiScaleLength(r.top, from, to);
    o.right = o.left + SalDpiScaleLength(r.right - r.left, from, to);
    o.bottom = o.top + SalDpiScaleLength(r.bottom - r.top, from, to);
    return o;
}

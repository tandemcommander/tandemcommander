// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// fieldlen.h (feature 522)
//
// The text of a field length in DB Viewer's Columns dialog, made UTF-16.
// Header-only, so saltests checks the rule without the plug-in.
//
// The plug-in interface's PrintDiskSize(..., 2) ("1 024 bytes") is neither UTF-8
// nor code page: the number carries the locale's digit-group separator as UTF-8
// (NumberToStr, feature 041) and the words around it come from the core's
// language module in the code page (spl_gen.h, feature 067). Handed to a list
// view as code page, a non-ASCII separator (the no-break space of Czech, French,
// Russian ...) read "1Â 024 bytes". Here the number - found as the NumberToStr text
// of the same value inside the whole text - is decoded as UTF-8 and the rest in
// the code page.
//
//*****************************************************************************

#include "../shared/splunicode.h" // SplU8ToW, SplDisplayTextToWAlloc

// 'full' = the PrintDiskSize text, 'num' = the NumberToStr text of the same value (UTF-8), 'cp' = the code
// page of the words (CP_ACP in the plug-in); writes the UTF-16 text into 'out' ('outLen' WCHARs, the
// terminator included). When 'num' is not found in 'full' the whole text is read as display text (UTF-8
// when it is, else the code page). Returns FALSE (with 'out' empty) when the text does not fit or does not
// convert - never a part of it.
inline BOOL DbvSizeTextToW(const char* full, const char* num, UINT cp, WCHAR* out, int outLen)
{
    if (out == NULL || outLen <= 0)
        return FALSE;
    out[0] = 0;
    if (full == NULL)
        return FALSE;
    const char* hit = (num != NULL && num[0] != 0) ? strstr(full, num) : NULL;
    if (hit == NULL)
    {
        WCHAR* w = SplDisplayTextToWAlloc(full);
        if (w == NULL)
            return FALSE;
        BOOL fits = (int)wcslen(w) < outLen;
        if (fits)
            wcscpy_s(out, (size_t)outLen, w);
        free(w);
        return fits;
    }
    int pos = 0;
    // the words before the number (code page)
    int before = (int)(hit - full);
    if (before > 0)
    {
        int n = MultiByteToWideChar(cp, 0, full, before, out, outLen - 1);
        if (n <= 0)
        {
            out[0] = 0;
            return FALSE;
        }
        pos = n;
    }
    // the number (UTF-8)
    int n = SplU8ToW(num, out + pos, outLen - pos);
    if (n <= 0)
    {
        out[0] = 0;
        return FALSE;
    }
    pos += n - 1; // without its terminator
    // the words after it (code page)
    const char* rest = hit + strlen(num);
    if (*rest != 0)
    {
        int m = outLen - 1 - pos > 0 ? MultiByteToWideChar(cp, 0, rest, (int)strlen(rest), out + pos, outLen - 1 - pos) : 0;
        if (m <= 0)
        {
            out[0] = 0;
            return FALSE;
        }
        pos += m;
    }
    out[pos] = 0;
    return TRUE;
}

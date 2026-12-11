// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Feature 464: per-byte text extents of a UTF-8 string from the extents of its UTF-16 form.
// Code that cuts UTF-8 text by byte offsets (SplitText / TruncateSringToFitWidth in fileswn4.cpp)
// used to measure the bytes with GetTextExtentExPointA, i.e. as code-page characters: wrong for every
// non-ASCII name, and GDI decodes with a code page of its own once the system-wide UTF-8 setting is
// switched. Now the UTF-16 form is measured and every byte of a character gets the extent at the end
// of that character, so a byte offset that passes the old fitting loops always ends on a character
// boundary. A 4-byte sequence is two UTF-16 units (a surrogate pair); a WTF-8 lone surrogate
// (3 bytes) is one unit.
//
// text/len: the UTF-8 (WTF-8) bytes; unitDx/units: the extents GetTextExtentExPointW gave for the
// UTF-16 form of exactly these bytes; byteDx: len entries. Returns false (byteDx partly written)
// when the byte structure does not match 'units' (not UTF-8, or not the same text).

inline bool SalU8UnitExtentsToBytes(const char* text, int len, const int* unitDx, int units, int* byteDx)
{
    if (text == nullptr || unitDx == nullptr || byteDx == nullptr || len < 0 || units < 0)
        return false;
    int u = 0;
    int i = 0;
    while (i < len)
    {
        unsigned char c = (unsigned char)text[i];
        int n;
        int w;
        if (c < 0x80)
            n = 1, w = 1;
        else if ((c & 0xE0) == 0xC0)
            n = 2, w = 1;
        else if ((c & 0xF0) == 0xE0)
            n = 3, w = 1;
        else if ((c & 0xF8) == 0xF0)
            n = 4, w = 2;
        else
            return false;
        if (n > len - i || w > units - u)
            return false;
        for (int k = 1; k < n; k++)
        {
            if (((unsigned char)text[i + k] & 0xC0) != 0x80)
                return false;
        }
        int ext = unitDx[u + w - 1];
        for (int k = 0; k < n; k++)
            byteDx[i + k] = ext;
        i += n;
        u += w;
    }
    return u == units;
}

// the number of bytes whose extent is at most maxExtent (GetTextExtentExPoint's lpnFit over byteDx)
inline int SalByteExtentsFit(const int* byteDx, int len, int maxExtent)
{
    int fit = 0;
    while (fit < len && byteDx[fit] <= maxExtent)
        fit++;
    return fit;
}

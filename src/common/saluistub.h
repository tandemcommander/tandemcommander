// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saluistub.h (feature 570)
//
// The interface font in the self-extractors of ZIP and 7-Zip: the same rule as saluifont.h for programs that are linked
// without the C runtime (no memcpy, no 64-bit division), in C and C++. Include it in one source of the program only.
//
//*****************************************************************************

#include "saluitext.h"

// The average width and the height of the letters of a dialog of 'points' points: its dialog units.
static BOOL SalUiStubBaseUnits(HDC dc, int points, int dpi, SIZE* base)
{
    TEXTMETRICA tm;
    BOOL ok;
    HGDIOBJ old;
    HFONT font = CreateFontW(-MulDiv(points, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, SAL_UI_FACE);
    if (font == NULL)
        return FALSE;
    old = SelectObject(dc, font);
    ok = GetTextExtentPoint32A(dc, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52, base) && GetTextMetricsA(dc, &tm);
    SelectObject(dc, old);
    DeleteObject(font);
    if (ok)
    {
        base->cx = (base->cx / 26 + 1) / 2;
        base->cy = tm.tmHeight;
    }
    return ok;
}

// The template of dialog 'id' with the text size of Windows, at most 150 %, and not larger than the screen; the resource
// itself when it cannot be read. Valid until the next call: create the dialog at once.
static LPCDLGTEMPLATE SalUiStubTemplate(HINSTANCE module, int id)
{
    static DWORD copy[2048];
    HRSRC res = FindResourceA(module, MAKEINTRESOURCEA(id), (LPCSTR)RT_DIALOG);
    const WORD* data = res != NULL ? (const WORD*)LockResource(LoadResource(module, res)) : NULL;
    DWORD size = res != NULL ? SizeofResource(module, res) : 0;
    DWORD i, words = size / sizeof(WORD);
    volatile WORD* to = (volatile WORD*)copy; // volatile: the compiler must not make a call of memcpy from the loop
    NONCLIENTMETRICSA ncm;
    RECT work, frame;
    HDC dc;
    int field, dpi, points;

    if (data == NULL || size > sizeof(copy) || words < 17 || data[0] != 1 || data[1] != 0xFFFF)
        return (LPCDLGTEMPLATE)data;
    i = 13;
    for (field = 0; field < 3; field++) // menu, class, title
    {
        if (field < 2 && data[i] == 0xFFFF)
            i++;
        else
        {
            while (i < words && data[i] != 0)
                i++;
        }
        if (++i + 4 >= words)
            return (LPCDLGTEMPLATE)data;
    }
    dc = GetDC(NULL);
    if (dc == NULL)
        return (LPCDLGTEMPLATE)data;
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ncm.cbSize = sizeof(ncm);
    points = SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0) ? SalUiDialogPointsOf(ncm.lfMessageFont.lfHeight, dpi)
                                                                                  : SAL_UI_POINTS_NORMAL;
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0))
    {
        frame.left = frame.top = frame.right = frame.bottom = 0;
        AdjustWindowRectEx(&frame, MAKELONG(data[6], data[7]), FALSE, MAKELONG(data[4], data[5]));
        while (points > SAL_UI_POINTS_MIN)
        {
            SIZE base;
            if (!SalUiStubBaseUnits(dc, points, dpi, &base) ||
                MulDiv((short)data[11], base.cx, 4) + frame.right - frame.left <= work.right - work.left &&
                    MulDiv((short)data[12], base.cy, 8) + frame.bottom - frame.top <= work.bottom - work.top)
            {
                break;
            }
            points = SalUiNextPoints(points, dpi);
        }
    }
    ReleaseDC(NULL, dc);
    for (field = 0; field < (int)words; field++)
        to[field] = data[field];
    to[i] = (WORD)points;
    return (LPCDLGTEMPLATE)copy;
}

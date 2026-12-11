// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salacpdraw.h (feature 464)
//
// The program's code-page text (LoadStr, column names, message and button
// texts, the fallback of a menu label that is not UTF-8) drawn and measured
// with the WIDE GDI functions.
//
// GDI's code-page functions (DrawTextA, TextOutA, ...) decode the bytes with a
// code page of their own, not with the process ANSI code page that produced
// them: with the font's charset under a per-process UTF-8 manifest, and with
// 1252 in a program started before the system-wide UTF-8 setting was switched
// and Windows was restarted - the main menu then read "Poíkazy" (measured,
// specs/464-shell-menu-utf8-labels/fix-log.md). These wrappers take the A
// function's arguments, decode the text with SalAcpToWDisplay (CP_ACP; under
// 65001 legacy bytes with the legacy code page) and call the W function. With
// an ANSI code page other than 65001 and a font of that code page's charset
// the output is the same as the A function's.
//
// Measure and draw one text with the same wrapper family.
//
//*****************************************************************************

#include "salunicode.h"

// the text as UTF-16: a stack buffer for short texts, the heap above
class CSalAcpTextW
{
public:
    WCHAR* Text;
    int Len;

    CSalAcpTextW(const char* text, int len)
    {
        Text = Stack;
        Len = 0;
        Stack[0] = 0;
        if (text == NULL)
            return;
        if (len < 0)
            len = (int)strlen(text);
        if (len == 0)
            return;
        int got = SalAcpToWDisplay(text, len, Stack, _countof(Stack) - 1);
        if (got > 0)
        {
            Len = got;
            Stack[got] = 0;
            return;
        }
        WCHAR* heap = SalAcpToWDisplayAlloc(text, len, &Len); // longer text (or low memory: empty)
        if (heap != NULL)
            Text = heap;
        else
            Len = 0;
    }
    ~CSalAcpTextW()
    {
        if (Text != Stack)
            free(Text);
    }

private:
    WCHAR Stack[512];
    CSalAcpTextW(const CSalAcpTextW&) = delete;
    CSalAcpTextW& operator=(const CSalAcpTextW&) = delete;
};

// strict UTF-8 first, else the display decoding of the code page, with 'extra' more units of room
// (PathCompactPathW edits in place); free(); NULL only for NULL text or low memory
inline WCHAR* SalTextToWDisplayAllocRoom(const char* text, int extra)
{
    int len = 0;
    WCHAR* w = SalTextToWDisplayAlloc(text, -1, &len);
    if (w == NULL || extra <= 0)
        return w;
    WCHAR* r = (WCHAR*)realloc(w, (len + 1 + extra) * sizeof(WCHAR));
    if (r == NULL)
        free(w);
    return r;
}

inline int SalDrawTextAcp(HDC hdc, const char* text, int len, RECT* r, UINT format)
{
    if (format & DT_MODIFYSTRING)
        format &= ~DT_MODIFYSTRING; // the A text cannot be written back; no caller asks for it
    CSalAcpTextW w(text, len);
    return DrawTextW(hdc, w.Text, w.Len, r, format);
}

inline BOOL SalTextOutAcp(HDC hdc, int x, int y, const char* text, int len)
{
    CSalAcpTextW w(text, len);
    return TextOutW(hdc, x, y, w.Text, w.Len);
}

// without lpDx: per-character positions of the bytes have no wide counterpart
inline BOOL SalExtTextOutAcp(HDC hdc, int x, int y, UINT options, const RECT* r, const char* text, UINT len)
{
    CSalAcpTextW w(text, (int)len);
    return ExtTextOutW(hdc, x, y, options, r, w.Text, (UINT)w.Len, NULL);
}

inline BOOL SalGetTextExtentPoint32Acp(HDC hdc, const char* text, int len, SIZE* sz)
{
    CSalAcpTextW w(text, len);
    return GetTextExtentPoint32W(hdc, w.Text, w.Len, sz);
}

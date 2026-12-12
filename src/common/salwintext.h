// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salwintext.h - feature 465: a window's text read into a fixed code-page buffer, whole or cut at a
// whole character, always terminated, and the caller told whether it was whole.
//
// Under the ANSI code page UTF-8 (65001) the A reads (GetWindowTextA, GetDlgItemTextA, WM_GETTEXT A)
// of a Unicode window into a buffer too small for the UTF-8 form fill the buffer to its last byte
// with NO terminator and return more than the buffer size (measured by feature 464,
// specs/464-shell-menu-utf8-labels/evidence/api-truth-table.md). These helpers read the wide text and
// convert it themselves. Contract: specs/465-window-text-reads/contracts/window-text-read.md.
// Header-only: the core and the plug-ins include it. Text the program keeps as UTF-8 uses the core's
// SalGetWindowTextU8 / SalWindowTextFitsU8 instead (or a plug-in's UTF-8 helper).

#pragma once

#include <windows.h>
#include <stdlib.h>
#include <string.h>

// The 'cp' form (WideCharToMultiByte(cp, 0, ...): the bytes the A read gives for a text that fits) of
// 'w' ('wLen' units, < 0 = null-terminated, NULL = empty) in 'buf': whole when it fits with its
// terminator (*whole = TRUE), else the longest prefix of whole characters - a surrogate pair is one
// character - that fits 'bufSize' - 1 bytes (*whole = FALSE). Always terminated when bufSize > 0.
// Returns the bytes written without the terminator. 'whole' may be NULL.
inline int SalWToCpBuf(UINT cp, const WCHAR* w, int wLen, char* buf, int bufSize, BOOL* whole)
{
    BOOL dummy;
    if (whole == NULL)
        whole = &dummy;
    if (w == NULL)
        wLen = 0;
    else if (wLen < 0)
        wLen = (int)wcslen(w);
    if (buf == NULL || bufSize <= 0)
    {
        *whole = (wLen == 0);
        return 0;
    }
    buf[0] = 0;
    if (wLen == 0)
    {
        *whole = TRUE;
        return 0;
    }
    int need = WideCharToMultiByte(cp, 0, w, wLen, NULL, 0, NULL, NULL);
    if (need > 0 && need < bufSize)
    {
        int n = WideCharToMultiByte(cp, 0, w, wLen, buf, bufSize - 1, NULL, NULL);
        if (n != need)
        {
            buf[0] = 0;
            *whole = FALSE;
            return 0;
        }
        buf[n] = 0;
        *whole = TRUE;
        return n;
    }
    // does not fit (or the size is unknown): whole characters while they fit
    *whole = FALSE;
    int units = 0, bytes = 0;
    while (units < wLen)
    {
        int c = 1;
        if (w[units] >= 0xD800 && w[units] <= 0xDBFF && units + 1 < wLen && w[units + 1] >= 0xDC00 && w[units + 1] <= 0xDFFF)
            c = 2; // a surrogate pair is one character
        int b = WideCharToMultiByte(cp, 0, w + units, c, NULL, 0, NULL, NULL);
        if (b <= 0 || bytes + b > bufSize - 1)
            break;
        bytes += b;
        units += c;
    }
    if (units == 0)
        return 0;
    int n = WideCharToMultiByte(cp, 0, w, units, buf, bufSize - 1, NULL, NULL);
    if (n <= 0 || n > bufSize - 1)
    {
        buf[0] = 0;
        return 0;
    }
    buf[n] = 0;
    return n;
}

// the window's whole text as a malloc'd wide string (*units = its length); NULL without memory
inline WCHAR* SalWindowTextWAlloc465(HWND hWnd, int* units)
{
    int len = (hWnd != NULL) ? GetWindowTextLengthW(hWnd) : 0;
    if (len < 0)
        len = 0;
    WCHAR* w = (WCHAR*)malloc(((size_t)len + 1) * sizeof(WCHAR));
    if (w == NULL)
        return NULL;
    w[0] = 0;
    int got = (hWnd != NULL) ? GetWindowTextW(hWnd, w, len + 1) : 0;
    if (got < 0 || got > len)
        got = 0;
    w[got] = 0;
    *units = got;
    return w;
}

// wipes and frees a copy made by SalWindowTextWAlloc465 (password fields go through these reads)
inline void SalWindowTextWFree465(WCHAR* w, int units)
{
    if (w != NULL)
    {
        SecureZeroMemory(w, ((size_t)units + 1) * sizeof(WCHAR));
        free(w);
    }
}

// the window's text in the process code page (CP_ACP) through its wide form: SalWToCpBuf. Without
// memory 'buf' is empty and *whole = FALSE. Returns the bytes written without the terminator.
inline int SalGetWindowTextCp(HWND hWnd, char* buf, int bufSize, BOOL* whole = NULL)
{
    BOOL dummy;
    if (whole == NULL)
        whole = &dummy;
    if (buf != NULL && bufSize > 0)
        buf[0] = 0;
    int units = 0;
    WCHAR* w = SalWindowTextWAlloc465(hWnd, &units);
    if (w == NULL)
    {
        *whole = FALSE;
        return 0;
    }
    int n = SalWToCpBuf(CP_ACP, w, units, buf, bufSize, whole);
    SalWindowTextWFree465(w, units);
    return n;
}

// the same for a dialog item; no such item: empty and whole
inline int SalGetDlgItemTextCp(HWND hDlg, int ctrlID, char* buf, int bufSize, BOOL* whole = NULL)
{
    HWND ctrl = GetDlgItem(hDlg, ctrlID);
    if (ctrl == NULL)
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        if (whole != NULL)
            *whole = TRUE;
        return 0;
    }
    return SalGetWindowTextCp(ctrl, buf, bufSize, whole);
}

// TRUE when the window's whole code-page text with its terminator fits 'bufSize' bytes; FALSE also
// without memory to measure (refuse, never cut)
inline BOOL SalWindowTextFitsCp(HWND hWnd, int bufSize)
{
    int units = 0;
    WCHAR* w = SalWindowTextWAlloc465(hWnd, &units);
    if (w == NULL)
        return FALSE;
    BOOL fits = FALSE;
    if (units == 0)
        fits = bufSize > 0;
    else
    {
        int need = WideCharToMultiByte(CP_ACP, 0, w, units, NULL, 0, NULL, NULL);
        fits = need > 0 && need < bufSize;
    }
    SalWindowTextWFree465(w, units);
    return fits;
}

// the window's whole text in the process code page, malloc'd (the caller frees it), never cut; NULL
// without memory. '*bytes' (may be NULL) gets its length without the terminator.
inline char* SalGetWindowTextCpAlloc(HWND hWnd, int* bytes = NULL)
{
    if (bytes != NULL)
        *bytes = 0;
    int units = 0;
    WCHAR* w = SalWindowTextWAlloc465(hWnd, &units);
    if (w == NULL)
        return NULL;
    int need = units == 0 ? 0 : WideCharToMultiByte(CP_ACP, 0, w, units, NULL, 0, NULL, NULL);
    if (need < 0)
        need = 0;
    char* buf = (char*)malloc((size_t)need + 1);
    if (buf != NULL)
    {
        int n = need == 0 ? 0 : WideCharToMultiByte(CP_ACP, 0, w, units, buf, need, NULL, NULL);
        if (n != need)
            n = 0;
        buf[n] = 0;
        if (bytes != NULL)
            *bytes = n;
    }
    SalWindowTextWFree465(w, units);
    return buf;
}

// the code-page form's length (bytes, without the terminator) of the whole window text; -1 without memory
inline int SalWindowTextCpLen(HWND hWnd)
{
    int units = 0;
    WCHAR* w = SalWindowTextWAlloc465(hWnd, &units);
    if (w == NULL)
        return -1;
    int need = units == 0 ? 0 : WideCharToMultiByte(CP_ACP, 0, w, units, NULL, 0, NULL, NULL);
    SalWindowTextWFree465(w, units);
    return need < 0 ? -1 : need;
}

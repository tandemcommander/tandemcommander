// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salexactpath.h (feature 523)
//
// A path the program hands to another program (Ctrl+C / Ctrl+X: a CF_HDROP on the clipboard)
// must name the same file there. A plain Win32 path is normalised by the receiver: a component
// that ends with a dot or a space loses them ('twin.' -> 'twin', 'gap ' -> 'gap' - another file
// when that one exists), and a bare DOS device name ('NUL', 'con') names the device. The shell's
// own parser does the same: with 'twin' beside 'twin.' it returned 'twin' for 'twin.' (review of
// 523), so Ctrl+C of 'twin.' put 'twin' on the clipboard. A device name with an extension
// ('NUL.txt', 'COM1.log', 'CON .txt') is an ordinary file on Windows 11 (measured on build 26300:
// GetFullPathNameW and SHParseDisplayName keep it) and stays a plain path, which Explorer can parse.
//
//   SalComponentWin32Alters   one path component that Win32 would read as another name or a device
//   SalRelPathWin32Alters     any component of a relative path does
//   SalPathWin32Alters        any component of a full path (after its root) does
//   SalExactPathU8Alloc       the path as it is, or its \\?\ form (\\?\UNC\ for \\server\share)
//                             when Win32 would alter it - the receiver then opens exactly that
//                             item or fails, never another one
//   SalExactPathHasPlainForm  a wide \\?\X:\ or \\?\UNC\ path - one that has a plain Win32 form
//   SalExactPathPlainWAlloc   that plain form (feature 542: the program's own readers of a dropped list)
//   SalNameEndingKept         a target name keeps the trailing dots and spaces of its source (542)
//
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

#include <windows.h>
#include <stdlib.h>
#include <string.h>

// [s, end) is one path component (no backslash)
inline BOOL SalComponentWin32Alters(const char* s, const char* end)
{
    if (end <= s)
        return FALSE;
    char last = *(end - 1);
    if (last == '.' || last == ' ')
        return TRUE; // Win32 strips trailing dots and spaces (also ".", "..", "..." - never in a full path)
    // a bare DOS device name (the whole component; with trailing dots or spaces it is caught above)
    size_t n = (size_t)(end - s);
    static const char* const dev3[] = {"CON", "PRN", "AUX", "NUL"};
    if (n == 3)
    {
        for (int i = 0; i < 4; i++)
            if (_strnicmp(s, dev3[i], 3) == 0)
                return TRUE;
    }
    if (n == 4 && s[3] >= '1' && s[3] <= '9' && (_strnicmp(s, "COM", 3) == 0 || _strnicmp(s, "LPT", 3) == 0))
        return TRUE; // COM1..COM9, LPT1..LPT9 ('COM0' / 'LPT0' are ordinary files: measured in review 3 of 523)
    // COM / LPT followed by superscript 1, 2, 3 (U+00B9, U+00B2, U+00B3 = C2 B9 / C2 B2 / C2 B3 in UTF-8)
    if (n == 5 && (_strnicmp(s, "COM", 3) == 0 || _strnicmp(s, "LPT", 3) == 0) && (unsigned char)s[3] == 0xC2 &&
        ((unsigned char)s[4] == 0xB9 || (unsigned char)s[4] == 0xB2 || (unsigned char)s[4] == 0xB3))
        return TRUE;
    return FALSE;
}

// [s, end) is a relative path 'a\b\c' (a panel item's name in the tree view, feature 454): any component does
inline BOOL SalRelPathWin32Alters(const char* s, const char* end)
{
    while (s < end)
    {
        const char* e = s;
        while (e < end && *e != '\\')
            e++;
        if (SalComponentWin32Alters(s, e))
            return TRUE;
        s = e < end ? e + 1 : e;
    }
    return FALSE;
}

// a full path 'C:\a\b' or '\\server\share\a'; the root (drive or server + share) is not checked
inline BOOL SalPathWin32Alters(const char* path)
{
    if (path == NULL)
        return FALSE;
    const char* p = path;
    if (p[0] == '\\' && p[1] == '\\')
    {
        if (p[2] == '?' || p[2] == '.')
            return FALSE; // already a \\?\ or \\.\ path: taken as it is
        p += 2;
        for (int part = 0; part < 2 && *p != 0; part++) // server, share
        {
            while (*p != 0 && *p != '\\')
                p++;
            if (*p == '\\')
                p++;
        }
    }
    else if (p[0] != 0 && p[1] == ':')
    {
        p += 2;
        if (*p == '\\')
            p++;
    }
    while (*p != 0)
    {
        const char* e = p;
        while (*e != 0 && *e != '\\')
            e++;
        if (SalComponentWin32Alters(p, e))
            return TRUE;
        p = (*e == '\\') ? e + 1 : e;
    }
    return FALSE;
}

// malloc'd copy of 'path', or of its \\?\ form when Win32 would alter it; NULL on low memory
inline char* SalExactPathU8Alloc(const char* path)
{
    if (path == NULL)
        return NULL;
    size_t len = strlen(path);
    const char* prefix = "";
    size_t skip = 0;
    if (SalPathWin32Alters(path))
    {
        if (path[0] == '\\' && path[1] == '\\')
        {
            prefix = "\\\\?\\UNC\\";
            skip = 2; // \\server\share -> \\?\UNC\server\share
        }
        else
            prefix = "\\\\?\\";
    }
    size_t prefixLen = strlen(prefix);
    char* res = (char*)malloc(prefixLen + len - skip + 1);
    if (res == NULL)
        return NULL;
    memcpy(res, prefix, prefixLen);
    memcpy(res + prefixLen, path + skip, len - skip + 1);
    return res;
}

// a wide \\?\X:\... or \\?\UNC\... path: SalPathFromWAlloc turns it into the plain path of the same
// item. Any other \\?\ path (\\?\Volume{...}\, \\?\GLOBALROOT\...) has no plain form: stripping
// its prefix would leave a relative path - it is kept as it is (review 2 of 523)
inline BOOL SalExactPathHasPlainForm(const WCHAR* path)
{
    if (path == NULL || wcsncmp(path, L"\\\\?\\", 4) != 0)
        return FALSE;
    const WCHAR* p = path + 4;
    if (((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) && p[1] == L':' && p[2] == L'\\')
        return TRUE;
    return wcsncmp(p, L"UNC\\", 4) == 0;
}

// feature 542: malloc'd plain form of a wide path SalExactPathHasPlainForm accepts (\\?\X:\a -> X:\a,
// \\?\UNC\s\h\a -> \\s\h\a), a copy of any other path; NULL on low memory. For the program's own file
// layer, which opens every path exactly - never for another program.
inline WCHAR* SalExactPathPlainWAlloc(const WCHAR* path)
{
    if (path == NULL)
        return NULL;
    size_t skip = 0;
    BOOL unc = FALSE;
    if (SalExactPathHasPlainForm(path))
    {
        unc = path[4] == L'U';
        skip = unc ? 7 : 4; // UNC: the backslash before the server stays and gets a second one before it
    }
    size_t len = wcslen(path + skip);
    WCHAR* res = (WCHAR*)malloc((len + 2) * sizeof(WCHAR));
    if (res == NULL)
        return NULL;
    WCHAR* d = res;
    if (unc)
        *d++ = L'\\';
    memcpy(d, path + skip, (len + 1) * sizeof(WCHAR));
    return res;
}

// feature 542: the length of the run of dots and spaces 'name' ends with (what Win32 strips)
inline size_t SalTrailingAlteredLen(const char* name)
{
    size_t len = name != NULL ? strlen(name) : 0;
    size_t n = 0;
    while (n < len && (name[len - 1 - n] == '.' || name[len - 1 - n] == ' '))
        n++;
    return n;
}

// feature 542: TRUE when 'target' ends with the same dots and spaces as 'source' ('dot.' -> 'DOT.') - a
// name the program derived from an existing one, not a new name that would only be hard to work with
inline BOOL SalNameEndingKept(const char* source, const char* target)
{
    size_t s = SalTrailingAlteredLen(source);
    return s > 0 && s == SalTrailingAlteredLen(target) &&
           memcmp(source + strlen(source) - s, target + strlen(target) - s, s) == 0;
}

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
//   SalPathWin32AltersW       the rule for a wide path (feature 545: the plug-ins), '/' separates too and
//                             the steps '.' and '..' are no names
//   SalNewNameLikeWindowsW    a new name without the dots and spaces at its end, as Windows makes it (545)
//   SalExactPathWAlloc        the \\?\ form of any wide full path, for the file functions of Windows (545)
//   SalOpenFormWAlloc         that form only when it is needed: Win32 would alter the path, or it is long (575)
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

// feature 545: cuts the dots and spaces the last component of 'path' ends with - a name the user typed for a new
// file, when there is none with exactly that name. The folders above it stay as they are. TRUE = it was changed
inline BOOL SalNewNameLikeWindowsW(WCHAR* path)
{
    size_t len = path != NULL ? wcslen(path) : 0;
    size_t end = len;
    while (end > 0 && (path[end - 1] == L'.' || path[end - 1] == L' '))
        end--;
    if (path != NULL)
        path[end] = 0;
    return end < len;
}

// ---------------------------------------------------------------------------
// feature 545: the same rule for the plug-ins that keep their paths as UTF-16

// [s, end) is one path component (no separator)
inline BOOL SalComponentWin32AltersW(const WCHAR* s, const WCHAR* end)
{
    if (end <= s)
        return FALSE;
    WCHAR last = *(end - 1);
    if (last == L'.' || last == L' ')
        return TRUE;
    size_t n = (size_t)(end - s);
    static const WCHAR* const dev3[] = {L"CON", L"PRN", L"AUX", L"NUL"};
    if (n == 3)
    {
        for (int i = 0; i < 4; i++)
            if (_wcsnicmp(s, dev3[i], 3) == 0)
                return TRUE;
    }
    // COM1..COM9, LPT1..LPT9 and the superscript digits 1, 2, 3
    return n == 4 && (_wcsnicmp(s, L"COM", 3) == 0 || _wcsnicmp(s, L"LPT", 3) == 0) &&
           (s[3] >= L'1' && s[3] <= L'9' || s[3] == 0xB9 || s[3] == 0xB2 || s[3] == 0xB3);
}

inline BOOL SalIsPathSepW(WCHAR c) { return c == L'\\' || c == L'/'; }

// [s, end) is a relative path; '.' and '..' are steps, not names
inline BOOL SalRelPathWin32AltersW(const WCHAR* s, const WCHAR* end)
{
    while (s < end)
    {
        const WCHAR* e = s;
        while (e < end && !SalIsPathSepW(*e))
            e++;
        BOOL step = e - s == 1 && s[0] == L'.' || e - s == 2 && s[0] == L'.' && s[1] == L'.';
        if (!step && SalComponentWin32AltersW(s, e))
            return TRUE;
        s = e < end ? e + 1 : e;
    }
    return FALSE;
}

// the length of the root of a wide path: 'C:\', '\\server\share\', '\\?\C:\', '\\?\UNC\server\share\'; 0 = none
inline size_t SalPathRootLenW(const WCHAR* path)
{
    const WCHAR* p = path;
    BOOL unc = SalIsPathSepW(p[0]) && SalIsPathSepW(p[1]);
    if (unc)
    {
        p += 2;
        if ((p[0] == L'?' || p[0] == L'.') && SalIsPathSepW(p[1]))
        {
            p += 2;
            unc = _wcsnicmp(p, L"UNC", 3) == 0 && SalIsPathSepW(p[3]);
            if (unc)
                p += 4;
            else
            { // a drive, a volume, a device
                while (*p != 0 && !SalIsPathSepW(*p))
                    p++;
                return (size_t)(p - path) + (*p != 0 ? 1 : 0);
            }
        }
        for (int part = 0; part < 2 && *p != 0; part++) // server, share
        {
            while (*p != 0 && !SalIsPathSepW(*p))
                p++;
            if (*p != 0)
                p++;
        }
        return (size_t)(p - path);
    }
    if (p[0] != 0 && p[1] == L':')
        return SalIsPathSepW(p[2]) ? 3 : 2;
    return 0;
}

// a wide full or relative path, also one in its \\?\ form: does the item have a name the plain form alters?
// (Unlike SalPathWin32Alters the prefix is looked behind: the caller asks whether the shell, Git or another
// program may get the plain form of this item.)
inline BOOL SalPathWin32AltersW(const WCHAR* path)
{
    if (path == NULL)
        return FALSE;
    return SalRelPathWin32AltersW(path + SalPathRootLenW(path), path + wcslen(path));
}

// malloc'd \\?\ form of a wide full path ('C:\...', '\\server\share\...'), so that a file function of Windows
// takes every name as it is written and any length. '/' becomes '\', the steps '.' and '..' and doubled
// separators are resolved (Windows does not do it behind \\?\), a separator at the end stays. A path that has
// the prefix, a relative path and a device (\\.\) are copied as they are. NULL on low memory.
inline WCHAR* SalExactPathWAlloc(const WCHAR* path)
{
    if (path == NULL)
        return NULL;
    size_t len = wcslen(path);
    WCHAR* res = (WCHAR*)malloc((len + 9) * sizeof(WCHAR));
    if (res == NULL)
        return NULL;
    BOOL drive = ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) &&
                 path[1] == L':' && SalIsPathSepW(path[2]);
    BOOL unc = SalIsPathSepW(path[0]) && SalIsPathSepW(path[1]) && path[2] != 0 && path[2] != L'?' && path[2] != L'.' &&
               !SalIsPathSepW(path[2]);
    if (!drive && !unc)
    {
        memcpy(res, path, (len + 1) * sizeof(WCHAR));
        return res;
    }
    const WCHAR* prefix = drive ? L"\\\\?\\" : L"\\\\?\\UNC\\";
    size_t o = wcslen(prefix);
    memcpy(res, prefix, o * sizeof(WCHAR));
    size_t rootLen = SalPathRootLenW(path);
    for (size_t i = drive ? 0 : 2; i < rootLen; i++)
        res[o++] = path[i] == L'/' ? L'\\' : path[i];
    const size_t rootEnd = o; // '..' never goes above the root
    const WCHAR* s = path + rootLen;
    const WCHAR* end = path + len;
    while (s < end)
    {
        const WCHAR* e = s;
        while (e < end && !SalIsPathSepW(*e))
            e++;
        size_t n = (size_t)(e - s);
        if (n == 2 && s[0] == L'.' && s[1] == L'.')
        {
            if (o > rootEnd) // the separator after the component that goes, then the component
                o--;
            while (o > rootEnd && res[o - 1] != L'\\')
                o--;
        }
        else if (n != 0 && !(n == 1 && s[0] == L'.'))
        {
            memcpy(res + o, s, n * sizeof(WCHAR));
            o += n;
            if (e < end)
                res[o++] = L'\\';
        }
        s = e < end ? e + 1 : e;
    }
    res[o] = 0;
    return res;
}

// feature 575: unless the user has switched long paths on, Win32 takes a plain path of at most 259 characters (a folder: 247).
// A path of SAL_OPEN_FORM_FROM and more leaves no room for the name of a temporary file beside it.
#define SAL_OPEN_FORM_FROM 236

// 'path' for the file functions of Windows: as it is, or its \\?\ form when Win32 would alter it or it is long. free() it;
// NULL = low memory.
inline WCHAR* SalOpenFormWAlloc(const WCHAR* path)
{
    return path == NULL || wcslen(path) >= SAL_OPEN_FORM_FROM || SalPathWin32AltersW(path) ? SalExactPathWAlloc(path)
                                                                                         : _wcsdup(path);
}

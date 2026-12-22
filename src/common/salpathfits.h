// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salpathfits.h
//
// Feature 518: one rule for "is this path too long?" - counted as Windows counts it, in
// UTF-16 units of the (WTF-8) text, against the limit of the place the path goes to. The
// program's paths are UTF-8, so a byte count (strlen) refused a path of 140 Cyrillic letters
// (270 bytes) that Windows takes, and the byte limits differed from site to site.
//
//   SalUtf16UnitsU8      UTF-16 units of WTF-8 text (a 4-byte sequence = 2, anything else = 1)
//   SalPathFitsU8        the whole text fits the target's limit (never measures bytes, never cuts)
//
// Targets:
//   SAL_PATHFIT_CLASSIC    a classic Win32 path: at most 259 units (MAX_PATH with its terminator)
//   SAL_PATHFIT_EXTENDED   a path with the \\?\ prefix: prefix + units at most 32,766
//                          (\\?\ adds 4 units, a UNC path \\s\x becomes \\?\UNC\s\x = +6;
//                          a path that already has the prefix adds nothing)
//   SAL_PATHFIT_SHELLITEM  a path the shell parses into an item (SHCreateItemFromParsingName):
//                          at most SAL_SHELLITEM_MAX_UNITS (measured, 518 fix-log T001)
//   SAL_PATHFIT_NAME       one path component: at most 255 units
//   SAL_PATHFIT_WORKDIR    the current folder of a started program (CreateProcessW
//                          lpCurrentDirectory, SetCurrentDirectoryW): the folder with its trailing
//                          backslash at most 259 units; the \\?\ form is no help there (feature 524,
//                          research R1: 258 units without the backslash start, 259 fail with
//                          ERROR_DIRECTORY, with or without long-path awareness)
//   SAL_PATHFIT_CMDLINE    a whole command line of CreateProcessW: at most 32,766 units (32,767
//                          with the terminator, documented; feature 524 research R4)
//
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

#include <windows.h>

#define SAL_PATHFIT_CLASSIC 0
#define SAL_PATHFIT_EXTENDED 1
#define SAL_PATHFIT_SHELLITEM 2
#define SAL_PATHFIT_NAME 3
#define SAL_PATHFIT_WORKDIR 4
#define SAL_PATHFIT_CMDLINE 5

// the longest classic path in UTF-16 units (MAX_PATH - 1 for the terminator)
#define SAL_CLASSIC_PATH_MAX_UNITS 259
// the longest path with the \\?\ prefix, prefix included (32,767 with the terminator)
#define SAL_EXTENDED_PATH_MAX_UNITS 32766
// the longest drive path SHCreateItemFromParsingName parses (Windows 11 26300: 32,746 parses,
// 32,747 fails with E_INVALIDARG - feature 518, probe/rbm2.cpp mode "parse")
#define SAL_SHELLITEM_MAX_UNITS 32746
// the longest name a Windows file system stores
#define SAL_PATHFIT_NAME_MAX_UNITS 255
// the longest command line CreateProcessW takes, without its terminator
#define SAL_CMDLINE_MAX_UNITS 32766

namespace SalPathFitsDetail
{
// bytes of the character at 's' (*s != 0): a lead byte with all its continuation bytes,
// otherwise 1 (ASCII, a stray byte, a sequence cut by the end of the text)
inline int CharLen(const char* s)
{
    unsigned char b = (unsigned char)s[0];
    int len = b >= 0xF8 ? 1 : (b >= 0xF0 ? 4 : (b >= 0xE0 ? 3 : (b >= 0xC0 ? 2 : 1)));
    for (int i = 1; i < len; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80)
            return 1;
    return len;
}
} // namespace SalPathFitsDetail

// UTF-16 units of the WTF-8 text 'text' (NULL = 0): a 4-byte sequence is a surrogate pair (2),
// every other sequence - a lone surrogate of WTF-8 too - and every stray byte is 1
inline int SalUtf16UnitsU8(const char* text)
{
    int units = 0;
    if (text != NULL)
    {
        while (*text != 0)
        {
            int len = SalPathFitsDetail::CharLen(text);
            units += len == 4 ? 2 : 1;
            text += len;
        }
    }
    return units;
}

// TRUE when the whole 'text' fits the limit of 'target' (SAL_PATHFIT_*); NULL never fits
inline BOOL SalPathFitsU8(const char* text, int target)
{
    if (text == NULL)
        return FALSE;
    int units = SalUtf16UnitsU8(text);
    switch (target)
    {
    case SAL_PATHFIT_CLASSIC:
        return units <= SAL_CLASSIC_PATH_MAX_UNITS;

    case SAL_PATHFIT_EXTENDED:
    {
        int prefix;
        if (text[0] == '\\' && text[1] == '\\' && (text[2] == '?' || text[2] == '.') && text[3] == '\\')
            prefix = 0; // \\?\ or \\.\ already there
        else if (text[0] == '\\' && text[1] == '\\')
            prefix = 6; // \\server\share -> \\?\UNC\server\share
        else
            prefix = 4; // C:\... -> \\?\C:\...
        return units <= SAL_EXTENDED_PATH_MAX_UNITS - prefix;
    }

    case SAL_PATHFIT_SHELLITEM:
        return units <= SAL_SHELLITEM_MAX_UNITS;

    case SAL_PATHFIT_NAME:
        return units <= SAL_PATHFIT_NAME_MAX_UNITS;

    case SAL_PATHFIT_WORKDIR:
    {
        // the folder is counted with its trailing backslash, added when it is missing
        size_t len = strlen(text);
        BOOL slash = len > 0 && (text[len - 1] == '\\' || text[len - 1] == '/');
        return units + (slash ? 0 : 1) <= SAL_CLASSIC_PATH_MAX_UNITS;
    }

    case SAL_PATHFIT_CMDLINE:
        return units <= SAL_CMDLINE_MAX_UNITS;
    }
    return FALSE; // an unknown target never fits
}

// TRUE when the UNC root 'path' .. 'end' (without its trailing backslash) is one Windows can open: at most
// MAX_PATH - 2 UTF-16 units (feature 525: it was counted in bytes)
inline BOOL SalUNCRootFitsU8(const char* path, const char* end)
{
    int units = 0;
    while (path < end)
    {
        int len = SalPathFitsDetail::CharLen(path);
        units += len == 4 ? 2 : 1;
        path += len;
    }
    return units <= MAX_PATH - 2; // + the trailing backslash
}

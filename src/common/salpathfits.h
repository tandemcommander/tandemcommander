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
//   SalPathJoinUnitsU8 / SalPathJoinFitsU8 / SalPathNameRoomU8  a folder joined with a name (529)
//   SalUtf16UnitsU8Len / SalPathExtendedPrefixUnitsU8  units of a part of a text, the \\?\ prefix (529)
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
#include <string.h>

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

// Feature 529: a folder and a name joined as SalPathAppend joins them (a backslash between them
// when 'dir' is not empty and does not end in one; one backslash in front of 'name' is dropped
// unless 'dir' is empty - then 'name' is the whole path),
// measured without building the text. An empty 'name' counts the separator a name would need.
//
// UTF-16 units of the joined path (NULL counts as empty)
inline int SalPathJoinUnitsU8(const char* dir, const char* name)
{
    if (name != NULL && name[0] == '\\' && dir != NULL && dir[0] != 0) // an empty 'dir': 'name' is the whole path
        name++;
    int units = SalUtf16UnitsU8(dir);
    if (dir != NULL && dir[0] != 0)
    {
        size_t len = strlen(dir);
        if (dir[len - 1] != '\\')
            units++;
    }
    return units + SalUtf16UnitsU8(name);
}

// UTF-16 units of the first 'len' bytes of the WTF-8 text 'text' (a character the end cuts counts
// its bytes 1 each, as SalUtf16UnitsU8 counts a sequence cut by the terminator)
inline int SalUtf16UnitsU8Len(const char* text, int len)
{
    int units = 0;
    int i = 0;
    if (text != NULL)
    {
        while (i < len && text[i] != 0)
        {
            int l = SalPathFitsDetail::CharLen(text + i);
            if (i + l > len)
                l = 1;
            units += l == 4 ? 2 : 1;
            i += l;
        }
    }
    return units;
}

namespace SalPathFitsDetail
{
// the units the \\?\ form adds to a path that starts like 'dir' (see SAL_PATHFIT_EXTENDED)
inline int ExtendedPrefixUnits(const char* dir)
{
    if (dir == NULL)
        return 4;
    if (dir[0] == '\\' && dir[1] == '\\' && (dir[2] == '?' || dir[2] == '.') && dir[3] == '\\')
        return 0;
    if (dir[0] == '\\' && dir[1] == '\\')
        return 6;
    return 4;
}
} // namespace SalPathFitsDetail

// the UTF-16 units the \\?\ form adds to a path that starts like 'path': 4 (C:\), 6 (\\server), 0
// (already \\?\ or \\.\)
inline int SalPathExtendedPrefixUnitsU8(const char* path)
{
    return SalPathFitsDetail::ExtendedPrefixUnits(path);
}

// TRUE when 'dir' joined with 'name' fits SAL_PATHFIT_EXTENDED (the prefix decided by 'dir', by
// 'name' when 'dir' is empty - then 'name' is the whole path); 'name' may be a relative path of
// several names - each name's own 255-unit limit is the caller's (SAL_PATHFIT_NAME); NULL 'dir'
// or 'name' never fits
inline BOOL SalPathJoinFitsU8(const char* dir, const char* name)
{
    if (dir == NULL || name == NULL)
        return FALSE;
    const char* start = dir[0] != 0 ? dir : name;
    return SalPathJoinUnitsU8(dir, name) <= SAL_EXTENDED_PATH_MAX_UNITS - SalPathFitsDetail::ExtendedPrefixUnits(start);
}

// UTF-16 units one name may take after 'dir' so that the joined path fits SAL_PATHFIT_EXTENDED
// and the name SAL_PATHFIT_NAME: at most 255; 0 or less when not even one unit fits
inline int SalPathNameRoomU8(const char* dir)
{
    if (dir == NULL)
        return 0;
    int room = SAL_EXTENDED_PATH_MAX_UNITS - SalPathFitsDetail::ExtendedPrefixUnits(dir) - SalPathJoinUnitsU8(dir, "");
    return room < SAL_PATHFIT_NAME_MAX_UNITS ? room : SAL_PATHFIT_NAME_MAX_UNITS;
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

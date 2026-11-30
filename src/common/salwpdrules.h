// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salwpdrules.h
//
// Feature 433: the pure rules of the Portable Devices plug-in's file
// operations (copy / move / delete / create folder / rename on a phone or
// another WPD device). Header-only: the plug-in and saltests share it.
//
//   SalWpdNameEqual            - one name in a device folder (ordinal, any case)
//   SalWpdMoveMayRemoveSource  - a moved source goes only after a complete copy
//   SalWpdParseTarget          - a typed "pd:" target path -> its folder names
//   SalWpdAsideName            - the temporary name of a device file being replaced
//
//*****************************************************************************

#include <windows.h>
#include <string>
#include <vector>

#if defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0600
// the Portables plug-in builds with _WIN32_WINNT 0x0501 (upstream), where the SDK hides this
// Vista function; kernel32 exports it on every supported Windows
extern "C" __declspec(dllimport) int WINAPI CompareStringOrdinal(LPCWCH lpString1, int cchCount1, LPCWCH lpString2,
                                                                 int cchCount2, BOOL bIgnoreCase);
#endif

// Two names of one device folder are the same name when Windows would call them one file name
// (CompareStringOrdinal, ignoring case): Android's shared storage folds case too, and a copy that
// treated "A.jpg" and "a.jpg" as two files would ask nothing and create a second object of a name
// that already exists.
inline BOOL SalWpdNameEqual(const WCHAR* a, const WCHAR* b)
{
    if (a == NULL || b == NULL)
        return FALSE;
    return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}

// The source of a move is removed only when its copy is known to be complete: the size the other
// side reports is known and equals the bytes copied. An unknown size keeps the source (not
// everything checked = not removed).
inline BOOL SalWpdMoveMayRemoveSource(BOOL sizeKnown, ULONGLONG reportedSize, ULONGLONG copiedBytes)
{
    return sizeKnown && reportedSize == copiedBytes;
}

enum CSalWpdTargetParse
{
    swtpOk,       // 'comps' holds the folder names below the root (may be empty = the root)
    swtpNotOurs,  // not a path of this file system (another FS name, a disk path)
    swtpBadMask,  // a wildcard other than a trailing "*.*" / "*"
    swtpBadPath,  // ".." above the root, an empty name
};

// A target typed in the Copy dialog (or dropped): "<fsName>:\dev\storage\folder[\*.*]". The FS
// name is compared ASCII-case-insensitively; '/' counts as '\'; "." is dropped, ".." goes one up;
// a trailing "*.*" or "*" (the program's "all files" mask) is dropped. Names are kept as typed
// (UTF-8); nothing is cut.
inline CSalWpdTargetParse SalWpdParseTarget(const char* path, const char* fsName, std::vector<std::string>& comps)
{
    comps.clear();
    if (path == NULL || fsName == NULL)
        return swtpNotOurs;
    size_t fsLen = strlen(fsName);
    if (fsLen == 0)
        return swtpNotOurs;
    if (strlen(path) <= fsLen || path[fsLen] != ':' || _strnicmp(path, fsName, fsLen) != 0)
        return swtpNotOurs;
    const char* s = path + fsLen + 1;
    std::vector<std::string> raw;
    std::string cur;
    for (;; s++)
    {
        if (*s == '\\' || *s == '/' || *s == 0)
        {
            if (!cur.empty())
                raw.push_back(cur);
            cur.clear();
            if (*s == 0)
                break;
        }
        else
            cur += *s;
    }
    if (!raw.empty() && (raw.back() == "*.*" || raw.back() == "*"))
        raw.pop_back();
    for (size_t i = 0; i < raw.size(); i++)
    {
        const std::string& c = raw[i];
        if (c.find_first_of("*?") != std::string::npos)
        {
            comps.clear();
            return swtpBadMask;
        }
        if (c == ".")
            continue;
        if (c == "..")
        {
            if (comps.empty())
            {
                comps.clear();
                return swtpBadPath;
            }
            comps.pop_back();
            continue;
        }
        // a name of only spaces cannot be a device name the panel shows
        if (c.find_first_not_of(' ') == std::string::npos)
        {
            comps.clear();
            return swtpBadPath;
        }
        comps.push_back(c);
    }
    return swtpOk;
}

// The name a device file is renamed to while its replacement is written: short, valid on every
// file system, never equal to a name the user chose ("~tcold-1a2b3c4d.tmp"). 'random' comes from
// the caller (SalGenRandom); the caller checks that no object of the name exists yet.
inline std::wstring SalWpdAsideName(DWORD random)
{
    WCHAR buf[32];
    wsprintfW(buf, L"~tcold-%08x.tmp", (unsigned)random);
    return std::wstring(buf);
}

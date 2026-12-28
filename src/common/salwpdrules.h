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
//   SalWpdAfterFailedListing   - feature 434: a path whose listing failed is shortened
//   feature 562: SalWpdWaitStep - when a request of the device is left; SalWpdIdMayBeUsed - ids of another
//   connection; SalWpdLocalName, SalWpdCacheKey - temporary copies; SalWpdMayHavePreview, SalWpdPreviewSizeOk - thumbnails
//
//*****************************************************************************

#include <windows.h>
#include <string>
#include <vector>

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
    swtpOk,      // 'comps' holds the folder names below the root (may be empty = the root)
    swtpNotOurs, // not a path of this file system (another FS name, a disk path)
    swtpBadMask, // a wildcard other than a trailing "*.*" / "*"
    swtpBadPath, // ".." above the root, an empty name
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
// file system, never a name the user chose - "~tcold-1a2b3c4d" plus the file's own extension
// ("~tcold-1a2b3c4d.jpg"; review of 433: Android's media store ties a file's type to its extension
// and may refuse a rename that changes it). No extension, or one over 16 characters: none.
// 'random' comes from the caller (SalGenRandom); the caller checks that no object of the name
// exists yet.
inline std::wstring SalWpdAsideName(DWORD random, const WCHAR* name)
{
    WCHAR buf[32];
    wsprintfW(buf, L"~tcold-%08x", (unsigned)random);
    std::wstring out(buf);
    const WCHAR* dot = name != NULL ? wcsrchr(name, L'.') : NULL;
    if (dot != NULL && dot != name && dot[1] != 0 && wcslen(dot) <= 17)
        out += dot;
    return out;
}

// Feature 434: what ChangePath does after a failed listing. The plug-in contract (spl_fs.h,
// ChangePath) says the path "is shortened when it cannot be listed (ListCurrentPath returns FALSE
// for it)": the core's change-and-list loop asks for the same path again and expects a shorter one.
// The framework answered with the same path and the loop never ended (the program hung).
//   haveRecord - a listing failed since the last ChangePath (the record is taken by this call)
//   samePath   - the requested path is the path whose listing failed (canonical form)
//   canCut     - the requested path has a component to cut (it is not the top level)
enum CSalWpdAfterFailedListing
{
    swflChangeAsAsked,     // no record, or another path: change as before
    swflShorten,           // show the error once, change to the parent
    swflNoneAccessible,    // show the error once, report that no path is accessible (FALSE)
};

inline CSalWpdAfterFailedListing SalWpdAfterFailedListing(BOOL haveRecord, BOOL samePath, BOOL canCut)
{
    if (!haveRecord || !samePath)
        return swflChangeAsAsked;
    return canCut ? swflShorten : swflNoneAccessible;
}

// ---------------------------------------------------------------------------- feature 562

// How the main thread waits for one request to the device that a worker makes. The user pressed Cancel (or
// Esc) 'sincePress' ms ago:
//   a request that only reads: 0.3 s to end by itself (a slow device: the connection stays good), then the
//   driver is asked to cancel it, and 2 s after the press it is left to its thread;
//   a request that changes the device: never cancelled (what the device made of it would not be known), left
//   15 s after the press - only a driver that no longer answers takes so long.
enum CSalWpdWaitStep
{
    swwsWait,
    swwsAskDriver, // IPortableDevice::Cancel, once
    swwsLeave,
};

inline CSalWpdWaitStep SalWpdWaitStep(BOOL pressed, DWORD sincePress, BOOL changesDevice, BOOL driverAsked)
{
    if (!pressed)
        return swwsWait;
    if (changesDevice)
        return sincePress >= 15000 ? swwsLeave : swwsWait;
    if (sincePress >= 2000)
        return swwsLeave;
    return sincePress >= 300 && !driverAsked ? swwsAskDriver : swwsWait;
}

// May the panel's item be asked for by its object id? An id is only good for the connection it was read
// from: a phone connected again numbers its objects anew, so the same id can be another file.
//   sameConnection - the connection is the one the panel was read from
//   changes        - the request deletes, moves or renames: only the same connection will do
//   sameFile       - what the id stands for now has the name, size and time the panel shows
inline BOOL SalWpdIdMayBeUsed(BOOL sameConnection, BOOL changes, BOOL sameFile)
{
    return sameConnection || (!changes && sameFile);
}

// The local name of a temporary copy of a device file: a name Windows can hold, at most 'maxBytes' bytes of
// UTF-8 without the terminating zero. The extension stays (the viewer and the associated program are chosen
// by it) and no other one comes up: a character Windows does not allow, and a dot or space at the end, become
// '_' ("a.exe." is not an .exe and must not turn into one). Only the copy is named so; the device's file
// keeps its name.
inline std::string SalWpdLocalName(const char* name, size_t maxBytes)
{
    std::string s = name != NULL ? name : "";
    for (size_t i = 0; i < s.size(); i++)
    {
        unsigned char c = (unsigned char)s[i];
        if (c < 32 || strchr("\\/:*?\"<>|", c) != NULL)
            s[i] = '_';
    }
    if (!s.empty() && (s.back() == '.' || s.back() == ' '))
        s.back() = '_';
    if (s.empty())
        s = "_";
    // a reserved device name (CON, AUX, COM1, ... - also with an extension or spaces before it)
    size_t stem = s.find('.');
    if (stem == std::string::npos)
        stem = s.size();
    while (stem > 0 && s[stem - 1] == ' ')
        stem--;
    static const char* const reserved[] = {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"};
    BOOL bad = FALSE;
    for (int i = 0; i < (int)(sizeof(reserved) / sizeof(reserved[0])); i++)
        bad |= stem == strlen(reserved[i]) && _strnicmp(s.c_str(), reserved[i], stem) == 0;
    if (stem >= 4 && (_strnicmp(s.c_str(), "COM", 3) == 0 || _strnicmp(s.c_str(), "LPT", 3) == 0))
    {
        std::string no = s.substr(3, stem - 3); // 0-9 and the superscripts 1, 2, 3
        bad |= no.size() == 1 && no[0] >= '0' && no[0] <= '9' || no == "\xC2\xB9" || no == "\xC2\xB2" || no == "\xC2\xB3";
    }
    if (bad)
        s.insert(0, "_");
    if (s.size() > maxBytes)
    {
        size_t dot = s.rfind('.');
        std::string ext = dot != std::string::npos && dot > 0 && s.size() - dot <= 17 && s.size() - dot < maxBytes ? s.substr(dot) : std::string();
        size_t keep = maxBytes - ext.size();
        while (keep > 0 && ((unsigned char)s[keep] & 0xC0) == 0x80) // a whole character
            keep--;
        s.resize(keep);
        s += ext;
        if (ext.empty() && !s.empty() && (s.back() == '.' || s.back() == ' '))
            s.back() = '_';
    }
    return s;
}

// The key of a temporary copy in the disk cache. An empty key = the copy may not be used again: without the
// size and the time nobody can tell whether the file on the device is still the same.
inline std::string SalWpdCacheKey(const std::string& path, const std::string& id, BOOL hasSize, ULONGLONG size, BOOL hasTime, FILETIME time)
{
    if (!hasSize || !hasTime)
        return std::string();
    char buf[64];
    _snprintf_s(buf, _TRUNCATE, "|%I64u|%08lx%08lx", size, time.dwHighDateTime, time.dwLowDateTime);
    return path + "|" + id + buf;
}

// The dimensions of a preview a device handed over, before memory is taken for it (at most 64 MB).
inline BOOL SalWpdPreviewSizeOk(unsigned width, unsigned height)
{
    return width > 0 && height > 0 && width <= 16384 && height <= 16384 && (unsigned __int64)width * height <= 16 * 1024 * 1024;
}

// Is it worth asking the device for a preview of the file? Pictures and videos by their extension (a phone
// has none for others, and each question costs a request).
inline BOOL SalWpdMayHavePreview(const char* name)
{
    static const char* const exts[] = {"jpg", "jpeg", "jpe", "jfif", "png", "gif", "bmp", "tif", "tiff", "webp", "heic", "heif", "hif", "avif", "jxl",
                                       "dng", "arw", "cr2", "cr3", "crw", "nef", "nrw", "orf", "pef", "raf", "raw", "rw2", "srw", "x3f",
                                       "mp4", "m4v", "mov", "3gp", "3g2", "avi", "mkv", "webm", "wmv", "mpg", "mpeg", "mts", "m2ts", "asf"};
    const char* dot = name != NULL ? strrchr(name, '.') : NULL;
    if (dot == NULL)
        return FALSE;
    for (int i = 0; i < (int)(sizeof(exts) / sizeof(exts[0])); i++)
        if (_stricmp(dot + 1, exts[i]) == 0)
            return TRUE;
    return FALSE;
}

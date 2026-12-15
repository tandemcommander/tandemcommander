// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// The top-index memory of a plug-in file system's panel (feature 494)
//
// When the user enters a subdirectory with Enter, the plug-in remembers the
// panel's top index for the path it left, and gives it back when the user
// returns to that path with Enter on "..". One memory keeps one chain of
// levels: the last remembered path and the top index of every level entered
// from it (the oldest dropped when 'Levels' are kept).
//
// The Registry Editor kept the path in WCHAR[MAX_PATH] while its panel can
// show a key of 511 characters, and copied it with wcscpy: Enter below a key
// over 259 characters wrote past the array into the top indexes and their
// count, and the next store wrote at an offset taken from the key name.
//
// CSalTopIndexMemW keeps the path in 'PathCap' characters and measures every
// path before copying it: a path that does not fit (or NULL) clears the
// memory - it is never cut (a cut path could match another key) and nothing
// is written outside the object. For every path that fits, the decisions are
// the ones the plug-in had (case-insensitive comparison by CompareStringW of
// the user's locale, a trailing backslash ignored).
//
// Header-only (the plug-ins cannot compile a .cpp from src\common); needs
// <windows.h>; checked by saltests (topindex494_tests.inc). Contract:
// specs/494-regedt-topindex-deep/contracts/topindexmem.md.
//

template <int PathCap, int Levels>
class CSalTopIndexMemW
{
    static_assert(PathCap >= 2, "CSalTopIndexMemW: PathCap must be at least 2");
    static_assert(Levels >= 1, "CSalTopIndexMemW: Levels must be at least 1");

protected:
    WCHAR Path[PathCap];    // path for the last remembered top index
    int TopIndexes[Levels]; // remembered top indexes, oldest first
    int TopIndexesCount;    // number of remembered top indexes

public:
    enum
    {
        PathCapacity = PathCap, // characters of the path buffer, with its terminator
        LevelCapacity = Levels
    };

    CSalTopIndexMemW() { Clear(); }

    void Clear() // clear the memory
    {
        Path[0] = L'\0';
        TopIndexesCount = 0;
    }

    int GetCount() const { return TopIndexesCount; }
    LPCWSTR GetPath() const { return Path; }

    // remember 'topIndex' for leaving 'path' downwards; a path that does not
    // fit 'PathCap' clears the memory instead
    void Push(LPCWSTR path, int topIndex)
    {
        if (path == NULL)
        {
            Clear();
            return;
        }
        size_t len = wcslen(path);
        if (len >= (size_t)PathCap)
        {
            Clear(); // refused: never cut, never written past Path
            return;
        }

        // determine whether path continues Path (path==Path+"\\name")
        LPCWSTR s = path + len;
        if (s > path && *(s - 1) == L'\\')
            s--;
        BOOL ok;
        if (s == path)
            ok = FALSE;
        else
        {
            if (s > path && *s == L'\\')
                s--;
            while (s > path && *s != L'\\')
                s--;

            int l = (int)wcslen(Path);
            if (l > 0 && Path[l - 1] == L'\\')
                l--;
            ok = s - path == l &&
                 CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, path, l, Path, l) == CSTR_EQUAL;
        }

        if (ok) // continues -> remember the next top index
        {
            if (TopIndexesCount == Levels) // drop the oldest top index
            {
                for (int i = 0; i < Levels - 1; i++)
                    TopIndexes[i] = TopIndexes[i + 1];
                TopIndexesCount--;
            }
            memcpy(Path, path, (len + 1) * sizeof(WCHAR));
            TopIndexes[TopIndexesCount++] = topIndex;
        }
        else // does not continue -> the first top index of a new chain
        {
            memcpy(Path, path, (len + 1) * sizeof(WCHAR));
            TopIndexesCount = 1;
            TopIndexes[0] = topIndex;
        }
    }

    // the top index for returning to 'path'; FALSE -> not remembered
    BOOL FindAndPop(LPCWSTR path, int& topIndex)
    {
        if (path == NULL)
        {
            Clear();
            return FALSE;
        }
        // determine whether path matches Path (path==Path)
        int l1 = (int)wcslen(path);
        if (l1 > 0 && path[l1 - 1] == L'\\')
            l1--;
        int l2 = (int)wcslen(Path);
        if (l2 > 0 && Path[l2 - 1] == L'\\')
            l2--;
        if (l1 == l2 &&
            CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, path, l1, Path, l1) == CSTR_EQUAL)
        {
            if (TopIndexesCount > 0)
            {
                LPWSTR s = Path + wcslen(Path);
                if (s > Path && *(s - 1) == L'\\')
                    s--;
                if (s > Path && *s == L'\\')
                    s--;
                while (s > Path && *s != L'\\')
                    s--;
                *s = L'\0';
                topIndex = TopIndexes[--TopIndexesCount];
                return TRUE;
            }
            else // no longer kept (never stored, or dropped as the oldest)
            {
                Clear();
                return FALSE;
            }
        }
        else // another path -> clear the memory after a long jump
        {
            Clear();
            return FALSE;
        }
    }
};

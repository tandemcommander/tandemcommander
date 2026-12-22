// SPDX-FileCopyrightText: 2026 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

// Feature 529: makes a file-name component valid for Windows WITHOUT shortening it - the same
// changes as the core's SalMakeValidFileNameComponent (salamdr5.cpp), which also cuts the name to
// MAX_PATH - 4 bytes for the plug-in contract (a name of 170 CJK letters with a '?' lost half of
// itself and its extension in the FTP plug-in's automatic rename). The length is the caller's
// question, in UTF-16 units (salpathfits.h): this rule never cuts.
//
//   - white-space and '.' at the end are removed (the file system drops them anyway); a name of
//     only those becomes "_";
//   - characters below or equal to ' ' become ' ', the characters * ? \ / < > | " : become '_';
//   - a reserved device name ("prn", "com1", ...) gets '_': "prn" -> "prn_", "prn.txt" -> "prn_.txt".
//
// The buffer must hold strlen(name) + 2 bytes (the name grows by at most one byte; an empty name
// becomes "_"). Bytes of UTF-8 / WTF-8 at or above 0x80 are never changed, so a letter is never
// split. Header-only: plug-ins include it (FTP).

#pragma once

#include <string.h>

namespace SalValidNameDetail
{
    inline char Upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

    inline bool SameAscii3(const char* s, const char* dev)
    {
        return Upper(s[0]) == dev[0] && Upper(s[1]) == dev[1] && Upper(s[2]) == dev[2];
    }

    // the text from 's' to 'end' (trailing white-space ignored) is a reserved device name
    inline bool IsDeviceName(const char* s, const char* end)
    {
        while (end > s && (unsigned char)*(end - 1) <= ' ')
            end--;
        if (end - s == 3)
        {
            static const char* const dev1[] = {"CON", "PRN", "AUX", "NUL"};
            for (const char* d : dev1)
                if (SameAscii3(s, d))
                    return true;
        }
        if (end - s == 4 && *(end - 1) >= '1' && *(end - 1) <= '9')
        {
            static const char* const dev2[] = {"COM", "LPT"};
            for (const char* d : dev2)
                if (SameAscii3(s, d))
                    return true;
        }
        return false;
    }
} // namespace SalValidNameDetail

inline void SalMakeValidNameNoCutU8(char* name)
{
    if (name == NULL)
        return;
    char* start = name;
    bool testSimple = true;
    bool simple = true; // a simple name may be a reserved device name ("lpt1", "prn"): '_' appended
    bool wasSpace = false;

    // white-space and '.' at the end
    char* s = name + strlen(name) - 1;
    while (s >= start && ((unsigned char)*s <= ' ' || *s == '.'))
        s--;
    if (s >= start)
        *(s + 1) = 0;
    else
    {
        strcpy(start, "_");
        simple = false;
        testSimple = false;
    }

    char* p = name;
    while (*p != 0)
    {
        unsigned char c = (unsigned char)*p;
        if (testSimple && c > ' ' && (c < 'a' || c > 'z') && (c < 'A' || c > 'Z') && (c < '0' || c > '9'))
        {
            simple = false; // both "prn.txt" and "prn  .txt" are reserved names
            testSimple = false;
            if (c == '.' && p > start && SalValidNameDetail::IsDeviceName(start, p))
            {
                // "prn.txt" -> "prn_.txt": the rest moves by one byte
                size_t rest = strlen(p);
                memmove(p + 1, p, rest + 1);
                *p++ = '_';
                c = (unsigned char)*p; // the '.'
            }
        }
        if (c <= ' ')
        {
            wasSpace = true;
            *p = ' '; // every white-space becomes ' '
        }
        else
        {
            if (testSimple && wasSpace)
            {
                simple = false; // "prn bla.txt" is not a reserved name
                testSimple = false;
            }
        }
        switch (*p)
        {
        case '*':
        case '?':
        case '\\':
        case '/':
        case '<':
        case '>':
        case '|':
        case '"':
        case ':':
            *p = '_';
            break;
        }
        p++;
    }
    if (simple && SalValidNameDetail::IsDeviceName(start, p)) // "prn" -> "prn_"
    {
        *p++ = '_';
        *p = 0;
    }
}

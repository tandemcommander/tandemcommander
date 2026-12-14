// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// cabname.h (feature 381)
//
// How the UnCAB plug-in reads the stored bytes of a cabinet entry name.
// Header-only, so saltests checks the rule without the plug-in.
//
// A cabinet stores a name either in the local code page or - when the entry's
// attributes carry _A_NAME_IS_UTF - in UTF-8. A Windows file name may hold an
// unpaired UTF-16 surrogate; written as UTF-8 it becomes the 3-byte WTF-8 form,
// which a strict UTF-8 test rejects. Such a name is accepted byte for byte (the
// program's names are WTF-8 since feature 066; like the core, a pair written as
// two 3-byte surrogate sequences is read as that pair - SplIsWtf8); bytes that are
// not even that are refused when flagged, never guessed into another name.
//

#include "../shared/splunicode.h" // SplIsWtf8

// _A_NAME_IS_UTF of the SDK's fdi.h (uncab.cpp asserts they are equal)
#define CABNAME_A_NAME_IS_UTF 0x80

enum CCabNameRead
{
    CABNAME_UTF8,     // the bytes are the UTF-8 (WTF-8) name - take them verbatim
    CABNAME_CODEPAGE, // the bytes are in the local code page - convert
    CABNAME_REFUSE,   // flagged UTF-8 but malformed - refuse the name
};

// 'attribs' = the entry's attributes, or -1 where FDI does not report them
// (fdintPARTIAL_FILE): the encoding is then guessed - valid WTF-8 is taken as
// UTF-8, anything else as the code page
inline CCabNameRead CabNameReadAs(const char* name, int attribs)
{
    BOOL wtf8 = SplIsWtf8(name);
    if (attribs < 0)
        return wtf8 ? CABNAME_UTF8 : CABNAME_CODEPAGE;
    if ((attribs & CABNAME_A_NAME_IS_UTF) == 0)
        return CABNAME_CODEPAGE;
    return wtf8 ? CABNAME_UTF8 : CABNAME_REFUSE;
}

// Feature 479: the next-cabinet and next-disk names of a cabinet header. The plug-in joins the
// next-cabinet name to the current cabinet's folder (and FDI opens that path itself), so it must be
// one plain file name: non-empty, no '\', '/' or ':' (a path, a drive, a stream), and not made only of
// dots and spaces (Windows strips those at the end of a name: "..", ". ." name a folder). Bytes >= 0x80
// are not examined - in UTF-8 they never form these ASCII bytes. Contract:
// specs/479-uncab-dotdot-name/contracts/name-rules.md (C1)
inline bool CabNextNameIsPlain(const char* name)
{
    if (name == NULL || name[0] == 0)
        return false;
    bool onlyDots = true;
    for (const char* s = name; *s != 0; s++)
    {
        if (*s == '\\' || *s == '/' || *s == ':')
            return false;
        if (*s != '.' && *s != ' ')
            onlyDots = false;
    }
    return !onlyDots;
}

// C2: 'stored' = the header's bytes as FDI keeps them (the code page), 'decoded' = their UTF-8 form
// the plug-in uses. Both readings must be plain: the plug-in's Open() reads the bytes FDI joined as
// UTF-8 first when they are valid (WTF-8), and a DBCS trail byte 0x5C hides a '\' from the code-page
// reading only.
inline bool CabNextNameAccepted(const char* stored, const char* decoded)
{
    if (!CabNextNameIsPlain(decoded))
        return false;
    return stored != NULL && (!SplIsWtf8(stored) || CabNextNameIsPlain(stored));
}

// C3 (review 1 of 479): the header's next-cabinet ('cab') and next-disk ('disk') names, each as stored
// and decoded (decoded NULL = it could not be decoded). An empty next-cabinet name = the set ends here:
// accepted, the disk name unused. Otherwise the cabinet name must be accepted (C2), and the disk name -
// only shown in the next-volume dialog - must be empty (makecab writes an empty label when the
// template is empty) or accepted.
inline bool CabNextNamesAccepted(const char* cabStored, const char* cabDecoded, const char* diskStored,
                                 const char* diskDecoded)
{
    if (cabStored == NULL || cabStored[0] == 0)
        return true;
    if (!CabNextNameAccepted(cabStored, cabDecoded))
        return false;
    if (diskStored == NULL || diskStored[0] == 0)
        return true;
    return CabNextNameAccepted(diskStored, diskDecoded);
}

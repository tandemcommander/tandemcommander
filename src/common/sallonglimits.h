// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// sallonglimits.h
//
// Feature 524: the pure decisions behind the places whose path limits were kept in UTF-8 bytes
// by features 097 and 101 and now follow Windows (UTF-16 units, the limit of the place; the
// length rule itself is SalPathFitsU8 of salpathfits.h).
//
//   SalExternalArchiverTakesLongPaths  which external (console) archivers take long paths
//   SalExternalArchiveNameFits         the archive name rule of an external archiver
//   SalExternalArchiverUidOfCommand    which external archiver a command calls
//   SalUnpackCommandNamesTarget        whether an unpack command says where to unpack (554)
//   SalWorkingDirAncestorLen           the deepest folder above a long one a program may run in
//   SalWorkingDirChoice                the folder a started program runs in: the folder, its short
//                                      form, or refused
//   SalCmdLinePathFitsOlderCopy        a -L/-R/-A path an older running copy can take whole
//   SalLongPathsBlockBuild / Parse     the content of the long-path hand-over between copies
//                                      (contracts/command-line-handover.md of feature 524)
//
// Header-only, no globals; saltests checks it (TestLongLimits524).
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

#include "salpathfits.h"

// external archiver ids (CArchiverConfig "Packer UID"; the same values as ARC_UID_* of pack.h)
#define SAL_EXTARC_UID_RAR32 2
#define SAL_EXTARC_UID_7ZIP 13

// TRUE for an external archiver whose console program takes a path to Windows' limit: 7-Zip
// (22.01 measured, feature 524 research R2: an archive, a target folder and a list file of 5,000
// units). Every other one (RAR, not measured - a leftover item) keeps the classic 259 units.
inline BOOL SalExternalArchiverTakesLongPaths(int uid)
{
    return uid == SAL_EXTARC_UID_7ZIP;
}

// TRUE when the archive name 'nameU8' fits what the external archiver 'uid' takes: the extended
// limit for one that takes long paths, the classic 259 units for the rest - units, never bytes
inline BOOL SalExternalArchiveNameFits(int uid, const char* nameU8)
{
    return SalPathFitsU8(nameU8, SalExternalArchiverTakesLongPaths(uid) ? SAL_PATHFIT_EXTENDED : SAL_PATHFIT_CLASSIC);
}

// the external archiver a command calls: SAL_EXTARC_UID_7ZIP when it starts (after blanks and an
// optional quote) with "$(SevenZipExecutable)", SAL_EXTARC_UID_RAR32 with "$(Rar32bitExecutable)" -
// the variables the program's own tables, the default entries and Archivers Autoconfiguration
// write (letters in any case, as ExpandVarString matches them); 0 for anything else (a program
// given by its own path: its limits are not known, it keeps the classic ones)
inline int SalExternalArchiverUidOfCommand(const char* command)
{
    if (command == NULL)
        return 0;
    while (*command == ' ' || *command == '\t')
        command++;
    if (*command == '"')
        command++;
    static const char sevenZip[] = "$(SevenZipExecutable)";
    static const char rar[] = "$(Rar32bitExecutable)";
    if (_strnicmp(command, sevenZip, sizeof(sevenZip) - 1) == 0)
        return SAL_EXTARC_UID_7ZIP;
    if (_strnicmp(command, rar, sizeof(rar) - 1) == 0)
        return SAL_EXTARC_UID_RAR32;
    return 0;
}

// feature 554: TRUE when an unpack command names the folder to unpack into, $(TargetPath) or
// $(TargetDOSPath) (letters in any case and "$$" = a dollar sign, as ExpandVarString reads them);
// a command that does not unpacks into its working folder
inline BOOL SalUnpackCommandNamesTarget(const char* command)
{
    for (const char* s = command; s != NULL && *s != 0; s++)
    {
        if (*s != '$')
            continue;
        s++;
        if (*s == 0)
            break;
        if (*s != '(')
            continue;
        size_t len = strcspn(s + 1, "):"); // ':' starts a width
        if (len == 10 && _strnicmp(s + 1, "TargetPath", len) == 0 ||
            len == 13 && _strnicmp(s + 1, "TargetDOSPath", len) == 0)
            return TRUE;
    }
    return FALSE;
}

#define SAL_WORKDIR_FOLDER 0  // the folder itself
#define SAL_WORKDIR_SHORT 1   // its short (8.3) form
#define SAL_WORKDIR_REFUSED 2 // neither fits: refuse, never run elsewhere

// the folder a started program runs in: 'folderU8' when it fits SAL_PATHFIT_WORKDIR, else
// 'shortU8' (its short form, NULL or "" when the volume has none) when that fits, else refused
inline int SalWorkingDirChoice(const char* folderU8, const char* shortU8)
{
    if (SalPathFitsU8(folderU8, SAL_PATHFIT_WORKDIR))
        return SAL_WORKDIR_FOLDER;
    if (shortU8 != NULL && shortU8[0] != 0 && SalPathFitsU8(shortU8, SAL_PATHFIT_WORKDIR))
        return SAL_WORKDIR_SHORT;
    return SAL_WORKDIR_REFUSED;
}

// the deepest folder at or above 'folderU8' that fits SAL_PATHFIT_WORKDIR, for a program whose every
// path on its command line is absolute (where it runs does not matter to it): returns how many bytes
// of 'folderU8' that folder takes - up to and with a backslash ("C:\" = 3), or the whole 'folderU8'
// when it fits itself; 0 when 'folderU8' has no root ("X:\" or "\\server\share\") or not even
// the root fits. A WTF-8 character is never split (the cut is always at a backslash).
inline int SalWorkingDirAncestorLen(const char* folderU8)
{
    if (folderU8 == NULL)
        return 0;
    int root; // bytes of the root with its backslash
    if (((folderU8[0] >= 'a' && folderU8[0] <= 'z') || (folderU8[0] >= 'A' && folderU8[0] <= 'Z')) &&
        folderU8[1] == ':' && folderU8[2] == '\\')
    {
        root = 3;
    }
    else if (folderU8[0] == '\\' && folderU8[1] == '\\' && folderU8[2] != '?' && folderU8[2] != '.')
    {
        const char* server = strchr(folderU8 + 2, '\\'); // end of the server name
        if (server == NULL || server == folderU8 + 2 || server[1] == 0 || server[1] == '\\')
            return 0;
        const char* share = strchr(server + 1, '\\'); // end of the share name
        root = share != NULL ? (int)(share - folderU8) + 1 : (int)strlen(folderU8) + 1; // + its backslash
    }
    else
        return 0;
    int best = 0;
    int units = 0;
    int i = 0;
    while (folderU8[i] != 0)
    {
        int len = SalPathFitsDetail::CharLen(folderU8 + i);
        units += len == 4 ? 2 : 1;
        i += len;
        if (units > SAL_CLASSIC_PATH_MAX_UNITS)
            return best;
        if (folderU8[i - 1] == '\\' && i >= root)
            best = i; // the folder up to here, with its backslash
    }
    // the whole folder without a trailing backslash: counted with one (SAL_PATHFIT_WORKDIR)
    if (i > 0 && folderU8[i - 1] != '\\' && i + 1 >= root && units + 1 <= SAL_CLASSIC_PATH_MAX_UNITS)
        best = i;
    return best;
}

// the -L/-R/-A fields of a running copy before 524 hold 2 * MAX_PATH bytes with the terminator
#define SAL_OLDER_COPY_CMDLINE_PATH_BYTES (2 * MAX_PATH)

// TRUE when the path (NULL = not given) fits the field of an older copy whole
inline BOOL SalCmdLinePathFitsOlderCopy(const char* pathU8)
{
    return pathU8 == NULL || strlen(pathU8) < SAL_OLDER_COPY_CMDLINE_PATH_BYTES;
}

// one path of the hand-over with its terminator fits this many bytes (the core's SAL_MAX_PATH_UTF8:
// 32,767 units of up to 3 bytes, plus the terminator)
#define SAL_LONGPATHS_MAX_PATH_BYTES (32767 * 3 + 1)
// the most the content may have: three paths with their terminators
#define SAL_LONGPATHS_MAX_BYTES (3 * SAL_LONGPATHS_MAX_PATH_BYTES)

// the content of the hand-over: left, right and active path (NULL = "") each followed by 0, written
// into 'buf' of 'bufSize' bytes; returns the bytes written, 0 when it does not fit 'bufSize' or a
// path is longer than SAL_LONGPATHS_MAX_PATH_BYTES - 1
inline DWORD SalLongPathsBlockBuild(const char* left, const char* right, const char* active, char* buf, DWORD bufSize)
{
    const char* parts[3] = {left != NULL ? left : "", right != NULL ? right : "", active != NULL ? active : ""};
    DWORD pos = 0;
    for (int i = 0; i < 3; i++)
    {
        size_t len = strlen(parts[i]);
        if (len >= SAL_LONGPATHS_MAX_PATH_BYTES || (size_t)pos + len + 1 > bufSize)
            return 0;
        memcpy(buf + pos, parts[i], len + 1);
        pos += (DWORD)(len + 1);
    }
    return pos;
}

// the bytes SalLongPathsBlockBuild needs for the three paths (0 when a path is too long)
inline DWORD SalLongPathsBlockSize(const char* left, const char* right, const char* active)
{
    const char* parts[3] = {left != NULL ? left : "", right != NULL ? right : "", active != NULL ? active : ""};
    DWORD size = 0;
    for (int i = 0; i < 3; i++)
    {
        size_t len = strlen(parts[i]);
        if (len >= SAL_LONGPATHS_MAX_PATH_BYTES)
            return 0;
        size += (DWORD)(len + 1);
    }
    return size;
}

// reads the content of 'size' bytes at 'data' (a view of the requester's mapping): TRUE when it
// holds exactly three 0-terminated strings in its 'size' bytes (3 .. SAL_LONGPATHS_MAX_BYTES), each
// shorter than SAL_LONGPATHS_MAX_PATH_BYTES; 'parts' then point into 'data' (left, right, active)
inline BOOL SalLongPathsBlockParse(const char* data, DWORD size, const char* parts[3])
{
    if (data == NULL || size < 3 || size > SAL_LONGPATHS_MAX_BYTES)
        return FALSE;
    DWORD pos = 0;
    for (int i = 0; i < 3; i++)
    {
        const char* end = (const char*)memchr(data + pos, 0, size - pos);
        if (end == NULL)
            return FALSE;
        DWORD len = (DWORD)(end - (data + pos));
        if (len >= SAL_LONGPATHS_MAX_PATH_BYTES)
            return FALSE;
        parts[i] = data + pos;
        pos += len + 1;
        if (i < 2 && pos >= size)
            return FALSE;
    }
    return pos == size; // nothing after the third terminator
}

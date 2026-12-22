// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// sallistingname.h
//
// Which names the panel listing takes (CSalamanderDirectory::AddFile / AddDir,
// src/zip.cpp). Header-only, no globals; saltests checks it.
//
// The panel formats every listed name into fixed buffers of SAL_FIND_NAME_U8
// (3 * MAX_PATH = 780) bytes - the column-width measuring, drawing, quick
// search, the info line. Feature 222 bounded the names to fit, but only for an
// entry added with a folder part; an entry with no folder part (path == NULL:
// every file-system plug-in, the root of an archive) skipped the bound, so a
// tar member of 300 CJK letters (904 bytes) overflowed the stack when the
// archive was opened (feature 321).
//
//   with a folder part   unchanged (feature 222): the folder part and a
//                        folder's name at most MAX_PATH - 5 bytes; a file's
//                        name longer than that only below SAL_FIND_NAME_U8
//                        bytes and at most 255 UTF-16 units
//   no folder part       a name below SAL_FIND_NAME_U8 bytes, file or folder -
//                        nothing else is refused: file-system plug-ins list
//                        names over 255 UTF-16 units (registry value names,
//                        FTP servers)
//
// Feature 528 (interface 113): a listing of an archiver that declared a longer path
// ('limit' > MAX_PATH, bytes with the terminator) takes with a folder part
//   the whole path (folder part, backslash, name) below 'limit' bytes and at most
//   32,767 UTF-16 units; every folder in it at most 255 units and at most
//   SAL_LISTING_MAX_DEPTH of them; a file's name as above, a folder's name as a
//   folder of a path. With no folder part: as above.
//
//*****************************************************************************

#include <stddef.h>

#include "salmaskname.h" // SalNameTooLongForFileSystemU8
#include "salpathfits.h" // SalUtf16UnitsU8

// feature 528: the deepest folder of a listing (spl_com.h, contract plugin-api-113.md section 5)
#ifndef SAL_LISTING_MAX_DEPTH
#define SAL_LISTING_MAX_DEPTH 4000
#endif // SAL_LISTING_MAX_DEPTH
#define SAL_LISTING_MAX_UNITS 32767

// the panel's name buffers (SAL_FIND_NAME_U8, salfileio.h - the core checks they are equal)
#define SAL_LISTING_NAME_MAX_BYTES (3 * MAX_PATH)
// a folder part, and a folder's own name in a folder part (feature 222)
#define SAL_LISTING_PATH_MAX_BYTES (MAX_PATH - 5)

// a file 'name' ('nameLen' bytes) added under 'path' ('pathLen' bytes, or NULL = no folder part)
inline bool SalListingAcceptsFileU8(const char* path, size_t pathLen, const char* name, size_t nameLen)
{
    if (path == NULL)
        return nameLen < SAL_LISTING_NAME_MAX_BYTES;
    if (pathLen > SAL_LISTING_PATH_MAX_BYTES)
        return false;
    return nameLen <= SAL_LISTING_PATH_MAX_BYTES ||
           (nameLen < SAL_LISTING_NAME_MAX_BYTES && !SalNameTooLongForFileSystemU8(name));
}

// a folder named with 'nameLen' bytes added under 'path' ('pathLen' bytes, or NULL)
inline bool SalListingAcceptsDirU8(const char* path, size_t pathLen, size_t nameLen)
{
    if (path == NULL)
        return nameLen < SAL_LISTING_NAME_MAX_BYTES;
    return pathLen <= SAL_LISTING_PATH_MAX_BYTES && nameLen <= SAL_LISTING_PATH_MAX_BYTES;
}

// feature 528: the folder part 'path' of a listing that takes long paths: every folder of it is one the
// panel can show, 'depth' (may be NULL) gets their number
inline bool SalListingFoldersFitU8(const char* path, int* depth)
{
    int n = 0;
    const char* s = path;
    while (*s != 0)
    {
        if (*s == '\\')
        {
            s++;
            continue;
        }
        int units = 0;
        const char* begin = s;
        while (*s != 0 && *s != '\\')
        {
            int len = SalPathFitsDetail::CharLen(s);
            units += len == 4 ? 2 : 1;
            s += len;
        }
        if (units > SAL_PATHFIT_NAME_MAX_UNITS || s - begin >= SAL_LISTING_NAME_MAX_BYTES || ++n > SAL_LISTING_MAX_DEPTH)
            return false;
    }
    if (depth != NULL)
        *depth = n;
    return true;
}

// feature 528: as SalListingAcceptsFileU8 for a listing with the path size 'limit' (<= MAX_PATH = the old rule)
inline bool SalListingAcceptsFileLimitU8(const char* path, size_t pathLen, const char* name, size_t nameLen, int limit)
{
    if (path == NULL || limit <= MAX_PATH)
        return SalListingAcceptsFileU8(path, pathLen, name, nameLen);
    return SalListingAcceptsFileU8("", 0, name, nameLen) && pathLen + 1 + nameLen < (size_t)limit &&
           SalListingFoldersFitU8(path, NULL) &&
           SalUtf16UnitsU8(path) + 1 + SalUtf16UnitsU8(name) <= SAL_LISTING_MAX_UNITS;
}

// feature 528: as SalListingAcceptsDirU8; a folder's contents have it in their folder part, so its name and
// depth follow the rule of one
inline bool SalListingAcceptsDirLimitU8(const char* path, size_t pathLen, const char* name, size_t nameLen, int limit)
{
    if (path == NULL || limit <= MAX_PATH)
        return SalListingAcceptsDirU8(path, pathLen, nameLen);
    int depth = 0;
    return nameLen < SAL_LISTING_NAME_MAX_BYTES && !SalNameTooLongForFileSystemU8(name) &&
           pathLen + 1 + nameLen < (size_t)limit && SalListingFoldersFitU8(path, &depth) &&
           depth < SAL_LISTING_MAX_DEPTH &&
           SalUtf16UnitsU8(path) + 1 + SalUtf16UnitsU8(name) <= SAL_LISTING_MAX_UNITS;
}

// feature 528: may 'path' (a folder or a file inside an archive) be given to an archiver with the path size
// 'limit' (<= MAX_PATH = an older one, which copies it into char[MAX_PATH])?
inline bool SalPathInArchiveFitsU8(const char* path, int limit)
{
    return strlen(path) < (size_t)limit && (limit <= MAX_PATH || SalUtf16UnitsU8(path) <= SAL_LISTING_MAX_UNITS);
}

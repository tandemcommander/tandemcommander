// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salfspathfits.h
//
// Feature 528: which path of a plug-in's file system ("fsName:userPart") a plug-in takes
// (specs/528-plugin-long-paths/contracts/plugin-api-113.md, sections 1 and 2).
//
//   a plug-in with the old limits   the user part below MAX_PATH bytes, exactly as before
//   a plug-in that declared more    the user part fits the declared size (bytes with the terminator)
//                                   and the whole path is at most 32,767 UTF-16 units
//
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

#include <string.h>

#include "salpathfits.h" // SalUtf16UnitsU8

// the longest path in UTF-16 units, the name of the file system and the colon included
#define SAL_FSPATH_MAX_UNITS 32767

// the size a plug-in answered, limited to the range of the contract; 'maxSize' = SAL_MAX_PATH_UTF8
inline int SalPluginPathBufSize(int answered, int maxSize)
{
    return answered < MAX_PATH ? MAX_PATH : (answered > maxSize ? maxSize : answered);
}

// TRUE when a plug-in with the path size 'bufSize' takes 'userPart' of a path whose "fsName:" has
// 'prefixLen' bytes (ASCII)
inline BOOL SalFSUserPartFits(int prefixLen, const char* userPart, int bufSize)
{
    if (userPart == NULL)
        return FALSE;
    size_t len = strlen(userPart);
    if (bufSize <= MAX_PATH)
        return len < MAX_PATH;
    return len < (size_t)bufSize && prefixLen + SalUtf16UnitsU8(userPart) <= SAL_FSPATH_MAX_UNITS;
}

// the same for a whole "fsName:userPart"; a text without a colon is no such path: FALSE
inline BOOL SalFSPathFits(const char* fsPath, int bufSize)
{
    const char* colon = fsPath != NULL ? strchr(fsPath, ':') : NULL;
    return colon != NULL && SalFSUserPartFits((int)(colon - fsPath) + 1, colon + 1, bufSize);
}

// bytes of 'text' with its terminator; 'two' = two strings one behind the other, both with their
// terminators ("path\0mask\0", CopyOrMoveFromFS modes 3 and 5)
inline size_t SalTextSizeWithNull(const char* text, bool two)
{
    size_t len = strlen(text) + 1;
    return two ? len + strlen(text + len) + 1 : len;
}

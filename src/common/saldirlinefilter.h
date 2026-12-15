// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldirlinefilter.h
//
// The text of a panel's directory line while its filter is on (feature 498):
// the location followed by the whole filter - "C:\dir\*.txt" for a disk or an
// archive (a backslash is added unless the location ends in one), "ftp:/path:*.txt"
// for a plug-in file system (the colon separates the filter). Header-only, no
// globals; CFilesWindow::DirectoryLineSetText (src/fileswn1.cpp) uses it and
// saltests checks it.
//
// The filter can hold up to MAX_GROUPMASK - 1 bytes (a tab's filter, Change
// Filter since 498); the line used to copy it into MAX_PATH bytes, so a longer
// filter was shown cut, possibly inside a UTF-8 character. Nothing is cut here:
// the buffer is sized for both texts.
//
//*****************************************************************************

#include <stdlib.h>
#include <string.h>

// returns a malloc'ed "location<sep>filter" ('pluginFS' FALSE: sep is a backslash, left out when
// the location already ends in one; TRUE: sep is ':'), or NULL when out of memory; the caller
// frees it; '*pathLen' (when not NULL) receives the length of the location part, the separator
// excluded
inline char* SalDirLineWithFilterAlloc(const char* location, const char* filter, bool pluginFS, int* pathLen)
{
    if (location == NULL)
        location = "";
    if (filter == NULL)
        filter = "";
    size_t l = strlen(location);
    size_t f = strlen(filter);
    char* buf = (char*)malloc(l + 1 + f + 1);
    if (buf == NULL)
        return NULL;
    memcpy(buf, location, l);
    size_t pos = l;
    if (pluginFS)
        buf[pos++] = ':';
    else if (l == 0 || location[l - 1] != '\\')
        buf[pos++] = '\\';
    memcpy(buf + pos, filter, f + 1);
    if (pathLen != NULL)
        *pathLen = (int)l;
    return buf;
}

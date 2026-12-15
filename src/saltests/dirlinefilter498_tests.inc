// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dirlinefilter498_tests.inc - feature 498 (Change Filter takes a panel filter as long as the panel
// holds it): saltests of src/common/saldirlinefilter.h, the directory line's text while a filter is
// on. Included by saltests.cpp.

#include "saldirlinefilter.h"

static void TestDirLineFilter498()
{
    // disk / archive: a backslash between, unless the location ends in one
    {
        int pl = -1;
        char* s = SalDirLineWithFilterAlloc("C:\\dir", "*.txt", false, &pl);
        CHECK(s != NULL && strcmp(s, "C:\\dir\\*.txt") == 0 && pl == 6);
        free(s);
        s = SalDirLineWithFilterAlloc("C:\\", "*.txt", false, &pl);
        CHECK(s != NULL && strcmp(s, "C:\\*.txt") == 0 && pl == 3);
        free(s);
    }
    // plug-in file system: a colon between, also after a backslash
    {
        int pl = -1;
        char* s = SalDirLineWithFilterAlloc("ftp:/srv/dir\\", "*.c", true, &pl);
        CHECK(s != NULL && strcmp(s, "ftp:/srv/dir\\:*.c") == 0 && pl == 13);
        free(s);
    }
    // the whole filter, at the panel's capacity (MAX_GROUPMASK - 1 = 1000 bytes): never cut at
    // MAX_PATH (the old line kept 259 bytes)
    {
        char filter[1001];
        memset(filter, 'q', 1000);
        filter[0] = '*';
        filter[1] = '.';
        filter[1000] = 0;
        char loc[4000];
        memset(loc, 'a', sizeof(loc) - 1); // a location longer than SAL_MAX_PATH_UTF8 is fine too
        loc[0] = 'C';
        loc[1] = ':';
        loc[2] = '\\';
        loc[sizeof(loc) - 1] = 0;
        int pl = -1;
        char* s = SalDirLineWithFilterAlloc(loc, filter, false, &pl);
        CHECK(s != NULL && pl == (int)strlen(loc) && strlen(s) == strlen(loc) + 1 + 1000);
        CHECK(s != NULL && s[pl] == '\\' && strcmp(s + pl + 1, filter) == 0);
        free(s);
    }
    // a UTF-8 filter over 259 bytes stays whole - the old copy cut it inside a character
    {
        char filter[1001];
        size_t n = 0;
        for (int i = 0; i < 333; i++) // U+4E2D, three bytes each: 999 bytes + '*'
        {
            filter[n++] = (char)0xE4;
            filter[n++] = (char)0xB8;
            filter[n++] = (char)0xAD;
        }
        filter[n++] = '*';
        filter[n] = 0;
        char* s = SalDirLineWithFilterAlloc("D:\\x", filter, false, NULL);
        CHECK(s != NULL && strncmp(s, "D:\\x\\", 5) == 0 && strcmp(s + 5, filter) == 0 && strlen(s) == 5 + 1000);
        free(s);
    }
    // an empty filter / NULL arguments: the location and its separator, nothing read past an end
    {
        char* s = SalDirLineWithFilterAlloc("C:\\dir", "", false, NULL);
        CHECK(s != NULL && strcmp(s, "C:\\dir\\") == 0);
        free(s);
        int pl = -1;
        s = SalDirLineWithFilterAlloc(NULL, NULL, true, &pl);
        CHECK(s != NULL && strcmp(s, ":") == 0 && pl == 0);
        free(s);
    }
}

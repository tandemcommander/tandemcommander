// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Names in the list file of an external archiver that reads the console or the Windows code page (feature 526).

#pragma once

#include "salunicode.h"

// 'name' (UTF-8; anything else is code-page text) in the code page 'codePage' (CP_OEMCP, CP_ACP), whole and
// exactly, into 'out' of 'outSize' bytes. ERROR_SUCCESS, or 'out' is empty and the name must be refused:
// ERROR_NO_UNICODE_TRANSLATION - the code page has no such letter (never '?' or a similar letter: that is
// another file), ERROR_FILENAME_EXCED_RANGE - it does not fit, ERROR_NOT_ENOUGH_MEMORY.
inline DWORD SalPackListText(const char* name, UINT codePage, char* out, int outSize)
{
    if (name == NULL || out == NULL || outSize <= 0)
        return ERROR_INVALID_PARAMETER;
    out[0] = 0;
    BOOL isU8 = SalU8ToW(name, -1, NULL, 0) != 0;
    if (!isU8 && codePage == CP_ACP) // such text already: the bytes as they are
    {
        size_t len = strlen(name);
        if (len >= (size_t)outSize)
            return ERROR_FILENAME_EXCED_RANGE;
        memcpy(out, name, len + 1);
        return ERROR_SUCCESS;
    }
    WCHAR* w = isU8 ? SalU8ToWAlloc(name) : SalLegacyToWAlloc(name);
    if (w == NULL)
        return ERROR_NOT_ENOUGH_MEMORY;
    BOOL lost = FALSE;
    int need = WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, w, -1, NULL, 0, NULL, &lost);
    DWORD err = need == 0 ? GetLastError() : lost ? ERROR_NO_UNICODE_TRANSLATION
                                         : need > outSize ? ERROR_FILENAME_EXCED_RANGE
                                                          : ERROR_SUCCESS;
    if (err == ERROR_SUCCESS &&
        WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, w, -1, out, outSize, NULL, &lost) == 0)
        err = GetLastError();
    free(w);
    if (err != ERROR_SUCCESS)
        out[0] = 0;
    return err;
}

// The length of the source folder as a DOS program counts it: bytes of its code page. The folder is not
// written to the list, so letters the code page lacks are no reason to refuse: they count as one each.
inline int SalPackListFolderLen(const char* folder, UINT codePage)
{
    WCHAR* w = SalLegacyToWAlloc(folder);
    int n = w != NULL ? WideCharToMultiByte(codePage, 0, w, -1, NULL, 0, NULL, NULL) : 0;
    free(w);
    return n > 0 ? n - 1 : (int)strlen(folder);
}

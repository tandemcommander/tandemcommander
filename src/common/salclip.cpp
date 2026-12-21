// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>
#include <shlobj.h> // DROPFILES

#include "salunicode.h"
#include "salpath.h" // SAL_MAX_PATH_W (feature 516)
#include "salclip.h"

HGLOBAL SalBuildWideDropFiles(const char* const* utf8Paths, int count)
{
    if (utf8Paths == NULL || count <= 0)
        return NULL;

    WCHAR** wide = (WCHAR**)calloc(count, sizeof(WCHAR*));
    if (wide == NULL)
        return NULL;

    HGLOBAL ret = NULL;
    SIZE_T totalChars = 1; // the final extra NUL of the double-NUL terminator
    int i;
    for (i = 0; i < count; i++)
    {
        wide[i] = SalU8ToWAlloc(utf8Paths[i]);
        if (wide[i] == NULL || wide[i][0] == 0)
            goto cleanup; // invalid UTF-8 or empty path: caller falls back to the legacy route
        totalChars += wcslen(wide[i]) + 1;
    }

    {
        SIZE_T size = sizeof(DROPFILES) + totalChars * sizeof(WCHAR);
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, size);
        if (h != NULL)
        {
            DROPFILES* df = (DROPFILES*)GlobalLock(h);
            if (df != NULL)
            {
                df->pFiles = sizeof(DROPFILES);
                df->fWide = TRUE;
                WCHAR* dst = (WCHAR*)((BYTE*)df + sizeof(DROPFILES));
                for (i = 0; i < count; i++)
                {
                    SIZE_T len = wcslen(wide[i]);
                    memcpy(dst, wide[i], (len + 1) * sizeof(WCHAR));
                    dst += len + 1;
                }
                *dst = 0; // double-NUL terminator (block is zero-inited, but be explicit)
                GlobalUnlock(h);
                ret = h;
            }
            else
                GlobalFree(h);
        }
    }

cleanup:
    for (i = 0; i < count; i++)
        free(wide[i]);
    free(wide);
    return ret;
}

int SalScanDropFiles(const DROPFILES* df, SIZE_T blockSize, int* longestLen)
{
    if (longestLen != NULL)
        *longestLen = 0;
    if (df == NULL || blockSize < sizeof(DROPFILES) || df->pFiles > blockSize)
        return -1;

    int count = 0;
    int longest = 0;
    if (df->fWide)
    {
        const WCHAR* s = (const WCHAR*)((const BYTE*)df + df->pFiles);
        SIZE_T remaining = (blockSize - df->pFiles) / sizeof(WCHAR);
        while (remaining > 0 && *s != 0)
        {
            SIZE_T len = 0;
            while (len < remaining && s[len] != 0)
                len++;
            if (len >= remaining)
                return -1; // unterminated string: malformed block
            count++;
            if ((int)len > longest)
                longest = (int)len;
            s += len + 1;
            remaining -= len + 1;
        }
        if (remaining == 0)
            return -1; // missing double-NUL terminator
    }
    else
    {
        const char* s = (const char*)df + df->pFiles;
        SIZE_T remaining = blockSize - df->pFiles;
        while (remaining > 0 && *s != 0)
        {
            SIZE_T len = 0;
            while (len < remaining && s[len] != 0)
                len++;
            if (len >= remaining)
                return -1;
            count++;
            if ((int)len > longest)
                longest = (int)len;
            s += len + 1;
            remaining -= len + 1;
        }
        if (remaining == 0)
            return -1;
    }
    if (longestLen != NULL)
        *longestLen = longest;
    return count;
}

int SalDropFilesFirstPathU8(const DROPFILES* df, SIZE_T blockSize, UINT acp, char** pathU8, int* count)
{
    if (pathU8 != NULL)
        *pathU8 = NULL;
    if (count != NULL)
        *count = 0;
    if (pathU8 == NULL)
        return SAL_DROPPATH_NONE;
    // the whole list must lie inside the block (SalScanDropFiles never reads past it); an offset
    // into the header is not a list
    if (df == NULL || blockSize < sizeof(DROPFILES) || df->pFiles < sizeof(DROPFILES))
        return SAL_DROPPATH_NONE;
    int n = SalScanDropFiles(df, blockSize, NULL);
    if (n <= 0)
        return SAL_DROPPATH_NONE;

    char* u8 = NULL;
    if (df->fWide)
    {
        const WCHAR* s = (const WCHAR*)((const BYTE*)df + df->pFiles);
        SIZE_T units = wcslen(s); // terminated inside the block (checked by the scan)
        if (units >= SAL_MAX_PATH_W)
            return SAL_DROPPATH_TOOLONG;
        u8 = SalWToU8Alloc(s, (int)units); // WTF-8: every UTF-16 text converts
        if (u8 == NULL)
            return SAL_DROPPATH_NOMEM;
    }
    else
    {
        const char* s = (const char*)df + df->pFiles;
        SIZE_T bytes = strlen(s); // terminated inside the block (checked by the scan)
        if (bytes > 0x7FFFFFFF)
            return SAL_DROPPATH_TOOLONG;
        // encoding-check: allow strict-probe-rejects-wtf8 - decodes a narrow DROPFILES list from the ANSI code page (the format's own encoding), not a UTF-8 probe: WTF-8 never reaches it; invalid bytes refuse the drop (feature 516)
        int units = MultiByteToWideChar(acp, MB_ERR_INVALID_CHARS, s, (int)bytes, NULL, 0);
        if (units <= 0)
            return SAL_DROPPATH_BADTEXT; // refused rather than guessed (substitutes = another name)
        if (units >= SAL_MAX_PATH_W)
            return SAL_DROPPATH_TOOLONG;
        WCHAR* w = (WCHAR*)malloc(((SIZE_T)units + 1) * sizeof(WCHAR));
        if (w == NULL)
            return SAL_DROPPATH_NOMEM;
        // encoding-check: allow strict-probe-rejects-wtf8 - decodes a narrow DROPFILES list from the ANSI code page (the format's own encoding), not a UTF-8 probe: WTF-8 never reaches it; invalid bytes refuse the drop (feature 516)
        if (MultiByteToWideChar(acp, MB_ERR_INVALID_CHARS, s, (int)bytes, w, units) != units)
        {
            free(w);
            return SAL_DROPPATH_BADTEXT;
        }
        w[units] = 0;
        u8 = SalWToU8Alloc(w, units);
        free(w);
        if (u8 == NULL)
            return SAL_DROPPATH_NOMEM;
    }
    *pathU8 = u8;
    if (count != NULL)
        *count = n;
    return SAL_DROPPATH_OK;
}

BOOL SalEditInsertFits(int textUnits, int selUnits, int insertUnits, int limitUnits)
{
    if (textUnits < 0 || selUnits < 0 || insertUnits < 0 || limitUnits < 0 || selUnits > textUnits)
        return FALSE;
    return (__int64)textUnits - selUnits + insertUnits <= (__int64)limitUnits;
}

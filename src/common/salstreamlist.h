// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// salstreamlist.h (feature 526)
//
// The names of a file's alternate data streams for the question before they are lost: UTF-8, whole,
// however many. They went through the system code page into 5000 bytes, so a name in another script was
// "??" and a long list ended without a word. Pure rules, no window: checked by saltests.
//
// A name comes as Windows gives it: ":name:$DATA" (NtQueryInformationFile, FileStreamInformation).

#pragma once

#include <stdlib.h>
#include <wchar.h>

#include "salheapstr.h"
#include "salunicode.h"

// the name between the colons; '*len' is its length
inline const WCHAR* SalStreamBareName(const WCHAR* name, size_t* len)
{
    if (*name == L':')
        name++;
    const WCHAR* end = name;
    while (*end != 0 && *end != L':')
        end++;
    *len = (size_t)(end - name);
    return name;
}

// TRUE when the only stream is one nobody misses: the mark of a downloaded file, or "encryptable",
// which Windows writes to thumbs.db
inline bool SalStreamsNotWorthAsking(const WCHAR* const* names, int count)
{
    if (count != 1 || names == NULL || names[0] == NULL)
        return false;
    size_t len;
    const WCHAR* bare = SalStreamBareName(names[0], &len);
    return len == 15 && _wcsnicmp(bare, L"Zone.Identifier", 15) == 0 ||
           len == 11 && _wcsnicmp(bare, L"encryptable", 11) == 0;
}

// "first, second, third" in UTF-8 (WTF-8). A control character is shown as \xNN, a stream without
// a name as "?". FALSE when memory is low ('out' is then empty).
inline bool SalStreamNamesToU8(const WCHAR* const* names, int count, CSalHeapString& out)
{
    out.Free();
    size_t need = 1;
    for (int i = 0; i < count; i++)
        need += 4 * wcslen(names[i]) + 3; // every unit as \xNN, or "?", and ", "
    WCHAR* text = need > 0x3FFFFFFF ? NULL : (WCHAR*)malloc(need * sizeof(WCHAR));
    if (text == NULL)
        return false;
    WCHAR* s = text;
    for (int i = 0; i < count; i++)
    {
        if (i > 0)
        {
            *s++ = L',';
            *s++ = L' ';
        }
        size_t len;
        const WCHAR* bare = SalStreamBareName(names[i], &len);
        if (len == 0)
            *s++ = L'?';
        for (size_t j = 0; j < len; j++)
        {
            if (bare[j] < L' ')
            {
                static const WCHAR hex[] = L"0123456789ABCDEF";
                *s++ = L'\\';
                *s++ = L'x';
                *s++ = hex[bare[j] >> 4];
                *s++ = hex[bare[j] & 15];
            }
            else
                *s++ = bare[j];
        }
    }
    *s = 0;
    char* u8 = SalWToU8Alloc(text);
    free(text);
    if (u8 == NULL)
        return false;
    out.Adopt(u8, strlen(u8) + 1);
    return true;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// salshellname.h (feature 526)
//
// The name IShellFolder::GetDisplayNameOf gives (STRRET) as UTF-8, whole. The wide form keeps every
// letter; the two narrow forms are code-page text by their definition.

#pragma once

#include <windows.h>
#include <objbase.h>
#include <shtypes.h>
#include <stdlib.h>

#include "salunicode.h"

// malloc'ed (free() it); NULL when memory is low or the form is unknown. Releases the wide string of
// '*str' - through 'alloc' when given (it frees only what it allocated itself), else CoTaskMemFree.
inline char* SalStrRetToU8Alloc(STRRET* str, const void* pidl, IMalloc* alloc = NULL)
{
    if (str == NULL)
        return NULL;
    if (str->uType == STRRET_WSTR)
    {
        char* u8 = str->pOleStr != NULL ? SalWToU8Alloc(str->pOleStr) : NULL;
        if (alloc == NULL)
            CoTaskMemFree(str->pOleStr);
        else
        {
            if (str->pOleStr != NULL && alloc->DidAlloc(str->pOleStr) != 0) // 1 = its own, -1 = it cannot tell
                alloc->Free(str->pOleStr);
        }
        str->pOleStr = NULL;
        return u8;
    }
    const char* text = NULL;
    if (str->uType == STRRET_CSTR)
        text = (const char*)str->cStr;
    else
    {
        if (str->uType == STRRET_OFFSET && pidl != NULL)
            text = (const char*)pidl + str->uOffset;
    }
    WCHAR* w = text != NULL ? SalAcpToWDisplayAlloc(text) : NULL;
    char* u8 = w != NULL ? SalWToU8Alloc(w) : NULL;
    free(w);
    return u8;
}

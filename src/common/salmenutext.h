// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salmenutext.h - feature 464: the label of a Windows menu item read with the wide API, whole, as UTF-8.
// The A read (GetMenuItemInfoA) returns at most as many bytes as the label has UTF-16 units, which cuts
// every non-ASCII label under the UTF-8 code page; the wide read holds every label. Used by the copy of a
// Windows menu into the program's own menus (CMenuPopup::LoadFromHandle) and checked by saltests.

#pragma once

#include <windows.h>
#include <stdlib.h>
#include "salunicode.h"

// 'textW' / 'lenW': what GetMenuItemInfoW (MIIM_STRING) returned for item 'pos' (by position) into a buffer of
// 'bufUnits' units (dwTypeData, cch). A label that may not have fit (lenW >= bufUnits - 1) is read again by its
// length. Returns the UTF-8 label (free()), or NULL: *empty = TRUE for an empty label, else low memory.
inline char* SalMenuItemTextU8Alloc(HMENU menu, UINT pos, const WCHAR* textW, int lenW, int bufUnits, BOOL* empty)
{
    *empty = FALSE;
    WCHAR* longText = NULL;
    if (textW == NULL)
        lenW = 0;
    else if (lenW >= bufUnits - 1) // may not have fit: ask for the length, read it whole
    {
        MENUITEMINFOW lmii;
        ZeroMemory(&lmii, sizeof(lmii));
        lmii.cbSize = sizeof(lmii);
        lmii.fMask = MIIM_STRING;
        lmii.dwTypeData = NULL;
        if (GetMenuItemInfoW(menu, pos, TRUE, &lmii) && lmii.cch >= (UINT)lenW)
        {
            longText = (WCHAR*)malloc((lmii.cch + 1) * sizeof(WCHAR));
            if (longText != NULL)
            {
                lmii.dwTypeData = longText;
                lmii.cch = lmii.cch + 1;
                if (GetMenuItemInfoW(menu, pos, TRUE, &lmii) && lmii.dwTypeData != NULL)
                {
                    textW = longText;
                    lenW = (int)lmii.cch;
                }
            }
        }
    }
    if (lenW <= 0)
    {
        *empty = TRUE;
        return NULL;
    }
    char* textU8 = SalWToU8Alloc(textW, lenW);
    if (longText != NULL)
        free(longText);
    return textU8;
}

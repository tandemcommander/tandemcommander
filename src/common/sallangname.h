// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// sallangname.h
//
// Feature 551: the name a language uses for itself ("Deutsch (Deutschland)"),
// for the list the user chooses the program's language from. The list showed
// LOCALE_SLANGUAGE, the name in the display language of Windows, so on a Czech
// Windows it was in Czech in a program of any language.
//
// SalUpperFirstLetterW: the first letter as a capital, by the language's rules.
// SalGetNativeLanguageNameW: the language's own name with that capital.
//
// Header-only, covered by saltests (lang551_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// makes the first letter of 'text' a capital by the rules of the locale 'localeName' (Windows
// gives "français", "русский"); a letter without a capital (Chinese) and the rest stay
inline void SalUpperFirstLetterW(WCHAR* text, const WCHAR* localeName)
{
    if (text == NULL || text[0] == 0)
        return;
    int len = IS_HIGH_SURROGATE(text[0]) && IS_LOW_SURROGATE(text[1]) ? 2 : 1;
    WCHAR upper[4];
    if (LCMapStringEx(localeName, LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING, text, len, upper, _countof(upper), NULL, NULL, 0) == len)
        memcpy(text, upper, len * sizeof(WCHAR));
}

// the name the language 'langID' uses for itself, with a capital first letter; FALSE and an empty
// text when Windows does not know the language or the name does not fit (it is never cut)
inline BOOL SalGetNativeLanguageNameW(LANGID langID, WCHAR* name, int nameSize)
{
    if (name == NULL || nameSize <= 0)
        return FALSE;
    LCID lcid = MAKELCID(langID, SORT_DEFAULT);
    if (GetLocaleInfoW(lcid, LOCALE_SNATIVEDISPLAYNAME, name, nameSize) == 0 || name[0] == 0)
    {
        name[0] = 0;
        return FALSE;
    }
    WCHAR localeName[LOCALE_NAME_MAX_LENGTH];
    if (LCIDToLocaleName(lcid, localeName, _countof(localeName), 0) != 0)
        SalUpperFirstLetterW(name, localeName);
    return TRUE;
}

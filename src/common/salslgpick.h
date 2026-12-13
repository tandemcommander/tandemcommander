// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salslgpick.h
//
// Feature 472: the language module a start uses when the configuration names
// none (a fresh or non-persistent profile, or a remembered module that is
// gone). The start-up asked only for an exact or primary-language match of
// the Windows UI language and otherwise opened the modal language selector,
// whose Exit ended the program - at every logon of a mandatory profile whose
// language is not shipped. Now the start takes the order the selector
// pre-selected: exact, same primary language, English, the first module.
//
// SalSlgPickIndex: that order over the installed modules' language ids.
// SalSlgParseProbeLangId: the Debug-only probe seam TC_PROBE_UI_LANGUAGE
// (a LANGID in hex) that stands for GetUserDefaultUILanguage().
//
// Contract: specs/472-first-start-language/contracts/start-language-choice.md.
// Header-only, covered by saltests (slg472_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// the primary language of a LANGID (PRIMARYLANGID without the macro's casts)
inline WORD SalSlgPrimaryLang(WORD langId)
{
    return (WORD)(langId & 0x3FF);
}

// index of the module to use for the UI language 'uiLang': the first module with exactly
// 'uiLang', else the first with its primary language; else (only when 'exactOnly' is FALSE)
// 'englishIndex' when it is a valid index, else 0; -1 when nothing is chosen or the list is empty
inline int SalSlgPickIndex(const WORD* ids, int count, int englishIndex, WORD uiLang, BOOL exactOnly)
{
    if (ids == NULL || count <= 0)
        return -1;
    int primary = -1;
    for (int i = 0; i < count; i++)
    {
        if (ids[i] == uiLang)
            return i;
        if (primary == -1 && SalSlgPrimaryLang(ids[i]) == SalSlgPrimaryLang(uiLang))
            primary = i;
    }
    if (primary != -1)
        return primary;
    if (exactOnly)
        return -1;
    return englishIndex >= 0 && englishIndex < count ? englishIndex : 0;
}

// TRUE when 'text' is 1 to 4 hexadecimal digits (nothing else) with a value other than 0;
// '*langId' is then that value; otherwise FALSE and '*langId' stays as it was
inline BOOL SalSlgParseProbeLangId(const char* text, WORD* langId)
{
    if (text == NULL || langId == NULL)
        return FALSE;
    unsigned value = 0;
    int n = 0;
    for (; text[n] != 0; n++)
    {
        if (n >= 4)
            return FALSE;
        char c = text[n];
        unsigned d;
        if (c >= '0' && c <= '9')
            d = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f')
            d = (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            d = (unsigned)(c - 'A' + 10);
        else
            return FALSE;
        value = value * 16 + d;
    }
    if (n == 0 || value == 0)
        return FALSE;
    *langId = (WORD)value;
    return TRUE;
}

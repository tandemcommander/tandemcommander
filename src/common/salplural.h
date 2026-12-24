// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salplural.h
//
// Feature 549: the number that decides the form of a plural text ("{!}%d {файлов|0|файл|1|файла|4|файлов}").
// ExpandPluralString compares a number with limits, so in Russian and Ukrainian 21 got the form of
// "5 and more" ("21 файлов"). There the last digits decide: 21, 31, 101 as 1; 22-24 as 2-4; 11-14 and
// numbers ending with 0 or 5-9 as 5.
//
// The rule is used only for a text of these languages (language of the program AND a letter outside ASCII in
// the text): a plug-in without their module shows its English texts, where 21 stays "21 files".
//
// Contract: specs/549-chinese-russian-ukrainian-on/contracts/plural-rule.md. Header-only, covered by
// saltests (plural549_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// TRUE when the last digits of a number decide its form: the program's language 'langId' (LANGID) is Russian or
// Ukrainian and 'text' holds a byte outside ASCII
inline BOOL SalPluralByLastDigits(WORD langId, const char* text)
{
    WORD primary = (WORD)(langId & 0x3FF);
    if (text == NULL || primary != LANG_RUSSIAN && primary != LANG_UKRAINIAN)
        return FALSE;
    for (const unsigned char* s = (const unsigned char*)text; *s != 0; s++)
        if (*s >= 0x80)
            return TRUE;
    return FALSE;
}

// the number to compare with the limits of a plural text
inline unsigned __int64 SalPluralValue(unsigned __int64 value, BOOL byLastDigits)
{
    if (!byLastDigits || value <= 20)
        return value;
    unsigned last2 = (unsigned)(value % 100);
    unsigned last = last2 % 10;
    return last == 0 || last2 >= 11 && last2 <= 14 ? 5 : last;
}

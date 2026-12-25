// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// lang551_tests.inc - feature 551 (the language list shows every language by its own name):
// saltests of src/common/sallangname.h. Included by saltests.cpp.

#include "sallangname.h"

static void TestLangName551()
{
    // the languages of translations/languages.cfg and English; the country in brackets is left to
    // Windows (its wording may change), the name of the language is not
    static const struct
    {
        LANGID Id;
        const WCHAR* Name;
    } langs[] = {
        {1029, L"\x010C" L"e\x0161tina ("},
        {1031, L"Deutsch ("},
        {1033, L"English ("},
        {1036, L"Fran\x00E7" L"ais ("},
        {1038, L"Magyar ("},
        {1043, L"Nederlands ("},
        {1048, L"Rom\x00E2n\x0103 ("},
        {1049, L"\x0420\x0443\x0441\x0441\x043A\x0438\x0439 ("},
        {1051, L"Sloven\x010Dina ("},
        {1058, L"\x0423\x043A\x0440\x0430\x0457\x043D\x0441\x044C\x043A\x0430 ("},
        {2052, L"\x4E2D\x6587"},
        {3082, L"Espa\x00F1ol ("},
    };
    WCHAR name[256];
    WCHAR other[256];
    ULONG n = 0;
    for (int pass = 0; pass < 2; pass++) // whatever language Windows answers this thread in
    {
        SetThreadPreferredUILanguages(MUI_LANGUAGE_NAME, pass == 0 ? L"en-US\0" : L"cs-CZ\0", &n);
        for (int i = 0; i < (int)_countof(langs); i++)
        {
            CHECK(SalGetNativeLanguageNameW(langs[i].Id, name, _countof(name)));
            CHECK(wcsncmp(name, langs[i].Name, wcslen(langs[i].Name)) == 0);
            // only the first letter differs from what Windows gives
            CHECK(GetLocaleInfoW(MAKELCID(langs[i].Id, SORT_DEFAULT), LOCALE_SNATIVEDISPLAYNAME, other, _countof(other)) != 0);
            CHECK(wcscmp(name + 1, other + 1) == 0);
        }
    }
    SetThreadPreferredUILanguages(MUI_RESET_FILTERS, NULL, &n);
    SetThreadPreferredUILanguages(0, NULL, &n);

    // an unknown language, a name that does not fit (never cut), no buffer
    wcscpy_s(name, L"x");
    CHECK(!SalGetNativeLanguageNameW(0x03FF, name, _countof(name)) && name[0] == 0);
    wcscpy_s(name, L"x");
    CHECK(!SalGetNativeLanguageNameW(1031, name, 8) && name[0] == 0);
    CHECK(!SalGetNativeLanguageNameW(1031, NULL, 0));

    // the capital by the rules of the language: Turkish has a capital i with a dot
    wcscpy_s(name, L"istanbul");
    SalUpperFirstLetterW(name, L"tr-TR");
    CHECK(wcscmp(name, L"\x0130stanbul") == 0);
    wcscpy_s(name, L"istanbul");
    SalUpperFirstLetterW(name, L"en-US");
    CHECK(wcscmp(name, L"Istanbul") == 0);
    // no capital, already a capital, a letter of two units, nothing
    wcscpy_s(name, L"\x4E2D\x6587");
    SalUpperFirstLetterW(name, L"zh-CN");
    CHECK(wcscmp(name, L"\x4E2D\x6587") == 0);
    wcscpy_s(name, L"Deutsch");
    SalUpperFirstLetterW(name, L"de-DE");
    CHECK(wcscmp(name, L"Deutsch") == 0);
    wcscpy_s(name, L"\xD801\xDC28x"); // Deseret small long i
    SalUpperFirstLetterW(name, L"en-US");
    CHECK(name[2] == L'x' && name[3] == 0 && IS_HIGH_SURROGATE(name[0]) && IS_LOW_SURROGATE(name[1]));
    name[0] = 0;
    SalUpperFirstLetterW(name, L"en-US");
    CHECK(name[0] == 0);
    SalUpperFirstLetterW(NULL, L"en-US");
}

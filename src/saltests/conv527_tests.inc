// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 527: the names of the conversion tables (src/common/salconvname.h) - the UTF-8 name of
// each raw name, what a comparison skips, and the lookup of a name an earlier version stored on a
// system of any region (the names of convert\centeuro\convert.cfg, 1250).

static const char* const Conv527Raw[] = {
    "&ISO-8859-2 - CP1250",
    "&Kameni\xE8t\xED - CP1250",
    "KOI-8 \xC8S&2 - CP1250",
    NULL, // a separator
    "CP&1250 - Kameni\xE8t\xED",
    "CP1250 - KOI-8 \xC8S2",
    "&Kameni\xE8t\xED - ISO-8859-2",
    "ISO-8859-2 - &Kameni\xE8t\xED",
    "Mac &CE - CP1250 "};

static int Find527(const WCHAR* name, int* step)
{
    static WCHAR names[_countof(Conv527Raw)][SAL_CONVNAME_W];
    for (int i = 0; i < _countof(Conv527Raw); i++)
        SalConvNameRawToW(Conv527Raw[i], 1250, names[i]);
    WCHAR key[SAL_CONVNAME_W];
    int len = SalConvNameKey(name, key, _countof(key));
    *step = 1;
    int r = SalConvNameFindName(_countof(Conv527Raw), [](int i) -> const WCHAR*
                                { return Conv527Raw[i] == NULL ? NULL : names[i]; }, key, len);
    if (r < 0)
    {
        *step = 3;
        r = SalConvNameFindStored(_countof(Conv527Raw), [](int i)
                                  { return Conv527Raw[i]; }, key, len);
    }
    return r;
}

static void TestConvName527()
{
    WCHAR w[SAL_CONVNAME_W];
    // ---- the name of a table -------------------------------------------------------------------------
    CHECK(SalConvNameRawToW("&Kameni\xE8t\xED - CP1250", 1250, w) == 20 && wcscmp(w, L"&Kameni\x010Dt\x00ED - CP1250") == 0);
    CHECK(SalConvNameRawToW("Kameni\xC4\x8Dt\xC3\xAD", 1250, w) > 0 && wcscmp(w, L"Kameni\x010Dt\x00ED") == 0); // UTF-8 kept
    CHECK(SalConvNameRawToW("\xCA\xCE\xC8-8", 1251, w) > 0 && wcscmp(w, L"\x041A\x041E\x0418-8") == 0);
    CHECK(SalConvNameRawToW("ASCII", 0xFFFFFFFF, w) == 6 && wcscmp(w, L"ASCII") == 0);
    CHECK(SalConvNameRawToW("x\xE8", 0xFFFFFFFF, w) > 0 && w[0] == L'x' && w[1] != 0xFFFD); // no line: the system's
    CHECK(SalConvNameRawToW("x\xE8", 65001, w) > 0 && w[1] != 0xFFFD);
    CHECK(SalConvNameRawToW(NULL, 1250, w) == 0 && w[0] == 0);
    {
        // a name the loader shortened at 199 bytes inside a letter
        char longName[300];
        longName[0] = 0;
        for (int i = 0; i < 100; i++)
            strcat_s(longName, i == 0 ? "a" : "\xC4\x8D");
        longName[SAL_CONVNAME_RAW - 1] = 0; // "a" + 99 letters = 199 bytes: whole
        CHECK(SalConvNameRawToW(longName, 1250, w) == 101 && w[99] == 0x010D);
        memmove(longName + 1, longName, 198); // "aa" + 98 letters + a half = 199 bytes
        longName[SAL_CONVNAME_RAW - 1] = 0;
        CHECK(strlen(longName) == 199);
        CHECK(SalConvNameRawToW(longName, 1250, w) == 101 && w[1] == L'a' && w[2] == 0x010D && w[99] == 0x010D && w[100] == 0);
        // the same length in the code page: every byte is a letter
        memset(longName, 'a', 199);
        longName[198] = '\xE8';
        CHECK(SalConvNameRawToW(longName, 1250, w) == 200 && w[198] == 0x010D);
        // the longest name fits the size the contract promises
        memset(longName, '\x80', 199); // the euro sign: three bytes in UTF-8
        char u8[SAL_CONVNAME_U8];
        CHECK(SalConvNameRawToW(longName, 1250, w) == 200 && SalWToU8(w, -1, u8, sizeof(u8)) == 3 * 199 + 1);
        longName[199] = 'a';
        longName[200] = 0;
        CHECK(SalConvNameRawToW(longName, 1250, w) == 0); // longer than the loader makes
    }
    // ---- the comparison ------------------------------------------------------------------------------
    {
        WCHAR k[SAL_CONVNAME_W];
        CHECK(SalConvNameKey(L" &A-b\t\x0085\x00A0", k, _countof(k)) == 4 && wcscmp(k, L"Ab\x0085\x00A0") == 0);
        CHECK(SalConvNameKey(L" - &", k, _countof(k)) == 0 && k[0] == 0);
        CHECK(SalConvNameKey(NULL, k, _countof(k)) == 0);
        CHECK(SalConvNameKey(L"abc", k, 3) == 0 && k[0] == 0); // does not fit: nothing, never a part
        CHECK(SalConvNameKey(L"abc", k, 4) == 3);
        CHECK(SalConvNameHasKey(L"&KAMENI\x010CT\x00CD", L"kameni\x010Dt\x00ED", 9));
        CHECK(!SalConvNameHasKey(L"Kamenict\x00ED", L"kameni\x010Dt\x00ED", 9));
        CHECK(!SalConvNameHasKey(L"", L"", 0));
    }
    // ---- the lookup ----------------------------------------------------------------------------------
    int step;
    CHECK(Find527(L"Kameni\x010Dt\x00ED - CP1250", &step) == 1 && step == 1);
    CHECK(Find527(L"iso 8859 2 cp1250", &step) == 0 && step == 1);
    CHECK(Find527(L"Mac CE - CP1250", &step) == 8 && step == 1);
    CHECK(Find527(L"", &step) == -1);
    CHECK(Find527(L" - ", &step) == -1);
    CHECK(Find527(L"Kamenicti - CP1250", &step) == -1); // a name it only resembles
    CHECK(Find527(L"Kamenick\x00FD - CP1250", &step) == -1);
    static const UINT cps[] = {874, 932, 936, 949, 950, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 65001};
    int lossy = 0;
    for (int c = 0; c < _countof(cps); c++)
    {
        if (!IsValidCodePage(cps[c]))
            continue;
        for (int i = 0; i < _countof(Conv527Raw); i++)
        {
            if (Conv527Raw[i] == NULL)
                continue;
            // what a version up to 0.6.1 stored on a system with this code page
            CHECK(MultiByteToWideChar(cps[c], 0, Conv527Raw[i], -1, w, _countof(w)) > 0);
            CHECK(Find527(w, &step) == i);
            char back[SAL_CONVNAME_U8];
            if (WideCharToMultiByte(cps[c], 0, w, -1, back, sizeof(back), NULL, NULL) == 0 || strcmp(back, Conv527Raw[i]) != 0)
                lossy++; // converting back would not find it (negative control)
            CHECK(SalAcpToWDisplayCp(Conv527Raw[i], -1, CP_UTF8, cps[c] == 65001 ? 1250 : cps[c], w, _countof(w)) > 0);
            CHECK(Find527(w, &step) == i);
        }
    }
    CHECK(lossy > 0);
    {
        // two tables whose stored forms are the same: not guessed
        static const char* const two[] = {"X\xE8", "X\xE9"};
        WCHAR key[SAL_CONVNAME_W];
        int len = SalConvNameKey(L"X\xFFFD", key, _countof(key));
        CHECK(SalConvNameFindStored(2, [](int i) { return two[i]; }, key, len) == -1);
        CHECK(SalConvNameFindStored(1, [](int i) { return two[i]; }, key, len) == 0);
    }
}

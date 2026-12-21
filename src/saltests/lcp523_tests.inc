// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 523: the code page of a legacy archive name on a system with "Beta: Use Unicode UTF-8"
// (src/plugins/shared/spllegacycp.h, used by the ZIP plug-in's CZipCommon::ProcessName). The
// regression suite measured a CP852 ZIP unpacked as U+FFFD names under OEM code page 65001.

static void TestLegacyCp523()
{
    // ---- the pure rule ------------------------------------------------------------------------------
    CHECK(SplLegacyCodePageChoose(852, FALSE, 852) == 0);       // a legacy system: as before
    CHECK(SplLegacyCodePageChoose(1250, FALSE, 1250) == 0);
    CHECK(SplLegacyCodePageChoose(437, TRUE, 852) == 0);
    CHECK(SplLegacyCodePageChoose(CP_UTF8, TRUE, 852) == 0);    // UTF-8 system, UTF-8 bytes: as before
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 852) == 852); // UTF-8 system, legacy bytes: the locale's
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 1250) == 1250);
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 932) == 932);
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 0) == 0);     // a Unicode-only locale: as before
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, CP_OEMCP) == 0);
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 2) == 0);     // CP_MACCP
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, 3) == 0);     // CP_THREAD_ACP
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, CP_UTF7) == 0);
    CHECK(SplLegacyCodePageChoose(CP_UTF8, FALSE, CP_UTF8) == 0);

    // ---- the system calls: any other code page passes through ---------------------------------------
    const char cp852[] = "\xA7lu\x9Cou\x9F" "k\xEC k\x85\xE5.txt"; // "zlutoucky kun.txt" with the Czech letters in CP852
    CHECK(SplLegacyNameCodePage(852, cp852, (int)strlen(cp852)) == 852);
    CHECK(SplLegacyNameCodePage(CP_UTF8, cp852, (int)strlen(cp852)) == CP_UTF8);
    CHECK(SplLegacyNameCodePage(1250, "abc", 3) == 1250);

    // on this machine: a legacy system (ACP / OEMCP not UTF-8) keeps CP_ACP / CP_OEMCP itself,
    // a UTF-8 system reads the CP852 bytes in a real legacy code page and keeps valid UTF-8 as UTF-8
    UINT oem = SplLegacyNameCodePage(CP_OEMCP, cp852, (int)strlen(cp852));
    UINT ansi = SplLegacyNameCodePage(CP_ACP, cp852, (int)strlen(cp852));
    if (GetOEMCP() != CP_UTF8)
        CHECK(oem == CP_OEMCP);
    else
        CHECK(oem == CP_OEMCP || SplLegacyCodePageIsReal(oem));
    if (GetACP() != CP_UTF8)
        CHECK(ansi == CP_ACP);
    else
        CHECK(ansi == CP_ACP || SplLegacyCodePageIsReal(ansi));
    CHECK(SplLegacyNameCodePage(CP_OEMCP, "b\xC3\xA9.txt", 7) == CP_OEMCP); // valid UTF-8: never re-read
    CHECK(SplLegacyNameCodePage(CP_OEMCP, "", 0) == CP_OEMCP);
}

// feature 523: a clipboard path names the same item in the receiver (src/common/salexactpath.h)
static void TestExactPath523()
{
    struct
    {
        const char* name;
        BOOL alters;
    } comps[] = {
        {"twin.", TRUE}, {"gap ", TRUE}, {"x..", TRUE}, {"CON", TRUE}, {"con", TRUE}, {"aux", TRUE},
        {"nul", TRUE}, {"PRN", TRUE}, {"lpt9", TRUE}, {"COM1", TRUE}, {"nul ", TRUE}, {"CON.", TRUE},
        {"COM\xC2\xB9", TRUE}, {"lpt\xC2\xB3", TRUE},                            // COM / LPT + superscript 1 / 3
        // review 2: a device name with an extension is an ordinary file on Windows 11 - plain path;
        // review 3: so are COM0 and LPT0
        {"COM0", FALSE}, {"lpt0", FALSE}, {"NUL.txt", FALSE}, {"COM1.log", FALSE}, {"CON .txt", FALSE}, {"aux.h", FALSE}, {"lpt\xC2\xB3.x", FALSE},
        {"twin", FALSE}, {"x..y.txt", FALSE}, {".starts_with_dot", FALSE}, {" leading_space.txt", FALSE},
        {"CONSOLE", FALSE}, {"COM10", FALSE}, {"COMx", FALSE}, {"ICON", FALSE}, {"aux_x", FALSE},
        {"COM\xC2\xB4", FALSE}, {"\xC5\xBElu\xC5\xA5", FALSE}, {"a\xED\xA0\x80", FALSE}, {"", FALSE}};
    for (int i = 0; i < _countof(comps); i++)
        CHECK(SalComponentWin32Alters(comps[i].name, comps[i].name + strlen(comps[i].name)) == comps[i].alters);

    CHECK(!SalPathWin32Alters("C:\\T\\s\\twin"));
    CHECK(SalPathWin32Alters("C:\\T\\s\\twin."));
    CHECK(SalPathWin32Alters("C:\\T\\folder.\\inside.txt")); // a folder on the way
    CHECK(SalPathWin32Alters("C:\\T\\LPT1\\inside.txt"));
    CHECK(!SalPathWin32Alters("C:\\T\\NUL.txt"));

    // review 3: a tree-view item's name is relative to the tree's root - every component counts
    const char* rels[] = {"twin.\\x.txt", "a\\gap \\b", "a\\nul\\b.txt", "twin.", "x\\y\\z."};
    for (int i = 0; i < _countof(rels); i++)
        CHECK(SalRelPathWin32Alters(rels[i], rels[i] + strlen(rels[i])));
    const char* plainRels[] = {"twin\\x.txt", "a\\b\\c.txt", "NUL.txt\\COM0", "", "x..y\\.z"};
    for (int i = 0; i < _countof(plainRels); i++)
        CHECK(!SalRelPathWin32Alters(plainRels[i], plainRels[i] + strlen(plainRels[i])));
    const char* part = "twin.\\x.txt"; // only [s, end) counts: "twin" of "twin.\x.txt"
    CHECK(!SalRelPathWin32Alters(part, part + 4));
    CHECK(!SalPathWin32Alters("C:\\"));
    CHECK(!SalPathWin32Alters("C:\\T\\"));
    CHECK(!SalPathWin32Alters("\\\\server\\share\\a.txt"));
    CHECK(SalPathWin32Alters("\\\\server\\share\\a.\\b"));
    CHECK(!SalPathWin32Alters("\\\\con\\aux\\x.txt"));       // server and share names are not file names
    CHECK(!SalPathWin32Alters("\\\\?\\C:\\T\\twin."));       // already exact
    CHECK(!SalPathWin32Alters(NULL));

    char* p = SalExactPathU8Alloc("C:\\T\\s\\twin.");
    CHECK(p != NULL && strcmp(p, "\\\\?\\C:\\T\\s\\twin.") == 0);
    free(p);
    p = SalExactPathU8Alloc("\\\\server\\share\\gap ");
    CHECK(p != NULL && strcmp(p, "\\\\?\\UNC\\server\\share\\gap ") == 0);
    free(p);
    p = SalExactPathU8Alloc("C:\\T\\s\\twin");
    CHECK(p != NULL && strcmp(p, "C:\\T\\s\\twin") == 0); // plain stays plain
    free(p);
    p = SalExactPathU8Alloc("C:\\T\\CON");
    CHECK(p != NULL && strcmp(p, "\\\\?\\C:\\T\\CON") == 0);
    free(p);
    CHECK(SalExactPathU8Alloc(NULL) == NULL);

    // the round trip of the program's own paste: SalPathFromWAlloc turns the exact form back into the plain path
    WCHAR* w = SalU8ToWAlloc("\\\\?\\C:\\T\\s\\twin.");
    char* back = w != NULL ? SalPathFromWAlloc(w) : NULL;
    CHECK(back != NULL && strcmp(back, "C:\\T\\s\\twin.") == 0);
    free(back);
    free(w);
    w = SalU8ToWAlloc("\\\\?\\UNC\\server\\share\\gap ");
    back = w != NULL ? SalPathFromWAlloc(w) : NULL;
    CHECK(back != NULL && strcmp(back, "\\\\server\\share\\gap ") == 0);
    free(back);
    free(w);

    // review 2: only \\?\X:\ and \\?\UNC\ have a plain form; \\?\Volume{...}\ and the like are kept as they
    // are (stripping their prefix left a relative path the current directory resolved)
    CHECK(SalExactPathHasPlainForm(L"\\\\?\\C:\\T\\twin."));
    CHECK(SalExactPathHasPlainForm(L"\\\\?\\d:\\x"));
    CHECK(SalExactPathHasPlainForm(L"\\\\?\\UNC\\server\\share\\gap "));
    CHECK(!SalExactPathHasPlainForm(L"\\\\?\\Volume{42005f8f-0000-0000-0000-100000000000}\\Windows\\win.ini"));
    CHECK(!SalExactPathHasPlainForm(L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume3\\x"));
    CHECK(!SalExactPathHasPlainForm(L"\\\\?\\C:"));       // the volume itself, not a path on it
    CHECK(!SalExactPathHasPlainForm(L"\\\\?\\unc\\s\\x")); // SalPathFromWAlloc strips only "UNC"
    CHECK(!SalExactPathHasPlainForm(L"C:\\T\\twin"));
    CHECK(!SalExactPathHasPlainForm(L"\\\\server\\share\\x"));
    CHECK(!SalExactPathHasPlainForm(NULL));
}

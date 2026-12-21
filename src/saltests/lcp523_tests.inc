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

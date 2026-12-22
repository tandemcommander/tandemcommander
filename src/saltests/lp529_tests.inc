// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 529: a folder joined with a name, measured in UTF-16 units against the long-path form
// (the FTP client's local paths and Batch Rename's new names)

#include "../common/salpathfits.h"
#include "../common/salvalidname.h"

#include <string>

// a folder of exactly 'units' UTF-16 units: 'start' + 'letter' repeated
static std::string Dir529(const char* start, int units, const char* letter)
{
    std::string s = start;
    while ((int)SalUtf16UnitsU8(s.c_str()) < units)
        s += letter;
    return s;
}

static void TestPathJoin529()
{
    // the separator is counted only when needed
    CHECK(SalPathJoinUnitsU8("C:\\a", "b") == 6);
    CHECK(SalPathJoinUnitsU8("C:\\a\\", "b") == 6);
    CHECK(SalPathJoinUnitsU8("C:\\", "b") == 4);
    CHECK(SalPathJoinUnitsU8("", "b") == 1);
    CHECK(SalPathJoinUnitsU8(NULL, "b") == 1);
    CHECK(SalPathJoinUnitsU8("C:\\a", "\\b") == 6);                   // SalPathAppend drops one leading backslash
    CHECK(SalPathJoinUnitsU8("C:\\a", "") == 5);                      // the separator a name needs
    CHECK(SalPathJoinUnitsU8("C:\\a", "\xE4\xB8\xAD") == 6);          // a CJK letter: 1 unit, 3 bytes
    CHECK(SalPathJoinUnitsU8("C:\\a", "\xF0\x9F\x98\x80") == 7);      // a pair: 2 units
    CHECK(SalPathJoinUnitsU8("C:\\a", "x\\y\\z") == 10);              // a relative path

    // drive: 4 units of prefix -> the joined path at most 32,762 units
    std::string d = Dir529("C:\\", 32760, "a"); // + '\' + 1 = 32,762
    CHECK(SalPathJoinFitsU8(d.c_str(), "b"));
    CHECK(!SalPathJoinFitsU8(d.c_str(), "bc"));
    CHECK(SalPathJoinFitsU8(d.c_str(), "b") == SalPathFitsU8((d + "\\b").c_str(), SAL_PATHFIT_EXTENDED));
    CHECK(SalPathJoinFitsU8(d.c_str(), "bc") == SalPathFitsU8((d + "\\bc").c_str(), SAL_PATHFIT_EXTENDED));
    CHECK(!SalPathJoinFitsU8(d.c_str(), "\xF0\x9F\x98\x80")); // 2 units do not fit where 1 does
    CHECK(SalPathNameRoomU8(d.c_str()) == 1);
    CHECK(SalPathNameRoomU8((d + "a").c_str()) == 0);
    CHECK(SalPathNameRoomU8((d + "aa").c_str()) == -1);

    // CJK: bytes never count
    std::string cjk = Dir529("C:\\", 900, "\xE4\xB8\xAD");
    CHECK(cjk.size() > 2600);
    CHECK(SalPathJoinFitsU8(cjk.c_str(), "one.txt"));
    CHECK(SalPathNameRoomU8(cjk.c_str()) == 255);

    // UNC: 6 units of prefix
    std::string u = Dir529("\\\\s\\x\\", 32758, "a"); // + '\' + 1 = 32,760
    CHECK(SalPathJoinFitsU8(u.c_str(), "b"));
    CHECK(!SalPathJoinFitsU8(u.c_str(), "bc"));
    CHECK(SalPathNameRoomU8(u.c_str()) == 1);

    // \\?\ already there: no prefix
    std::string x = Dir529("\\\\?\\C:\\", 32764, "a"); // + '\' + 1 = 32,766
    CHECK(SalPathJoinFitsU8(x.c_str(), "b"));
    CHECK(!SalPathJoinFitsU8(x.c_str(), "bc"));

    // the name's own limit: 255 units
    CHECK(SalPathNameRoomU8("C:\\") == 255);
    CHECK(SalPathNameRoomU8("C:\\a") == 255);
    CHECK(SalPathNameRoomU8(NULL) == 0);

    // an empty folder: 'name' is the whole path and decides the prefix
    std::string un = Dir529("\\\\s\\x\\", 32760, "a");
    CHECK(SalPathJoinFitsU8("", un.c_str()));
    CHECK(!SalPathJoinFitsU8("", (un + "a").c_str()));
    CHECK(SalPathJoinFitsU8("", d.c_str()) == SalPathFitsU8(d.c_str(), SAL_PATHFIT_EXTENDED));

    // a part of a text
    CHECK(SalUtf16UnitsU8Len("abc", 2) == 2);
    CHECK(SalUtf16UnitsU8Len("a\xE4\xB8\xAD" "b", 4) == 2);         // a + the CJK letter
    CHECK(SalUtf16UnitsU8Len("a\xE4\xB8\xAD" "b", 2) == 2);         // the letter cut: its byte counts 1
    CHECK(SalUtf16UnitsU8Len("\xF0\x9F\x98\x80" "a", 4) == 2);    // a pair
    CHECK(SalUtf16UnitsU8Len("ab", 10) == 2);                        // stops at the terminator
    CHECK(SalUtf16UnitsU8Len(NULL, 3) == 0);
    CHECK(SalPathExtendedPrefixUnitsU8("C:\\") == 4);
    CHECK(SalPathExtendedPrefixUnitsU8("\\\\s\\x") == 6);
    CHECK(SalPathExtendedPrefixUnitsU8("\\\\?\\C:\\") == 0);

    // NULL never fits
    CHECK(!SalPathJoinFitsU8(NULL, "a"));
    CHECK(!SalPathJoinFitsU8("C:\\", NULL));
}

// a name made valid for Windows, never shortened (review 1 MUST of 529: the core's rule cut it to
// 256 bytes in the FTP client's automatic rename)
static std::string Valid529(const std::string& in)
{
    std::string buf = in;
    buf.resize(in.size() + 2, '\0');
    SalMakeValidNameNoCutU8(&buf[0]);
    return std::string(buf.c_str());
}

static void TestValidName529()
{
    CHECK(Valid529("a?b.txt") == "a_b.txt");
    CHECK(Valid529("a*b<c>d|e\"f:g/h\\i") == "a_b_c_d_e_f_g_h_i");
    CHECK(Valid529("name. . ") == "name");
    CHECK(Valid529("...") == "_");
    CHECK(Valid529("") == "_");
    CHECK(Valid529("a\tb") == "a b");
    CHECK(Valid529("prn") == "prn_");
    CHECK(Valid529("PRN.txt") == "PRN_.txt");
    CHECK(Valid529("com1") == "com1_");
    CHECK(Valid529("lpt9.log") == "lpt9_.log");
    CHECK(Valid529("com0") == "com0");
    CHECK(Valid529("prn bla.txt") == "prn bla.txt");
    CHECK(Valid529("prnx.txt") == "prnx.txt");
    CHECK(Valid529("ok.txt") == "ok.txt");
    // 170 CJK letters + "?.txt" (515 bytes): every letter and the extension stay
    std::string cjk;
    for (int i = 0; i < 170; i++)
        cjk += "\xE4\xB8\xAD";
    CHECK(Valid529(cjk + "?.txt") == cjk + "_.txt");
    CHECK(SalUtf16UnitsU8(Valid529(cjk + "?.txt").c_str()) == 175);
    // a name of 255 CJK letters with a trailing dot: only the dot goes
    std::string cjk255;
    for (int i = 0; i < 255; i++)
        cjk255 += "\xE4\xB8\xAD";
    CHECK(Valid529(cjk255 + ".") == cjk255);
    CHECK(Valid529("\xF0\x9F\x98\x80:") == "\xF0\x9F\x98\x80_"); // a pair stays whole
    SalMakeValidNameNoCutU8(NULL);                                   // no crash
}

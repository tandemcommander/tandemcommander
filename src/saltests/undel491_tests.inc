// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// undel491_tests.inc - feature 491 (Undelete never writes a deleted file's NTFS stream outside the disk
// cache or the restore target): saltests of SalUndeleteStreamNameUsableU8 in src/common/salundeletedisk.h
// (contract specs/491-undelete-stream-names/contracts/stream-name.md). Included by saltests.cpp.

// an independent statement of the rule: refused when NULL, empty or holding '\', '/' or ':'
static bool StreamNameOracle491(const char* s)
{
    if (s == NULL || *s == 0)
        return false;
    return strchr(s, '\\') == NULL && strchr(s, '/') == NULL && strchr(s, ':') == NULL;
}

// a name only of dots and spaces (the one difference from feature 477's one-name rule)
static bool OnlyDotsSpaces491(const char* s)
{
    if (s == NULL || *s == 0)
        return false;
    for (; *s != 0; s++)
        if (*s != '.' && *s != ' ')
            return false;
    return true;
}

static void TestUndeleteStreamName491()
{
    // refused: the probe's crafted names and their relatives
    CHECK(!SalUndeleteStreamNameUsableU8(NULL));
    CHECK(!SalUndeleteStreamNameUsableU8(""));
    CHECK(!SalUndeleteStreamNameUsableU8("\\..\\..\\tc491_esc_bs.txt")); // two folders up (probe bs)
    CHECK(!SalUndeleteStreamNameUsableU8("/../../tc491_esc_fs.txt"));    // the same with '/' (probe fs)
    CHECK(!SalUndeleteStreamNameUsableU8("\\..\\..\\Startup\\x.bat"));   // the item's example
    CHECK(!SalUndeleteStreamNameUsableU8(":$DATA"));                     // the file's own data (probe colon)
    CHECK(!SalUndeleteStreamNameUsableU8("x:$DATA"));
    CHECK(!SalUndeleteStreamNameUsableU8("$I30:$INDEX_ALLOCATION"));      // a directory index
    CHECK(!SalUndeleteStreamNameUsableU8("a\\b"));
    CHECK(!SalUndeleteStreamNameUsableU8("a/b"));
    CHECK(!SalUndeleteStreamNameUsableU8("x\\"));
    CHECK(!SalUndeleteStreamNameUsableU8("..\\x"));
    CHECK(!SalUndeleteStreamNameUsableU8("\xC4\x8D\\x")); // a separator after a UTF-8 letter
    // accepted: names a real NTFS volume stores
    CHECK(SalUndeleteStreamNameUsableU8("Zone.Identifier"));
    CHECK(SalUndeleteStreamNameUsableU8("$EFS")); // the EFS stream keeps its name (encrypted files)
    CHECK(SalUndeleteStreamNameUsableU8("SummaryInformation"));
    CHECK(SalUndeleteStreamNameUsableU8("\x05SummaryInformation")); // OLE property streams start with 0x05
    CHECK(SalUndeleteStreamNameUsableU8("x."));
    CHECK(SalUndeleteStreamNameUsableU8(" x"));
    CHECK(SalUndeleteStreamNameUsableU8("..x"));
    CHECK(SalUndeleteStreamNameUsableU8("\xC4\x8D\xC3\xA1st"));  // UTF-8 letters
    CHECK(SalUndeleteStreamNameUsableU8("\xED\xA0\x80x"));       // WTF-8: an unpaired surrogate
    // review 1 of 491: a name only of dots and spaces stays a stream of the file - every write opens
    // "\\?\<file>:<name>", nothing trims or collapses it - and NTFS stores such names (probe dots: ".. ")
    CHECK(SalUndeleteStreamNameUsableU8(".. "));
    CHECK(SalUndeleteStreamNameUsableU8("."));
    CHECK(SalUndeleteStreamNameUsableU8(".."));
    CHECK(SalUndeleteStreamNameUsableU8("..."));
    CHECK(SalUndeleteStreamNameUsableU8(" "));
    CHECK(SalUndeleteStreamNameUsableU8(". ."));
    {
        // the longest stream name NTFS stores: 255 UTF-16 units, here 255 CJK letters = 765 bytes
        char longName[3 * 255 + 1];
        for (int i = 0; i < 255; i++)
        {
            longName[3 * i] = '\xE4';
            longName[3 * i + 1] = '\xB8';
            longName[3 * i + 2] = '\x80';
        }
        longName[3 * 255] = 0;
        CHECK(SalUndeleteStreamNameUsableU8(longName));
        longName[3 * 254] = '\\'; // a separator at the very end is still found
        longName[3 * 254 + 1] = 0;
        CHECK(!SalUndeleteStreamNameUsableU8(longName));
    }
    // every name of up to 4 characters over the characters that matter equals the independent oracle,
    // and feature 477's one-name rule except for the names only of dots and spaces
    const char alphabet[] = {'a', '.', ' ', '\\', '/', ':', '\xC4', '$'};
    const int n = (int)sizeof(alphabet);
    int mismatches = 0, tried = 0;
    char name[5];
    for (int len = 0; len <= 4; len++)
    {
        int total = 1;
        for (int i = 0; i < len; i++)
            total *= n;
        for (int k = 0; k < total; k++)
        {
            int v = k;
            for (int i = 0; i < len; i++)
            {
                name[i] = alphabet[v % n];
                v /= n;
            }
            name[len] = 0;
            tried++;
            BOOL got = SalUndeleteStreamNameUsableU8(name);
            if ((got != FALSE) != StreamNameOracle491(name))
                mismatches++;
            if ((got != FALSE) != (SalCacheTmpNameIsOneComponentU8(name) != FALSE || OnlyDotsSpaces491(name)))
                mismatches++;
        }
    }
    CHECK(tried == 1 + 8 + 64 + 512 + 4096);
    CHECK(mismatches == 0);
}

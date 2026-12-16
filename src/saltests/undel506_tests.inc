// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// undel506_tests.inc - feature 506 (Undelete never restores a deleted file or folder outside the target
// folder): saltests of SalUndeleteItemNameUsableU8 in src/common/salundeletedisk.h (contract
// specs/506-undelete-item-names/contracts/item-name-rule.md). Included by saltests.cpp after 491's tests.

// an independent statement of the rule: refused when NULL, empty, holding '\', '/' or ':', or made only of
// dots and spaces
static bool ItemNameOracle506(const char* s)
{
    if (s == NULL || *s == 0)
        return false;
    if (strchr(s, '\\') != NULL || strchr(s, '/') != NULL || strchr(s, ':') != NULL)
        return false;
    for (const char* p = s; *p != 0; p++)
        if (*p != '.' && *p != ' ')
            return true;
    return false;
}

static void TestUndeleteItemName506()
{
    // refused: the probe's crafted names (undel506_probe.ps1) and their relatives
    CHECK(!SalUndeleteItemNameUsableU8(NULL));
    CHECK(!SalUndeleteItemNameUsableU8(""));
    CHECK(!SalUndeleteItemNameUsableU8("..\\..\\tc506_fbs_ntfs.txt"));   // case fbs: two folders up
    CHECK(!SalUndeleteItemNameUsableU8("a/../../../tc506_ffs_ntfs.txt")); // case ffs: '/'
    CHECK(!SalUndeleteItemNameUsableU8("tc506_fc_ntfs:x.txt"));          // case fcolon: a stream of a file
    CHECK(!SalUndeleteItemNameUsableU8(".."));                           // cases fdots, ddots: the parent
    CHECK(!SalUndeleteItemNameUsableU8(".. "));                          // case dsp
    CHECK(!SalUndeleteItemNameUsableU8("..\\..\\tc506_dbs_ntfs"));       // case dbs: a folder
    CHECK(!SalUndeleteItemNameUsableU8("."));
    CHECK(!SalUndeleteItemNameUsableU8("..."));
    CHECK(!SalUndeleteItemNameUsableU8(" "));
    CHECK(!SalUndeleteItemNameUsableU8(". ."));
    CHECK(!SalUndeleteItemNameUsableU8("C:x"));        // a drive-relative path
    CHECK(!SalUndeleteItemNameUsableU8("\\\\srv\\s")); // a UNC path
    CHECK(!SalUndeleteItemNameUsableU8("x\\"));
    CHECK(!SalUndeleteItemNameUsableU8("\xC4\x8D/x")); // a separator after a UTF-8 letter
    // accepted: names a real volume stores (the control's names, dots and spaces with another character,
    // UTF-8 and WTF-8, characters only the file system refuses)
    CHECK(SalUndeleteItemNameUsableU8("ok.txt"));
    CHECK(SalUndeleteItemNameUsableU8("okdir"));
    CHECK(SalUndeleteItemNameUsableU8(".gitignore"));
    CHECK(SalUndeleteItemNameUsableU8("..x"));
    CHECK(SalUndeleteItemNameUsableU8("x."));
    CHECK(SalUndeleteItemNameUsableU8(" x"));
    CHECK(SalUndeleteItemNameUsableU8("a (1).txt"));                 // a numbered duplicate (feature 148)
    CHECK(SalUndeleteItemNameUsableU8("$XYZ.TXT"));                  // a FAT name whose first byte was lost
    CHECK(SalUndeleteItemNameUsableU8("\xC4\x8D\xC3\xA1st"));        // UTF-8 letters
    CHECK(SalUndeleteItemNameUsableU8("\xED\xA0\x80x"));             // WTF-8: an unpaired surrogate
    CHECK(SalUndeleteItemNameUsableU8("a*b?"));                      // the file system refuses these itself
    {
        // the longest name a volume stores: 255 UTF-16 units, here 255 CJK letters = 765 bytes
        char longName[3 * 255 + 1];
        for (int i = 0; i < 255; i++)
        {
            longName[3 * i] = '\xE4';
            longName[3 * i + 1] = '\xB8';
            longName[3 * i + 2] = '\x80';
        }
        longName[3 * 255] = 0;
        CHECK(SalUndeleteItemNameUsableU8(longName));
        longName[3 * 254] = '/'; // a separator at the very end is still found
        longName[3 * 254 + 1] = 0;
        CHECK(!SalUndeleteItemNameUsableU8(longName));
    }
    // every name of up to 4 characters over the characters that matter equals the independent oracle and
    // feature 477's one-name rule, and differs from the stream rule (491) exactly on the dots-and-spaces names
    const char alphabet[] = {'a', '.', ' ', '\\', '/', ':', '\xC4', '$'};
    const int n = (int)sizeof(alphabet);
    int mismatches = 0, tried = 0, differFromStream = 0;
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
            BOOL got = SalUndeleteItemNameUsableU8(name);
            if ((got != FALSE) != ItemNameOracle506(name))
                mismatches++;
            if ((got != FALSE) != (SalCacheTmpNameIsOneComponentU8(name) != FALSE))
                mismatches++;
            if ((got != FALSE) != (SalUndeleteStreamNameUsableU8(name) != FALSE))
            {
                differFromStream++;
                if (!OnlyDotsSpaces491(name)) // only those names may differ
                    mismatches++;
            }
        }
    }
    CHECK(tried == 1 + 8 + 64 + 512 + 4096);
    CHECK(mismatches == 0);
    CHECK(differFromStream == 2 + 4 + 8 + 16); // every dots-and-spaces name of 1..4 characters
}

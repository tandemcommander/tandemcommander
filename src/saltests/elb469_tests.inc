// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// elb469_tests.inc - feature 469 (long paths in Find's ignore list): saltests of src/common/salelbtext.h
// (contract specs/469-find-ignore-long-path/contracts/elb-long-text.md). Included by saltests.cpp.

#include "salelbtext.h"

// SalElbDisplayCopyU8 into a buffer pre-filled with 0xCC: the expected text and return value, and
// nothing written at or past bufSize
static bool Copy469(const char* text, int bufSize, const char* expect, BOOL expectWhole)
{
    char buf[64];
    memset(buf, 0xCC, sizeof(buf));
    BOOL whole = SalElbDisplayCopyU8(buf, bufSize, text);
    bool ok = whole == expectWhole && strcmp(buf, expect) == 0;
    for (int i = bufSize; ok && i < (int)sizeof(buf); i++)
        ok = (unsigned char)buf[i] == 0xCC;
    if (!ok)
        printf("  Copy469(bufSize %d): whole %d (expect %d), got '%s' expect '%s'\n", bufSize, whole, expectWhole, buf, expect);
    return ok;
}

static void TestElb469()
{
    // whole copies
    CHECK(Copy469("abc", 4, "abc", TRUE)); // exact fit: 3 bytes + terminator
    CHECK(Copy469("", 1, "", TRUE));
    CHECK(Copy469(NULL, 8, "", TRUE));
    // ASCII cut by bytes
    CHECK(Copy469("abcd", 4, "abc", FALSE));
    // a 2-byte letter (U+0159) at the cut: "ab" + C5 99 into 4 bytes -> "ab" + C5 cut -> "ab"
    CHECK(Copy469("ab\xC5\x99", 4, "ab", FALSE));
    CHECK(Copy469("ab\xC5\x99", 5, "ab\xC5\x99", TRUE));
    // 3-byte letters (CJK U+4E01): two letters into 6 bytes keep one, into 7 keep two
    const char* cjk2 = "\xE4\xB8\x81\xE4\xB8\x81";
    CHECK(Copy469(cjk2, 6, "\xE4\xB8\x81", FALSE));
    CHECK(Copy469(cjk2, 5, "\xE4\xB8\x81", FALSE));
    CHECK(Copy469(cjk2, 4, "\xE4\xB8\x81", FALSE));
    CHECK(Copy469(cjk2, 3, "", FALSE));
    CHECK(Copy469(cjk2, 7, cjk2, TRUE));
    // a 4-byte letter (U+1F600) after "a": cut in each position -> "a"
    const char* emo = "a\xF0\x9F\x98\x80z";
    CHECK(Copy469(emo, 3, "a", FALSE));
    CHECK(Copy469(emo, 4, "a", FALSE));
    CHECK(Copy469(emo, 5, "a", FALSE));
    CHECK(Copy469(emo, 6, "a\xF0\x9F\x98\x80", FALSE));
    // WTF-8: an unpaired surrogate (ED A0 80) is a 3-byte sequence and is cut whole
    const char* wtf = "x\xED\xA0\x80y";
    CHECK(Copy469(wtf, 3, "x", FALSE));
    CHECK(Copy469(wtf, 4, "x", FALSE));
    CHECK(Copy469(wtf, 5, "x\xED\xA0\x80", FALSE));
    // unusable buffers: nothing written
    {
        char b[4] = {'q', 'q', 'q', 0};
        CHECK(!SalElbDisplayCopyU8(b, 0, "abc") && b[0] == 'q');
        CHECK(!SalElbDisplayCopyU8(NULL, 4, "abc"));
    }

    // SalElbEditKeepsStored
    CHECK(SalElbEditKeepsStored("abcd", "abc", 4));  // unchanged cut copy: keep
    CHECK(!SalElbEditKeepsStored("abcd", "ab", 4));  // shortened: store it
    CHECK(!SalElbEditKeepsStored("abcd", "abX", 4)); // changed
    CHECK(!SalElbEditKeepsStored("abc", "abc", 4));  // fits: stored as typed
    CHECK(!SalElbEditKeepsStored("abc", "ab", 4));
    CHECK(SalElbEditKeepsStored(cjk2, "\xE4\xB8\x81", 6));  // cut at a whole letter
    CHECK(!SalElbEditKeepsStored(cjk2, "\xE4\xB8\x81", 7)); // fits whole
    CHECK(SalElbEditKeepsStored(emo, "a", 5));
    CHECK(!SalElbEditKeepsStored(emo, "a\xF0\x9F\x98", 5)); // a torn letter is not the display
    CHECK(!SalElbEditKeepsStored(NULL, "a", 4));
    CHECK(!SalElbEditKeepsStored("abcd", NULL, 4));
    CHECK(!SalElbEditKeepsStored("abcd", "abc", 0));
    // the real size: a 496-byte path of a CJK folder and MAX_PATH
    {
        char path[600];
        strcpy(path, "C:\\T\\");
        for (int i = 0; i < 150; i++)
            strcat(path, "\xE4\xB8\x81");
        strcat(path, "\\");
        char shown[MAX_PATH];
        CHECK(!SalElbDisplayCopyU8(shown, MAX_PATH, path));
        CHECK(strlen(shown) <= MAX_PATH - 1 && strlen(shown) >= MAX_PATH - 3); // 259 minus a torn letter
        CHECK((strlen(shown) - 5) % 3 == 0);                                   // whole CJK letters only
        CHECK(strncmp(shown, path, strlen(shown)) == 0);
        CHECK(SalElbEditKeepsStored(path, shown, MAX_PATH));
        shown[strlen(shown) - 3] = 0; // one letter deleted
        CHECK(!SalElbEditKeepsStored(path, shown, MAX_PATH));
        // a buffer larger than the comparison's stack copy (heap branch)
        static char big[3000];
        memset(big, 'a', sizeof(big) - 1);
        big[sizeof(big) - 1] = 0;
        static char bigShown[2000];
        CHECK(!SalElbDisplayCopyU8(bigShown, (int)sizeof(bigShown), big));
        CHECK(strlen(bigShown) == sizeof(bigShown) - 1);
        CHECK(SalElbEditKeepsStored(big, bigShown, (int)sizeof(bigShown)));
        CHECK(!SalElbEditKeepsStored(big, "aaa", (int)sizeof(bigShown)));
    }
}

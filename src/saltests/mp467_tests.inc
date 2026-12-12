// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// mp467_tests.inc - feature 467 (every letter of a new Master Password counts): saltests of
// src/common/salmasterpwd.h (contract specs/467-master-password-letters/contracts/new-master-password.md).
// Included by saltests.cpp. The checks name their code page; none depends on the process code page.

#include "salmasterpwd.h"

// SalNewMasterPasswordCp into a buffer pre-filled with 0xCC: the result, the bytes (for OK the same as
// SalWToCpBuf gives), the terminator, an empty buffer for a refusal, nothing written past bufSize
static bool NewMp467(UINT cp, const wchar_t* w, int bufSize, SalNewMpwResult expect)
{
    char buf[200], ref[200];
    memset(buf, 0xCC, sizeof(buf));
    SalNewMpwResult r = SalNewMasterPasswordCp(cp, w, -1, buf, bufSize);
    bool ok = r == expect;
    if (ok && expect == SAL_NEWMPW_OK)
    {
        BOOL whole = FALSE;
        int n = SalWToCpBuf(cp, w, -1, ref, (int)sizeof(ref), &whole);
        ok = whole && n < bufSize && memcmp(buf, ref, (size_t)n + 1) == 0;
    }
    else if (ok && bufSize > 0)
        ok = buf[0] == 0;
    for (int i = bufSize > 0 ? bufSize : 0; ok && i < (int)sizeof(buf); i++)
        ok = (unsigned char)buf[i] == 0xCC;
    if (!ok)
        printf("  NewMp467(cp %u, bufSize %d): result %d (expect %d)\n", cp, bufSize, (int)r, (int)expect);
    return ok;
}

// the texts as named constants: CHECK stringifies its expression into narrow text (C4566)
static const wchar_t kCyr467[] = L"\u041F\u0430\u0440\u043E\u043B\u044C1";               // Cyrillic "Parol" + 1
static const wchar_t kBestFit467[] = L"Heslo-\u01011";                                   // a-macron: best fit 'a' in 1250
static const wchar_t kCz467[] = L"P\u0159\u00EDli\u0161-\u017Elu\u0165ou\u010Dk\u00FD1"; // all in 1250
static const wchar_t kQuestion467[] = L"??????1";                                        // literal question marks
static const wchar_t kCjk467[] = L"\u4E00\u4E01\u4E02";
static const wchar_t kEmoji467[] = L"a\U0001F600b";
static const wchar_t kLoneSur467[] = L"x\xD800y";
static const wchar_t kJa467[] = L"\u65E5\u672C\u8A9E";
static const wchar_t kGreek467[] = L"\u03B1\u03B2\u03B3";
static const wchar_t kDecomposed467[] = L"e\u0301"; // e + combining acute: not a 1250 character pair

static void TestNewMasterPassword467()
{
    // the round trip
    CHECK(SalWTextKeptInCp(1250, L"Probe!Pass1234", -1));
    CHECK(SalWTextKeptInCp(1250, kCz467, -1));
    CHECK(SalWTextKeptInCp(1250, kQuestion467, -1)); // a typed '?' is a kept character
    CHECK(!SalWTextKeptInCp(1250, kCyr467, -1));     // '?' for every Cyrillic letter
    CHECK(!SalWTextKeptInCp(1250, kBestFit467, -1)); // best fit is a lost letter too
    CHECK(!SalWTextKeptInCp(1250, kGreek467, -1));
    CHECK(!SalWTextKeptInCp(1250, kCjk467, -1));
    CHECK(!SalWTextKeptInCp(1250, kDecomposed467, -1));
    CHECK(SalWTextKeptInCp(1250, L"", -1));
    CHECK(SalWTextKeptInCp(1250, NULL, -1));
    CHECK(SalWTextKeptInCp(1250, kCyr467, 0));     // the length counts: no units = empty
    CHECK(SalWTextKeptInCp(1250, kCyr467 + 6, 1)); // "1" alone
    CHECK(SalWTextKeptInCp(1251, kCyr467, -1));    // a Cyrillic code page keeps it
    CHECK(SalWTextKeptInCp(1253, kGreek467, -1));  // a Greek one keeps Greek
    CHECK(SalWTextKeptInCp(CP_UTF8, kCyr467, -1));
    CHECK(SalWTextKeptInCp(CP_UTF8, kCjk467, -1));
    CHECK(SalWTextKeptInCp(CP_UTF8, kEmoji467, -1));
    CHECK(SalWTextKeptInCp(CP_UTF8, kDecomposed467, -1));
    CHECK(!SalWTextKeptInCp(CP_UTF8, kLoneSur467, -1)); // U+FFFD in, U+FFFD out: not the typed text
    if (IsValidCodePage(932))
    {
        CHECK(SalWTextKeptInCp(932, kJa467, -1));
        CHECK(!SalWTextKeptInCp(932, kBestFit467, -1));
    }

    // a new Master Password (SAL_AES_MAX_PWD_LENGTH = 128: 127 bytes + terminator)
    CHECK(NewMp467(1250, L"Probe!Pass1234", 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(1250, kCz467, 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(1250, kQuestion467, 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(1250, kCyr467, 128, SAL_NEWMPW_NOTKEPT));
    CHECK(NewMp467(1250, kBestFit467, 128, SAL_NEWMPW_NOTKEPT));
    CHECK(NewMp467(1250, L"", 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(CP_UTF8, kCyr467, 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(CP_UTF8, kEmoji467, 128, SAL_NEWMPW_OK));
    CHECK(NewMp467(CP_UTF8, kLoneSur467, 128, SAL_NEWMPW_NOTKEPT));
    if (IsValidCodePage(932))
        CHECK(NewMp467(932, kJa467, 128, SAL_NEWMPW_OK));
    {
        wchar_t a127[128], a128[129], r64[65], cyrLong[130];
        for (int i = 0; i < 127; i++)
            a127[i] = L'a';
        a127[127] = 0;
        for (int i = 0; i < 128; i++)
            a128[i] = L'a';
        a128[128] = 0;
        for (int i = 0; i < 64; i++)
            r64[i] = 0x0159; // r-caron: 1 byte in 1250, 2 in UTF-8
        r64[64] = 0;
        for (int i = 0; i < 129; i++)
            cyrLong[i] = 0x0436;
        cyrLong[129] = 0;
        CHECK(NewMp467(1250, a127, 128, SAL_NEWMPW_OK));         // exactly 127 bytes
        CHECK(NewMp467(1250, a128, 128, SAL_NEWMPW_TOOLONG));    // one byte over
        CHECK(NewMp467(1250, r64, 128, SAL_NEWMPW_OK));          // 64 bytes
        CHECK(NewMp467(CP_UTF8, r64, 128, SAL_NEWMPW_TOOLONG));  // 128 bytes: over
        CHECK(NewMp467(1250, cyrLong, 128, SAL_NEWMPW_NOTKEPT)); // the letter check comes first
        CHECK(NewMp467(1250, L"abc", 3, SAL_NEWMPW_TOOLONG));
        CHECK(NewMp467(1250, L"abc", 4, SAL_NEWMPW_OK));
    }
    // the entry read is unchanged: the Cyrillic text still gives the bytes an earlier version stored
    {
        char b[32];
        BOOL whole = FALSE;
        CHECK(SalWToCpBuf(1250, kCyr467, -1, b, (int)sizeof(b), &whole) == 7 && whole && strcmp(b, "??????1") == 0);
        CHECK(SalWToCpBuf(1250, kBestFit467, -1, b, (int)sizeof(b), &whole) == 8 && whole && strcmp(b, "Heslo-a1") == 0);
    }
}

static void TestMp467()
{
    TestNewMasterPassword467();
}

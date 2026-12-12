// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// wt465_tests.inc - feature 465 (window-text reads whole or refused under every code page): saltests of
// src/common/salwintext.h (contract specs/465-window-text-reads/contracts/window-text-read.md). Included
// by saltests.cpp. The checks hold in a normal run (ACP 1250) and in a copy of saltests.exe with the
// activeCodePage UTF-8 manifest (ACP 65001): the comparisons with the A read use the process code page.

#include "salwintext.h"

// SalWToCpBuf into a buffer pre-filled with 0xCC: expected bytes, length and whole flag; the terminator
// right after the text and nothing written past bufSize
static bool Cp465(UINT cp, const wchar_t* w, int bufSize, const char* expect, BOOL expectWhole)
{
    char buf[64];
    memset(buf, 0xCC, sizeof(buf));
    BOOL whole = -1;
    int n = SalWToCpBuf(cp, w, -1, buf, bufSize, &whole);
    int expLen = (int)strlen(expect);
    bool ok = n == expLen && whole == expectWhole;
    if (ok && bufSize > 0)
        ok = memcmp(buf, expect, expLen) == 0 && buf[n] == 0;
    for (int i = bufSize > 0 ? bufSize : 0; ok && i < (int)sizeof(buf); i++)
        ok = (unsigned char)buf[i] == 0xCC;
    if (!ok)
        printf("  Cp465(cp %u, bufSize %d): n %d (expect %d) whole %d (expect %d)\n", cp, bufSize, n, expLen, whole, expectWhole);
    return ok;
}

// a hidden EDIT window holding 'w'; SalGetWindowTextCp equals GetWindowTextA whenever the text fits
static bool SameAsA465(HWND edit, const wchar_t* w)
{
    SetWindowTextW(edit, w);
    char a[400], c[400];
    memset(a, 0, sizeof(a));
    memset(c, 0xCC, sizeof(c));
    int na = GetWindowTextA(edit, a, (int)sizeof(a));
    BOOL whole = FALSE;
    int nc = SalGetWindowTextCp(edit, c, (int)sizeof(c), &whole);
    bool ok = whole && na == nc && memcmp(a, c, na) == 0 && c[nc] == 0;
    if (!ok)
        printf("  SameAsA465: A %d bytes, Cp %d bytes, whole %d\n", na, nc, whole);
    return ok;
}

// 'count' x 'ch' in the edit; the A read into 128 bytes (the former Master Password read) and
// SalGetWindowTextCp into 128 bytes give the same text whenever the A read terminated its buffer
static bool CompatA465(HWND edit, int count, WCHAR ch)
{
    WCHAR w[256];
    for (int i = 0; i < count; i++)
        w[i] = ch;
    w[count] = 0;
    SetWindowTextW(edit, w);
    char a[160], c[160];
    memset(a, 0xCC, sizeof(a));
    memset(c, 0xCC, sizeof(c));
    GetWindowTextA(edit, a, 128);
    SalGetWindowTextCp(edit, c, 128, NULL);
    const char* nul = (const char*)memchr(a, 0, 128);
    bool ok = c[127] == 0 || memchr(c, 0, 128) != NULL; // always terminated within 128
    if (nul != NULL)                                     // the A read terminated: the same bytes
        ok = ok && strcmp(a, c) == 0;
    if (!ok)
        printf("  CompatA465(%d x U+%04X): A terminated %d, A %d bytes, Cp %d bytes\n", count, ch, nul != NULL,
               nul != NULL ? (int)(nul - a) : -1, (int)strlen(c));
    return ok;
}

// the texts as named constants: CHECK stringifies its expression into narrow text (C4566)
static const wchar_t kCjk2_465[] = L"\u4E00\u4E01";
static const wchar_t kCjk3_465[] = L"\u4E00\u4E01\u4E02";
static const wchar_t kJa3_465[] = L"\u65E5\u672C\u8A9E";
static const wchar_t kAJa_465[] = L"a\u65E5";
static const wchar_t kBestFit465[] = L"voil\u00E0 \u0101\u0107\u5000";
static const wchar_t kEmoji465[] = L"a\U0001F600b";
static const wchar_t kEmojiLine465[] = L"emoji \U0001F600 end";

static void TestWindowText465()
{
    // code page 1250: one byte per letter
    CHECK(Cp465(1250, L"abc", 4, "abc", TRUE));
    CHECK(Cp465(1250, L"abc", 3, "ab", FALSE));
    CHECK(Cp465(1250, L"P\u0159\u00EDkaz", 7, "P\xF8\xEDkaz", TRUE));
    CHECK(Cp465(1250, kCjk2_465, 8, "??", TRUE)); // outside the code page: '?' as the A read gives
    CHECK(Cp465(1250, L"", 1, "", TRUE));
    CHECK(Cp465(1250, L"a", 1, "", FALSE)); // only the terminator fits
    // UTF-8: two bytes for r-caron, four for an emoji, a surrogate pair is one character
    CHECK(Cp465(CP_UTF8, L"\u0159\u0159\u0159", 7, "\xC5\x99\xC5\x99\xC5\x99", TRUE)); // exact fit
    CHECK(Cp465(CP_UTF8, L"\u0159\u0159\u0159", 6, "\xC5\x99\xC5\x99", FALSE));        // one byte over: whole letters
    CHECK(Cp465(CP_UTF8, L"\u0159\u0159\u0159", 5, "\xC5\x99\xC5\x99", FALSE));
    CHECK(Cp465(CP_UTF8, L"\u0159", 2, "", FALSE)); // never half a letter
    CHECK(Cp465(CP_UTF8, kEmoji465, 7, "a\xF0\x9F\x98\x80" "b", TRUE));
    CHECK(Cp465(CP_UTF8, kEmoji465, 6, "a\xF0\x9F\x98\x80", FALSE));
    CHECK(Cp465(CP_UTF8, kEmoji465, 5, "a", FALSE)); // the pair is never split
    CHECK(Cp465(CP_UTF8, kCjk3_465, 8, "\xE4\xB8\x80\xE4\xB8\x81", FALSE));
    CHECK(Cp465(CP_UTF8, L"x\xD800y", 8, "x\xEF\xBF\xBDy", TRUE)); // a lone surrogate: U+FFFD, as the A read
    // a DBCS code page
    if (IsValidCodePage(932))
    {
        CHECK(Cp465(932, kJa3_465, 7, "\x93\xFA\x96\x7B\x8C\xEA", TRUE));
        CHECK(Cp465(932, kJa3_465, 6, "\x93\xFA\x96\x7B", FALSE));
        CHECK(Cp465(932, kAJa_465, 3, "a", FALSE));
    }
    // arguments
    {
        char b[4] = {'x', 'x', 'x', 'x'};
        BOOL whole = -1;
        CHECK(SalWToCpBuf(CP_UTF8, L"abc", -1, b, 0, &whole) == 0 && whole == FALSE && b[0] == 'x');
        CHECK(SalWToCpBuf(CP_UTF8, L"", -1, b, 0, &whole) == 0 && whole == TRUE);
        CHECK(SalWToCpBuf(CP_UTF8, NULL, -1, b, 4, &whole) == 0 && whole == TRUE && b[0] == 0);
        CHECK(SalWToCpBuf(CP_UTF8, L"abcdef", 2, b, 4, &whole) == 2 && whole == TRUE && strcmp(b, "ab") == 0);
        CHECK(SalWToCpBuf(CP_UTF8, L"abc", -1, b, 4, NULL) == 3);
    }

    // against the A read of a real EDIT window (the process code page)
    HWND edit = CreateWindowExW(0, L"EDIT", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, GetModuleHandleW(NULL), NULL);
    CHECK(edit != NULL);
    if (edit != NULL)
    {
        SendMessageW(edit, EM_LIMITTEXT, 0, 0);
        CHECK(SameAsA465(edit, L"plain ASCII"));
        CHECK(SameAsA465(edit, L"P\u0159\u00EDkaz \u017Elu\u0165ou\u010Dk\u00FD k\u016F\u0148"));
        CHECK(SameAsA465(edit, kBestFit465)); // best fit / '?' under 1250, exact under 65001
        CHECK(SameAsA465(edit, kEmojiLine465));
        CHECK(SameAsA465(edit, L""));
        // a buffer too small: terminated, whole characters, told so
        SetWindowTextW(edit, L"\u0159\u0159\u0159\u0159\u0159"); // 5 letters: 5 bytes (1250) or 10 (65001)
        int need = WideCharToMultiByte(CP_ACP, 0, L"\u0159\u0159\u0159\u0159\u0159", 5, NULL, 0, NULL, NULL);
        char tooSmall[6];
        memset(tooSmall, 0xCC, sizeof(tooSmall));
        BOOL whole = -1;
        int n = SalGetWindowTextCp(edit, tooSmall, 6, &whole);
        CHECK(n < 6 && tooSmall[n] == 0);
        CHECK(whole == (need < 6));
        CHECK(SalWindowTextFitsCp(edit, need + 1) && !SalWindowTextFitsCp(edit, need));
        CHECK(SalWindowTextCpLen(edit) == need);
        // the heap form: whole, terminated, its length told
        {
            int bytes = -1;
            char* all = SalGetWindowTextCpAlloc(edit, &bytes);
            CHECK(all != NULL && bytes == need && (int)strlen(all) == need);
            char cmp[32];
            CHECK(WideCharToMultiByte(CP_ACP, 0, L"řřřřř", -1, cmp, 32, NULL, NULL) > 0 &&
                  all != NULL && strcmp(all, cmp) == 0);
            free(all);
            SetWindowTextW(edit, L"");
            all = SalGetWindowTextCpAlloc(edit, &bytes);
            CHECK(all != NULL && bytes == 0 && all[0] == 0);
            free(all);
            all = SalGetWindowTextCpAlloc(edit); // the length is optional
            CHECK(all != NULL && all[0] == 0);
            free(all);
        }
        // the plug-ins' UTF-8 reads (splunicode.h): whole, or whole letters and terminated
        {
            SetWindowTextW(edit, kCjk3_465); // 3 CJK letters: 9 bytes of UTF-8
            char* u8 = SplGetWindowTextU8Alloc(edit);
            CHECK(u8 != NULL && strcmp(u8, "\xE4\xB8\x80\xE4\xB8\x81\xE4\xB8\x82") == 0);
            free(u8);
            char b10[10], b8[8];
            BOOL whole = -1;
            CHECK(SplGetWindowTextU8(edit, b10, 10, &whole) == 9 && whole == TRUE && strcmp(b10, "\xE4\xB8\x80\xE4\xB8\x81\xE4\xB8\x82") == 0);
            memset(b8, 0xCC, sizeof(b8));
            CHECK(SplGetWindowTextU8(edit, b8, 8, &whole) == 6 && whole == FALSE && strcmp(b8, "\xE4\xB8\x80\xE4\xB8\x81") == 0);
            SetWindowTextW(edit, kEmoji465); // "a" + an emoji (4 bytes): the pair is never split
            CHECK(SplGetWindowTextU8(edit, b8, 5, &whole) == 1 && whole == FALSE && strcmp(b8, "a") == 0);
            CHECK(SplGetWindowTextU8(edit, b8, 0, &whole) == 0 && whole == FALSE);
            SetWindowTextW(edit, L"řřřřř");
        }
        // the dialog-item form: no such item = empty and whole
        char d[4] = {'x', 0, 0, 0};
        whole = FALSE;
        CHECK(SalGetDlgItemTextCp(edit, 12345, d, 4, &whole) == 0 && d[0] == 0 && whole == TRUE);
        // the Master Password's compatibility (pwdmngr.cpp ReadMasterPasswordField): a text longer than
        // 127 bytes gives the same bytes as the former A read with 128 whenever that read terminated
        // its buffer (always under 1250; under 65001 when the whole letters left a byte for the NUL)
        CHECK(CompatA465(edit, 200, 0x0159)); // 200 r-caron: 1250 -> 127 bytes; 65001 -> the A read was unterminated
        CHECK(CompatA465(edit, 50, 0x4E00));  // 50 CJK: 1250 -> 50 '?'; 65001 -> 42 letters, 126 bytes
        CHECK(CompatA465(edit, 130, 'a'));    // ASCII: 127 bytes in every code page
        DestroyWindow(edit);
    }
}

static void TestWt465()
{
    TestWindowText465();
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// pwd531_tests.inc - feature 531: the stored forms of a password (salpwdblob.h) and the server's
// questions at SSH login (salsshkbdint.h); contracts in specs/531-one-time-code-dpapi/contracts/.
// Included by saltests.cpp.

#include "salpwdblob.h"
#include "salsshkbdint.h"

static int Hex531(const char* hex, BYTE* out)
{
    int n = 0;
    for (; hex[0] != 0 && hex[1] != 0; hex += 2)
    {
        char two[3] = {hex[0], hex[1], 0};
        out[n++] = (BYTE)strtoul(two, NULL, 16);
    }
    return n;
}

static void TestPwdBlob531()
{
    // a value made by an independent program (Python hashlib + cryptography): master password
    // "Heslo-1", 600000 rounds, salt 00..0f, nonce 40..4b
    static const char* const keyHex = "c7ea50c3cb67d6d7f4afb9d169ce440b36544f43ae2313f579154acc234aef05";
    static const char* const blobHex = "04c0270900000102030405060708090a0b0c0d0e0f404142434445464748494a4b894ae25f222c843095fa9d7f98590c0a5b99d1fa0283712f6b00e9f44f58e1d0457fa970f5c32bed787f11e129ec0e47";
    static const char plain[] = "tajn\xC3\xA9 heslo";
    const int plainLen = (int)strlen(plain);
    BYTE key[SALPWD_KEY], wanted[SALPWD_KEY], vec[300];
    CHECK(Hex531(keyHex, wanted) == SALPWD_KEY);
    int vecSize = Hex531(blobHex, vec);
    CHECK(vecSize == SALPWD_HEADER + 32 + SALPWD_TAG);

    const BYTE* salt = NULL;
    DWORD rounds = 0;
    CHECK(SalPwdMasterParams(vec, vecSize, &salt, &rounds) && rounds == SALPWD_ROUNDS && salt == vec + 5);
    CHECK(SalPwdDeriveKey("Heslo-1", salt, rounds, key) && memcmp(key, wanted, sizeof(key)) == 0);

    BYTE* out = NULL;
    int len = 0;
    CHECK(SalPwdOpenMaster(key, vec, vecSize, &out, &len) && len == plainLen && memcmp(out, plain, len + 1) == 0);
    SalPwdWipeFree(out, len);

    BYTE* blob = NULL;
    int size = 0;
    CHECK(SalPwdSealMasterWith(key, vec + 5, rounds, vec + 21, (const BYTE*)plain, plainLen, &blob, &size) &&
          size == vecSize && memcmp(blob, vec, size) == 0);
    free(blob);

    // two values of one password differ (the nonce), both open
    BYTE *a = NULL, *b = NULL;
    int aSize = 0, bSize = 0;
    CHECK(SalPwdSealMaster(key, vec + 5, rounds, (const BYTE*)plain, plainLen, &a, &aSize));
    CHECK(SalPwdSealMaster(key, vec + 5, rounds, (const BYTE*)plain, plainLen, &b, &bSize));
    CHECK(aSize == bSize && memcmp(a, b, aSize) != 0);
    CHECK(SalPwdOpenMaster(key, a, aSize, &out, &len) && len == plainLen);
    SalPwdWipeFree(out, len);
    free(a);
    free(b);

    // any changed byte makes it unreadable, also in the header; a cut or longer one too
    int opened = 0;
    for (int i = 0; i < vecSize; i++)
    {
        vec[i] ^= 1;
        opened += SalPwdOpenMaster(key, vec, vecSize, &out, &len);
        vec[i] ^= 1;
    }
    CHECK(opened == 0);
    for (int n = 0; n < vecSize; n++)
        opened += SalPwdOpenMaster(key, vec, n, &out, &len);
    CHECK(opened == 0);
    key[0] ^= 1;
    CHECK(!SalPwdOpenMaster(key, vec, vecSize, &out, &len) && out == NULL && len == 0);

    // rounds out of the accepted range are refused before anything is derived
    SalPwdPutU32(vec + 1, SALPWD_ROUNDS_MAX + 1);
    CHECK(!SalPwdMasterParams(vec, vecSize, &salt, &rounds));
    SalPwdPutU32(vec + 1, 1000);
    CHECK(!SalPwdMasterParams(vec, vecSize, &salt, &rounds));
    CHECK(!SalPwdMasterParams(NULL, 0, &salt, &rounds));

    // the length is hidden in steps of 32, and every length comes back whole
    for (int n = 0; n <= 100; n++)
    {
        BYTE text[100];
        memset(text, 'x', sizeof(text));
        int padded = 0;
        BYTE* p = SalPwdPad(text, n, &padded);
        BYTE* u = SalPwdUnpad(p, padded, &len);
        CHECK(p != NULL && padded % SALPWD_PAD == 0 && padded >= n + 4 && padded < n + 4 + SALPWD_PAD && u != NULL && len == n);
        free(u);
        if (padded > n + 4)
        {
            p[padded - 1] = 1; // not zeros behind
            u = SalPwdUnpad(p, padded, &len);
            CHECK(u == NULL);
            free(u);
        }
        free(p);
    }
    BYTE bad[32];
    memset(bad, 0xFF, sizeof(bad)); // a length past the end
    CHECK(SalPwdUnpad(bad, sizeof(bad), &len) == NULL);

    // bound to the account
    CHECK(SalPwdSealAccount((const BYTE*)plain, plainLen, &a, &aSize) && a[0] == SALPWD_FORM_ACCOUNT);
    CHECK(SalPwdOpenAccount(a, aSize, &out, &len) && len == plainLen && memcmp(out, plain, len + 1) == 0);
    SalPwdWipeFree(out, len);
    BOOL seen = FALSE;
    for (int i = 0; i + plainLen <= aSize; i++)
        seen |= memcmp(a + i, plain, plainLen) == 0;
    CHECK(!seen);
    DATA_BLOB in = {(DWORD)(aSize - 1), a + 1}, res = {0, NULL};
    CHECK(!CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &res)); // without our entropy
    a[aSize / 2] ^= 1;
    CHECK(!SalPwdOpenAccount(a, aSize, &out, &len) && out == NULL);
    free(a);
    CHECK(SalPwdSealAccount((const BYTE*)"", 0, &a, &aSize) && SalPwdOpenAccount(a, aSize, &out, &len) && len == 0);
    SalPwdWipeFree(out, len);
    free(a);

    // which form is stored again: [form][master][portable]
    static const BOOL convert[5][2][2] = {
        {{0, 0}, {0, 0}}, // unknown: never touched
        {{1, 0}, {1, 1}}, // scrambled
        {{1, 1}, {1, 1}}, // old AES
        {{0, 1}, {1, 1}}, // the account
        {{1, 1}, {0, 0}}, // the Master Password
    };
    for (int form = 0; form <= 4; form++)
        for (int master = 0; master < 2; master++)
            for (int portable = 0; portable < 2; portable++)
            {
                BYTE v[2] = {(BYTE)(form == 0 ? 9 : form), 0};
                CHECK(SalPwdBlobNeedsConversion(v, 2, master, portable) == convert[form][master][portable]);
                CHECK(SalPwdBlobNeedsMaster(v, 2) == (form == 2 || form == 4));
            }
    CHECK(!SalPwdBlobNeedsConversion(NULL, 0, TRUE, FALSE) && !SalPwdBlobNeedsMaster(NULL, 0));
}

static void TestKbdInt531()
{
    static const WCHAR* const yes[] = {
        L"Password: ", L"Password:", L"password", L"PASSWORD: ", L"Password for tctest@server:", L"tctest@server's password: ",
        L"Enter password:", L"Please enter your password: ", L"(current) UNIX password: ", L"Current Password:",
        L"Heslo:", L"Passwort: ", L"Mot de passe\x00A0: ", L"Mot de passe : ", L"Contrase\x00F1" L"a:", L"Has\x0142o: ",
        L"\x041F\x0430\x0440\x043E\x043B\x044C: ", L"\x5BC6\x7801\xFF1A", L"\x30D1\x30B9\x30EF\x30FC\x30C9:", L"\r\nPassword:\r\n"};
    for (int i = 0; i < _countof(yes); i++)
        CHECK(SalSshKbdIsPasswordPrompt(yes[i], L"tctest"));
    static const WCHAR* const no[] = {
        L"", L":", L" ", L"One-time password: ", L"One-time password (OATH) for `tctest': ", L"New password:", L"Retype new password:",
        L"Verification code: ", L"Verification code:", L"Password + code:", L"Password or token:", L"Password and one-time code:",
        L"Passcode:", L"PIN:", L"Token password:", L"Password for the one-time code:", L"Your one-time password:",
        L"Enter your new password:", L"Password2:", L"Passwords:", L"Password?", L"Duo two-factor login", L"Enter:", L"for x:", L"Password for OTP:", L"Password for token:", L"Password for tctest2:", L"OTP's password:", L"Password for tctest@a b:",
        L"the server's password:", L"'s password:", L"Password for :", L"Jednor\x00E1zov\x00E9 heslo:", L"RSA SecurID password:"};
    for (int i = 0; i < _countof(no); i++)
        CHECK(!SalSshKbdIsPasswordPrompt(no[i], L"tctest"));
    CHECK(!SalSshKbdIsPasswordPrompt(NULL, L"tctest"));

    CHECK(SalSshKbdAnswerWithPassword(1, FALSE, L"Password: ", L"tctest", TRUE, FALSE));
    CHECK(!SalSshKbdAnswerWithPassword(2, FALSE, L"Password: ", L"tctest", TRUE, FALSE)); // several questions
    CHECK(!SalSshKbdAnswerWithPassword(1, TRUE, L"Password: ", L"tctest", TRUE, FALSE));  // shown while typed
    CHECK(!SalSshKbdAnswerWithPassword(1, FALSE, L"Password: ", L"tctest", FALSE, FALSE)); // none known
    CHECK(!SalSshKbdAnswerWithPassword(1, FALSE, L"Password: ", L"tctest", TRUE, TRUE));  // used already
    CHECK(!SalSshKbdAnswerWithPassword(1, FALSE, L"Verification code:", L"tctest", TRUE, FALSE));

    WCHAR out[200];
    static const struct
    {
        const WCHAR* In;
        const WCHAR* Out;
    } clean[] = {
        {L"Password: ", L"Password:"},
        {L"a\nb\r\nc\rd", L"a\r\nb\r\nc\r\nd"},
        {L"a\n\n\n\n\n\nb", L"a\r\n\r\nb"},
        {L"\n\n a", L"a"},
        {L"a\tb  c", L"a b  c"},
        {L"a\x1b[31mb\x07\x7f\x9b", L"a[31mb"},
        {L"abc\x202E" L"def\x2066g\x200F\x200B\xFEFF", L"abcdefg"},
        {L"k\x00F3" L"d \x0915\x094D\x200D\x0937", L"k\x00F3" L"d \x0915\x094D\x200D\x0937"},
        {L"x\xD83D\xDE00y", L"x\xD83D\xDE00y"},
        {L"x\xD83Dy\xDE00", L"x\xFFFDy\xFFFD"},
        {L"", L""},
    };
    for (int i = 0; i < _countof(clean); i++)
    {
        int n = SalSshKbdCleanText(clean[i].In, out, _countof(out) - 1);
        CHECK(wcscmp(out, clean[i].Out) == 0 && n == (int)wcslen(clean[i].Out));
    }
    CHECK(SalSshKbdCleanText(NULL, out, 10) == 0 && out[0] == 0);
    for (int m = 0; m < 10; m++) // the limit holds, a character is never cut in two
    {
        for (int k = 0; k < _countof(out); k++)
            out[k] = 0x7777;
        int n = SalSshKbdCleanText(L"a\n\xD83D\xDE00\xD83D\xDE00zzzz", out, m);
        CHECK(n <= m && out[n] == 0 && out[m + 1] == 0x7777 && (n == 0 || !(out[n - 1] >= 0xD800 && out[n - 1] <= 0xDBFF)));
    }
}

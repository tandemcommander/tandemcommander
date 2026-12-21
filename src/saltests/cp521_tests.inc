// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 521: SplGetModuleFileNameU8 (src/plugins/shared/splunicode.h) - the module's name as UTF-8
// for the plug-ins that read the program's folder (FTP's OpenSSL libraries): the same name as
// GetModuleFileNameW, and a name that does not fit is refused (0, empty buffer), never cut.

static void TestModuleName521()
{
    WCHAR wide[32768];
    DWORD n = GetModuleFileNameW(NULL, wide, _countof(wide));
    CHECK(n > 0 && n < _countof(wide));
    char expected[4 * 32768];
    int expectedLen = SplWToU8(wide, expected, (int)sizeof(expected));
    CHECK(expectedLen > 1);

    // the whole name, the same as the wide function's
    static char buf[4 * 32768];
    int len = SplGetModuleFileNameU8(NULL, buf, (int)sizeof(buf));
    CHECK(len == expectedLen && strcmp(buf, expected) == 0);

    // a buffer of exactly the name and its terminator is enough
    len = SplGetModuleFileNameU8(NULL, buf, expectedLen);
    CHECK(len == expectedLen && strcmp(buf, expected) == 0);

    // one byte less: refused, nothing of the name stays (never cut)
    len = SplGetModuleFileNameU8(NULL, buf, expectedLen - 1);
    CHECK(len == 0 && buf[0] == 0);

    // a module of the process other than the program (kernel32) - the same as the wide function
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    CHECK(k32 != NULL);
    n = GetModuleFileNameW(k32, wide, _countof(wide));
    CHECK(n > 0 && SplWToU8(wide, expected, (int)sizeof(expected)) > 0);
    len = SplGetModuleFileNameU8(k32, buf, (int)sizeof(buf));
    CHECK(len > 0 && strcmp(buf, expected) == 0);

    // no buffer: refused
    CHECK(SplGetModuleFileNameU8(NULL, NULL, 10) == 0);
    CHECK(SplGetModuleFileNameU8(NULL, buf, 0) == 0);
}

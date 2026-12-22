// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 526: names kept in UTF-8 / UTF-16 to the end - stream names, shell names, COMSPEC, text of
// unknown origin.

#include "../common/salstreamlist.h"
#include "../common/salshellname.h"
#include "../common/salcomspec.h"
#include "../common/salpacklist.h"

#include <string>
#include <vector>

static std::string U8_526(const WCHAR* w)
{
    char* p = SalWToU8Alloc(w);
    std::string s = p != NULL ? p : "";
    free(p);
    return s;
}

static void TestPackList526()
{
    char out[64];
    const std::string cz = U8_526(L"p\x0159\x00EDloha.txt"), cn = U8_526(L"C:\\\x4E2D\x6587"), fr = U8_526(L"\x00E9t\x00E9");
    // exactly, in the code page asked for (852 = Czech console, 1250, 1252)
    CHECK(SalPackListText(cz.c_str(), 852, out, sizeof(out)) == ERROR_SUCCESS && strcmp(out, "p\xFD\xA1loha.txt") == 0);
    CHECK(SalPackListText(cz.c_str(), 1250, out, sizeof(out)) == ERROR_SUCCESS && strcmp(out, "p\xF8\xEDloha.txt") == 0);
    CHECK(SalPackListText(fr.c_str(), 1252, out, sizeof(out)) == ERROR_SUCCESS && strcmp(out, "\xE9t\xE9") == 0);
    // a letter the code page lacks: refused, also when a similar one exists (r-caron -> r in 1252)
    CHECK(SalPackListText(cn.c_str(), 852, out, sizeof(out)) == ERROR_NO_UNICODE_TRANSLATION && out[0] == 0);
    CHECK(SalPackListText(cz.c_str(), 1252, out, sizeof(out)) == ERROR_NO_UNICODE_TRANSLATION && out[0] == 0);
    // whole or not at all; the buffer that just fits; a double-byte code page counts bytes
    CHECK(SalPackListText("abcd", 852, out, 5) == ERROR_SUCCESS && strcmp(out, "abcd") == 0);
    CHECK(SalPackListText("abcd", 852, out, 4) == ERROR_FILENAME_EXCED_RANGE && out[0] == 0);
    CHECK(SalPackListText("abcd", CP_ACP, out, 4) == ERROR_FILENAME_EXCED_RANGE && out[0] == 0);
    CHECK(SalPackListText(cn.c_str(), 936, out, 7) == ERROR_FILENAME_EXCED_RANGE && out[0] == 0);
    CHECK(SalPackListText(cn.c_str(), 936, out, 8) == ERROR_SUCCESS && strlen(out) == 7);
    // text that is not UTF-8 goes to the Windows code page as it is
    CHECK(SalPackListText("\xE9t.txt", CP_ACP, out, sizeof(out)) == ERROR_SUCCESS && strcmp(out, "\xE9t.txt") == 0);
    // the source folder only gives a length: never refused
    CHECK(SalPackListFolderLen("C:\\abc", 852) == 6);
    CHECK(SalPackListFolderLen(cn.c_str(), 852) == 5);
    CHECK(SalPackListFolderLen(cn.c_str(), 936) == 7);
}

static void TestStreamNames526()
{
    CSalHeapString out;
    const WCHAR* one[] = {L":pozn\x00E1mka:$DATA", L":\x4E2D\x6587:$DATA", L":smile\xD83D\xDE00:$DATA", L":lone\xD800:$DATA"};
    CHECK(SalStreamNamesToU8(one, 4, out));
    CHECK(U8_526(L"pozn\x00E1mka, \x4E2D\x6587, smile\xD83D\xDE00, lone\xD800") == out.Text());
    // control characters are visible, a stream without a name is "?"
    const WCHAR* ctl[] = {L":\x0005Summary\x001F:$DATA", L"::$BITMAP", L"plain"};
    CHECK(SalStreamNamesToU8(ctl, 3, out));
    CHECK(strcmp(out.Text(), "\\x05Summary\\x1F, ?, plain") == 0);
    // all of many long names (they ended after about 5000 bytes)
    std::vector<std::wstring> many;
    std::vector<const WCHAR*> ptrs;
    std::wstring all;
    for (int i = 0; i < 300; i++)
    {
        std::wstring n = std::wstring(100, (WCHAR)0x4E2D) + std::to_wstring(i);
        many.push_back(L":" + n + L":$DATA");
        all += (i > 0 ? L", " : L"") + n;
    }
    for (auto& s : many)
        ptrs.push_back(s.c_str());
    CHECK(SalStreamNamesToU8(ptrs.data(), 300, out));
    CHECK(U8_526(all.c_str()) == out.Text());
    CHECK(SalStreamNamesToU8(ptrs.data(), 0, out) && out.Text()[0] == 0);
    // not worth a question: only when it is the only stream and the whole name
    const WCHAR* zone[] = {L":Zone.Identifier:$DATA", L":encryptable:$DATA", L":zone.identifier:$DATA",
                           L":Zone.Identifier2:$DATA", L":Zone.Identifie:$DATA", L"::$BITMAP"};
    CHECK(SalStreamsNotWorthAsking(zone, 1));
    CHECK(SalStreamsNotWorthAsking(zone + 1, 1));
    CHECK(SalStreamsNotWorthAsking(zone + 2, 1));
    CHECK(!SalStreamsNotWorthAsking(zone + 3, 1));
    CHECK(!SalStreamsNotWorthAsking(zone + 4, 1));
    CHECK(!SalStreamsNotWorthAsking(zone + 5, 1));
    CHECK(!SalStreamsNotWorthAsking(zone, 2));
    CHECK(!SalStreamsNotWorthAsking(NULL, 0));
}

static void TestShellName526()
{
    // a long server name in any script, whole
    std::wstring name = L"\\\\" + std::wstring(400, (WCHAR)0x4E2D) + L"\x00E1\xD83D\xDE00";
    STRRET str;
    str.uType = STRRET_WSTR;
    str.pOleStr = (LPWSTR)CoTaskMemAlloc((name.size() + 1) * sizeof(WCHAR));
    CHECK(str.pOleStr != NULL);
    if (str.pOleStr != NULL)
    {
        wcscpy_s(str.pOleStr, name.size() + 1, name.c_str());
        char* u8 = SalStrRetToU8Alloc(&str, NULL);
        CHECK(u8 != NULL && U8_526(name.c_str()) == u8);
        CHECK(str.pOleStr == NULL); // released
        free(u8);
    }
    str.uType = STRRET_WSTR;
    str.pOleStr = NULL;
    CHECK(SalStrRetToU8Alloc(&str, NULL) == NULL);
    // the narrow forms are code-page text
    str.uType = STRRET_CSTR;
    strcpy_s((char*)str.cStr, sizeof(str.cStr), "C:\\");
    char* u8 = SalStrRetToU8Alloc(&str, NULL);
    CHECK(u8 != NULL && strcmp(u8, "C:\\") == 0);
    free(u8);
    str.cStr[0] = 0xE1; // a letter of the code page, not UTF-8
    str.cStr[1] = 0;
    WCHAR w[4] = {0};
    SalAcpToWDisplay("\xE1", -1, w, 4);
    u8 = SalStrRetToU8Alloc(&str, NULL);
    CHECK(u8 != NULL && U8_526(w) == u8);
    free(u8);
    char item[] = "xxserver";
    str.uType = STRRET_OFFSET;
    str.uOffset = 2;
    u8 = SalStrRetToU8Alloc(&str, item);
    CHECK(u8 != NULL && strcmp(u8, "server") == 0);
    free(u8);
    str.uType = 77;
    CHECK(SalStrRetToU8Alloc(&str, item) == NULL);
    CHECK(SalStrRetToU8Alloc(NULL, item) == NULL);
}

static void TestComSpec526()
{
    CSalHeapString path, cmd;
    CHECK(SalShellPathFromComSpec("C:\\Windows\\system32\\cmd.exe", path));
    CHECK(strcmp(path.Text(), "C:\\Windows\\system32\\cmd.exe") == 0);
    CHECK(SalShellCommandLimit(path.Text()) == 8191 - 27 - 6);
    CHECK(SalShellCommandLine(path.Text(), "dir \"a b\"", false, cmd));
    CHECK(strcmp(cmd.Text(), "C:\\Windows\\system32\\cmd.exe /C \"dir \"a b\"\"") == 0);
    // quotes and blanks around the value: the policy is asked about the bare name
    for (const char* v : {"\"C:\\my shell\\cmd.exe\"", "  C:\\my shell\\cmd.exe ", "C:\\my shell\\cmd.exe"})
    {
        CHECK(SalShellPathFromComSpec(v, path) && strcmp(path.Text(), "C:\\my shell\\cmd.exe") == 0);
        CHECK(SalShellCommandLine(path.Text(), "ver", true, cmd));
        CHECK(strcmp(cmd.Text(), "\"C:\\my shell\\cmd.exe\" /K \"ver\"") == 0);
        CHECK(SalShellCommandLimit(path.Text()) == 8191 - 19 - 2 - 6);
    }
    // counted in UTF-16 units: 3 CJK letters are 3 (9 bytes), an emoji is 2 (4 bytes)
    CHECK(SalShellPathFromComSpec(U8_526(L"C:\\\x4E2D\x6587\x5B57\\cmd.exe").c_str(), path));
    CHECK(SalShellCommandLimit(path.Text()) == 8191 - 14 - 6);
    CHECK(SalShellPathFromComSpec(U8_526(L"C:\\\xD83D\xDE00\\cmd.exe").c_str(), path));
    CHECK(SalShellCommandLimit(path.Text()) == 8191 - 13 - 6);
    // not set, blank
    for (const char* v : {"", "   ", "\"\""})
        CHECK(SalShellPathFromComSpec(v, path) && path.Text()[0] == 0);
    CHECK(SalShellPathFromComSpec(NULL, path) && path.Text()[0] == 0);
    CHECK(SalShellCommandLimit("") == 8185);
    // very long: never 0 (= no limit) or less
    std::string lng = "C:\\" + std::string(20000, 'x') + "\\cmd.exe";
    CHECK(SalShellCommandLimit(lng.c_str()) == 1);
    CHECK(SalCommandLineFits(std::string(32766, 'x').c_str()));
    CHECK(!SalCommandLineFits(std::string(32767, 'x').c_str()));
    CHECK(SalCommandLineFits(U8_526(std::wstring(32766, (WCHAR)0x4E2D).c_str()).c_str()));
}

static void TestLegacyToW526()
{
    // valid UTF-8 exactly, whatever the code page and the length
    std::wstring name = L"C:\\" + std::wstring(5000, (WCHAR)0x4E2D) + L"\x00E1\xD83D\xDE00\xD800";
    std::string u8 = U8_526(name.c_str());
    WCHAR* w = SalLegacyToWAlloc(u8.c_str());
    CHECK(w != NULL && name == w);
    free(w);
    // a small buffer: refused, never the bytes read in the code page
    WCHAR buf[8];
    wcscpy_s(buf, L"zzz");
    CHECK(SalLegacyToW(u8.c_str(), -1, buf, 8) == 0 && buf[0] == 0);
    CHECK(SalLegacyToW(u8.c_str(), -1, NULL, 0) == (int)name.size() + 1);
    // the terminator is counted for a given length too
    CHECK(SalLegacyToW("C:\\dir", 3, buf, 8) == 4 && wcscmp(buf, L"C:\\") == 0);
    // not UTF-8: code-page text
    WCHAR ref[8], got[8];
    CHECK(SalAcpToWDisplay("a\xE1" "b", -1, ref, 8) == 4);
    CHECK(SalLegacyToW("a\xE1" "b", -1, got, 8) == 4 && wcscmp(ref, got) == 0);
    w = SalLegacyToWAlloc("a\xE1" "b");
    CHECK(w != NULL && wcscmp(ref, w) == 0);
    free(w);
    w = SalLegacyToWAlloc("");
    CHECK(w != NULL && w[0] == 0);
    free(w);
    CHECK(SalLegacyToWAlloc(NULL) == NULL);
    // CF_TEXT: UTF-8 -> code page 1250; ASCII and text that is not UTF-8 stay as they are (NULL)
    char* t = SalU8ToCodePageTextAlloc(U8_526(L"C:\\\x017Elu\x0165").c_str(), 1250);
    CHECK(t != NULL && strcmp(t, "C:\\\x9Elu\x9D") == 0);
    free(t);
    CHECK(SalU8ToCodePageTextAlloc("C:\\dir", 1250) == NULL);
    CHECK(SalU8ToCodePageTextAlloc("C:\\\x9Elu", 1250) == NULL);
    CHECK(SalU8ToCodePageTextAlloc(NULL, 1250) == NULL);
}

static void TestCodePage526()
{
    TestPackList526();
    TestStreamNames526();
    TestShellName526();
    TestComSpec526();
    TestLegacyToW526();
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 525: paths on the heap - a relative path is resolved whole, the heap array's contract.

#include "../common/salpathbuf.h"

#include <string>

// what SalPathToWExtAlloc must give for 'rel' (WCHARs) below the current folder
static std::wstring Expected525(const std::wstring& rel)
{
    WCHAR cwd[2 * MAX_PATH];
    DWORD len = GetCurrentDirectoryW(_countof(cwd), cwd);
    std::wstring s(cwd, len);
    if (s.back() != L'\\')
        s += L'\\';
    s += rel;
    return s.compare(0, 2, L"\\\\") == 0 ? L"\\\\?\\UNC\\" + s.substr(2) : L"\\\\?\\" + s;
}

static bool Resolves525(const std::wstring& rel, const std::wstring& tail)
{
    char* u8 = SalWToU8Alloc(rel.c_str(), -1);
    WCHAR* ext = u8 != NULL ? SalPathToWExtAlloc(u8) : NULL;
    bool ok = ext != NULL && Expected525(tail) == ext;
    free(ext);
    free(u8);
    return ok;
}

static void TestPathBuf525()
{
    // a relative path of any length: 520 units and more were refused before 525
    for (int units : {1, 100, 259, 260, 400, 518, 519, 520, 521, 1000, 5000, 30000})
    {
        for (WCHAR letter : {L'a', (WCHAR)0x4E2D})
        {
            std::wstring rel;
            while ((int)rel.size() < units)
            {
                if (!rel.empty() && rel.size() % 201 == 200 && (int)rel.size() + 1 < units)
                    rel += L'\\';
                else
                    rel += letter;
            }
            CHECK(Resolves525(rel, rel));
            CHECK(Resolves525(L".\\" + rel, rel));
            CHECK(Resolves525(L"x\\..\\" + rel, rel));
        }
    }
    // over the longest path Windows opens: refused, never cut
    std::wstring tooLong;
    while (tooLong.size() < 32767)
        tooLong += L"abcdefghi\\";
    char* u8 = SalWToU8Alloc(tooLong.c_str(), -1);
    CHECK(u8 != NULL);
    WCHAR* ext = SalPathToWExtAlloc(u8);
    CHECK(ext == NULL);
    free(ext);
    free(u8);
    CHECK(SalPathToWExtAlloc("") == NULL);

    // the heap array: an empty string at first, its size in elements
    CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 4> c;
    CHECK(c != NULL && c.Get() == (char*)c && *c.Get() == 0);
    CHECK(c.Size() == SAL_MAX_PATH_UTF8 + 4);
    CSalHeapArray<WCHAR, 40000> w;
    CHECK(w != NULL && w.Get()[0] == 0);
    CHECK(w.Size() == 40000);
    w.Get()[w.Size() - 1] = L'x'; // elements, not bytes: the debug heap checks it on free
    CHECK(_CrtCheckMemory());

    // a share's root: 258 units without its trailing backslash, whatever its length in bytes
    auto rootFits = [](const char* unit, int count)
    {
        std::string r = "\\\\s\\"; // \\s\ = 4 units
        for (int i = 0; i < count; i++)
            r += unit;
        return SalUNCRootFitsU8(r.c_str(), r.c_str() + r.size()) != FALSE;
    };
    CHECK(rootFits("a", 254) && !rootFits("a", 255));
    CHECK(rootFits("\xE4\xB8\xAD", 254) && !rootFits("\xE4\xB8\xAD", 255)); // 3 bytes, 1 unit
    CHECK(rootFits("\xF0\x9F\x98\x80", 127) && !rootFits("\xF0\x9F\x98\x80", 128)); // 4 bytes, 2 units
}

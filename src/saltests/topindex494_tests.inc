// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// topindex494_tests.inc - feature 494 (the Registry Editor's top-index memory stays inside its
// bounds below a key deeper than 259 characters): saltests of CSalTopIndexMemW in
// src/common/saltopindexmem.h (contract specs/494-regedt-topindex-deep/contracts/topindexmem.md).
// Included by saltests.cpp.

#include "saltopindexmem.h"
#include <string>

// the Registry Editor's sizes (regedt.h: MAX_KEYNAME 512, MAX_PREDEF_KEYNAME 32, levels 50)
#define TOPINDEX494_FULL_KEYNAME (512 + 32 + 1)
#define TOPINDEX494_LEVELS 50

// a memory followed by a canary: nothing may be written past the object
template <int PathCap, int Levels>
struct CTopIndexGuard494
{
    CSalTopIndexMemW<PathCap, Levels> Mem;
    DWORD Canary[16];
    CTopIndexGuard494()
    {
        for (int i = 0; i < 16; i++)
            Canary[i] = 0xC0DE0494;
    }
    bool CanaryIntact() const
    {
        for (int i = 0; i < 16; i++)
            if (Canary[i] != 0xC0DE0494)
                return false;
        return true;
    }
};

// "\HKEY_CURRENT_USER\Software\TcProbe494\" + the components, each 'n' times its letter
static std::wstring TopIndexPath494(const char* letters, const int* lengths, int count)
{
    std::wstring p = L"\\HKEY_CURRENT_USER\\Software\\TcProbe494";
    for (int i = 0; i < count; i++)
    {
        p += L'\\';
        p.append((size_t)lengths[i], (WCHAR)letters[i]);
    }
    return p;
}

static void TestTopIndexMem494()
{
    // the probe's chain: user parts of 239, 370 and 501 characters (the panel allows 511)
    const char letters[] = {'a', 'b', 'c', 'd'};
    const int lengths[] = {200, 130, 130, 1};
    std::wstring a = TopIndexPath494(letters, lengths, 1);
    std::wstring ab = TopIndexPath494(letters, lengths, 2);
    std::wstring abc = TopIndexPath494(letters, lengths, 3);
    CHECK(a.length() == 239 && ab.length() == 370 && abc.length() == 501);

    // 1. the Registry Editor's instantiation keeps the whole deep chain and gives it back
    {
        CTopIndexGuard494<TOPINDEX494_FULL_KEYNAME, TOPINDEX494_LEVELS>* g =
            new CTopIndexGuard494<TOPINDEX494_FULL_KEYNAME, TOPINDEX494_LEVELS>;
        g->Mem.Push(a.c_str(), 11);   // Enter into B
        g->Mem.Push(ab.c_str(), 22);  // Enter into C (the push that overflowed before 494)
        g->Mem.Push(abc.c_str(), 33); // Enter into D
        CHECK(g->Mem.GetCount() == 3);
        CHECK(abc == g->Mem.GetPath());
        CHECK(g->CanaryIntact());
        int top = -1;
        CHECK(g->Mem.FindAndPop(abc.c_str(), top) && top == 33); // ".." from D
        CHECK(g->Mem.FindAndPop(ab.c_str(), top) && top == 22);  // ".." from C
        CHECK(g->Mem.FindAndPop(a.c_str(), top) && top == 11);   // ".." from B
        CHECK(g->Mem.GetCount() == 0);
        CHECK(!g->Mem.FindAndPop(L"\\HKEY_CURRENT_USER\\Software", top)); // nothing left
        CHECK(g->CanaryIntact());
        delete g;
    }

    // 2. the largest path that fits (544 characters) is kept whole; 545 is refused, never cut
    {
        CTopIndexGuard494<TOPINDEX494_FULL_KEYNAME, TOPINDEX494_LEVELS>* g =
            new CTopIndexGuard494<TOPINDEX494_FULL_KEYNAME, TOPINDEX494_LEVELS>;
        std::wstring fit = L"\\HKEY_CURRENT_USER\\";
        fit.append(TOPINDEX494_FULL_KEYNAME - 1 - fit.length(), L'k');
        CHECK(fit.length() == TOPINDEX494_FULL_KEYNAME - 1);
        g->Mem.Push(fit.c_str(), 7);
        CHECK(g->Mem.GetCount() == 1 && fit == g->Mem.GetPath());
        std::wstring over = fit + L"\\x";
        g->Mem.Push(over.c_str(), 8); // continues the path but does not fit
        CHECK(g->Mem.GetCount() == 0 && g->Mem.GetPath()[0] == L'\0');
        std::wstring over1 = fit + L"k"; // exactly PathCap characters
        g->Mem.Push(over1.c_str(), 9);
        CHECK(g->Mem.GetCount() == 0 && g->Mem.GetPath()[0] == L'\0');
        CHECK(g->CanaryIntact());
        delete g;
    }

    // 3. a small memory: a path far past it never touches the bytes after the object
    {
        CTopIndexGuard494<16, 3> g;
        g.Mem.Push(L"\\r\\abcdefghijkl", 1); // 15 characters: fits
        CHECK(g.Mem.GetCount() == 1);
        g.Mem.Push(L"\\r\\abcdefghijkl\\m", 2); // continues, 17 characters: refused
        CHECK(g.Mem.GetCount() == 0);
        std::wstring huge(4000, L'z');
        g.Mem.Push(huge.c_str(), 3);
        CHECK(g.Mem.GetCount() == 0 && g.Mem.GetPath()[0] == L'\0');
        g.Mem.Push(NULL, 4);
        CHECK(g.Mem.GetCount() == 0);
        int top = -1;
        CHECK(!g.Mem.FindAndPop(NULL, top) && top == -1);
        CHECK(g.CanaryIntact());
    }

    // 4. the size before 494 (MAX_PATH) with the bounded copy: the 370-character path is refused, not
    //    written past the object (before 494: the overflow). This is why the Registry Editor uses
    //    MAX_FULL_KEYNAME - its regedt.h asserts the capacity at compile time. (The negative control of
    //    the bounds is a build with the length check removed: these checks then end in 0xC0000409.)
    {
        CTopIndexGuard494<MAX_PATH, TOPINDEX494_LEVELS> g;
        g.Mem.Push(a.c_str(), 11);
        CHECK(g.Mem.GetCount() == 1);
        g.Mem.Push(ab.c_str(), 22);
        CHECK(g.Mem.GetCount() == 0); // refused: the deep level is not remembered
        int top = -1;
        CHECK(!g.Mem.FindAndPop(ab.c_str(), top));
        CHECK(g.CanaryIntact());
    }

    // 5. the decisions of the plug-in before 494, for paths that fit
    {
        CSalTopIndexMemW<64, 3> m;
        int top = -1;
        // a jump that does not continue starts a new chain
        m.Push(L"\\HKEY_CURRENT_USER\\a", 1);
        m.Push(L"\\HKEY_LOCAL_MACHINE\\b", 2);
        CHECK(m.GetCount() == 1 && wcscmp(m.GetPath(), L"\\HKEY_LOCAL_MACHINE\\b") == 0);
        // two levels deeper continues only by one component each
        m.Clear();
        m.Push(L"\\R\\a", 1);
        m.Push(L"\\R\\a\\b\\c", 2); // two components deeper: a new chain
        CHECK(m.GetCount() == 1);
        // case-insensitive continuation, a trailing backslash ignored
        m.Clear();
        m.Push(L"\\R\\Key\\", 1);
        m.Push(L"\\r\\KEY\\sub", 2);
        CHECK(m.GetCount() == 2);
        CHECK(m.FindAndPop(L"\\r\\key\\SUB\\", top) && top == 2);
        CHECK(wcscmp(m.GetPath(), L"\\r\\KEY") == 0);
        CHECK(m.FindAndPop(L"\\R\\Key", top) && top == 1);
        // the oldest level is dropped when 'Levels' are kept
        m.Clear();
        m.Push(L"\\R", 1);
        m.Push(L"\\R\\a", 2);
        m.Push(L"\\R\\a\\b", 3);
        m.Push(L"\\R\\a\\b\\c", 4);
        CHECK(m.GetCount() == 3);
        CHECK(m.FindAndPop(L"\\R\\a\\b\\c", top) && top == 4);
        CHECK(m.FindAndPop(L"\\R\\a\\b", top) && top == 3);
        CHECK(m.FindAndPop(L"\\R\\a", top) && top == 2);
        CHECK(!m.FindAndPop(L"\\R", top)); // dropped: not remembered
        CHECK(m.GetCount() == 0 && m.GetPath()[0] == L'\0');
        // a query for another path clears the memory (a long jump)
        m.Push(L"\\R", 1);
        m.Push(L"\\R\\a", 2);
        CHECK(!m.FindAndPop(L"\\Q\\a", top));
        CHECK(m.GetCount() == 0 && m.GetPath()[0] == L'\0');
        // the root "\" pushed and found again
        m.Push(L"\\", 5);
        CHECK(m.GetCount() == 1);
        CHECK(m.FindAndPop(L"\\", top) && top == 5);
    }
}

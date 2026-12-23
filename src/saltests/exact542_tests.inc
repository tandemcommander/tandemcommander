// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 542: names ending with a dot or a space act on exactly the chosen item - the plain form of an
// exact path, a name that keeps its ending, a folder the shell gives up on because of a name inside it.

#include "../common/salexactpath.h"
#include "../common/salshdelete.h"

static BOOL PlainIs542(const WCHAR* path, const WCHAR* expected)
{
    WCHAR* p = SalExactPathPlainWAlloc(path);
    BOOL ok = p != NULL && wcscmp(p, expected) == 0;
    free(p);
    return ok;
}

static void TestExactPlain542()
{
    CHECK(SalExactPathPlainWAlloc(NULL) == NULL);
    CHECK(PlainIs542(L"", L""));
    CHECK(PlainIs542(L"C:\\T\\twin", L"C:\\T\\twin"));
    CHECK(PlainIs542(L"\\\\?\\C:\\T\\twin.", L"C:\\T\\twin."));
    CHECK(PlainIs542(L"\\\\?\\C:\\", L"C:\\"));
    CHECK(PlainIs542(L"\\\\?\\UNC\\srv\\share\\gap ", L"\\\\srv\\share\\gap "));
    CHECK(PlainIs542(L"\\\\srv\\share\\a", L"\\\\srv\\share\\a"));
    // no plain form: kept as it is
    CHECK(PlainIs542(L"\\\\?\\Volume{1}\\a.", L"\\\\?\\Volume{1}\\a."));
    CHECK(PlainIs542(L"\\\\.\\C:\\a", L"\\\\.\\C:\\a"));
    // there and back
    static const char* const both[] = {"C:\\T\\dot.", "\\\\srv\\share\\d.\\x", "C:\\T\\CON", "C:\\T\\plain"};
    for (int i = 0; i < _countof(both); i++)
    {
        char* exact = SalExactPathU8Alloc(both[i]);
        WCHAR w[100];
        WCHAR expected[100];
        CHECK(exact != NULL && MultiByteToWideChar(CP_UTF8, 0, exact, -1, w, 100) != 0);
        CHECK(MultiByteToWideChar(CP_UTF8, 0, both[i], -1, expected, 100) != 0);
        CHECK(PlainIs542(w, expected));
        free(exact);
    }
}

static void TestNameEnding542()
{
    CHECK(SalTrailingAlteredLen(NULL) == 0);
    CHECK(SalTrailingAlteredLen("") == 0);
    CHECK(SalTrailingAlteredLen("a.txt") == 0);
    CHECK(SalTrailingAlteredLen("dot.") == 1);
    CHECK(SalTrailingAlteredLen("gap . ") == 3);
    CHECK(SalTrailingAlteredLen("...") == 3);
    CHECK(SalNameEndingKept("dot.", "Copy of dot."));
    CHECK(SalNameEndingKept("gap ", "gap (2) "));
    CHECK(!SalNameEndingKept("dot", "Copy of dot.")); // a new ending
    CHECK(!SalNameEndingKept("dot.", "dot"));
    CHECK(!SalNameEndingKept("dot.", "dot.."));
    CHECK(!SalNameEndingKept("dot.", "dot "));
    CHECK(!SalNameEndingKept("dot", "dot"));
}

static void TestShellNames542()
{
    // what the shell answered for a folder holding 'dot.' (measured: 0x80070002, 0x80070057)
    CHECK(SalShDelCannotHandleNames((HRESULT)0x80070002L, TRUE));
    CHECK(SalShDelCannotHandleNames((HRESULT)0x80070003L, TRUE));
    CHECK(SalShDelCannotHandleNames((HRESULT)0x80070057L, TRUE));
    CHECK(SalShDelCannotHandleNames(HRESULT_FROM_WIN32(ERROR_INVALID_NAME), TRUE));
    CHECK(SalShDelCannotHandleNames((HRESULT)0x8027001BL, TRUE)); // COPYENGINE_E_INVALID_FILES_SRC
    CHECK(SalShDelCannotHandleNames((HRESULT)0x80270023L, TRUE)); // COPYENGINE_E_PATH_NOT_FOUND_SRC
    // gone, no error, or another cause: never offered for a permanent delete
    CHECK(!SalShDelCannotHandleNames((HRESULT)0x80070002L, FALSE));
    CHECK(!SalShDelCannotHandleNames(S_OK, TRUE));
    CHECK(!SalShDelCannotHandleNames(HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION), TRUE));
    CHECK(!SalShDelCannotHandleNames((HRESULT)0x80270027L, TRUE)); // sharing violation
    CHECK(!SalShDelCannotHandleNames(HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED), TRUE));
    CHECK(!SalShDelCannotHandleNames((HRESULT)0x80270021L, TRUE)); // access denied
    CHECK(!SalShDelCannotHandleNames(SALSHDEL_E_USER_CANCELLED, TRUE));
    CHECK(!SalShDelCannotHandleNames(E_UNEXPECTED, TRUE));
}

static void RunTests542()
{
    TestExactPlain542();
    TestNameEnding542();
    TestShellNames542();
}

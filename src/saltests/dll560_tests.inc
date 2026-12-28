// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dll560_tests.inc - feature 560 (a library is loaded only from a known folder): saltests of
// src/common/saldllpath.h and of SalLoadLibrary. Included by saltests.cpp.

// the vendored nanosvg wrote past two buffers of 32 characters (CVE-2019-1010258 and its neighbour)
static void TestNanoSvg560()
{
    std::string svg = "<svg width=\"16\" height=\"16\"><rect x=\"1" + std::string(500, 'q') + "\" y=\"1\" width=\"9\" height=\"9\" fill=\"rgb(1," +
                      std::string(500, ' ') + "2," + std::string(500, ' ') + "3)\"/><rect width=\"5\" height=\"5\" fill=\"rgb(1, 2, 3)\"/></svg>";
    NSVGimage* image = nsvgParse(&svg[0], "px", 96.0f);
    CHECK(image != NULL && image->shapes != NULL && image->shapes->next != NULL);
    if (image != NULL && image->shapes != NULL && image->shapes->next != NULL)
        CHECK((image->shapes->next->fill.color & 0xffffff) == 0x030201);
    nsvgDelete(image);
}

static void TestDll560()
{
    TestNanoSvg560();
    CHECK(SalDllPathIsFull(L"C:\\x\\a.dll"));
    CHECK(SalDllPathIsFull(L"z:\\a.dll"));
    CHECK(SalDllPathIsFull(L"\\\\server\\share\\a.dll"));
    CHECK(SalDllPathIsFull(L"\\\\?\\C:\\a.dll"));
    CHECK(!SalDllPathIsFull(NULL));
    CHECK(!SalDllPathIsFull(L""));
    CHECK(!SalDllPathIsFull(L"a.dll"));
    CHECK(!SalDllPathIsFull(L"lang\\english.slg"));
    CHECK(!SalDllPathIsFull(L"\\a.dll"));
    CHECK(!SalDllPathIsFull(L"\\\\"));
    CHECK(!SalDllPathIsFull(L"\\\\\\a.dll"));
    CHECK(!SalDllPathIsFull(L"C:a.dll"));
    CHECK(!SalDllPathIsFull(L"C:\\"));
    CHECK(!SalDllPathIsFull(L"C:"));
    CHECK(!SalDllPathIsFull(L"[:\\a.dll")); // '[' | 0x20 = '{'
    CHECK(!SalDllPathIsFull(L"1:\\a.dll"));
    WCHAR path[] = L"C:/x\\y/a.dll";
    SalDllPathNormalize(path);
    CHECK(wcscmp(path, L"C:\\x\\y\\a.dll") == 0 && SalDllPathIsFull(path));
    SalDllPathNormalize(NULL);

    // the wrapper: a name is refused although System32 has the library, a full path is loaded
    char system[MAX_PATH * 3];
    WCHAR systemW[MAX_PATH];
    CHECK(GetSystemDirectoryW(systemW, MAX_PATH) != 0 && SalWToU8(systemW, -1, system, sizeof(system)) != 0);
    SetLastError(0);
    CHECK(SalLoadLibraryQ("msimg32.dll") == NULL && GetLastError() == ERROR_BAD_PATHNAME);
    SetLastError(0);
    CHECK(SalLoadLibraryQ(NULL) == NULL && GetLastError() == ERROR_INVALID_NAME);
    std::string full = std::string(system) + "/msimg32.dll";
    HINSTANCE h = SalLoadLibraryQ(full.c_str());
    CHECK(h != NULL);
    if (h != NULL)
        FreeLibrary(h);
    CHECK(SalLoadLibraryQ((std::string(system) + "\\no560.dll").c_str()) == NULL && GetLastError() == ERROR_MOD_NOT_FOUND);
}

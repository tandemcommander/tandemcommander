// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// reopen559_tests.inc - feature 559 (Retry after a read or write failed goes on in the same file): saltests of
// src/common/salreopen.h. Included by saltests.cpp.

static void TestReopen559()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring name = std::wstring(temp) + L"saltests559o_" + std::to_wstring(GetCurrentProcessId()), other = name + L"b";
    const DWORD access = GENERIC_READ | GENERIC_WRITE;
    DWORD w;
    auto content = [&](const std::wstring& path)
    {
        char buffer[100];
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
        DWORD read = 0;
        CHECK(h != INVALID_HANDLE_VALUE && ReadFile(h, buffer, sizeof(buffer), &read, NULL));
        CloseHandle(h);
        return std::string(buffer, read);
    };
    for (int old = 1; old >= 0; old--) // the first round is how it was: the file was created again
    {
        HANDLE h = CreateFileW(name.c_str(), access, 0, NULL, CREATE_ALWAYS, 0, NULL);
        CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, "beginning ", 10, &w, NULL));
        CSalReopen reopen;
        reopen.Remember(h, 10); // the next write fails and the user presses Retry
        CloseHandle(h);
        LARGE_INTEGER to = {10};
        h = old ? CreateFileW(name.c_str(), access, 0, NULL, CREATE_ALWAYS, 0, NULL) : reopen.Open(name.c_str(), access, 0, 0, 10);
        CHECK(h != INVALID_HANDLE_VALUE && (!old || SetFilePointerEx(h, to, NULL, FILE_BEGIN)) && WriteFile(h, "end", 3, &w, NULL));
        CloseHandle(h);
        CHECK((content(name) == "beginning end") == !old);
    }
    CSalReopen reopen;
    HANDLE h = CreateFileW(name.c_str(), access, 0, NULL, OPEN_EXISTING, 0, NULL);
    reopen.Remember(h, 13);
    CloseHandle(h);
    auto refused = [&](const std::wstring& path, DWORD err)
    {
        HANDLE again = reopen.Open(path.c_str(), access, 0, 0, 13);
        const DWORD said = GetLastError();
        CHECK(again == INVALID_HANDLE_VALUE && said == err);
        if (again != INVALID_HANDLE_VALUE)
            CloseHandle(again);
    };
    // a dead handle tells nothing: what was known before is still right
    reopen.Remember(INVALID_HANDLE_VALUE, 13);
    CHECK(CopyFileW(name.c_str(), other.c_str(), FALSE));
    refused(other, ERROR_FILE_INVALID); // another file with the same content
    CHECK(content(other) == "beginning end");
    h = CreateFileW(name.c_str(), access, 0, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER five = {5};
    CHECK(SetFilePointerEx(h, five, NULL, FILE_BEGIN) && SetEndOfFile(h));
    CloseHandle(h);
    refused(name, ERROR_FILE_INVALID); // it has lost its end
    CHECK(DeleteFileW(name.c_str()));
    refused(name, ERROR_FILE_NOT_FOUND); // it is not made again
    CHECK(GetFileAttributesW(name.c_str()) == INVALID_FILE_ATTRIBUTES && DeleteFileW(other.c_str()));
    // a file that was not finished goes, unless its path leads to another one by now
    auto make = [&](const std::wstring& path, const char* text, DWORD attrs, CSalMadeFile* made)
    {
        HANDLE f = CreateFileW(path.c_str(), access, 0, NULL, CREATE_ALWAYS, attrs, NULL);
        CHECK(f != INVALID_HANDLE_VALUE && WriteFile(f, text, (DWORD)strlen(text), &w, NULL));
        if (made != NULL)
            made->Made(f);
        CloseHandle(f);
    };
    for (DWORD attrs : {FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_READONLY})
    {
        CSalMadeFile made;
        make(name, "part", attrs, &made);
        CHECK(made.Remove(name.c_str()) && GetFileAttributesW(name.c_str()) == INVALID_FILE_ATTRIBUTES);
        CHECK(!made.Remove(name.c_str())); // it is not there
    }
    CSalMadeFile made;
    make(name, "part", FILE_ATTRIBUTE_NORMAL, &made);
    CHECK(MoveFileW(name.c_str(), other.c_str())); // it still exists, so its number is not given to the next file
    make(name, "the user's", FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(!made.Remove(name.c_str()) && content(name) == "the user's");
    CHECK(made.Remove(other.c_str()));
    CSalMadeFile unknown;
    CHECK(!unknown.Remove(name.c_str()) && content(name) == "the user's"); // in doubt it stays
    CHECK(DeleteFileW(name.c_str()));
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 559: src/common/salanswer.h - calls that can be given up. Included by saltests.cpp.

#define CHECK559(text, ...) CHECK((__VA_ARGS__)) // 'text' says what is checked

struct CWait559
{
    DWORD GiveUpAfter = INFINITE; // milliseconds
    int Calls = 0;

    static bool Wait(CSalAnswering& scope, HANDLE done, void* param)
    {
        CWait559* me = (CWait559*)param;
        me->Calls++;
        CHECK559("nested calls of the waiting go directly", CSalAnswering::Get() == NULL);
        if (WaitForSingleObject(done, me->GiveUpAfter) == WAIT_OBJECT_0)
            return true;
        scope.CancelCalls();
        return false;
    }
};

static void TestAnswer559()
{
    WCHAR temp[MAX_PATH];
    CHECK559("the temporary folder", GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring root = std::wstring(temp) + L"saltests559a_" + std::to_wstring(GetCurrentProcessId());
    CHECK559("our folder", CreateDirectoryW(root.c_str(), NULL));
    const DWORD me = GetCurrentThreadId();
    CHECK559("no scope: called here", CSalAnswering::Call<DWORD>(0, []
                                                                 { return GetCurrentThreadId(); }) == me);
    CHECK559("no scope: nothing is put off", !CSalAnswering::Later([] {}) && !CSalAnswering::IsGivenUp());

    // quick and slow calls, their results and errors
    {
        CWait559 wait;
        CSalAnswering scope(CWait559::Wait, &wait);
        CHECK559("another thread", CSalAnswering::Call<DWORD>(0, []
                                                              { return GetCurrentThreadId(); }) != me);
        SetLastError(ERROR_SUCCESS);
        const int r = CSalAnswering::Call<int>(-1, []
                                               { SetLastError(ERROR_SHARING_VIOLATION); return 7; });
        CHECK559("result and error", GetLastError() == ERROR_SHARING_VIOLATION && r == 7);
        CHECK559("quick calls do not show the wait", wait.Calls == 0);
        CHECK559("a slow call ends normally", CSalAnswering::Call<int>(-1, []
                                                                       { Sleep(400); return 8; }) == 8 &&
                                                  wait.Calls == 1 && !CSalAnswering::IsGivenUp());
        {
            CSalAnswering::CDirect direct;
            CHECK559("direct", CSalAnswering::Call<DWORD>(0, []
                                                          { return GetCurrentThreadId(); }) == me);
        }
        bool other = false;
        std::thread([&other]
                    { other = CSalAnswering::Get() == NULL; })
            .join();
        CHECK559("other threads are not touched", other);
        CHECK559("nothing is put off before giving up", !CSalAnswering::Later([] {}));
    }
    CHECK559("the scope has ended", CSalAnswering::Get() == NULL);

    // giving up: the result is undone, nothing more is called, the clean-up comes later and in order
    {
        std::atomic<int> undone(0), called(0);
        std::vector<int> order;
        const HANDLE last = CreateEventW(NULL, TRUE, FALSE, NULL);
        CWait559 wait;
        wait.GiveUpAfter = 50;
        const ULONGLONG start = GetTickCount64();
        {
            CSalAnswering scope(CWait559::Wait, &wait);
            const int r = CSalAnswering::Call<int>(
                -1, []
                { Sleep(900); return 9; },
                [&undone](int& r)
                { undone = r; });
            const DWORD err = GetLastError();
            CHECK559("given up", r == -1 && err == ERROR_CANCELLED && CSalAnswering::IsGivenUp());
            CHECK559("the next call fails", CSalAnswering::Call<int>(-1, [&called]
                                                                     { called++; return 1; }) == -1 &&
                                                GetLastError() == ERROR_CANCELLED);
            CHECK559("put off", CSalAnswering::Later([&order]
                                                     { order.push_back(1); }) &&
                                    CSalAnswering::Later([&order, &undone, last]
                                                         { order.push_back(2); SetEvent(last); }));
        }
        CHECK559("nobody waits for the call", GetTickCount64() - start < 700);
        CHECK559("the clean-up is done", WaitForSingleObject(last, 5000) == WAIT_OBJECT_0);
        Sleep(50);
        CHECK559("in order, undone once, nothing else called", order.size() == 2 && order[0] == 1 && undone == 9 && called == 0);
        CloseHandle(last);
    }

    // Cancel, but the call succeeds in the time it still has: its result is given, and the caller is told
    {
        struct CLate
        {
            static bool Wait(CSalAnswering& scope, HANDLE done, void*)
            {
                scope.CancelCalls();
                return WaitForSingleObject(done, 5000) == WAIT_OBJECT_0;
            }
        };
        CSalAnswering scope(CLate::Wait, NULL);
        const int r = CSalAnswering::Call<int>(-1, []
                                               { Sleep(400); return 5; });
        CHECK559("the result and the giving up", r == 5 && CSalAnswering::IsGivenUp());
        CHECK559("nothing more", CSalAnswering::Call<int>(-1, []
                                                          { return 5; }) == -1);
    }
    // Cancel ends the call with an error of its own
    {
        struct CEnd
        {
            static bool Wait(CSalAnswering& scope, HANDLE done, void*)
            {
                for (int i = 0; i < 100; i++)
                {
                    scope.CancelCalls();
                    if (WaitForSingleObject(done, 50) == WAIT_OBJECT_0)
                        return true;
                }
                return false;
            }
        };
        HANDLE rd = NULL, wr = NULL;
        CHECK559("a pipe", CreatePipe(&rd, &wr, NULL, 0));
        {
            CSalAnswering scope(CEnd::Wait, NULL);
            const DWORD r = CSalAnswering::Call<DWORD>(0, [rd]() -> DWORD
                                                       { char c; DWORD n; return ReadFile(rd, &c, 1, &n, NULL) ? 1 : GetLastError(); });
            CHECK559("the call was ended", r == ERROR_OPERATION_ABORTED && CSalAnswering::IsGivenUp());
        }
        CloseHandle(rd);
        CloseHandle(wr);
    }

    // the user has given up in another wait of the operation
    {
        CWait559 wait;
        CSalAnswering scope(CWait559::Wait, &wait);
        CHECK559("before", CSalAnswering::Call<int>(-1, []
                                                    { return 3; }) == 3);
        scope.GiveUp();
        CHECK559("given up from outside, nobody is asked again", CSalAnswering::IsGivenUp() && CSalAnswering::Call<int>(-1, []
                                                                                                                        { return 3; }) == -1 &&
                                                                     GetLastError() == ERROR_CANCELLED && wait.Calls == 0 && CSalAnswering::Later([] {}));
    }

    // the wrappers of salfileio.h
    {
        char dir[1000];
        CHECK559("path", SalWToU8((root + L"\\answer").c_str(), -1, dir, sizeof(dir)) > 0);
        CreateDirectoryW((root + L"\\answer").c_str(), NULL);
        const std::string base(dir);
        std::vector<std::wstring> made;
        CWait559 wait;
        CSalAnswering scope(CWait559::Wait, &wait);
        CSalAnswering::SetFolderMade([&made](const WCHAR* path)
                                     { made.push_back(path); });
        CHECK559("a folder is made and told", SalCreateDirectory((base + "\\n").c_str(), NULL) && made.size() == 1 && made[0].find(L"\\answer\\n") != std::wstring::npos);
        CHECK559("one that is there is not told", !SalCreateDirectory((base + "\\n").c_str(), NULL) && GetLastError() == ERROR_ALREADY_EXISTS && made.size() == 1);
        CHECK559("attributes", (SalGetFileAttributes((base + "\\n").c_str()) & FILE_ATTRIBUTE_DIRECTORY) != 0);
        CHECK559("no such file", SalGetFileAttributes((base + "\\x").c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND);
        HANDLE f = SalCreateFile((base + "\\n\\f.txt").c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        CHECK559("a file", f != INVALID_HANDLE_VALUE);
        if (f != INVALID_HANDLE_VALUE)
            CloseHandle(f);
        WIN32_FIND_DATAW data;
        int files = 0;
        HANDLE find = SalFindFirstFile((base + "\\n\\*").c_str(), &data);
        CHECK559("find", find != INVALID_HANDLE_VALUE);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
                files += wcscmp(data.cFileName, L"f.txt") == 0;
            while (SalFindNextFile(find, &data));
            CHECK559("the end of the list", GetLastError() == ERROR_NO_MORE_FILES && files == 1);
            CHECK559("closed", SalFindClose(find));
        }
        // a listing is read by parts of 500 (review 2): two at once, all names once, one that is not read to its end
        const int many = 1203;
        CHECK559("a folder", SalCreateDirectory((base + "\\m").c_str(), NULL));
        for (int i = 0; i < many; i++)
        {
            const HANDLE h = CreateFileW((root + L"\\answer\\m\\" + std::to_wstring(i)).c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
            if (h != INVALID_HANDLE_VALUE)
                CloseHandle(h);
        }
        std::set<std::wstring> names[2];
        HANDLE finds[2];
        int seen[2] = {1, 1};
        for (int i = 0; i < 2; i++)
        {
            finds[i] = SalFindFirstFile((base + "\\m\\*").c_str(), &data);
            CHECK559("find many", finds[i] != INVALID_HANDLE_VALUE);
            names[i].insert(data.cFileName);
        }
        for (bool more[2] = {true, true}; more[0] || more[1];)
        {
            for (int i = 0; i < 2; i++)
            {
                if (more[i] && SalFindNextFile(finds[i], &data))
                {
                    names[i].insert(data.cFileName);
                    seen[i]++;
                }
                else if (more[i])
                {
                    more[i] = false;
                    CHECK559("the end of many", GetLastError() == ERROR_NO_MORE_FILES);
                }
            }
        }
        for (int i = 0; i < 2; i++)
            CHECK559("every name once, . and .. too", names[i].size() == many + 2 && seen[i] == many + 2 && names[i].count(L"1202") == 1 && SalFindClose(finds[i]));
        for (int i = 0; i < 20; i++) // closed early; the number of the handle is used again
        {
            const HANDLE h = SalFindFirstFile((base + "\\m\\*").c_str(), &data);
            int n = 1;
            while (n < 10 + i * 40 && SalFindNextFile(h, &data))
                n++;
            CHECK559("closed early", h != INVALID_HANDLE_VALUE && n == 10 + i * 40 && SalFindClose(h));
        }
        for (int i = 0; i < many; i++)
            DeleteFileW((root + L"\\answer\\m\\" + std::to_wstring(i)).c_str());
        CHECK559("empty again", RemoveDirectoryW((root + L"\\answer\\m").c_str()));
        ULARGE_INTEGER free1 = {}, total1 = {};
        CHECK559("free space", SalGetDiskFreeSpaceExU8(base.c_str(), &free1, &total1, NULL) && total1.QuadPart > 0);
        STARTUPINFOA si = {sizeof(si)};
        PROCESS_INFORMATION pi = {};
        std::string cmd = "cmd.exe /c exit 5";
        DWORD code = 0;
        CHECK559("a program runs", SalCreateProcess(NULL, cmd.c_str(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, base.c_str(), &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0 &&
                                       GetExitCodeProcess(pi.hProcess, &code) && code == 5);
        if (pi.hProcess != NULL)
        {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }

        // given up: nothing is made, a folder is removed later
        wait.GiveUpAfter = 0;
        CSalAnswering::Call<int>(0, []
                                 { Sleep(600); return 1; });
        CHECK559("given up, no folder is made", CSalAnswering::IsGivenUp() && !SalCreateDirectory((base + "\\late").c_str(), NULL) && GetLastError() == ERROR_CANCELLED);
        CHECK559("given up, the attributes are not read", SalGetFileAttributes(base.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_CANCELLED);
        CSalAnswering::CDirect direct;
        CHECK559("it was not made", SalGetFileAttributes((base + "\\late").c_str()) == INVALID_FILE_ATTRIBUTES);
        SalDeleteFile((base + "\\n\\f.txt").c_str());
    }
    {
        CWait559 wait;
        wait.GiveUpAfter = 0;
        const std::wstring n = root + L"\\answer\\n";
        char dir[1000];
        SalWToU8(n.c_str(), -1, dir, sizeof(dir));
        {
            CSalAnswering scope(CWait559::Wait, &wait);
            CSalAnswering::Call<int>(0, []
                                     { Sleep(500); return 1; });
            CHECK559("a removal is put off", SalRemoveDirectory(dir) && GetFileAttributesW(n.c_str()) != INVALID_FILE_ATTRIBUTES);
        }
        for (int i = 0; i < 100 && GetFileAttributesW(n.c_str()) != INVALID_FILE_ATTRIBUTES; i++)
            Sleep(50);
        CHECK559("and done", GetFileAttributesW(n.c_str()) == INVALID_FILE_ATTRIBUTES);
        RemoveDirectoryW((root + L"\\answer").c_str());
    }
    CHECK559("nothing is left", RemoveDirectoryW(root.c_str()));
}

#undef CHECK559

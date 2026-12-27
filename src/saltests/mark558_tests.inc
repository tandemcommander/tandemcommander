// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// mark558_tests.inc - features 557 and 558 (files an external unpacker leaves in the target folder get the Mark of the Web, away from
// the main thread): saltests of src/common/salzonework.h, salzonewatch.h and salzonerun.h. Included by saltests.cpp.

// runs the command by cmd.exe; 'plain' = a path of its own in it, so no output code page matters
static void Cmd558(const std::wstring& what)
{
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    std::wstring cmd = L"cmd.exe /c " + what + L" >nul 2>nul";
    CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

// the removal of the temporary folder: what links in it lead to keeps its contents, attributes and times
static void TestZoneRemove558()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests558r_" + std::to_wstring(GetCurrentProcessId());
    const std::wstring net = plain[1] == L':' ? std::wstring(L"\\\\?\\UNC\\localhost\\") + plain[0] + L"$" + plain.substr(2) : std::wstring();
    auto put = [](const std::wstring& p, DWORD attributes)
    {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD w;
        FILETIME old = {0, 0x01C00000};
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, "mine", 4, &w, NULL) && SetFileTime(h, NULL, NULL, &old);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok && SetFileAttributesW(p.c_str(), attributes);
    };
    auto whole = [](const std::wstring& p, DWORD attributes)
    {
        WIN32_FILE_ATTRIBUTE_DATA d;
        return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d) && d.nFileSizeLow == 4 && d.dwFileAttributes == attributes && d.ftLastWriteTime.dwHighDateTime == 0x01C00000;
    };
    auto exists = [](const std::wstring& p)
    { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    for (int where = 0; where < 2; where++)
    {
        const std::wstring dir = L"\\\\?\\" + plain;
        const DWORD hidden = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE;
        CHECK(CreateDirectoryW(dir.c_str(), NULL) && CreateDirectoryW((dir + L"\\mine").c_str(), NULL) && CreateDirectoryW((dir + L"\\mine\\deep").c_str(), NULL));
        CHECK(CreateDirectoryW((dir + L"\\tmp").c_str(), NULL) && CreateDirectoryW((dir + L"\\tmp\\d").c_str(), NULL));
        CHECK(put(dir + L"\\mine\\a.txt", hidden) && put(dir + L"\\mine\\b.txt", hidden) && put(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        CHECK(put(dir + L"\\tmp\\d\\ro.txt", FILE_ATTRIBUTE_READONLY) && put(dir + L"\\tmp\\x.txt", FILE_ATTRIBUTE_NORMAL));
        // another name of the user's file, read-only with it; a link to a file, read-only itself; a link to a folder; a junction
        CHECK(CreateHardLinkW((dir + L"\\tmp\\d\\hard.txt").c_str(), (dir + L"\\mine\\a.txt").c_str(), NULL) || GetLastError() == ERROR_INVALID_FUNCTION);
        BOOL links = CreateSymbolicLinkW((dir + L"\\tmp\\d\\file.lnk").c_str(), (plain + L"\\mine\\b.txt").c_str(), 2) && // unprivileged: in the developer mode
                     CreateSymbolicLinkW((dir + L"\\tmp\\d\\dir.lnk").c_str(), (plain + L"\\mine").c_str(), 2 | SYMBOLIC_LINK_FLAG_DIRECTORY);
        if (links)
        {
            HANDLE h = CreateFileW((dir + L"\\tmp\\d\\file.lnk").c_str(), FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            FILE_BASIC_INFO info = {0};
            info.FileAttributes = FILE_ATTRIBUTE_READONLY;
            CHECK(SetFileInformationByHandle(h, FileBasicInfo, &info, sizeof(info)));
            CloseHandle(h);
        }
        else if (where == 0)
            printf("TestZoneRemove558: symbolic links cannot be made here, only a junction and a second name are tried\n");
        STARTUPINFOW si = {sizeof(si)};
        PROCESS_INFORMATION pi;
        std::wstring cmd = L"cmd.exe /c mklink /J \"" + plain + L"\\tmp\\junc\" \"" + plain + L"\\mine\" >nul";
        CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CHECK(exists(dir + L"\\tmp\\junc\\deep\\c.txt"));

        bool useNet = where == 1 && !net.empty() && exists(net + L"\\tmp");
        if (where == 1 && !useNet)
            printf("TestZoneRemove558: no network path to %%TEMP%%, that part says nothing\n");
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, (useNet ? net : dir) + L"\\tmp\\");
        CHECK(whole(dir + L"\\mine\\a.txt", hidden) && whole(dir + L"\\mine\\b.txt", hidden) && whole(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        CHECK(!exists(dir + L"\\tmp"));

        // a folder that is a link is not the program's
        CHECK(exists(dir + L"\\tmp") || CreateDirectoryW((dir + L"\\tmp").c_str(), NULL));
        cmd = L"cmd.exe /c rd \"" + plain + L"\\tmp\" & mklink /J \"" + plain + L"\\tmp\" \"" + plain + L"\\mine\" >nul";
        CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        SalZoneRemoveFolder(p, (useNet ? net : dir) + L"\\tmp\\");
        CHECK(whole(dir + L"\\mine\\a.txt", hidden) && whole(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        RemoveDirectoryW((dir + L"\\tmp").c_str());
        SalZoneRemoveFolder(p, dir + L"\\");
        CHECK(!exists(dir));
    }
}

// a folder in the temporary one is exchanged for a junction to the user's files while it is being removed: none of them goes
static void TestZoneRemoveRace558()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests558x_" + std::to_wstring(GetCurrentProcessId()), dir = L"\\\\?\\" + plain;
    const int files = 200, folders = 400;
    auto fill = [&](const std::wstring& folder)
    {
        BOOL ok = CreateDirectoryW(folder.c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
        for (int i = 0; i < files; i++)
        {
            HANDLE h = CreateFileW((folder + L"\\f" + std::to_wstring(i)).c_str(), GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
            ok &= h != INVALID_HANDLE_VALUE;
            CloseHandle(h);
        }
        return ok;
    };
    CHECK(CreateDirectoryW(dir.c_str(), NULL) && fill(dir + L"\\mine"));
    int swaps = 0;
    for (int round = 0; round < 6; round++)
    {
        Cmd558(L"mklink /J \"" + plain + L"\\junc\" \"" + plain + L"\\mine\"");
        CHECK(CreateDirectoryW((dir + L"\\tmp").c_str(), NULL) && fill(dir + L"\\tmp\\d"));
        for (int i = 0; i < folders; i++) // listed after 'd', before the first file is deleted
            CreateDirectoryW((dir + L"\\tmp\\e" + std::to_wstring(i)).c_str(), NULL);
        CSalZoneProgress p;
        volatile LONG end = 0;
        std::thread swapper([&]
                            {
            while (p.GetSteps() < 2 && !ReadAcquire(&end)) // the folder is listed, its files are not deleted yet
                YieldProcessor();
            while (!ReadAcquire(&end))
            {
                if (MoveFileW((dir + L"\\tmp\\d").c_str(), (dir + L"\\kept").c_str())) // not while a file in it is open
                {
                    swaps += MoveFileW((dir + L"\\junc").c_str(), (dir + L"\\tmp\\d").c_str()) && p.GetSteps() < folders;
                    break;
                }
            } });
        SalZoneRemoveFolder(p, dir + L"\\tmp\\");
        InterlockedExchange(&end, 1);
        swapper.join();
        for (const WCHAR* rest : {L"\\junc", L"\\tmp\\d", L"\\tmp"}) // a junction, or an empty folder that came too late
            RemoveDirectoryW((dir + rest).c_str());
        CSalZoneProgress rest;
        SalZoneRemoveFolder(rest, dir + L"\\kept\\");
        SalZoneRemoveFolder(rest, dir + L"\\tmp\\");
    }
    int left = 0;
    for (int i = 0; i < files; i++)
        left += GetFileAttributesW((dir + L"\\mine\\f" + std::to_wstring(i)).c_str()) != INVALID_FILE_ATTRIBUTES;
    printf("TestZoneRemoveRace558: %d of %d files of the user are there after %d of 6 exchanges in time\n", left, files, swaps);
    CHECK(left == files && swaps > 0);
    CSalZoneProgress p;
    SalZoneRemoveFolder(p, dir + L"\\");
    CHECK(GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES);
}

// a folder of its own for one test, over the disk or over the network ("\\localhost\D$")
struct CZoneTest558
{
    std::wstring Plain, Local, Dir; // without "\\?\"; with it; the way the test goes
    bool Net = false;

    // FALSE = there is no such way, or the disk has no marks
    bool Make(const WCHAR* name, bool net)
    {
        WCHAR temp[MAX_PATH];
        CHECK(GetTempPathW(MAX_PATH, temp) != 0);
        Plain = std::wstring(temp) + name + std::to_wstring(GetCurrentProcessId());
        Dir = Local = L"\\\\?\\" + Plain;
        CHECK(CreateDirectoryW(Local.c_str(), NULL));
        Net = net;
        if (net)
            Dir = Plain[1] == L':' ? std::wstring(L"\\\\?\\UNC\\localhost\\") + Plain[0] + L"$" + Plain.substr(2) : std::wstring(L"?");
        CreateDirectoryW((Dir + L"\\arc").c_str(), NULL);
        if (!Is(L"\\arc") || !Put(L"\\arc\\a.zip") || !Put(L"\\arc\\a.zip:Zone.Identifier", "[ZoneTransfer]\r\nZoneId=3\r\n"))
        {
            printf("CZoneTest558: %%TEMP%% %s, a part says nothing\n", net ? "cannot be reached over the network" : "has no named streams");
            return false;
        }
        return true;
    }

    ~CZoneTest558()
    {
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, Local + L"\\");
        CHECK(GetFileAttributesW(Local.c_str()) == INVALID_FILE_ATTRIBUTES);
    }

    bool Is(const std::wstring& name) const { return GetFileAttributesW((Dir + name).c_str()) != INVALID_FILE_ATTRIBUTES; }
    bool IsMarked(const std::wstring& name) const { return Is(name + L":Zone.Identifier"); }

    bool Put(const std::wstring& name, const std::string& text = "x", DWORD how = CREATE_ALWAYS) const
    {
        HANDLE h = CreateFileW((Dir + name).c_str(), GENERIC_WRITE, 7, NULL, how, 0, NULL);
        DWORD w;
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &w, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok;
    }

    void Folder(const WCHAR* name) const { CHECK(CreateDirectoryW((Dir + name).c_str(), NULL)); }

    bool Move(const std::wstring& from, const std::wstring& to) const
    {
        // the client of a server can keep a folder open for a moment after the program has closed it
        for (int i = 0; i < 100; i++)
        {
            if (MoveFileW((Dir + from).c_str(), (Dir + to).c_str()))
                return i == 0 || Net;
            if (GetLastError() != ERROR_ACCESS_DENIED && GetLastError() != ERROR_SHARING_VIOLATION)
                break;
            Sleep(20);
        }
        return false;
    }

    // a run for the target 'out' with the temporary folder in it
    void Set(CSalZoneRun& run, const WCHAR* out, bool target = true) const
    {
        run.Archive = Dir + L"\\arc\\a.zip";
        run.Mark.Read(run.Archive.c_str());
        CHECK(!run.Mark.IsEmpty());
        if (target)
            run.Target = Dir + out;
        static int number = 0;
        run.TempFolder = Dir + out + L"\\PACK" + std::to_wstring(number++) + L".tmp";
        CHECK(CreateDirectoryW(run.TempFolder.c_str(), NULL));
    }

    // the names are marked, those that begin with '!' are there and are not
    void Check(int line, std::initializer_list<const WCHAR*> names) const
    {
        for (const WCHAR* name : names)
        {
            const bool no = *name == L'!';
            const bool ok = Is(name + no) && IsMarked(name + no) != no;
            CHECK(ok);
            if (!ok)
                printf("CZoneTest558: line %d, %ls%s: %s\n", line, name + no, Net ? " (network)" : "", !Is(name + no) ? "is not there" : no ? "is marked" : "has no mark");
        }
    }
};

// FALSE where the root of the volume cannot be listed: the target is searched by the time there
static bool CanWatch558()
{
    WCHAR temp[MAX_PATH];
    HANDLE h = GetTempPathW(MAX_PATH, temp) != 0 ? CreateFileW(temp, 0, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL) : INVALID_HANDLE_VALUE;
    const std::wstring root = h != INVALID_HANDLE_VALUE ? SalZoneVolumeRoot(SalZoneWithSlash(SalZoneRealPath(h))) : std::wstring();
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    h = CreateFileW(root.c_str(), FILE_LIST_DIRECTORY, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(h);
    return true;
}

static bool SureZone558() { return !CSalZoneRun::NoWatch && CanWatch558(); } // what was only renamed can be told

static void TestZoneTarget558(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests558_", net))
        return;
    for (const WCHAR* name : {L"\\out", L"\\out\\sub", L"\\out\\old", L"\\real", L"\\named"})
        t.Folder(name);
    CHECK(t.Put(L"\\out\\same.txt") && t.Put(L"\\out\\ren.txt") && t.Put(L"\\out\\old\\same.txt") && t.Put(L"\\real\\over.txt") && t.Put(L"\\real\\same.txt") && t.Put(L"\\out\\over.txt"));
    Cmd558(L"mklink /J \"" + t.Plain + L"\\out\\sub\\junc\" \"" + t.Plain + L"\\real\"");
    Sleep(50); // the files above are older than the start
    // the command writes to the target, beside the archive, to a folder it names, through a link in the target
    {
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.Prepare();
        CHECK(run.Unfinished != 0);
        CHECK(t.Put(L"\\out\\new.txt") && t.Put(L"\\out\\sub\\new.txt") && t.Put(L"\\out\\over.txt", "2", OPEN_EXISTING) && t.Move(L"\\out\\ren.txt", L"\\out\\ren2.txt"));
        CHECK(t.Put(L"\\arc\\beside.txt") && t.Put(L"\\named\\n.txt") && t.Put(L"\\out\\sub\\junc\\j.txt") && t.Put(L"\\real\\over.txt", "2", OPEN_EXISTING));
        CHECK(t.Put(L"\\out\\moved.txt") && t.Move(L"\\out\\moved.txt", L"\\named\\moved.txt")); // written in the target and taken out of it
        run.Finish(false);
        run.RemoveTemp();
        CHECK(run.Progress.GetFailed() == 0 && run.Unfinished == 0 && !t.Is(run.TempFolder.substr(t.Dir.size())));
        CHECK(run.HasLost() != SureZone558());
        t.Check(__LINE__, {L"\\out\\new.txt", L"\\out\\sub\\new.txt", L"\\out\\over.txt", L"!\\arc\\beside.txt", L"!\\named\\n.txt", L"!\\real\\j.txt", L"!\\real\\over.txt", L"!\\real\\same.txt",
                           L"!\\named\\moved.txt", L"!\\out\\same.txt", L"!\\out\\old\\same.txt"});
        if (SureZone558())
            t.Check(__LINE__, {L"!\\out\\ren2.txt"});
        CHECK(run.Progress.GetMarked() == (SureZone558() ? 3 : 4));
        CHECK(run.GetShown(t.Dir + L"\\out\\new.txt") == t.Dir + L"\\out\\new.txt" && run.GetShown(L"\\\\?\\X:\\a") == L"\\\\?\\X:\\a");
    }
    Sleep(50); // a disk can tell the time in larger steps
    // the command unpacks into the temporary folder and writes its log to the target
    {
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.UsesTemp = true;
        const std::wstring temp = run.TempFolder.substr(t.Dir.size());
        run.Prepare();
        t.Folder((temp + L"\\d").c_str());
        CHECK(t.Put(temp + L"\\d\\1.txt") && t.Put(temp + L"\\2.txt") && t.Put(L"\\out\\log.txt"));
        run.Finish(true);
        CHECK(run.Progress.GetFailed() == 0 && run.Progress.GetMarked() == 3 && run.Unfinished == 0 && t.IsMarked(temp + L"\\d\\1.txt") && t.IsMarked(temp + L"\\2.txt") && t.IsMarked(L"\\out\\log.txt"));
        run.RemoveTemp();
        CHECK(!t.Is(temp));
    }
    // only the temporary folder; an unpack that failed; Cancel; no mark
    for (int how = 0; how < 4; how++)
    {
        CSalZoneRun run;
        t.Set(run, L"\\out", false);
        run.UsesTemp = true;
        if (how == 3)
            run.Mark.Clear();
        const std::wstring temp = run.TempFolder.substr(t.Dir.size());
        run.Prepare();
        CHECK(t.Put(temp + L"\\1.txt") && t.Put(L"\\out\\others.txt"));
        if (how == 2)
            run.Progress.Cancel();
        run.Finish(how != 1);
        CHECK(run.Progress.GetFailed() == 0 && run.Unfinished == 0 && t.IsMarked(temp + L"\\1.txt") == (how == 0) && !t.IsMarked(L"\\out\\others.txt"));
        run.RemoveTemp();
        CHECK(!t.Is(temp));
    }
    // Cancel before the target was looked at: that has to be said
    {
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.Prepare();
        CHECK(t.Put(L"\\out\\cancelled.txt"));
        run.Progress.Cancel();
        run.Finish(false);
        CHECK(run.Unfinished != 0 && run.Progress.GetFailed() == 0);
        run.RemoveTemp();
    }
    // a folder something was written in becomes a link; then with the temporary folder deleted by the command, which ends the watch
    for (int gone = 0; gone < 2; gone++)
    {
        const std::wstring turn = L"\\turn" + std::to_wstring(gone), file = L"\\t" + std::to_wstring(gone), stays = L"\\out\\stays" + std::to_wstring(gone);
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.Prepare();
        t.Folder((L"\\out" + turn).c_str());
        CHECK(t.Put(L"\\real" + file) && t.Put(L"\\out" + turn + file) && t.Put(stays) && t.Move(L"\\out" + turn, L"\\named" + turn));
        Cmd558(L"mklink /J \"" + t.Plain + L"\\out" + turn + L"\" \"" + t.Plain + L"\\real\"");
        CHECK(t.Is(L"\\out" + turn + file));
        if (gone)
            RemoveDirectoryW(run.TempFolder.c_str());
        run.Finish(false);
        CHECK(run.Progress.GetFailed() == 0);
        CHECK(gone || run.HasLost() != SureZone558());
        t.Check(__LINE__, {stays.c_str(), (L"!\\real" + file).c_str(), L"!\\out\\same.txt"});
        run.RemoveTemp();
    }
    // several unpacks at once
    {
        CSalZoneRun runs[3];
        for (CSalZoneRun& run : runs)
        {
            t.Set(run, L"\\out");
            run.Prepare();
        }
        std::vector<std::thread> threads;
        for (int i = 0; i < 3; i++)
        {
            threads.emplace_back([&, i]
                                 {
                for (int j = 0; j < 100; j++)
                    CHECK(t.Put(L"\\out\\sub\\s" + std::to_wstring(i) + L"_" + std::to_wstring(j))); });
        }
        for (std::thread& thread : threads)
            thread.join();
        int missing = 0;
        for (int i = 0; i < 3; i++)
        {
            runs[i].Finish(false);
            runs[i].RemoveTemp();
            CHECK(runs[i].Progress.GetFailed() == 0 && runs[i].HasLost() != SureZone558());
            for (int j = 0; j < 100; j++)
                missing += !t.IsMarked(L"\\out\\sub\\s" + std::to_wstring(i) + L"_" + std::to_wstring(j));
            CHECK(missing == 0);
        }
    }
}

// the folder made for an unpack that failed: only empty folders and links go, no file, and nothing a link leads to
static void TestZoneNewFolders558(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests558n_", net))
        return;
    for (const WCHAR* name : {L"\\new", L"\\new\\a", L"\\new\\a\\b", L"\\new\\a\\c", L"\\new\\d", L"\\mine", L"\\mine\\empty"})
        t.Folder(name);
    CHECK(t.Put(L"\\new\\a\\c\\f.txt") && t.Put(L"\\mine\\m.txt"));
    Cmd558(L"mklink /J \"" + t.Plain + L"\\new\\d\\junc\" \"" + t.Plain + L"\\mine\"");
    auto removeEmpty = [&](CSalZoneProgress& p, const WCHAR* later = NULL)
    {
        CSalZoneRemover remover(p, true);
        remover.List(t.Dir + L"\\new\\", {t.Dir + L"\\new\\PACK1.tmp\\"});
        if (later != NULL)
            t.Folder(later);
        remover.Remove();
    };
    CSalZoneProgress cancelled;
    cancelled.Cancel();
    removeEmpty(cancelled);
    CHECK(t.Is(L"\\new\\a\\b") && t.Is(L"\\new\\d\\junc"));
    CSalZoneProgress p;
    t.Folder(L"\\new\\PACK1.tmp");
    removeEmpty(p, L"\\new\\d\\user"); // made by the user after the list
    CHECK(t.Is(L"\\new\\a\\c\\f.txt") && !t.Is(L"\\new\\a\\b") && !t.Is(L"\\new\\d\\junc") && t.Is(L"\\new\\d\\user") && t.Is(L"\\new\\PACK1.tmp"));
    CHECK(DeleteFileW((t.Dir + L"\\new\\a\\c\\f.txt").c_str()) && RemoveDirectoryW((t.Dir + L"\\new\\PACK1.tmp").c_str()));
    removeEmpty(p);
    CHECK(!t.Is(L"\\new") && t.Is(L"\\mine\\m.txt") && t.Is(L"\\mine\\empty"));
}

// another program holds a file of the temporary folder when it is to go: it goes once the file is let go, and the end of the program does not wait
static void TestZoneHeld558(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests558h_", net))
        return;
    t.Folder(L"\\out");
    for (int end = 0; end < 2; end++)
    {
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.Prepare();
        const std::wstring temp = run.TempFolder.substr(t.Dir.size());
        t.Folder((temp + L"\\sub").c_str());
        CHECK(t.Put(temp + L"\\1.txt") && t.Put(temp + L"\\sub\\2.txt"));
        HANDLE held = CreateFileW((run.TempFolder + L"\\sub\\2.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        CHECK(held != INVALID_HANDLE_VALUE);
        run.Finish(false);
        std::thread remover([&]
                            { run.RemoveTemp(); });
        Sleep(700);
        CHECK(!t.Is(temp + L"\\1.txt") && t.Is(temp + L"\\sub\\2.txt"));
        if (end == 1)
        {
            InterlockedExchange(&CSalZoneRun::NoMoreTries, 1);
            const ULONGLONG start = GetTickCount64();
            remover.join();
            CHECK(GetTickCount64() - start < 2000 && t.Is(temp));
            InterlockedExchange(&CSalZoneRun::NoMoreTries, 0);
        }
        CloseHandle(held);
        if (end == 0)
            remover.join();
        else
            run.RemoveTemp();
        CHECK(!t.Is(temp));
    }
}

// the target or a folder above it is renamed, moved, deleted or replaced by the command: nothing stops it, and all its files are found or it is said
static void TestZoneReplaced558(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests558p_", net))
        return;
    for (const WCHAR* name : {L"\\app", L"\\else", L"\\links"})
        t.Folder(name);
    enum CWhat
    {
        whRename,      // and another one is made in its place
        whAbove,       // the folder above it is
        whMove,        // to another folder
        whTwice,       // and renamed there
        whAboveMoved,  // the folder above it, to another folder
        whDelete,
        whDeleteNew,   // and made again
        whThereAndBack,
        whLink,        // a link to another folder stands there
        whTempGone,    // renamed, the temporary folder deleted first
        whCount
    };
    for (int what = 0; what < whCount; what++)
    {
        const std::wstring n = L"\\a" + std::to_wstring(what), above = L"\\app" + n, out = above + L"\\out";
        t.Folder(above.c_str());
        t.Folder(out.c_str());
        CHECK(t.Put(out + L"\\mine.txt") && t.Put(above + L"\\mine.txt"));
        Sleep(30);
        CSalZoneRun run;
        t.Set(run, out.c_str());
        const std::wstring tempName = run.TempFolder.substr(run.TempFolder.rfind(L'\\'));
        run.Prepare();
        CHECK(t.Put(out + L"\\before.txt"));
        std::wstring now = out; // the original one
        bool made = false;
        auto moveIt = [&](const std::wstring& to)
        { CHECK(t.Move(now, to)); now = to; };
        CSalZoneProgress p;
        switch (what)
        {
        case whRename:
            moveIt(above + L"\\out_old");
            made = true;
            break;
        case whAbove:
            CHECK(t.Move(above, above + L"_old"));
            now = above + L"_old\\out";
            t.Folder(above.c_str());
            made = true;
            break;
        case whMove:
            moveIt(L"\\else" + n);
            break;
        case whTwice:
            t.Folder((L"\\else" + n).c_str());
            moveIt(L"\\else" + n + L"\\out");
            moveIt(L"\\else" + n + L"\\out2");
            CHECK(t.Move(L"\\else" + n, L"\\else" + n + L"b"));
            now = L"\\else" + n + L"b\\out2";
            made = true;
            break;
        case whAboveMoved:
            CHECK(t.Move(above, L"\\else" + n));
            now = L"\\else" + n + L"\\out";
            break;
        case whDelete:
        case whDeleteNew:
            SalZoneRemoveFolder(p, t.Dir + out + L"\\");
            CHECK(!t.Is(out));
            now.clear();
            made = what == whDeleteNew;
            break;
        case whThereAndBack:
            moveIt(above + L"\\x");
            CHECK(t.Put(now + L"\\between.txt"));
            moveIt(out);
            break;
        case whLink:
            moveIt(L"\\else" + n);
            CHECK(t.Put(L"\\links\\mine.txt"));
            Cmd558(L"mklink /J \"" + t.Plain + out + L"\" \"" + t.Plain + L"\\links\"");
            CHECK(t.Put(out + L"\\linked.txt"));
            break;
        case whTempGone:
            CHECK(RemoveDirectoryW(run.TempFolder.c_str()));
            moveIt(above + L"\\out_old");
            made = true;
            break;
        }
        if (made)
        {
            t.Folder(out.c_str());
            CHECK(t.Put(out + L"\\after.txt"));
        }
        if (!now.empty())
            CHECK(t.Put(now + L"\\late.txt"));
        run.Finish(false);
        // on a server, without the watch, nobody knows where it went: that is said
        const bool found = !now.empty() && (!net || !CSalZoneRun::NoWatch || what == whThereAndBack);
        const bool told = net && CSalZoneRun::NoWatch && what != whThereAndBack;
        CHECK((run.Progress.GetFailed() != 0) == told && (run.Unfinished != 0) == told);
        if ((run.Progress.GetFailed() != 0) != told)
        {
            std::wstring first;
            const DWORD err = run.Progress.GetFirst(&first);
            printf("TestZoneReplaced558: case %d%s: %d failed, %u %ls\n", what, net ? " (network)" : "", run.Progress.GetFailed(), err, first.c_str());
        }
        if (made)
            t.Check(what, {(out + L"\\after.txt").c_str()});
        if (found)
            t.Check(what, {(now + L"\\before.txt").c_str(), (now + L"\\late.txt").c_str(), (L"!" + now + L"\\mine.txt").c_str()});
        if (what == whThereAndBack)
            t.Check(what, {(now + L"\\between.txt").c_str()});
        if (what == whLink)
            t.Check(what, {(out + L"\\linked.txt").c_str()});
        run.RemoveTemp();
        if (found)
            CHECK(!t.Is(now + tempName)); // it went with the target
    }
}

// Cancel never waits and ends a call that waits for a program that holds a file: a server that does not answer looks the same
static void TestZoneCancel558()
{
    CZoneTest558 t;
    if (!t.Make(L"saltests558c_", false))
        return;
    t.Folder(L"\\out");
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.Prepare();
    HANDLE held[8];
    OVERLAPPED ov[8] = {0};
    for (int i = 0; i < 8; i++)
    {
        held[i] = CreateFileW((t.Dir + L"\\out\\stuck" + std::to_wstring(i) + L":Zone.Identifier").c_str(), GENERIC_READ | GENERIC_WRITE, 7, NULL, OPEN_ALWAYS, FILE_FLAG_OVERLAPPED, NULL);
        CHECK(!DeviceIoControl(held[i], FSCTL_REQUEST_BATCH_OPLOCK, NULL, 0, NULL, 0, NULL, &ov[i]) && GetLastError() == ERROR_IO_PENDING);
    }
    std::thread worker([&]
                       { CSalZoneProgress::CThread thread(run.Progress); run.Finish(false); });
    Sleep(1000);
    HANDLE h = (HANDLE)worker.native_handle();
    CHECK(WaitForSingleObject(h, 0) == WAIT_TIMEOUT);
    const ULONGLONG start = GetTickCount64();
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    LONGLONG longest = 0;
    while (WaitForSingleObject(h, 50) != WAIT_OBJECT_0 && GetTickCount64() - start < 10000)
    {
        QueryPerformanceCounter(&a);
        run.Progress.Cancel();
        QueryPerformanceCounter(&b);
        longest = max(longest, b.QuadPart - a.QuadPart);
    }
    printf("TestZoneCancel558: ended after %d ms, the longest Cancel took %d us\n", (int)(GetTickCount64() - start), (int)(longest * 1000000 / f.QuadPart));
    CHECK(GetTickCount64() - start < 5000 && longest < f.QuadPart / 5);
    CHECK(run.Unfinished != 0 && run.Progress.GetFailed() == 0);
    for (HANDLE file : held)
        CloseHandle(file); // ends it in any case
    worker.join();
    run.RemoveTemp();
}

// files and folders are made, written to and moved at random between the target and two folders of the user, before the run and in it: what was
// written in the run and lies in the target at the end has the mark, nothing outside of the target has it, nor what nobody touched
static void TestZoneMoves558()
{
    int written = 0, missing = 0, outside = 0, tooMuch = 0, only = 0, onlyMarked = 0;
    for (int round = 0; round < 45; round++)
    {
        CZoneTest558 t;
        if (!t.Make(L"saltests558m_", false))
            break;
        struct CFile
        {
            bool Written, Touched; // in the run; written or moved in the run, also with a folder
        };
        unsigned seed = 1000 + round;
        auto rnd = [&](size_t n)
        { seed = seed * 214013 + 2531011; return (size_t)(seed >> 16 & 0x7FFF) % n; };
        std::map<std::wstring, CFile> files;
        std::vector<std::wstring> dirs = {L"\\out", L"\\own", L"\\data"};
        int number = 0;
        auto in = [](const std::wstring& name, const std::wstring& folder)
        { return name.compare(0, folder.size(), folder) == 0; };
        auto step = [&](bool run)
        {
            const size_t what = rnd(run ? 10 : 4);
            const std::wstring to = dirs[rnd(dirs.size())] + (what >= 6 || what == 2 ? L"\\d" : L"\\f") + std::to_wstring(number++);
            if (what <= 1 || files.empty())
            {
                const std::wstring name = dirs[rnd(dirs.size())] + L"\\n" + std::to_wstring(number);
                CHECK(t.Put(name));
                files[name] = {run, run};
            }
            else if (what == 2)
            {
                t.Folder(to.c_str());
                dirs.push_back(to);
            }
            else if (what <= 5)
            {
                auto file = files.begin();
                std::advance(file, rnd(files.size()));
                if (what == 3)
                {
                    CHECK(t.Put(file->first, "again"));
                    file->second.Written |= run;
                    file->second.Touched |= run;
                    return;
                }
                CHECK(t.Move(file->first, to));
                const CFile moved = {file->second.Written, true};
                files.erase(file);
                files[to] = moved;
            }
            else if (dirs.size() > 3)
            {
                const std::wstring from = dirs[3 + rnd(dirs.size() - 3)], below = from + L"\\";
                if (in(to, below))
                    return;
                CHECK(t.Move(from, to));
                std::map<std::wstring, CFile> moved;
                for (const auto& file : files)
                {
                    const bool is = in(file.first, below);
                    moved[is ? to + file.first.substr(from.size()) : file.first] = {file.second.Written, file.second.Touched || is};
                }
                files.swap(moved);
                for (std::wstring& name : dirs)
                {
                    if (in(name + L"\\", below))
                        name = to + name.substr(from.size());
                }
            }
        };
        for (const WCHAR* name : {L"\\out", L"\\own", L"\\data"})
            t.Folder(name);
        for (int i = 0; i < 25; i++)
            step(false);
        Sleep(40);
        CSalZoneRun run;
        t.Set(run, L"\\out");
        run.Prepare();
        for (int i = 0; i < 40; i++)
            step(true);
        run.Finish(false);
        CHECK(run.Progress.GetFailed() == 0);
        run.RemoveTemp();
        for (const auto& file : files)
        {
            const bool marked = t.IsMarked(file.first);
            if (!in(file.first, L"\\out\\"))
                outside += marked;
            else if (file.second.Written)
            {
                written++;
                missing += !marked;
            }
            else if (file.second.Touched)
            {
                only++;
                onlyMarked += marked;
            }
            tooMuch += !file.second.Touched && marked;
        }
    }
    CHECK(missing == 0 && outside == 0 && tooMuch == 0);
    printf("TestZoneMoves558: %d files written and in the target, %d without the mark; %d outside marked; %d not touched and marked; %d of %d only moved and marked\n", written, missing, outside, tooMuch, onlyMarked, only);
}

// all of them: with the numbers of the files (NTFS), without them (ReFS, servers), and without the watch
static void TestZoneRuns558()
{
    for (int how = 0; how < 3; how++)
    {
        CSalZoneWatch::NoNumbers = how == 1;
        CSalZoneRun::NoWatch = how == 2;
        for (int net = 0; net < (how == 1 ? 1 : 2); net++) // a server never tells the numbers: the first round has it
        {
            TestZoneTarget558(net != 0);
            TestZoneReplaced558(net != 0);
        }
        TestZoneMoves558();
    }
    CSalZoneWatch::NoNumbers = CSalZoneRun::NoWatch = false;
    TestZoneCancel558();
    TestZoneNewFolders558(false);
    TestZoneNewFolders558(true);
    TestZoneHeld558(false);
    TestZoneHeld558(true);
    CHECK(SalZoneKnownId(~0ULL) == 0 && SalZoneKnownId(~0ULL - 1) == ~0ULL - 1 && SalZoneKnownId(5) == 5);
    CHECK(SalZonePlainPath(L"\\\\?\\UNC\\s\\h\\x") == L"\\\\s\\h\\x" && SalZonePlainPath(L"\\\\?\\D:\\x") == L"D:\\x");
    CHECK(SalZoneIsBelow(L"\\\\?\\D:\\A\\b", L"\\\\?\\d:\\a\\") && SalZoneIsBelow(L"\\\\?\\D:\\a", L"\\\\?\\d:\\a\\") && !SalZoneIsBelow(L"\\\\?\\D:\\ab", L"\\\\?\\d:\\a\\") && !SalZoneIsBelow(L"\\\\?\\D:\\", L"\\\\?\\d:\\a\\"));
}

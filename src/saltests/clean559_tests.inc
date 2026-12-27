// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// clean559_tests.inc - feature 559 (the clean-up after an unpack that was cancelled): saltests of CSalZoneRemover, CSalZoneMadeFolders and
// CSalZoneRun. Included by saltests.cpp after mark558_tests.inc.

// one try, as at the end of the program
static void RemoveOnce559(CSalZoneRun& run)
{
    InterlockedExchange(&CSalZoneRun::NoMoreTries, 1);
    run.RemoveTemp();
    InterlockedExchange(&CSalZoneRun::NoMoreTries, 0);
}

// what the user has put into the temporary folder, or changed there, after the program ended stays; all the rest goes. 'thrown': the
// unpack was cancelled and the folder is listed at that end; else it is listed later and the time of the end decides. 'late': thrown away, but the
// program did not end in time, so the folder is listed only when the user has put his files there (review 1)
static void TestCleanUsers559(bool net, bool thrown, bool marked, bool late = false)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559u_", net))
        return;
    t.Folder(L"\\out");
    CHECK(t.Put(L"\\old.txt", "old"));
    for (const WCHAR* name : {L"\\docs", L"\\docs\\in", L"\\other"})
        t.Folder(name);
    CHECK(t.Put(L"\\docs\\a.txt", "old") && t.Put(L"\\docs\\in\\b.txt", "old") && t.Put(L"\\other\\4.txt"));
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.UsesTemp = true;
    if (!marked)
        run.Mark.Clear();
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    for (const WCHAR* name : {L"\\d", L"\\d\\e", L"\\gone"})
        t.Folder((temp + name).c_str());
    for (const WCHAR* name : {L"\\1.txt", L"\\ro.txt", L"\\edited.txt", L"\\saved.txt", L"\\d\\2.txt", L"\\d\\e\\3.txt", L"\\gone\\4.txt", L"\\ro2.txt"})
        CHECK(t.Put(temp + name));
    for (const WCHAR* name : {L"\\ro.txt", L"\\ro2.txt"})
        CHECK(SetFileAttributesW((run.TempFolder + name).c_str(), FILE_ATTRIBUTE_READONLY));
    if (thrown && !late)
    {
        run.TempEnded();
        run.ListTemp();
    }
    else if (late)
    {
        run.TempEnded();
        Sleep(1500); // SAL_ZONE_END_DOUBT
    }
    else
    {
        run.TempEnded();
        run.Finish(true); // the marks do not make the files of the program newer
        Sleep(1500);      // SAL_ZONE_END_DOUBT
        CHECK(t.IsMarked(temp + L"\\1.txt") == marked);
    }
    t.Folder((temp + L"\\mine").c_str());
    CHECK(t.Put(temp + L"\\document.txt", "mine") && t.Put(temp + L"\\mine\\5.txt", "mine") && t.Put(temp + L"\\d\\e\\deep.txt", "mine"));
    CHECK(t.Put(temp + L"\\edited.txt", "y", OPEN_EXISTING)); // the same length
    CHECK(DeleteFileW((run.TempFolder + L"\\saved.txt").c_str()) && t.Put(temp + L"\\saved.txt")); // as an editor saves
    CHECK(t.Move(L"\\old.txt", temp + L"\\moved.txt")); // keeps its times but that of the change
    CHECK(t.Move(L"\\docs", temp + L"\\docs")); // its time of creation and all the times of its files stay (review 5)
    if (!thrown)
    {
        CHECK(t.Move(temp + L"\\gone", L"\\out\\gone") && t.Move(L"\\other", temp + L"\\gone")); // one went to the target, another of that name came
        for (DWORD attr : {FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_READONLY})                      // as a move does with a file that is skipped then
            CHECK(SetFileAttributesW((run.TempFolder + L"\\ro2.txt").c_str(), attr));
    }
    if (late)
        run.ListTemp();
    RemoveOnce559(run);
    CHECK(!t.Is(temp + L"\\1.txt") && !t.Is(temp + L"\\ro.txt") && !t.Is(temp + L"\\ro2.txt") && !t.Is(temp + L"\\d\\2.txt"));
    CHECK(late || !t.Is(temp + L"\\d\\e\\3.txt")); // listed late, a folder that was changed after the end is left alone
    CHECK(t.Is(temp + L"\\gone\\4.txt") == !thrown);
    for (const WCHAR* name : {L"\\document.txt", L"\\mine\\5.txt", L"\\d\\e\\deep.txt", L"\\edited.txt", L"\\saved.txt", L"\\moved.txt", L"\\docs\\a.txt", L"\\docs\\in\\b.txt"})
    {
        const bool there = t.Is(temp + name);
        CHECK(there);
        if (!there)
            printf("TestCleanUsers559: %ls was deleted (network %d, thrown away %d, marked %d)\n", name, net, thrown, marked);
    }
}

// a server did not answer: the program that was told to end does so only when the server is back, with its last calls (found by the probe)
static void TestCleanLastCall559(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559l_", net))
        return;
    for (const WCHAR* name : {L"\\out", L"\\docs"})
        t.Folder(name);
    CHECK(t.Put(L"\\docs\\a.txt", "old"));
    Sleep(1200); // older than the start
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.UsesTemp = true;
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    for (const WCHAR* name : {L"\\d", L"\\e", L"\\e\\d"})
        t.Folder((temp + name).c_str());
    for (const WCHAR* name : {L"\\1.txt", L"\\e\\edited.txt", L"\\e\\2.txt"})
        CHECK(t.Put(temp + name));
    Sleep(1200);
    for (const WCHAR* name : {L"\\3.txt", L"\\d\\4.txt", L"\\d\\5.txt"})
        CHECK(t.Put(temp + name));
    HANDLE h = CreateFileW((run.TempFolder + L"\\d\\5.txt").c_str(), FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, 0, NULL);
    LONGLONG made;
    CHECK(GetFileTime(h, (FILETIME*)&made, NULL, NULL));
    made -= made % 10000000; // tar gives whole seconds
    CHECK(SetFileTime(h, (FILETIME*)&made, NULL, NULL));
    CloseHandle(h);
    run.TempEnded();
    Sleep(1200);
    CHECK(t.Put(temp + L"\\e\\d\\document.txt", "mine")); // e\d is left alone then, but not what is beside it
    Sleep(1200);
    run.TempSeen(true);
    CHECK(t.Put(temp + L"\\d\\5.txt", "the rest", OPEN_EXISTING) && t.Put(temp + L"\\d\\6.txt", "")); // its last calls
    CHECK(t.Put(temp + L"\\e\\edited.txt", "y", OPEN_EXISTING) && t.Put(temp + L"\\new.txt", "mine") && t.Move(L"\\docs", temp + L"\\docs"));
    run.TempSeen(false);
    RemoveOnce559(run);
    CHECK(!t.Is(temp + L"\\1.txt") && !t.Is(temp + L"\\3.txt") && !t.Is(temp + L"\\e\\2.txt"));
    for (const WCHAR* name : {L"\\e\\d\\document.txt", L"\\e\\edited.txt", L"\\new.txt", L"\\docs\\a.txt"})
        CHECK(t.Is(temp + name));
    CHECK(t.Is(temp + L"\\d") == !net); // a disk of this computer always answers: what is newer there is of somebody else
}

// another folder at the path of the temporary one, and the temporary one elsewhere
static void TestCleanSwapped559()
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559s_", false))
        return;
    t.Folder(L"\\out");
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    CHECK(t.Put(temp + L"\\1.txt"));
    run.ListTemp();
    CHECK(t.Move(temp, L"\\kept"));
    t.Folder(temp.c_str());
    CHECK(t.Put(temp + L"\\1.txt", "mine"));
    RemoveOnce559(run);
    CHECK(t.Is(temp + L"\\1.txt") && t.Is(L"\\kept\\1.txt"));
    CHECK(DeleteFileW((run.TempFolder + L"\\1.txt").c_str()) && RemoveDirectoryW(run.TempFolder.c_str()));
}

// the folders made for the target: only these, only empty
static void TestCleanMade559(bool net)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559m_", net))
        return;
    auto make = [&](CSalZoneMadeFolders& made)
    {
        for (const WCHAR* name : {L"\\new", L"\\new\\a", L"\\new\\a\\b"})
        {
            t.Folder(name);
            made.Add(t.Dir + name);
        }
    };
    CSalZoneProgress p, cancelled;
    {
        CSalZoneMadeFolders made;
        CHECK(made.IsEmpty());
        make(made);
        CHECK(!made.IsEmpty());
        made.Remove(p);
        CHECK(!t.Is(L"\\new"));
    }
    {
        CSalZoneMadeFolders made; // an empty folder of the user in it
        make(made);
        t.Folder(L"\\new\\a\\user");
        made.Remove(p);
        CHECK(!t.Is(L"\\new\\a\\b") && t.Is(L"\\new\\a\\user"));
        CHECK(RemoveDirectoryW((t.Dir + L"\\new\\a\\user").c_str()) && RemoveDirectoryW((t.Dir + L"\\new\\a").c_str()) && RemoveDirectoryW((t.Dir + L"\\new").c_str()));
    }
    {
        CSalZoneMadeFolders made; // the same name, another folder; a junction in place of one
        make(made);
        t.Folder(L"\\mine");
        CHECK(RemoveDirectoryW((t.Dir + L"\\new\\a\\b").c_str()));
        t.Folder(L"\\hold"); // else the number could be used again
        t.Folder(L"\\new\\a\\b");
        made.Remove(p);
        CHECK(t.Is(L"\\new\\a\\b"));
        CHECK(RemoveDirectoryW((t.Dir + L"\\new\\a\\b").c_str()));
        Cmd558(L"mklink /J \"" + t.Plain + L"\\new\\a\\b\" \"" + t.Plain + L"\\mine\"");
        made.Remove(p);
        CHECK(t.Is(L"\\new\\a\\b") && t.Is(L"\\mine"));
        CHECK(RemoveDirectoryW((t.Dir + L"\\new\\a\\b").c_str()));
        cancelled.Cancel();
        CHECK(t.Put(L"\\new\\a\\f.txt"));
        const ULONGLONG start = GetTickCount64();
        made.Remove(cancelled);
        CHECK(GetTickCount64() - start < 400 && t.Is(L"\\new\\a\\f.txt"));
    }
}

static void TestClean559()
{
    for (int i = 0; i < 8; i++)
        TestCleanUsers559((i & 1) != 0, (i & 2) != 0, (i & 4) != 0);
    for (int i = 0; i < 4; i++)
        TestCleanUsers559((i & 1) != 0, true, (i & 2) != 0, true);
    TestCleanLastCall559(false);
    TestCleanLastCall559(true);
    TestCleanSwapped559();
    TestCleanMade559(false);
    TestCleanMade559(true);
}

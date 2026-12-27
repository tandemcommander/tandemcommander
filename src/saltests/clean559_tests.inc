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
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.UsesTemp = true;
    if (!marked)
        run.Mark.Clear();
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    for (const WCHAR* name : {L"\\d", L"\\d\\e", L"\\gone"})
        t.Folder((temp + name).c_str());
    for (const WCHAR* name : {L"\\1.txt", L"\\ro.txt", L"\\edited.txt", L"\\saved.txt", L"\\d\\2.txt", L"\\d\\e\\3.txt", L"\\gone\\4.txt"})
        CHECK(t.Put(temp + name));
    CHECK(SetFileAttributesW((run.TempFolder + L"\\ro.txt").c_str(), FILE_ATTRIBUTE_READONLY));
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
    if (late)
        run.ListTemp();
    RemoveOnce559(run);
    CHECK(!t.Is(temp + L"\\1.txt") && !t.Is(temp + L"\\ro.txt") && !t.Is(temp + L"\\d\\2.txt") && !t.Is(temp + L"\\d\\e\\3.txt") && !t.Is(temp + L"\\gone"));
    for (const WCHAR* name : {L"\\document.txt", L"\\mine\\5.txt", L"\\d\\e\\deep.txt", L"\\edited.txt", L"\\saved.txt", L"\\moved.txt"})
    {
        const bool there = t.Is(temp + name);
        CHECK(there);
        if (!there)
            printf("TestCleanUsers559: %ls was deleted (network %d, thrown away %d, marked %d)\n", name, net, thrown, marked);
    }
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
    TestCleanSwapped559();
    TestCleanMade559(false);
    TestCleanMade559(true);
}

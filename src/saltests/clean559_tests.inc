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
        Sleep(50); // the clock of a disk goes in steps (about 15 ms on the build server): a change in the step of the listing leaves all times as they were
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

// The table in specs/559-cancel-retry-server/fix-log.md: who made or changed a thing x when x what it is x the disk. A program is told to end and ends only
// 2 seconds later, with its last call done. 'note': what is there could be noted at once (not when a server is silent)
enum class EDisk559
{
    local,
    server,
    fat // no change time
};
enum class ELast559
{
    write,  // to the file it had open
    file,   // a new one, nothing written yet
    folder, // a new one
    time,   // the old time of the archive to the file it had open
    user,   // nothing to be seen; the user saves the file made last just then
    edited  // as 'write', and later the user edits that file
};

// a process that holds a file as the unpacker does
class CHolder559
{
public:
    CHolder559()
    {
        STARTUPINFOW si = {sizeof(si)};
        WCHAR cmd[MAX_PATH + 20];
        GetSystemDirectoryW(cmd, MAX_PATH);
        wcscat_s(cmd, L"\\cmd.exe");
        CHECK(CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL, NULL, &si, &Info)); // it never runs
    }
    ~CHolder559()
    {
        TerminateProcess(Info.hProcess, 1);
        CloseHandle(Info.hThread);
        CloseHandle(Info.hProcess);
    }
    void Take(HANDLE h) { CHECK(DuplicateHandle(GetCurrentProcess(), h, Info.hProcess, &Held, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE)); }
    HANDLE Return()
    {
        HANDLE h = NULL;
        CHECK(DuplicateHandle(Info.hProcess, Held, GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE));
        return h;
    }
    std::vector<DWORD> GetRunning() const { return {Info.dwProcessId}; }

private:
    PROCESS_INFORMATION Info = {0};
    HANDLE Held = NULL;
};

enum class ENote559
{
    none,  // the server is silent
    first, // before the last call
    late   // the last call and the user were faster
};

static void TestCleanTable559(EDisk559 disk, ENote559 note, ELast559 last)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559t_", disk == EDisk559::server))
        return;
    CSalZoneItem::NoChangeTime = disk == EDisk559::fat;
    for (const WCHAR* name : {L"\\out", L"\\docs1", L"\\docs2", L"\\docs3"})
        t.Folder(name);
    for (const WCHAR* name : {L"\\docs1\\a.txt", L"\\docs2\\a.txt", L"\\docs3\\a.txt", L"\\moved.txt"})
        CHECK(t.Put(name, "old"));
    Sleep(1100); // older than the start
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.UsesTemp = true;
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    for (const WCHAR* name : {L"\\d", L"\\e", L"\\f"})
        t.Folder((temp + name).c_str());
    for (const WCHAR* name : {L"\\1.txt", L"\\d\\2.txt", L"\\e\\3.txt", L"\\e\\edited.txt", L"\\f\\4.txt", L"\\replaced.txt"})
        CHECK(t.Put(temp + name));
    Sleep(30);
    // of the user: a document they have open for writing, and a copy made meanwhile with its old time
    const HANDLE open = CreateFileW((run.TempFolder + L"\\open.txt").c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, 0, NULL);
    CHECK(open != INVALID_HANDLE_VALUE && t.Put(L"\\copied.txt", "old"));
    const LONGLONG old = SalZoneNow() - 36000000000LL;
    HANDLE h = CreateFileW((t.Dir + L"\\copied.txt").c_str(), FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(SetFileTime(h, NULL, NULL, (const FILETIME*)&old));
    CloseHandle(h);
    CHolder559 holder;
    h = CreateFileW((run.TempFolder + L"\\d\\last.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, 0, NULL);
    DWORD w;
    CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, "part", 4, &w, NULL));
    const bool holds = last == ELast559::write || last == ELast559::time || last == ELast559::edited;
    if (holds)
        holder.Take(h);
    else
        CloseHandle(h);
    run.TempEnded(); // Cancel
    run.TempSeen(true);
    Sleep(1100);
    CHECK(t.Move(L"\\docs1", temp + L"\\docs1")); // before the folder is read
    if (note == ENote559::first)
        run.NoteTemp(run.Removal, holder.GetRunning());
    CHECK(t.Move(L"\\docs2", temp + L"\\docs2") && t.Move(L"\\moved.txt", temp + L"\\moved.txt"));
    CHECK(t.Put(temp + L"\\new.txt", "mine") && t.Put(temp + L"\\e\\new.txt", "mine") && t.Put(temp + L"\\e\\edited.txt", "y!", OPEN_EXISTING));
    CHECK(DeleteFileW((run.TempFolder + L"\\replaced.txt").c_str()) && t.Put(temp + L"\\replaced.txt", "mine"));
    Sleep(1100);
    run.TempSeen(true);
    if (holds)
    {
        h = holder.Return();
        CHECK(last == ELast559::time ? SetFileTime(h, NULL, NULL, (const FILETIME*)&old) : WriteFile(h, " rest", 5, &w, NULL));
        CloseHandle(h);
    }
    if (last == ELast559::file)
        CHECK(t.Put(temp + L"\\d\\last call.txt", ""));
    if (last == ELast559::folder)
        t.Folder((temp + L"\\d\\last call").c_str());
    if (last == ELast559::user)
        CHECK(t.Put(temp + L"\\d\\last.txt", "mine", OPEN_EXISTING));
    CHECK(t.Put(temp + L"\\saved.txt", "mine")); // in the same moment
    CHECK(t.Move(L"\\copied.txt", temp + L"\\copied.txt") && WriteFile(open, "mine", 4, &w, NULL));
    CloseHandle(open);
    if (note == ENote559::late)
        run.NoteTemp(run.Removal, holder.GetRunning());
    run.TempSeen(false);
    Sleep(1100);
    CHECK(t.Move(L"\\docs3", temp + L"\\docs3") && t.Put(temp + L"\\late.txt", "mine"));
    if (last == ELast559::edited)
        CHECK(t.Put(temp + L"\\d\\last.txt", "mine", OPEN_EXISTING));
    RemoveOnce559(run);
    CSalZoneItem::NoChangeTime = false;

    auto check = [&](const WCHAR* name, bool there)
    {
        const bool ok = t.Is(temp + name) == there;
        CHECK(ok);
        if (!ok)
            printf("TestCleanTable559: %ls %s (disk %d, note %d, last call %d)\n", name, there ? "was deleted" : "is still there", (int)disk, (int)note, (int)last);
    };
    for (const WCHAR* name : {L"\\docs1\\a.txt", L"\\docs2\\a.txt", L"\\docs3\\a.txt", L"\\moved.txt", L"\\new.txt", L"\\e\\new.txt", L"\\e\\edited.txt", L"\\replaced.txt", L"\\saved.txt",
                              L"\\late.txt", L"\\open.txt"})
        check(name, true);
    if (disk != EDisk559::fat || note != ENote559::late) // made during the unpack and there before the note: FAT has nothing that would tell
        check(L"\\copied.txt", true);
    for (const WCHAR* name : {L"\\1.txt", L"\\d\\2.txt", L"\\f"})
        check(name, false);
    check(L"\\e\\3.txt", note == ENote559::none || note == ENote559::late && disk != EDisk559::fat); // a folder somebody has put a file into before the note is left alone
    const bool stays = last == ELast559::user || last == ELast559::edited ||
                       holds && note != ENote559::first && !(last == ELast559::time && disk == EDisk559::fat); // it cannot be told from a document
    check(L"\\d\\last.txt", stays);
    check(L"\\d\\last call.txt", false);
    check(L"\\d\\last call", false);
    check(L"\\d", stays);
}

// the file the unpacker had open, and somebody else in the moment of its last call
enum class EHeld559
{
    both,     // an editor has it open too, and saves it
    replaced, // an editor saves a new file in its place
    late      // nobody has seen for long that the unpacker is gone; the user has saved it meanwhile
};

static void TestCleanHeld559(EHeld559 kind)
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559h_", false))
        return;
    t.Folder(L"\\out");
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size()), path = run.TempFolder + L"\\last.txt";
    CHolder559 holder;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 7, NULL, CREATE_NEW, 0, NULL);
    DWORD w;
    CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, "part", 4, &w, NULL));
    holder.Take(h);
    const HANDLE editor = kind == EHeld559::both ? CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 7, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
    run.TempEnded();
    run.TempSeen(true);
    run.NoteTemp(run.Removal, holder.GetRunning());
    Sleep(1100);
    if (kind != EHeld559::late)
        run.TempSeen(true);
    CloseHandle(holder.Return());
    if (kind == EHeld559::both)
    {
        CHECK(WriteFile(editor, "mine", 4, &w, NULL));
        CloseHandle(editor);
    }
    else if (kind == EHeld559::replaced)
        CHECK(DeleteFileW(path.c_str()) && t.Put(temp + L"\\last.txt", "mine"));
    else
    {
        CHECK(t.Put(temp + L"\\last.txt", "mine", OPEN_EXISTING));
        Sleep(9500);
    }
    run.TempSeen(false);
    RemoveOnce559(run);
    CHECK(t.Is(temp + L"\\last.txt"));
}

// two things that can be the last call: one of them is of the user, both stay
static void TestCleanTwo559()
{
    CZoneTest558 t;
    if (!t.Make(L"saltests559w_", false))
        return;
    t.Folder(L"\\out");
    CSalZoneRun run;
    t.Set(run, L"\\out");
    run.Prepare();
    const std::wstring temp = run.TempFolder.substr(t.Dir.size());
    t.Folder((temp + L"\\d").c_str());
    CHECK(t.Put(temp + L"\\d\\1.txt"));
    run.TempEnded();
    run.TempSeen(true);
    Sleep(1100);
    CHECK(t.Put(temp + L"\\d\\a.txt", "") && t.Put(temp + L"\\b.txt", ""));
    run.TempSeen(false);
    RemoveOnce559(run);
    CHECK(t.Is(temp + L"\\d\\a.txt") && t.Is(temp + L"\\b.txt") && t.Is(temp + L"\\d\\1.txt")); // nor is it known whose the folder is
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
    for (ELast559 last : {ELast559::write, ELast559::file, ELast559::folder, ELast559::time, ELast559::user, ELast559::edited})
    {
        TestCleanTable559(EDisk559::local, ENote559::first, last);
        TestCleanTable559(EDisk559::server, ENote559::first, last);
        TestCleanTable559(EDisk559::server, ENote559::late, last);
        TestCleanTable559(EDisk559::server, ENote559::none, last);
        TestCleanTable559(EDisk559::fat, ENote559::first, last);
        TestCleanTable559(EDisk559::fat, ENote559::late, last);
    }
    for (EHeld559 kind : {EHeld559::both, EHeld559::replaced, EHeld559::late})
        TestCleanHeld559(kind);
    TestCleanTwo559();
    TestCleanSwapped559();
    TestCleanMade559(false);
    TestCleanMade559(true);
}

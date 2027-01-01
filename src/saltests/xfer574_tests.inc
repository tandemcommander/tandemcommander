// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 574: src/common/salxferprogress.h - the numbers of a transfer. Included by saltests.cpp.

#define CHECK574(text, ...) CHECK((__VA_ARGS__)) // 'text' says what is checked

static CSalTransferNumbers Numbers574(CSalTransferProgress& p, ULONGLONG now)
{
    CSalTransferNumbers n;
    p.Get(&n, now);
    return n;
}

static CSalTransferShare Files574(int count, unsigned __int64 size)
{
    CSalTransferShare s;
    for (int i = 0; i < count; i++)
        s.AddFile(TRUE, size);
    return s;
}

static void TestTransferProgress574()
{
    ULONGLONG t = 5000000;
    CSalTransferNumbers n;
    {
        // two files, 1000 and 3000 bytes, in steps
        CSalTransferProgress p;
        n = Numbers574(p, t);
        CHECK574("nothing planned", n.File == 0 && n.Files == 0 && n.TotalPercent == 0 && n.Speed == -1 && n.SecsLeft == -1);
        CSalTransferShare s;
        s.AddFile(TRUE, 1000);
        s.AddFile(TRUE, 3000);
        p.Plan(s);
        n = Numbers574(p, t += 60000);
        CHECK574("before the first file", n.File == 0 && n.Files == 2 && n.Total == 4000 && n.Speed == -1);
        p.BeginFile(TRUE, 1000, t);
        p.Bytes(500, t += 500);
        n = Numbers574(p, t);
        CHECK574("half of the first", n.File == 1 && n.Files == 2 && n.FilePercent == 50 && n.TotalPercent == 12 && n.Done == 500);
        CHECK574("no speed in the first second", n.Speed == -1 && n.SecsLeft == -1);
        p.Bytes(500, t += 500);
        n = Numbers574(p, t);
        CHECK574("the first is here, its end is not confirmed yet", n.FilePercent == 99 && n.TotalPercent == 25 && n.Speed >= 990 && n.Speed <= 1000);
        CHECK574("the time left", n.SecsLeft == 4);
        p.EndFile();
        p.BeginFile(TRUE, 3000, t);
        CHECK574("a new file starts at 0", Numbers574(p, t).FilePercent == 0 && Numbers574(p, t).File == 2);
        p.Bytes(2999, t += 2000);
        n = Numbers574(p, t);
        CHECK574("a byte is missing: not 100", n.FilePercent == 99 && n.TotalPercent == 99);
        p.Bytes(1, t);
        p.EndFile();
        n = Numbers574(p, t);
        CHECK574("the end", n.File == 2 && n.Files == 2 && n.FilePercent == 100 && n.TotalPercent == 100 && n.Done == 4000 && n.Total == 4000 && n.SecsLeft == -1);
    }
    {
        // skipped, failed: what they still had to bring leaves the whole
        CSalTransferProgress p;
        p.Plan(Files574(4, 1000));
        p.BeginFile(TRUE, 1000, t);
        p.EndFile(); // skipped
        n = Numbers574(p, t);
        CHECK574("skipped", n.Total == 3000 && n.Done == 0 && n.TotalPercent == 0);
        p.BeginFile(TRUE, 1000, t);
        p.Bytes(400, t += 100);
        p.EndFile(); // failed
        n = Numbers574(p, t);
        CHECK574("failed", n.Total == 2400 && n.Done == 400 && n.TotalPercent == 16 && n.File == 2 && n.Files == 4);
        p.BeginFile(TRUE, 1000, t);
        p.Bytes(1000, t += 100);
        p.EndFile();
        p.BeginFile(TRUE, 1000, t);
        p.Bytes(1000, t += 100);
        p.EndFile();
        CHECK574("the rest is right", Numbers574(p, t).TotalPercent == 100 && Numbers574(p, t).Total == 2400);
    }
    {
        // resumed
        CSalTransferProgress p;
        p.Plan(Files574(2, 10000));
        p.BeginFile(TRUE, 10000, t);
        p.FileStartsAt(8000);
        n = Numbers574(p, t);
        CHECK574("starts at its offset", n.FilePercent == 80 && n.TotalPercent == 0 && n.Done == 0 && n.Total == 12000);
        p.Bytes(1000, t += 1000);
        n = Numbers574(p, t);
        CHECK574("the old part is no speed", n.FilePercent == 90 && n.Speed <= 1000 && n.Done == 1000);
        p.EndFile();
        CSalTransferProgress q;
        q.Plan(Files574(1, 100));
        q.BeginFile(TRUE, 100, t);
        q.FileStartsAt(500);
        q.Bytes(10, t);
        CHECK574("an offset beyond the size", Numbers574(q, t).FilePercent == 99 && Numbers574(q, t).Total == 10);
    }
    {
        // longer and shorter than the list said
        CSalTransferProgress p;
        p.Plan(Files574(2, 1000));
        p.BeginFile(TRUE, 1000, t);
        int before = 0;
        BOOL back = FALSE, over = FALSE;
        for (int i = 0; i < 50; i++)
        {
            p.Bytes(100, t += 10);
            n = Numbers574(p, t);
            back |= n.TotalPercent < before;
            over |= n.TotalPercent > 99 || n.FilePercent > 100;
            before = n.TotalPercent;
        }
        CHECK574("a growing file: never back, never over", !back && !over);
        CHECK574("... and the whole grows with it", n.Done == 5000 && n.Total == 6000);
        p.EndFile();
        p.BeginFile(TRUE, 1000, t);
        p.FileSize(200); // it is shorter now
        p.Bytes(200, t);
        CHECK574("another size before the first byte", Numbers574(p, t).FilePercent == 99 && Numbers574(p, t).Total == 5200);
        p.EndFile();
        CHECK574("whole", Numbers574(p, t).TotalPercent == 100);
        CSalTransferProgress q; // a list that says 0 bytes, looked at before the file is opened
        q.Plan(Files574(1, 0));
        q.BeginFile(TRUE, 0, t);
        CHECK574("nothing has come of an empty file", Numbers574(q, t).FilePercent < 100 && Numbers574(q, t).TotalPercent < 100);
        q.FileSize(1000);
        q.Bytes(100, t);
        CHECK574("the real size counts", Numbers574(q, t).FilePercent == 10 && Numbers574(q, t).TotalPercent == 10);
    }
    {
        // the second transfer of the same file
        CSalTransferProgress p;
        p.Plan(Files574(1, 1000));
        p.BeginFile(TRUE, 1000, t);
        p.Bytes(900, t += 100);
        int shown = Numbers574(p, t).TotalPercent;
        p.FileAgain(1000);
        p.Bytes(100, t += 100);
        n = Numbers574(p, t);
        CHECK574("again: not back", shown == 90 && n.FilePercent == 90 && n.TotalPercent == 90 && n.Total == 1900);
        p.Bytes(900, t += 100);
        p.EndFile();
        CHECK574("again: whole", Numbers574(p, t).TotalPercent == 100);
    }
    {
        // not known
        CSalTransferProgress p;
        CSalTransferShare s = Files574(1, 1000), file;
        file.AddFile(FALSE, 77);
        s.Add(file);
        p.Plan(s);
        n = Numbers574(p, t);
        CHECK574("one size is missing: no percent of the whole", n.TotalPercent == -1 && n.Total == -1 && n.Files == 2);
        p.BeginFile(FALSE, 77, t);
        p.Bytes(500, t += 2000);
        n = Numbers574(p, t);
        CHECK574("nor of that file, no time left, but a speed", n.FilePercent == -1 && n.TotalPercent == -1 && n.SecsLeft == -1 && n.Speed > 200);
        p.EndFile();
        n = Numbers574(p, t);
        CHECK574("known again behind it", n.TotalPercent == 33 && n.Total == 1500);

        CSalTransferProgress q;
        CSalTransferShare open = Files574(2, 100);
        open.AddOpen();
        q.Plan(open);
        n = Numbers574(q, t);
        CHECK574("a folder that was not read: no count, no percent", n.Files == -1 && n.TotalPercent == -1);
        q.Opened(Files574(3, 100));
        n = Numbers574(q, t);
        CHECK574("read in its turn", n.Files == 5 && n.Total == 500 && n.TotalPercent == 0);

        CSalTransferProgress huge;
        CSalTransferShare claim;
        for (int i = 0; i < 10000; i++)
            claim.AddFile(TRUE, CSalTransferShare::MOST);
        claim.AddFile(TRUE, 0xFFFFFFFFFFFFFFFFui64);
        huge.Plan(claim);
        CHECK574("sizes no disk has", claim.Unsized == 1 && claim.Bytes == CSalTransferShare::MOST && Numbers574(huge, t).TotalPercent == -1);
    }
    {
        // a folder that is left before its end, and one that held more than the list said
        CSalTransferProgress p;
        CSalTransferShare folder = Files574(10, 100), rest = Files574(1, 100), all = folder;
        folder.AddOpen();
        all.Add(rest);
        all.AddOpen();
        p.Plan(all);
        CSalTransferShare after = p.LeftAfter(folder);
        p.BeginFile(TRUE, 100, t);
        p.Bytes(100, t);
        p.EndFile();
        p.Settle(after);
        n = Numbers574(p, t);
        CHECK574("the rest of the folder leaves the plan", n.File == 1 && n.Files == 2 && n.Total == 200 && n.TotalPercent == 50);

        CSalTransferProgress q;
        q.Plan(Files574(2, 100));
        after = q.LeftAfter(Files574(1, 100));
        for (int i = 0; i < 3; i++) // three instead of one
        {
            q.BeginFile(TRUE, 100, t);
            q.Bytes(100, t);
            q.EndFile();
        }
        CHECK574("more than planned: never more files done than there are", Numbers574(q, t).Files >= 3);
        q.Settle(after);
        n = Numbers574(q, t);
        CHECK574("the other one is still to come", n.File == 3 && n.Files == 4 && n.Total == 400);
    }
    {
        // only empty files
        CSalTransferProgress p;
        p.Plan(Files574(4, 0));
        p.BeginFile(TRUE, 0, t);
        CHECK574("the first one is not done", Numbers574(p, t).TotalPercent == 0);
        p.EndFile();
        CHECK574("by the files", Numbers574(p, t).TotalPercent == 25);
        for (int i = 0; i < 3; i++)
        {
            p.BeginFile(TRUE, 0, t);
            p.EndFile();
        }
        CHECK574("all", Numbers574(p, t).TotalPercent == 100 && Numbers574(p, t).File == 4);
    }
    {
        // the speed: the last 10 seconds of work, a question does not count
        CSalTransferProgress p;
        p.Plan(Files574(1, 100000000));
        p.BeginFile(TRUE, 100000000, t);
        for (int i = 0; i < 300; i++)
            p.Bytes(10000, t += 100); // 100,000 B/s for 30 s
        n = Numbers574(p, t);
        CHECK574("the speed", n.Speed > 97000 && n.Speed < 103000);
        __int64 left = n.SecsLeft;
        CHECK574("the time left, rounded", left == 960 || left == 1020);
        p.Pause(t);
        CHECK574("a question: the speed stays", Numbers574(p, t + 600000).Speed == n.Speed);
        p.Resume(t += 600000);
        p.Bytes(10000, t += 100);
        n = Numbers574(p, t);
        CHECK574("... and after it", n.Speed > 95000 && n.Speed < 105000);
        for (int i = 0; i < 110; i++)
            p.Bytes(1000, t += 100);
        n = Numbers574(p, t);
        CHECK574("11 s later only the new speed", n.Speed > 9000 && n.Speed < 11000);
        n = Numbers574(p, t += 11000);
        CHECK574("the server is silent: 0, and no time left", n.Speed == 0 && n.SecsLeft == -1);
    }
    {
        // the time left does not jump
        CSalTransferProgress p;
        p.Plan(Files574(1, 60000000));
        p.BeginFile(TRUE, 60000000, t);
        for (int i = 0; i < 20; i++)
            p.Bytes(100000, t += 100);
        int changes = 0;
        __int64 shown = Numbers574(p, t).SecsLeft;
        for (int i = 0; i < 100; i++) // 10 s, the speed swings by a fifth
        {
            p.Bytes(i % 2 ? 80000 : 120000, t += 100);
            __int64 now = Numbers574(p, t).SecsLeft;
            changes += now != shown;
            shown = now;
        }
        CHECK574("10 s: few changes", changes <= 6);
        CHECK574("and it is about right", shown >= 40 && shown <= 55);
        CHECK574("rounded", CSalTransferProgress::RoundTime(7) == 7 && CSalTransferProgress::RoundTime(33) == 34 &&
                                CSalTransferProgress::RoundTime(3700) % 300 == 0 && CSalTransferProgress::RoundTime(1) == 1);
    }
}

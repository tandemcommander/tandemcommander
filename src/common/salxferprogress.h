// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salxferprogress.h
//
// Feature 574: the numbers of a transfer of files - percent of the file and of the whole, speed, time left, "3 of 20". Pure rules: no window, no
// server; the time is given by the caller (milliseconds, GetTickCount64). Not synchronized.
//
// The amount of the whole is not a number that is corrected, it is always the sum of: what has come, what the file in work still has to bring, and
// what is left of the plan. So a file that is skipped, fails, is resumed or has another size than the list said cannot leave a wrong rest behind.
//
// Header-only; checked by saltests (xfer574_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// what a part of the plan (a file, a folder with everything in it) brings
struct CSalTransferShare
{
    __int64 Files;
    __int64 Bytes;
    __int64 Unsized; // files of 'Files' whose size is not known
    __int64 Open;    // folders whose content is not known: neither the count of files nor the bytes

    enum : __int64
    {
        MOST = 1LL << 52 // bytes of one file, and of the whole: what a server claims beyond is no size
    };

    CSalTransferShare() { Files = Bytes = Unsized = Open = 0; }

    static BOOL IsSize(BOOL known, unsigned __int64 size) { return known && size <= (unsigned __int64)MOST; }

    void AddFile(BOOL known, unsigned __int64 size)
    {
        Files++;
        if (IsSize(known, size))
            Bytes += (__int64)size;
        else
            Unsized++;
        Limit();
    }
    void AddOpen() { Open++; }
    void Add(const CSalTransferShare& s)
    {
        Files += s.Files;
        Bytes += s.Bytes;
        Unsized += s.Unsized;
        Open += s.Open;
        Limit();
    }
    void Subtract(const CSalTransferShare& s)
    {
        Files -= s.Files;
        Bytes -= s.Bytes;
        Unsized -= s.Unsized;
        Open -= s.Open;
        Limit();
    }

private:
    void Limit() // keeps the sums far from an overflow, whatever a server claims
    {
        if (Bytes > MOST)
            Bytes = MOST;
        if (Bytes < -MOST)
            Bytes = -MOST;
    }
};

// what the window shows
struct CSalTransferNumbers
{
    __int64 File;      // the number of the file in work, 1 = the first; 0 = none yet
    __int64 Files;     // of how many; -1 = not known
    int FilePercent;   // -1 = not known
    int TotalPercent;  // -1 = not known
    __int64 Done;      // bytes that this transfer has brought
    __int64 Total;     // of how many; -1 = not known
    __int64 Speed;     // bytes per second; -1 = not known
    __int64 SecsLeft;  // -1 = not known
};

class CSalTransferProgress
{
public:
    enum
    {
        STEP = 250,    // ms of work whose bytes are kept as one number
        STEPS = 40,    // so many steps the speed is taken from: the last 10 s of work
        KNOWN = 1000,  // ms of work after which there is a speed
    };

    CSalTransferProgress()
    {
        Done = 0;
        File = Ended = 0;
        Active = Known = FALSE;
        FileDone = FileRest = 0;
        FilePercent = TotalPercent = 0;
        Worked = 0;
        Since = 0;
        Running = Started = FALSE;
        for (int i = 0; i <= STEPS; i++)
        {
            StepBytes[i] = 0;
            StepNumber[i] = -1;
        }
        ShownLeft = -1;
        NextLeftAt = 0;
    }

    // ---- the plan
    void Plan(const CSalTransferShare& share) { Left.Add(share); }
    // What is left when 'share' - a file, a folder - will be over; given to Settle when it is, however it ended: what of it
    // did not come leaves the plan, what came beyond it enters.
    CSalTransferShare LeftAfter(const CSalTransferShare& share) const
    {
        CSalTransferShare left = Left;
        left.Subtract(share);
        return left;
    }
    void Settle(const CSalTransferShare& left) { Left = left; }
    // a folder of the plan whose content was not known has been read now
    void Opened(const CSalTransferShare& content)
    {
        Left.Open--;
        Left.Add(content);
    }

    // ---- one file
    // 'known', 'size': as the plan has it
    void BeginFile(BOOL known, unsigned __int64 size, ULONGLONG now)
    {
        CSalTransferShare one;
        one.AddFile(known, size);
        Left.Subtract(one);
        File++;
        Active = TRUE;
        Known = one.Unsized == 0;
        FileDone = 0;
        FileRest = one.Bytes;
        FilePercent = 0;
        Started = TRUE;
        Resume(now);
    }
    // the size turned out to be another one, before the first byte
    void FileSize(unsigned __int64 size)
    {
        Known = CSalTransferShare::IsSize(TRUE, size);
        FileRest = Known ? (__int64)size : 0;
        if (FileDone == 0) // (it may have been seen with the size of the list)
            FilePercent = 0;
    }
    // so much of the file is there already: it is no work of this transfer
    void FileStartsAt(unsigned __int64 offset)
    {
        if (!CSalTransferShare::IsSize(TRUE, offset))
            return;
        FileDone = (__int64)offset;
        FileRest = FileRest > FileDone ? FileRest - FileDone : 0;
    }
    // the whole file is sent once more; its percent waits until it gets there again
    void FileAgain(unsigned __int64 size)
    {
        int shown = FilePercent;
        FileDone = 0;
        FileSize(size);
        FilePercent = shown;
    }
    void Bytes(int count, ULONGLONG now)
    {
        if (count <= 0)
            return;
        Done += count;
        FileDone += count;
        FileRest = FileRest > count ? FileRest - count : 0;
        __int64 step = Work(now) / STEP;
        int slot = (int)(step % (STEPS + 1));
        if (StepNumber[slot] != step)
        {
            StepNumber[slot] = step;
            StepBytes[slot] = 0;
        }
        StepBytes[slot] += count;
    }
    // whole, failed or skipped
    void EndFile()
    {
        if (Active)
            Ended++;
        if (Active && Known && FileRest == 0) // the last bytes may have come after the last look
            FilePercent = 100;
        Active = FALSE;
        FileRest = 0;
    }

    // ---- the clock: stands while the user is asked
    void Pause(ULONGLONG now)
    {
        Worked = Work(now);
        Running = FALSE;
    }
    void Resume(ULONGLONG now)
    {
        if (Running || !Started)
            return;
        Running = TRUE;
        Since = now;
    }

    // ---- the numbers now
    void Get(CSalTransferNumbers* n, ULONGLONG now)
    {
        const BOOL bytesKnown = Left.Open <= 0 && Left.Unsized <= 0 && (!Active || Known);
        const __int64 rest = FileRest + (Left.Bytes > 0 ? Left.Bytes : 0);
        const __int64 filesLeft = Left.Files > 0 ? Left.Files : 0;

        n->File = File;
        n->Files = Left.Open > 0 ? -1 : File + filesLeft;
        n->Done = Done;
        n->Total = bytesKnown ? Done + rest : -1;

        if (Active && Known)
            Raise(&FilePercent, Percent(FileDone, FileDone + FileRest, FALSE)); // (EndFile says 100)
        n->FilePercent = Active && !Known ? -1 : FilePercent;

        if (bytesKnown)
        {
            if (Done + rest > 0)
                Raise(&TotalPercent, Percent(Done, Done + rest, rest == 0 && filesLeft == 0 && !Active));
            else if (File + filesLeft > 0) // only empty files
                Raise(&TotalPercent, Percent(Ended, File + filesLeft, Ended == File + filesLeft));
        }
        n->TotalPercent = bytesKnown ? TotalPercent : -1;

        n->Speed = Speed(now);
        n->SecsLeft = TimeLeft(bytesKnown && rest > 0 && n->Speed > 0 ? rest / n->Speed + 1 : -1, now);
    }

    // "about 10 %", to 1, 2, 5, 10, 20 or 40 seconds, minutes or hours: as the window of Copy of the program does
    static __int64 RoundTime(__int64 secs)
    {
        __int64 dif = (secs + 5) / 10;
        __int64 unit = 1;
        while (dif >= 50)
        {
            dif /= 60;
            unit *= 60;
        }
        dif = dif <= 1 ? 1 : dif <= 3 ? 2
                         : dif <= 7   ? 5
                         : dif < 15   ? 10
                         : dif < 30   ? 20
                                      : 40;
        dif *= unit;
        return (secs + dif / 2) / dif * dif;
    }

private:
    CSalTransferShare Left; // what has not begun yet
    __int64 Done;
    __int64 File, Ended;
    BOOL Active, Known; // a file is in work; its size is known
    __int64 FileDone;   // with the part that was there
    __int64 FileRest;   // what it still has to bring
    int FilePercent, TotalPercent; // the largest ones shown

    __int64 Worked; // ms of work before 'Since'
    ULONGLONG Since;
    BOOL Running, Started;
    __int64 StepBytes[STEPS + 1];
    __int64 StepNumber[STEPS + 1];

    __int64 ShownLeft;
    ULONGLONG NextLeftAt;

    __int64 Work(ULONGLONG now) const { return Worked + (Running && now > Since ? (__int64)(now - Since) : 0); }

    static void Raise(int* shown, int percent)
    {
        if (*shown < percent)
            *shown = percent;
    }
    // 100 only when nothing is left
    static int Percent(__int64 done, __int64 total, BOOL whole)
    {
        if (whole)
            return 100;
        if (total <= 0 || done <= 0)
            return 0;
        int p = (int)((double)done * 100 / (double)total);
        return p > 99 ? 99 : p;
    }
    __int64 Speed(ULONGLONG now) const
    {
        const __int64 work = Work(now);
        if (work < KNOWN)
            return -1;
        const __int64 step = work / STEP;
        const __int64 first = step >= STEPS ? step - STEPS + 1 : 0;
        __int64 bytes = 0;
        for (int i = 0; i <= STEPS; i++)
        {
            if (StepNumber[i] >= first && StepNumber[i] <= step)
                bytes += StepBytes[i];
        }
        return bytes * 1000 / (work - first * STEP + 1);
    }
    // the time shown changes at most every 0.5 to 10 seconds, sooner only when it is off by more than a half
    __int64 TimeLeft(__int64 secs, ULONGLONG now)
    {
        if (secs < 0)
            return ShownLeft = -1;
        secs = RoundTime(secs);
        if (ShownLeft < 0 || now >= NextLeftAt || secs > ShownLeft * 3 / 2 || secs < ShownLeft / 2)
        {
            ShownLeft = secs;
            NextLeftAt = now + (secs <= 10 ? 500 : secs <= 30 ? 1000
                                               : secs <= 60   ? 2000
                                               : secs <= 300  ? 5000
                                                              : 10000);
        }
        return ShownLeft;
    }
};

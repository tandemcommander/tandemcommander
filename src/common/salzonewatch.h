// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonewatch.h
//
// Features 555 and 558: what changes in the target folder while an external unpacker runs that writes straight into it. Its files
// get the Mark of the Web (salzonemark.h); they are known only by the changes.
//
// The root of the volume or share is what is watched, and only what happens in the target is kept: an open folder cannot be
// renamed by its parent, so a script that puts the old version of a folder above the target aside would fail; the root is in nobody's way.
//
// What is written in the target or comes to it was written by the program: another program that saves a file there in that time cannot
// be told from it. A file that was there and was only renamed, or moved out and back, was not - when that is sure: by the number of the
// file, which NTFS tells, or without it (ReFS, servers) by a rename reported at once with both names. A folder that comes or gets
// another name is searched for files changed since the start. In doubt a file counts as written.
//
// HasLost: the changes do not say all (too many at once, a disk that does not report them, the target itself or a folder above it moved,
// a short name on the way to it): the target has to be searched for files changed since the start.
//
// All paths are in the exact form ("\\?\"). Header-only; checked by saltests (mark558_tests.inc).
//
//*****************************************************************************

#include <set>

#include "salzonework.h"

// TRUE when a part of the path 'name' can be a short (8.3) name the system made: "PACKAG~1.0", "AB12CD~1". The changes are reported
// under the name the program used, so such an entry can be known under its long name as well
inline bool SalZoneHasShortName(const std::wstring& name)
{
    for (size_t i = 0; i < name.size();)
    {
        const size_t end = min(name.find(L'\\', i), name.size());
        const size_t dot = min(name.find(L'.', i), end);
        size_t digits = dot;
        while (digits > i && name[digits - 1] >= L'0' && name[digits - 1] <= L'9')
            digits--;
        if (digits < dot && digits > i + 1 && name[digits - 1] == L'~' && dot - i <= 8 && end - dot <= 4)
            return true;
        i = end + 1;
    }
    return false;
}

#define SAL_ZONE_WATCH_BUFFER (1024 * 1024)
#define SAL_ZONE_WATCH_BUFFER_NET (64 * 1024) // the most a network folder takes

inline bool SalZoneIsSame(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_EQUAL; }

class CSalZoneWatch
{
public:
    static inline bool NoNumbers = false; // for the tests: as on ReFS and on servers

    CSalZoneWatch() {}
    ~CSalZoneWatch() { Stop(); }
    CSalZoneWatch(const CSalZoneWatch&) = delete;
    CSalZoneWatch& operator=(const CSalZoneWatch&) = delete;

    // before the program runs, on a thread that lives until Stop (the system ends the calls of a thread with it). 'target': where Windows says
    // the folder is, 'temp': the name of our temporary folder in it, whose changes are not wanted; both with a backslash at the end.
    // 'network': it is on a server. Throws std::bad_alloc. 'bufferSize' 0 = the usual one
    void Start(const std::wstring& target, const std::wstring& temp, bool network, DWORD bufferSize = 0)
    {
        Target = target;
        Temp = temp;
        Root = SalZoneVolumeRoot(target);
        if (Root.empty() || Root.size() > Target.size() || !SalZoneIsBelow(Target, Root))
            return;
        Rel = Target.substr(Root.size());
        Names.push_back(Rel);
        // plain path: the exact form
        Folder = CreateFileW(Root.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        DWORD volume, own;
        if (Folder == INVALID_HANDLE_VALUE || !VolumeOf(Folder, &volume) || !VolumeOf(Target, &own) || own != volume) // a share that leads to other servers
            return;
        Buffer.resize((bufferSize != 0 ? bufferSize : network ? SAL_ZONE_WATCH_BUFFER_NET
                                                              : SAL_ZONE_WATCH_BUFFER) /
                      sizeof(LONGLONG));
        static volatile LONG count = 0;
        swprintf_s(LastName, L"~tc%08X%08X%X.tmp", GetCurrentProcessId(), GetTickCount(), InterlockedIncrement(&count));
        Io = CreateEventW(NULL, TRUE, FALSE, NULL);
        Seen = CreateEventW(NULL, TRUE, FALSE, NULL);
        Quit = CreateEventW(NULL, TRUE, FALSE, NULL);
        Lost = false;
        // the first call decides the size of the system's buffer; from now on nothing is missed
        if (Io == NULL || Seen == NULL || Quit == NULL || !Read(true) ||
            (Thread = (HANDLE)_beginthreadex(NULL, 0, ThreadProc, this, 0, NULL)) == NULL)
            Lost = true;
    }

    // the end: a file of this name is to be made and deleted in our temporary folder; once its change is reported (the event is set), all earlier
    // ones are. The event is set also when the watch has ended. NULL = there is no watch
    const WCHAR* GetLastName() const { return LastName; }
    HANDLE GetSeen() const { return Thread != NULL ? Seen : NULL; }
    void SetLost() { Lost = true; }

    // ends the watch. What follows here is to be called after it, but GetNames
    void Stop()
    {
        if (Thread != NULL)
        {
            SetEvent(Quit);
            WaitForSingleObject(Thread, INFINITE);
            CloseHandle(Thread);
            Thread = NULL;
        }
        if (Folder != INVALID_HANDLE_VALUE)
        {
            DWORD size; // a call without a thread: the system writes to 'Buffer' until it has ended
            if (Io != NULL && !Buffer.empty() && CancelIoEx(Folder, NULL))
                GetOverlappedResult(Folder, &Ov, &size, TRUE);
            CloseHandle(Folder);
            Folder = INVALID_HANDLE_VALUE;
        }
        for (HANDLE* event : {&Io, &Seen, &Quit})
        {
            if (*event != NULL)
                CloseHandle(*event);
            *event = NULL;
        }
    }

    bool HasLost() const { return Lost; }
    bool HasNumbers() const { return Extended; } // for the tests: the changes come with the file numbers

    // the original target was deleted, and every change of its place was reported
    bool IsDeleted() const { return Deleted && !Overflow; }

    // where the original target can be now when it was moved, the last one first; with a backslash at the end. Throws std::bad_alloc
    std::vector<std::wstring> GetNames()
    {
        std::vector<std::wstring> names;
        CLock lock(NamesLock);
        for (size_t i = Names.size(); i > 0; i--)
            names.push_back(Root + Names[i - 1]);
        return names;
    }

    // the files that were written (some can be gone, or be folders), and the folders to be searched for files changed since the start (some
    // can be files), these with a backslash at the end. Throws std::bad_alloc
    void Collect(std::vector<std::wstring>& files, std::vector<std::wstring>& folders) const
    {
        for (const std::wstring& name : Folders)
        {
            if (!IsBelowFolder(name))
                folders.push_back(Target + name + L'\\');
        }
        for (const std::wstring& name : Files)
            files.push_back(Target + name);
    }

private:
    struct CAnyCase
    {
        const std::wstring& Name;
    };

    // by the names in any letters, then by the letters: a folder can have both "a" and "A" in it
    struct CNameLess
    {
        typedef void is_transparent;
        static int Compare(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) - CSTR_EQUAL; }
        bool operator()(const std::wstring& a, const std::wstring& b) const
        {
            const int c = Compare(a, b);
            return c < 0 || c == 0 && a < b;
        }
        bool operator()(const std::wstring& a, const CAnyCase& b) const { return Compare(a, b.Name) < 0; }
        bool operator()(const CAnyCase& a, const std::wstring& b) const { return Compare(a.Name, b) < 0; }
    };

    struct CLock
    {
        SRWLOCK& L;
        CLock(SRWLOCK& l) : L(l) { AcquireSRWLockExclusive(&L); }
        ~CLock() { ReleaseSRWLockExclusive(&L); }
    };

    static bool VolumeOf(HANDLE h, DWORD* volume)
    {
        BY_HANDLE_FILE_INFORMATION info;
        if (!GetFileInformationByHandle(h, &info))
            return false;
        *volume = info.dwVolumeSerialNumber;
        return true;
    }

    static bool VolumeOf(const std::wstring& dir, DWORD* volume)
    {
        // plain path: the exact form
        HANDLE h = CreateFileW(dir.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        const bool ok = h != INVALID_HANDLE_VALUE && VolumeOf(h, volume);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok;
    }

    // 'first' = the call that decides whether the disk gives the file numbers
    bool Read(bool first)
    {
        const DWORD what = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE |
                           FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION;
        const DWORD size = (DWORD)(Buffer.size() * sizeof(LONGLONG));
        memset(&Ov, 0, sizeof(Ov));
        Ov.hEvent = Io;
        if (first)
            Extended = !NoNumbers;
        if (Extended)
        {
            // taken by its name: the headers have it only for Windows 10 1709 and newer, the program is compiled for an older one
            typedef BOOL(WINAPI * FReadChangesEx)(HANDLE, LPVOID, DWORD, BOOL, DWORD, LPDWORD, LPOVERLAPPED, LPOVERLAPPED_COMPLETION_ROUTINE, int);
            static const FReadChangesEx readChangesEx =
                (FReadChangesEx)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "ReadDirectoryChangesExW");
            const int extendedInformation = 2; // ReadDirectoryNotifyExtendedInformation
            if (readChangesEx != NULL && readChangesEx(Folder, Buffer.data(), size, TRUE, what, NULL, &Ov, NULL, extendedInformation))
                return true;
            if (!first)
                return false;
            Extended = false;
        }
        return ReadDirectoryChangesW(Folder, Buffer.data(), size, TRUE, what, NULL, &Ov, NULL) != FALSE;
    }

    static unsigned __stdcall ThreadProc(void* param)
    {
        ((CSalZoneWatch*)param)->Watch();
        return 0;
    }

    void Watch()
    {
        for (;;)
        {
            HANDLE wait[] = {Io, Quit};
            DWORD size;
            if (WaitForMultipleObjects(2, wait, FALSE, INFINITE) != WAIT_OBJECT_0)
                CancelIoEx(Folder, &Ov);
            const bool ok = GetOverlappedResult(Folder, &Ov, &size, TRUE) != FALSE;
            if (!ok && GetLastError() != ERROR_NOTIFY_ENUM_DIR)
            {
                if (WaitForSingleObject(Quit, 0) != WAIT_OBJECT_0)
                    Lost = Overflow = true; // the disk or the server has gone
                break;
            }
            if (!ok || size == 0)
                Lost = Overflow = true; // the changes did not fit. Where the target is moved to is still of use
            else
            {
                try
                {
                    if (Store())
                        break; // the last one
                }
                catch (const std::bad_alloc&)
                {
                    Lost = Overflow = true;
                }
            }
            if (WaitForSingleObject(Quit, 0) == WAIT_OBJECT_0)
                break;
            if (!Read(false))
            {
                Lost = Overflow = true;
                break;
            }
        }
        SetEvent(Seen); // nobody waits in vain
    }

    // the changes in 'Buffer'. TRUE = the last one was among them
    bool Store()
    {
        const BYTE* p = (const BYTE*)Buffer.data();
        for (;;)
        {
            const FILE_NOTIFY_INFORMATION* info = (const FILE_NOTIFY_INFORMATION*)p; // both start with the offset and the action
            const FILE_NOTIFY_EXTENDED_INFORMATION* infoEx = (const FILE_NOTIFY_EXTENDED_INFORMATION*)p;
            const std::wstring name(Extended ? infoEx->FileName : info->FileName, (Extended ? infoEx->FileNameLength : info->FileNameLength) / sizeof(WCHAR));
            if (_wcsicmp(name.c_str() + name.rfind(L'\\') + 1, LastName) == 0)
                return true;
            Store(name, info->Action, Extended ? SalZoneKnownId(infoEx->FileId.QuadPart) : 0,
                  !Extended || infoEx->FileAttributes == 0 ? -1 : (infoEx->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
            if (info->NextEntryOffset == 0)
                return false;
            p += info->NextEntryOffset;
        }
    }

    enum CPlace
    {
        plElsewhere,
        plBelow,  // in the target
        plAbove,  // the target or a folder above it
        plUnclear // a short name stands where a part of the target's path does
    };

    // 'rest' = the name below the target
    CPlace GetPlace(const std::wstring& name, std::wstring& rest) const
    {
        bool unclear = false;
        size_t i = 0, j = 0;
        while (i < name.size() && j < Rel.size())
        {
            const size_t a = min(name.find(L'\\', i), name.size()), b = min(Rel.find(L'\\', j), Rel.size());
            const std::wstring part = name.substr(i, a - i), own = Rel.substr(j, b - j);
            if (!SalZoneIsSame(part, own))
            {
                if (!SalZoneHasShortName(part) && !SalZoneHasShortName(own))
                    return plElsewhere;
                unclear = true;
            }
            i = a + 1;
            j = b + 1;
        }
        if (unclear)
            return plUnclear;
        if (i >= name.size())
            return plAbove;
        rest = name.substr(i);
        return plBelow;
    }

    // one change. 'dir': 1 = a folder, 0 = not, -1 = not known
    void Store(const std::wstring& name, DWORD action, LONGLONG id, signed char dir)
    {
        const std::wstring renamed = std::move(Renamed); // by the change right before this one
        Renamed.clear();
        if (!Rel.empty() && action != FILE_ACTION_MODIFIED)
            Follow(name, action);
        std::wstring rest;
        const CPlace place = GetPlace(name, rest);
        if (place == plAbove || place == plUnclear)
        {
            if (action != FILE_ACTION_MODIFIED || place == plUnclear)
                Lost = true;
            return;
        }
        if (Lost)
            return; // nobody asks any more
        if (place == plElsewhere || IsOut(rest))
        {
            if (action == FILE_ACTION_MODIFIED)
                Left.erase(id); // it was taken out of the target and somebody writes to it
            return;
        }
        if (SalZoneHasShortName(rest))
            Short = true;
        switch (action)
        {
        case FILE_ACTION_MODIFIED:
            if (dir != 1) // of a folder only that something in it has changed, which is reported by itself
                AddFile(rest, id);
            break;

        case FILE_ACTION_REMOVED:
        case FILE_ACTION_RENAMED_OLD_NAME:
        {
            // under a short name something was written, perhaps: then none is known not to be
            const bool untouched = !Short && !IsWritten(rest) && (id == 0 || Wrote.count(id) == 0);
            if (id == 0)
            {
                if (untouched && action == FILE_ACTION_RENAMED_OLD_NAME)
                    Renamed = rest;
            }
            else if (untouched)
                Left.insert(id);
            else
                Left.erase(id);
            break;
        }

        case FILE_ACTION_ADDED:
        case FILE_ACTION_RENAMED_NEW_NAME:
        {
            const bool untouched = id != 0 ? Left.erase(id) != 0 : action == FILE_ACTION_RENAMED_NEW_NAME && !renamed.empty() && IsSameFolder(renamed, rest);
            if (dir != 0)
                Folders.insert(rest);
            if (dir != 1 && !untouched)
                AddFile(rest, id);
            break;
        }
        }
    }

    // the original target, wherever it goes below 'Root': all the places where it can be are followed, the caller asks each for its number
    void Follow(const std::wstring& name, DWORD action)
    {
        const std::wstring folder = name + L'\\';
        std::vector<std::wstring> now;
        switch (action)
        {
        case FILE_ACTION_RENAMED_OLD_NAME:
            FollowName = name;
            break;

        case FILE_ACTION_RENAMED_NEW_NAME:
            if (FollowName.empty() || !IsSameFolder(FollowName, name))
                break;
            for (const std::wstring& known : Names) // it is the target or a folder above it
            {
                if (known.size() > FollowName.size() && SalZoneIsBelow(known, FollowName + L'\\'))
                    now.push_back(folder + known.substr(FollowName.size() + 1));
            }
            FollowName.clear();
            break;

        case FILE_ACTION_REMOVED: // it is deleted, or moved to another folder: then the new name follows
            for (const std::wstring& known : Names)
            {
                if (known.size() < folder.size() || !SalZoneIsBelow(known, folder))
                    continue;
                const std::wstring rest = known.substr(folder.size());
                Deleted |= rest.empty();
                if (std::find(MovedRests.begin(), MovedRests.end(), rest) == MovedRests.end())
                    MovedRests.push_back(rest);
                MovedWait = 8; // changes of others can come between
            }
            break;

        case FILE_ACTION_ADDED:
            for (const std::wstring& rest : MovedRests)
                now.push_back(folder + rest);
            if (MovedWait > 0 && --MovedWait == 0)
                MovedRests.clear();
            break;
        }
        CLock lock(NamesLock);
        for (std::wstring& known : now)
        {
            if (std::find(Names.begin(), Names.end(), known) != Names.end())
                continue;
            if (Names.size() >= 1000)
                Overflow = true;
            else
                Names.push_back(std::move(known));
        }
    }

    void AddFile(const std::wstring& name, LONGLONG id)
    {
        Files.insert(name);
        if (id != 0)
        {
            Left.erase(id);
            Wrote.insert(id);
        }
    }

    // TRUE for our temporary folder, and for what Windows keeps in the root of a disk
    bool IsOut(const std::wstring& rest) const
    {
        return SalZoneIsBelow(rest, Temp) ||
               Rel.empty() && (SalZoneIsBelow(rest, L"$Recycle.Bin\\") || SalZoneIsBelow(rest, L"System Volume Information\\"));
    }

    bool IsBelowFolder(const std::wstring& name) const
    {
        for (size_t pos = name.rfind(L'\\'); !Folders.empty() && pos != std::wstring::npos && pos > 0; pos = name.rfind(L'\\', pos - 1))
        {
            const std::wstring above = name.substr(0, pos);
            if (Folders.find(CAnyCase{above}) != Folders.end())
                return true;
        }
        return false;
    }

    bool IsWritten(const std::wstring& name) const { return Files.find(CAnyCase{name}) != Files.end() || IsBelowFolder(name); }

    static bool IsSameFolder(const std::wstring& a, const std::wstring& b)
    {
        return SalZoneIsSame(a.substr(0, a.rfind(L'\\') + 1), b.substr(0, b.rfind(L'\\') + 1));
    }

    std::wstring Target; // with a backslash at the end, as all folders here
    std::wstring Temp;   // below 'Target'
    std::wstring Root;
    std::wstring Rel; // 'Target' below 'Root'; "" = the root itself

    // the thread's until it ends
    std::set<std::wstring, CNameLess> Files;   // written to or arrived, below 'Target'; never taken out
    std::set<std::wstring, CNameLess> Folders; // arrived or renamed
    std::set<LONGLONG> Left;                   // the numbers of files taken out of their place that nobody had written to
    std::set<LONGLONG> Wrote;                  // the numbers of 'Files'
    std::wstring Renamed;                      // without the numbers: the last change took this name from a file nobody had written to
    bool Short = false;                        // a short name was used in the target
    std::wstring FollowName;                   // something is being renamed
    std::vector<std::wstring> MovedRests;      // the target or a folder above it was taken away: the rest of its path below that one
    int MovedWait = 0;                         // so many new names can still be its own
    volatile bool Deleted = false;
    volatile bool Overflow = false; // some changes were not reported
    volatile bool Lost = true;

    SRWLOCK NamesLock = SRWLOCK_INIT;
    std::vector<std::wstring> Names; // the original target has or had, perhaps, below 'Root'; only the thread changes them

    std::vector<LONGLONG> Buffer;
    bool Extended = true; // the changes are FILE_NOTIFY_EXTENDED_INFORMATION
    OVERLAPPED Ov = {0};
    WCHAR LastName[50] = {0};
    HANDLE Folder = INVALID_HANDLE_VALUE;
    HANDLE Io = NULL;
    HANDLE Seen = NULL; // the last change was reported, or the thread has ended
    HANDLE Quit = NULL;
    HANDLE Thread = NULL;
};

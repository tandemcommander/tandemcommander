// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonewatch.h
//
// Feature 555: the Mark of the Web (salzonemark.h) for files another program writes straight into a
// folder the user has: an unpacker that is not told where to unpack. Its files are known only by what
// changes in the folder while it runs, so the folder is watched. When the watch cannot tell (too many
// changes at once, a disk that does not report them), the folder is searched for files changed since
// the start, by their change time: archivers set the other times to those of the archive.
//
// A file another program writes in the folder in that time gets the mark as well: nothing tells who
// wrote it. The archive itself never gets it, nor does a file that was there and was only renamed or
// moved (a backup the program makes); only the search, also that of a new folder it was moved into, cannot
// tell this one. In doubt (a short name, an order of changes that says too little) the folder is searched. A mark a file has already is replaced only by a stricter one, a damaged one always.
//
// All paths are in the exact form ("\\?\"). Header-only; saltests checks it (TestZoneWatch555).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <map>
#include <new>
#include <string>
#include <vector>

#include "salzonemark.h"

// the zone of a mark that Windows reads for certain: the one section [ZoneTransfer] at its start and one "ZoneId=" with a digit;
// -1 for anything else. SalZoneOfText takes a damaged mark for the Internet - right for the archive, but a file with such a
// mark is a local one to Windows
inline int SalZoneOfValidText(const char* text, size_t size)
{
    static const char section[] = "[ZoneTransfer]";
    const size_t sectionLen = sizeof(section) - 1;
    if (size <= sectionLen || _strnicmp(text, section, sectionLen) != 0 || memchr(text, 0, size) != NULL ||
        text[sectionLen] != '\r' && text[sectionLen] != '\n')
        return -1;
    int zone = -1;
    for (size_t i = sectionLen; i < size;)
    {
        size_t end = i;
        while (end < size && text[end] != '\r' && text[end] != '\n')
            end++;
        const char* s = text + i;
        size_t len = end - i;
        for (size_t j = 0; j < len; j++)
        {
            if ((unsigned char)s[j] < ' ') // Windows skips some of these before a name or a section
                return -1;
        }
        if (len > 0 && !(s[0] >= 'A' && s[0] <= 'Z' || s[0] >= 'a' && s[0] <= 'z')) // another section, a comment, a space before the name
            return -1;
        if (len > 9 && _strnicmp(s, "AppZoneId", 9) == 0)
            return -1;
        if (len >= 6 && _strnicmp(s, "ZoneId", 6) == 0)
        {
            if (zone != -1 || len != 8 || s[6] != '=' || s[7] < '0' || s[7] > '4')
                return -1;
            zone = s[7] - '0';
        }
        i = end + 1;
    }
    return zone;
}

// TRUE when a part of the path 'name' can be a short (8.3) name the system made: "PACKAG~1.0", "AB12CD~1". The changes are reported
// under the name the program used, so such an entry can be known under its long name as well
inline bool SalZoneHasShortName(const std::wstring& name)
{
    for (size_t i = 0; i < name.size();)
    {
        size_t end = name.find(L'\\', i);
        if (end == std::wstring::npos)
            end = name.size();
        size_t dot = name.find(L'.', i);
        if (dot > end)
            dot = end;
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

class CSalZoneWatch
{
public:
    CSalZoneWatch() : Folder(INVALID_HANDLE_VALUE), Io(NULL), Seen(NULL), Thread(NULL), Lost(true), Active(false), NoMemory(false), From(0), VolumeID(0), FileID(0) {}
    ~CSalZoneWatch() { Close(); }
    CSalZoneWatch(const CSalZoneWatch&) = delete;
    CSalZoneWatch& operator=(const CSalZoneWatch&) = delete;

    // call before the program runs. Does nothing when the mark is empty or the volume of 'dir' cannot hold marks.
    // 'mark' must live until Finish. 'bufferSize' 0 = the usual one
    void Start(const WCHAR* dir, const WCHAR* archive, const CSalZoneMark* mark, DWORD bufferSize = 0)
    {
        if (mark->IsEmpty())
            return;
        // plain path: the caller gives the exact form
        Folder = CreateFileW(dir, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        if (Folder != INVALID_HANDLE_VALUE && SalZoneVolumeHasNoStreams(Folder))
        {
            Close();
            return;
        }
        try
        {
            Mark = mark;
            Dir = dir;
            if (!Dir.empty() && Dir.back() != L'\\')
                Dir += L'\\';
            // plain path: the caller gives the exact form
            HANDLE h = CreateFileW(archive, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
            BY_HANDLE_FILE_INFORMATION info;
            if (h != INVALID_HANDLE_VALUE)
            {
                if (GetFileInformationByHandle(h, &info))
                {
                    VolumeID = info.dwVolumeSerialNumber;
                    FileID = IdOf(info);
                }
                CloseHandle(h);
            }
            LONGLONG now;
            if (!FolderTime(NULL, &now))
                GetSystemTimeAsFileTime((FILETIME*)&now);
            From = now;
            Active = true;
            Lost = false;
            if (bufferSize == 0)
                bufferSize = IsNetwork() ? SAL_ZONE_WATCH_BUFFER_NET : SAL_ZONE_WATCH_BUFFER;
            Buffer.resize(bufferSize / sizeof(LONGLONG));
            Io = CreateEventW(NULL, TRUE, FALSE, NULL);
            Seen = CreateEventW(NULL, TRUE, FALSE, NULL);
            swprintf_s(LastName, L"~tc%08X%08X.tmp", GetCurrentProcessId(), GetTickCount());
            // the first call decides the size of the system's buffer; from now on nothing is missed
            if (Folder == INVALID_HANDLE_VALUE || Io == NULL || Seen == NULL || !Read(true) ||
                (Thread = (HANDLE)_beginthreadex(NULL, 0, ThreadProc, this, 0, NULL)) == NULL)
                Lost = true;
        }
        catch (const std::bad_alloc&)
        {
            NoMemory = !Active; // nothing is known of the folder: Finish says so
            Active = Lost = true;
        }
    }

    // call after the program has ended, however it ended: marks what it wrote. Returns the number of files and folders
    // it could not do, '*firstErr' the first error
    int Finish(DWORD* firstErr)
    {
        *firstErr = ERROR_SUCCESS;
        if (!Active)
            return 0;
        Active = false;
        int failed = 0;
        if (NoMemory)
        {
            Fail(ERROR_NOT_ENOUGH_MEMORY, &failed, firstErr);
            Close();
            return failed;
        }
        // a file of our own: once its change is reported, all the earlier ones are; and the folder's time at the end
        LONGLONG to = MAXLONGLONG;
        try
        {
            if (!FolderTime(LastName, &to))
                Lost = true;
        }
        catch (const std::bad_alloc&)
        {
            Lost = true;
        }
        if (Thread != NULL && !Lost && WaitForSingleObject(Seen, 5000) != WAIT_OBJECT_0)
            Lost = true;
        StopThread();
        try
        {
            if (Lost)
                MarkChanged(Dir, to, &failed, firstErr);
            else
            {
                for (const auto& change : Changes)
                {
                    MarkEntry(change.first, change.second, to, &failed, firstErr);
                }
            }
        }
        catch (const std::bad_alloc&)
        {
            Fail(ERROR_NOT_ENOUGH_MEMORY, &failed, firstErr);
        }
        Close();
        return failed;
    }

    bool HasLost() const { return Lost; } // for the tests: the folder was searched

private:
    static ULONGLONG IdOf(const BY_HANDLE_FILE_INFORMATION& info) { return (ULONGLONG)info.nFileIndexHigh << 32 | info.nFileIndexLow; }

    static void Fail(DWORD err, int* failed, DWORD* firstErr)
    {
        if ((*failed)++ == 0)
            *firstErr = err;
    }

    bool IsNetwork() const
    {
        FILE_REMOTE_PROTOCOL_INFO info;
        return GetFileInformationByHandleEx(Folder, FileRemoteProtocolInfo, &info, sizeof(info)) != FALSE;
    }

    // the time by the clock of the folder's volume (a server has its own): the change time of a file made and deleted there
    bool FolderTime(const WCHAR* name, LONGLONG* time) const
    {
        WCHAR own[50];
        if (name == NULL)
        {
            swprintf_s(own, L"~tc%08X%08X.tm0", GetCurrentProcessId(), GetTickCount());
            name = own;
        }
        // plain path: the caller gives the exact form
        HANDLE h = CreateFileW((Dir + name).c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_NEW,
                               FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        FILE_BASIC_INFO info;
        bool ok = GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof(info)) && info.ChangeTime.QuadPart != 0;
        CloseHandle(h);
        if (ok)
            *time = info.ChangeTime.QuadPart;
        return ok;
    }

    // 'first' = the call that decides whether the disk gives the file numbers
    bool Read(bool first)
    {
        const DWORD what = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE |
                           FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION;
        DWORD size = (DWORD)(Buffer.size() * sizeof(LONGLONG));
        memset(&Ov, 0, sizeof(Ov));
        Ov.hEvent = Io;
        if (Extended) // with the file numbers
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
            DWORD size;
            if (!GetOverlappedResult(Folder, &Ov, &size, TRUE))
            {
                Lost = true; // ERROR_NOTIFY_ENUM_DIR: the changes did not fit; ERROR_OPERATION_ABORTED: StopThread, or somebody else
                break;
            }
            if (size == 0 || !Store()) // 0: the changes did not fit
            {
                Lost = true;
                break;
            }
            if (WaitForSingleObject(Seen, 0) == WAIT_OBJECT_0)
                break;
            if (!Read(false))
            {
                Lost = true;
                break;
            }
        }
        SetEvent(Seen); // nobody waits in vain
    }

    bool Store()
    {
        try
        {
            const BYTE* p = (const BYTE*)Buffer.data();
            for (;;)
            {
                const FILE_NOTIFY_INFORMATION* info = (const FILE_NOTIFY_INFORMATION*)p; // both start with the offset and the action
                const FILE_NOTIFY_EXTENDED_INFORMATION* infoEx = (const FILE_NOTIFY_EXTENDED_INFORMATION*)p;
                std::wstring name(Extended ? infoEx->FileName : info->FileName, (Extended ? infoEx->FileNameLength : info->FileNameLength) / sizeof(WCHAR));
                LONGLONG id = Extended ? infoEx->FileId.QuadPart : 0;
                if (_wcsicmp(name.c_str(), LastName) == 0)
                {
                    SetEvent(Seen);
                    break;
                }
                if (SalZoneHasShortName(name))
                    return false; // known under another name, perhaps: the folder is searched
                switch (info->Action)
                {
                case FILE_ACTION_MODIFIED:
                    Changes.emplace(name, false); // a new one stays new
                    Moved = false;
                    break;

                case FILE_ACTION_REMOVED:
                    Take(name, id);
                    MovedID = id;
                    Moved = true;
                    break;

                case FILE_ACTION_RENAMED_OLD_NAME:
                {
                    // a change of letter case only is reported as removed, old name, new name: what was known was taken with the first
                    auto gone = Gone.find(id);
                    if (gone == Gone.end() || gone->second.Name != name || IsBelowNewFolder(name))
                        Take(name, id);
                    else if (IsKnown(name)) // it was back meanwhile, or somebody wrote to it just now: the folder is searched
                        return false;
                    Moved = false;
                    break;
                }

                case FILE_ACTION_RENAMED_NEW_NAME:
                    Put(name, id);
                    Moved = false;
                    break;

                case FILE_ACTION_ADDED:
                    // a move to another folder is reported as removed and added, one right after the other; without the
                    // file number that is taken for a new entry
                    if (Moved && id != 0 && id == MovedID)
                        Put(name, id);
                    else
                    {
                        Gone.erase(id);
                        Changes[name] = true;
                    }
                    Moved = false;
                    break;
                }
                if (info->NextEntryOffset == 0)
                    break;
                p += info->NextEntryOffset;
            }
            return true;
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
    }

    // the entry 'name' with the file number 'id' (0 = not known) is no longer there: what is known of it and of all below it goes
    // to 'Gone' - it may be a move or a rename. An entry nothing is known of was there before the start
    void Take(const std::wstring& name, LONGLONG id)
    {
        CGone& gone = Gone[id];
        gone.Name = name;
        gone.Known.clear();
        auto entry = Changes.find(name);
        if (entry != Changes.end())
        {
            // also one that only something changed in, in a new folder
            gone.Known.push_back(std::make_pair(std::wstring(), entry->second || IsBelowNewFolder(name)));
            Changes.erase(entry);
        }
        else if (IsBelowNewFolder(name))
            gone.Known.push_back(std::make_pair(std::wstring(), true));
        const std::wstring below = name + L'\\';
        for (auto i = Changes.lower_bound(below); i != Changes.end() && i->first.compare(0, below.size(), below) == 0; i = Changes.erase(i))
            gone.Known.push_back(std::make_pair(i->first.substr(name.size()), i->second));
    }

    // and it is there under the name 'name', not new when it was not; an entry nobody saw go is new
    void Put(const std::wstring& name, LONGLONG id)
    {
        auto gone = Gone.find(id);
        if (gone == Gone.end())
        {
            Changes[name] = true;
            return;
        }
        Changes.erase(name);
        for (const auto& i : gone->second.Known)
            Changes[name + i.first] = i.second;
        Gone.erase(gone);
    }

    void StopThread()
    {
        if (Thread == NULL)
            return;
        if (WaitForSingleObject(Thread, 0) != WAIT_OBJECT_0)
        {
            do // the thread may be just between two calls
                CancelIoEx(Folder, NULL);
            while (WaitForSingleObject(Thread, 20) != WAIT_OBJECT_0);
        }
        CloseHandle(Thread);
        Thread = NULL;
    }

    void Close()
    {
        Active = false;
        StopThread();
        if (Folder != INVALID_HANDLE_VALUE)
        {
            DWORD size; // a call without a thread: the system writes to 'Buffer' until it has ended
            if (Io != NULL && Buffer.size() > 0 && CancelIoEx(Folder, NULL))
                GetOverlappedResult(Folder, &Ov, &size, TRUE);
            CloseHandle(Folder);
        }
        if (Io != NULL)
            CloseHandle(Io);
        if (Seen != NULL)
            CloseHandle(Seen);
        Folder = INVALID_HANDLE_VALUE;
        Io = Seen = NULL;
    }

    // TRUE when something is known of 'name' or of what is below it
    bool IsKnown(const std::wstring& name) const
    {
        const std::wstring below = name + L'\\';
        auto i = Changes.lower_bound(below);
        return Changes.count(name) != 0 || i != Changes.end() && i->first.compare(0, below.size(), below) == 0;
    }

    // TRUE when a folder above 'name' is new: it is searched whole
    bool IsBelowNewFolder(const std::wstring& name) const
    {
        for (size_t pos = name.rfind(L'\\'); pos != std::wstring::npos && pos > 0; pos = name.rfind(L'\\', pos - 1))
        {
            auto above = Changes.find(name.substr(0, pos));
            if (above != Changes.end() && above->second)
                return true;
        }
        return false;
    }

    void MarkEntry(const std::wstring& name, bool isNew, LONGLONG to, int* failed, DWORD* firstErr)
    {
        std::wstring path = Dir + name;
        WIN32_FIND_DATAW data;
        // plain path: made of the exact form
        HANDLE find = FindFirstFileW(path.c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND) // gone meanwhile
                Fail(err, failed, firstErr);
            return;
        }
        FindClose(find);
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(data.dwReserved0))
            return; // a link: what it leads to was not unpacked here
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            MarkOne(path, failed, firstErr);
        else if (isNew && !IsBelowNewFolder(name)) // else only something in it has changed, which is reported by itself
            MarkChanged(path + L'\\', to, failed, firstErr);
    }

    // the zone of the mark the file has; -1 when it has none, a damaged one or one that cannot be read
    static int OwnZone(const std::wstring& path)
    {
        // plain path: made of the exact form
        HANDLE h = CreateFileW((path + L":Zone.Identifier").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                               OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return -1;
        char text[4096];
        DWORD size = 0;
        BOOL ok = ReadFile(h, text, sizeof(text), &size, NULL); // a longer one is replaced
        CloseHandle(h);
        return ok && size < sizeof(text) ? SalZoneOfValidText(text, size) : -1;
    }

    void MarkOne(const std::wstring& path, int* failed, DWORD* firstErr)
    {
        // the mark of another download that ended here meanwhile, or the one we have just given; first: it can run out of memory
        bool strict = OwnZone(path) >= SalZoneOfText(Mark->Data(), Mark->GetSize());
        // plain path: made of the exact form
        HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        DWORD err = ERROR_SUCCESS;
        if (file == INVALID_HANDLE_VALUE)
            err = GetLastError();
        else
        {
            BY_HANDLE_FILE_INFORMATION info;
            if (!strict && (FileID == 0 || !GetFileInformationByHandle(file, &info) || info.dwVolumeSerialNumber != VolumeID || IdOf(info) != FileID))
                err = SalZoneMarkFile(file, path.c_str(), *Mark, true);
            CloseHandle(file);
        }
        if (err != ERROR_SUCCESS && err != ERROR_NOT_SUPPORTED && err != ERROR_FILE_NOT_FOUND)
            Fail(err, failed, firstErr);
    }

    // marks the files below 'dir' (with a backslash at its end) that changed from the start until 'to'
    void MarkChanged(const std::wstring& dir, LONGLONG to, int* failed, DWORD* firstErr)
    {
        std::vector<std::wstring> todo(1, dir);
        std::vector<LONGLONG> buffer(8192);
        while (!todo.empty())
        {
            std::wstring folder = std::move(todo.back());
            todo.pop_back();
            // plain path: made of the exact form
            HANDLE h = CreateFileW(folder.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS, NULL);
            if (h == INVALID_HANDLE_VALUE)
            {
                Fail(GetLastError(), failed, firstErr);
                continue;
            }
            std::vector<std::wstring> files; // marked when the folder is read: that changes it
            while (GetFileInformationByHandleEx(h, FileFullDirectoryInfo, buffer.data(), (DWORD)(buffer.size() * sizeof(LONGLONG))))
            {
                const BYTE* p = (const BYTE*)buffer.data();
                for (;;)
                {
                    const FILE_FULL_DIR_INFO* info = (const FILE_FULL_DIR_INFO*)p;
                    std::wstring name(info->FileName, info->FileNameLength / sizeof(WCHAR));
                    bool link = (info->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(info->EaSize); // the tag
                    if (name != L"." && name != L".." && !link)
                    {
                        if (info->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                        {
                            if ((info->FileAttributes & FILE_ATTRIBUTE_RECALL_ON_OPEN) == 0) // a cloud folder nobody has opened yet
                                todo.push_back(folder + name + L'\\');
                        }
                        else if (info->ChangeTime.QuadPart >= From && info->ChangeTime.QuadPart <= to)
                            files.push_back(folder + name);
                    }
                    if (info->NextEntryOffset == 0)
                        break;
                    p += info->NextEntryOffset;
                }
            }
            DWORD err = GetLastError();
            CloseHandle(h);
            if (err != ERROR_NO_MORE_FILES)
                Fail(err, failed, firstErr);
            for (const std::wstring& file : files)
                MarkOne(file, failed, firstErr);
        }
    }

    std::wstring Dir; // with a backslash at its end
    const CSalZoneMark* Mark = NULL;
    std::map<std::wstring, bool> Changes; // below 'Dir': TRUE = a new entry, FALSE = written to. The thread's until it ends
    struct CGone
    {
        std::wstring Name;                                // the name it had
        std::vector<std::pair<std::wstring, bool>> Known; // of it (an empty name) and of what is below it, as in 'Changes'
    };
    std::map<LONGLONG, CGone> Gone; // the entries that are no longer there, by the file number (several threads can rename and
                                    // delete at once); without the numbers the last one, under 0
    bool Moved = false;             // the last change: the entry with the number 'MovedID' was removed
    LONGLONG MovedID = 0;
    std::vector<LONGLONG> Buffer;
    bool Extended = true; // the changes are FILE_NOTIFY_EXTENDED_INFORMATION
    OVERLAPPED Ov = {0};
    WCHAR LastName[50] = {0};
    HANDLE Folder;
    HANDLE Io;
    HANDLE Seen; // the change of 'LastName' was reported, or the thread has ended
    HANDLE Thread;
    volatile bool Lost; // the watch cannot tell
    bool Active;
    bool NoMemory; // Start could not even remember the folder
    LONGLONG From;
    DWORD VolumeID; // of the archive
    ULONGLONG FileID;
};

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
// wrote it. The archive itself never gets it.
//
// All paths are in the exact form ("\\?\"). Header-only; saltests checks it (TestZoneWatch555).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "salzonemark.h"

#define SAL_ZONE_WATCH_BUFFER (1024 * 1024)
#define SAL_ZONE_WATCH_BUFFER_NET (64 * 1024) // the most a network folder takes

class CSalZoneWatch
{
public:
    CSalZoneWatch() : Folder(INVALID_HANDLE_VALUE), Io(NULL), Seen(NULL), Thread(NULL), Lost(true), Active(false), From(0), VolumeID(0), FileID(0) {}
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
            Buffer.resize(bufferSize / sizeof(DWORD));
            Io = CreateEventW(NULL, TRUE, FALSE, NULL);
            Seen = CreateEventW(NULL, TRUE, FALSE, NULL);
            swprintf_s(LastName, L"~tc%08X%08X.tmp", GetCurrentProcessId(), GetTickCount());
            // the first call decides the size of the system's buffer; from now on nothing is missed
            if (Folder == INVALID_HANDLE_VALUE || Io == NULL || Seen == NULL || !Read() ||
                (Thread = (HANDLE)_beginthreadex(NULL, 0, ThreadProc, this, 0, NULL)) == NULL)
                Lost = true;
        }
        catch (const std::bad_alloc&)
        {
            Lost = true;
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
        // a file of our own: once its change is reported, all the earlier ones are; and the folder's time at the end
        LONGLONG to = MAXLONGLONG;
        if (!FolderTime(LastName, &to))
            Lost = true;
        if (Thread != NULL && !Lost && WaitForSingleObject(Seen, 5000) != WAIT_OBJECT_0)
            Lost = true;
        StopThread();
        int failed = 0;
        try
        {
            if (Lost)
                MarkChanged(Dir, to, &failed, firstErr);
            else
            {
                for (const auto& change : Changes)
                {
                    if (!IsBelowNewFolder(change.first))
                        MarkEntry(Dir + change.first, change.second, to, &failed, firstErr);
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

    bool Read()
    {
        memset(&Ov, 0, sizeof(Ov));
        Ov.hEvent = Io;
        return ReadDirectoryChangesW(Folder, Buffer.data(), (DWORD)(Buffer.size() * sizeof(DWORD)), TRUE,
                                     FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE |
                                         FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION,
                                     NULL, &Ov, NULL) != FALSE;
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
                if (GetLastError() != ERROR_OPERATION_ABORTED)
                    Lost = true; // ERROR_NOTIFY_ENUM_DIR: the changes did not fit
                break;
            }
            if (size == 0 || !Store()) // 0: the changes did not fit
            {
                Lost = true;
                break;
            }
            if (WaitForSingleObject(Seen, 0) == WAIT_OBJECT_0)
                break;
            if (!Read())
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
                const FILE_NOTIFY_INFORMATION* info = (const FILE_NOTIFY_INFORMATION*)p;
                std::wstring name(info->FileName, info->FileNameLength / sizeof(WCHAR));
                if (_wcsicmp(name.c_str(), LastName) == 0)
                {
                    SetEvent(Seen);
                    break;
                }
                bool added = info->Action == FILE_ACTION_ADDED || info->Action == FILE_ACTION_RENAMED_NEW_NAME;
                if (added || info->Action == FILE_ACTION_MODIFIED)
                {
                    bool& isNew = Changes[name];
                    isNew = isNew || added;
                }
                else
                    Changes.erase(name); // it is no longer there under this name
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

    void MarkEntry(const std::wstring& path, bool isNew, LONGLONG to, int* failed, DWORD* firstErr)
    {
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
        else if (isNew) // else only something in it has changed, which is reported by itself
            MarkChanged(path + L'\\', to, failed, firstErr);
    }

    void MarkOne(const std::wstring& path, int* failed, DWORD* firstErr)
    {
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
            if (FileID == 0 || !GetFileInformationByHandle(file, &info) || info.dwVolumeSerialNumber != VolumeID || IdOf(info) != FileID)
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
    std::unordered_map<std::wstring, bool> Changes; // below 'Dir': TRUE = a new entry, FALSE = written to. The thread's until it ends
    std::vector<DWORD> Buffer;
    OVERLAPPED Ov = {0};
    WCHAR LastName[50] = {0};
    HANDLE Folder;
    HANDLE Io;
    HANDLE Seen; // the change of 'LastName' was reported, or the thread has ended
    HANDLE Thread;
    volatile bool Lost; // the watch cannot tell
    bool Active;
    LONGLONG From;
    DWORD VolumeID; // of the archive
    ULONGLONG FileID;
};

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonework.h
//
// Feature 557: giving the Mark of the Web (salzonemark.h) to many files away from the main thread.
//
//   - CSalZoneProgress: what the window of the program knows of the work: how much is done, what failed, and
//     Cancel, which also ends the calls that wait for a disk or a server that does not answer. Ending such a call can itself
//     take minutes (feature 558: 238 s were measured, a file held on a server), so it is done on threads of its own.
//   - SalZoneParallel: the same work for many items on a few threads (measured: four threads take half of
//     the time over a network, more of them bring nothing).
//   - SalZoneWalk: the files below folders. A loop, not a recursion; links are never entered.
//   - CSalZoneMarker: marks finished files. The archive never gets the mark; a mark a file has already is
//     replaced only by a stricter one, a damaged one always.
//   - CSalZoneRemover: removes a temporary folder of the program by a list made once (feature 559): what was changed or added since stays.
//     Nothing outside of it is entered, changed or deleted.
//   - CSalZoneMadeFolders: the folders made for a target; they go when they are still the same and empty.
//
// All paths are in the exact form ("\\?\"). Header-only; checked by saltests (mark558_tests.inc, clean559_tests.inc).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <algorithm>
#include <functional>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "salzonemark.h"

class CSalZoneProgress
{
public:
    CSalZoneProgress() : Cancelled(0), Steps(0), Marked(0), Failed(0), FirstErr(ERROR_SUCCESS) { InitializeSRWLock(&Lock); }
    CSalZoneProgress(const CSalZoneProgress&) = delete;
    CSalZoneProgress& operator=(const CSalZoneProgress&) = delete;

    // ends the work: nothing new is begun and a call that waits for an answer returns. Never waits itself. To be called again until the
    // work has ended: a thread can begin its work only now, and there can be no memory for the thread that ends its calls
    void Cancel()
    {
        InterlockedExchange(&Cancelled, 1);
        AcquireSRWLockShared(&Lock);
        for (const std::shared_ptr<CWorker>& worker : Workers)
        {
            if (InterlockedCompareExchange(&worker->Stopping, 1, 0) != 0)
                continue;
            std::shared_ptr<CWorker>* param = NULL;
            try
            {
                param = new std::shared_ptr<CWorker>(worker);
            }
            catch (const std::bad_alloc&)
            {
            }
            HANDLE thread = param != NULL ? (HANDLE)_beginthreadex(NULL, 64 * 1024, StopCalls, param, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL) : NULL;
            if (thread != NULL)
                CloseHandle(thread);
            else
            {
                delete param;
                InterlockedExchange(&worker->Stopping, 0);
            }
        }
        ReleaseSRWLockShared(&Lock);
    }
    bool IsCancelled() const { return ReadAcquire(&Cancelled) != 0; }

    LONG GetSteps() const { return ReadAcquire(&Steps); } // moves while the work goes on
    int GetMarked() const { return ReadAcquire(&Marked); }
    int GetFailed() const { return ReadAcquire(&Failed); }

    // the first file or folder that could not be done
    DWORD GetFirst(std::wstring* path)
    {
        AcquireSRWLockShared(&Lock);
        DWORD err = FirstErr;
        try
        {
            if (path != NULL)
                *path = FirstPath;
        }
        catch (const std::bad_alloc&)
        {
        }
        ReleaseSRWLockShared(&Lock);
        return err;
    }

    void Step()
    {
        InterlockedIncrement(&Steps);
        InterlockedIncrement(&AllSteps);
    }
    static LONG GetAllSteps() { return ReadAcquire(&AllSteps); } // of every work of the program

    void Done()
    {
        InterlockedIncrement(&Marked);
        Step();
    }

    void Fail(DWORD err, const WCHAR* path)
    {
        Step();
        if (IsCancelled())
            return; // it ended because of that
        if (InterlockedIncrement(&Failed) != 1)
            return;
        AcquireSRWLockExclusive(&Lock);
        FirstErr = err;
        try
        {
            FirstPath = path;
        }
        catch (const std::bad_alloc&)
        {
        }
        ReleaseSRWLockExclusive(&Lock);
    }

private:
    struct CWorker // a thread that does the work
    {
        HANDLE Thread;
        volatile LONG Stopping; // a thread ends its calls
        volatile LONG Calling;  // it is just doing so
        volatile LONG Gone;     // the worker has no more of them

        CWorker(HANDLE thread) : Thread(thread), Stopping(0), Calling(0), Gone(0) {}
        ~CWorker() { CloseHandle(Thread); }
        CWorker(const CWorker&) = delete;
        CWorker& operator=(const CWorker&) = delete;
    };

    // ends the calls of one worker until it has none
    static unsigned __stdcall StopCalls(void* param)
    {
        std::unique_ptr<std::shared_ptr<CWorker>> worker((std::shared_ptr<CWorker>*)param);
        while (!ReadAcquire(&(*worker)->Gone))
        {
            InterlockedExchange(&(*worker)->Calling, 1);
            if (InterlockedCompareExchange(&(*worker)->Gone, 0, 0) == 0)
                CancelSynchronousIo((*worker)->Thread);
            InterlockedExchange(&(*worker)->Calling, 0);
            Sleep(20); // it can be just before such a call
        }
        return 0;
    }

public:
    // on the stack of a thread that does the work: its calls can be ended by Cancel
    class CThread
    {
    public:
        CThread(CSalZoneProgress& progress) : Progress(progress)
        {
            HANDLE thread = OpenThread(THREAD_TERMINATE, FALSE, GetCurrentThreadId());
            if (thread == NULL)
                return;
            try
            {
                Worker = std::make_shared<CWorker>(thread);
            }
            catch (const std::bad_alloc&)
            {
                CloseHandle(thread);
                return;
            }
            AcquireSRWLockExclusive(&Progress.Lock);
            try
            {
                Progress.Workers.push_back(Worker);
            }
            catch (const std::bad_alloc&)
            {
                Worker.reset();
            }
            ReleaseSRWLockExclusive(&Progress.Lock);
        }
        ~CThread()
        {
            if (!Worker)
                return;
            InterlockedExchange(&Worker->Gone, 1);
            while (ReadAcquire(&Worker->Calling)) // else it would end a call of what this thread does next
                Sleep(1);
            AcquireSRWLockExclusive(&Progress.Lock);
            Progress.Workers.erase(std::remove(Progress.Workers.begin(), Progress.Workers.end(), Worker), Progress.Workers.end());
            ReleaseSRWLockExclusive(&Progress.Lock);
        }
        CThread(const CThread&) = delete;
        CThread& operator=(const CThread&) = delete;

    private:
        CSalZoneProgress& Progress;
        std::shared_ptr<CWorker> Worker;
    };

private:
    volatile LONG Cancelled;
    volatile LONG Steps;
    static inline volatile LONG AllSteps = 0;
    volatile LONG Marked;
    volatile LONG Failed;
    SRWLOCK Lock; // of what follows
    DWORD FirstErr;
    std::wstring FirstPath;
    std::vector<std::shared_ptr<CWorker>> Workers;
};

#define SAL_ZONE_MARK_THREADS 4
#define SAL_ZONE_WALK_THREADS 8

// calls work(i) for every i below 'count', on up to 'threads' threads and this one; returns when all is done or the work was
// cancelled. An item there is no memory for is a failed one
template <class CWork>
void SalZoneParallel(CSalZoneProgress& progress, size_t count, int threads, CWork& work)
{
    struct CShared
    {
        CSalZoneProgress& Progress;
        CWork& Work;
        LONG64 Count;
        volatile LONG64 Next;

        void Run()
        {
            while (!Progress.IsCancelled())
            {
                LONG64 i = InterlockedIncrement64(&Next) - 1;
                if (i >= Count)
                    break;
                try
                {
                    Work((size_t)i);
                }
                catch (const std::bad_alloc&)
                {
                    Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, L"");
                }
            }
        }

        static unsigned __stdcall Body(void* param)
        {
            CShared* shared = (CShared*)param;
            CSalZoneProgress::CThread thread(shared->Progress);
            shared->Run();
            return 0;
        }
    } shared = {progress, work, (LONG64)count, 0};

    HANDLE handles[16];
    DWORD n = 0;
    while (n + 1 < (DWORD)threads && n + 1 < count && n < _countof(handles))
    {
        HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, CShared::Body, &shared, 0, NULL);
        if (thread == NULL)
            break; // the others do it
        handles[n++] = thread;
    }
    shared.Run();
    if (n > 0)
        WaitForMultipleObjects(n, handles, TRUE, INFINITE);
    for (DWORD i = 0; i < n; i++)
        CloseHandle(handles[i]);
}

// a file number of 64 bits, 0 = not known: ReFS says -1 when it does not fit
inline ULONGLONG SalZoneKnownId(ULONGLONG id) { return id == ~0ULL ? 0 : id; }

inline bool SalZoneIsGone(DWORD err) { return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND; }

// TRUE when 'path' is the folder 'dir' (with a backslash at its end) or something below it
inline bool SalZoneIsBelow(const std::wstring& path, const std::wstring& dir)
{
    size_t len = dir.size();
    if (len > 0 && path.size() + 1 == len)
        len--;
    return len > 0 && path.size() >= len && CompareStringOrdinal(path.c_str(), (int)len, dir.c_str(), (int)len, TRUE) == CSTR_EQUAL;
}

// TRUE for the attributes and the tag of a link: a junction, a symbolic link, a mounted volume; also of one a server tells no tag of
inline bool SalZoneIsLink(DWORD attributes, DWORD tag)
{
    return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && (tag == 0 || IsReparseTagNameSurrogate(tag));
}

inline std::wstring SalZoneWithSlash(std::wstring path)
{
    if (!path.empty() && path.back() != L'\\')
        path += L'\\';
    return path;
}

// the root of the disk, of the mounted volume or of the share 'path' is on, with a backslash at the end; "" when it cannot be told
inline std::wstring SalZoneVolumeRoot(const std::wstring& path)
{
    std::vector<WCHAR> root(path.size() + 10);
    // plain path: the caller gives the exact form
    return GetVolumePathNameW(path.c_str(), root.data(), (DWORD)root.size()) ? SalZoneWithSlash(root.data()) : std::wstring();
}

// TRUE unless the open file or folder is on a local disk
inline bool SalZoneIsNetwork(HANDLE file)
{
    FILE_REMOTE_PROTOCOL_INFO info;
    return GetFileInformationByHandleEx(file, FileRemoteProtocolInfo, &info, sizeof(info)) || GetLastError() != ERROR_INVALID_PARAMETER;
}

// where Windows says the open file or folder is, without a backslash at its end (a whole disk has it); "" when it cannot be told
inline std::wstring SalZoneRealPath(HANDLE h, bool compareOnly = false)
{
    for (DWORD form : {FILE_NAME_NORMALIZED | VOLUME_NAME_DOS, FILE_NAME_OPENED | VOLUME_NAME_DOS, // some servers know only the second
                       FILE_NAME_NORMALIZED | VOLUME_NAME_NT})                                     // and disks of some drivers only the third
    {
        if ((form & VOLUME_NAME_NT) && !compareOnly)
            continue;
        DWORD size = GetFinalPathNameByHandleW(h, NULL, 0, form);
        if (size == 0)
            continue;
        std::wstring path(size, 0);
        size = GetFinalPathNameByHandleW(h, &path[0], size, form);
        if (size == 0 || size >= path.size())
            continue;
        path.resize(size);
        return path;
    }
    return std::wstring();
}

// TRUE when the file or folder belongs to somebody else: what the user cannot write to there was not written by a program the user has
// just run. In doubt FALSE, so on a server for an owner that is not of the user's domain: the server can know this user as somebody else
inline bool SalZoneIsOthers(const std::wstring& path)
{
    // plain path: made of the exact form
    HANDLE h = CreateFileW(path.c_str(), READ_CONTROL, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_ACCESS_DENIED; // the owner may always read who owns it
    LONGLONG data[512];
    DWORD size;
    PSID owner = NULL;
    BOOL defaulted;
    const bool network = SalZoneIsNetwork(h);
    bool others = GetKernelObjectSecurity(h, OWNER_SECURITY_INFORMATION, (PSECURITY_DESCRIPTOR)data, sizeof(data), &size) &&
                  GetSecurityDescriptorOwner((PSECURITY_DESCRIPTOR)data, &owner, &defaulted) && owner != NULL;
    CloseHandle(h);
    if (!others)
        return false;
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;
    for (TOKEN_INFORMATION_CLASS what : {TokenUser, TokenOwner}) // both begin with the SID
    {
        LONGLONG own[64];
        BOOL same;
        if (!GetTokenInformation(token, what, own, sizeof(own), &size) || EqualSid(*(PSID*)own, owner))
            others = false;
        else if (network && what == TokenUser && (!EqualDomainSid(*(PSID*)own, owner, &same) || !same))
            others = false;
    }
    CloseHandle(token);
    return others;
}

struct CSalZoneWalkRule
{
    bool AllFiles = false;          // every file; else those changed since 'From'
    LONGLONG From = MAXLONGLONG;    // no end of the time: a scanner can have touched a file since, that must not cost it the mark
    std::vector<std::wstring> Skip; // folders that are not entered, with a backslash at the end
    std::wstring Within;            // the folders given are entered only when they are folders, no links, and really below this one ("" = they are entered as they are)
};

// adds the files below the folders 'dirs' (each with a backslash at its end) to 'files'. A folder that
// cannot be listed is a failed one only when something can have been put there: 'AllFiles', one of 'dirs' or one that changed
inline void SalZoneWalk(CSalZoneProgress& progress, const std::vector<std::wstring>& dirs, const CSalZoneWalkRule& rule, std::vector<std::wstring>& files)
{
    struct CFolder
    {
        std::wstring Path;
        bool Changed;
        bool Root;  // it is entered also when it is a link
        bool Check; // that it is in 'rule.Within'
    };
    std::vector<CFolder> level;
    for (const std::wstring& dir : dirs)
        level.push_back({dir, true, rule.Within.empty(), !rule.Within.empty()});
    SRWLOCK lock = SRWLOCK_INIT;
    while (!level.empty() && !progress.IsCancelled())
    {
        std::vector<CFolder> next;
        auto work = [&](size_t i)
        {
            const CFolder& folder = level[i];
            // plain path: the caller gives the exact form
            HANDLE h = CreateFileW((folder.Root ? folder.Path : folder.Path.substr(0, folder.Path.size() - 1)).c_str(), FILE_LIST_DIRECTORY,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | (folder.Root ? 0 : FILE_FLAG_OPEN_REPARSE_POINT), NULL);
            FILE_ATTRIBUTE_TAG_INFO tag;
            if (h != INVALID_HANDLE_VALUE && !folder.Root && GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) &&
                (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != FILE_ATTRIBUTE_DIRECTORY)
            {
                CloseHandle(h);
                if ((tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || SalZoneIsLink(tag.FileAttributes, tag.ReparseTag))
                    return; // a file, or put there since the folder above was listed
                // a folder of a cloud and the like
                // plain path: the caller gives the exact form
                h = CreateFileW(folder.Path.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
            }
            if (h == INVALID_HANDLE_VALUE)
            {
                DWORD err = GetLastError();
                if (folder.Changed && !SalZoneIsGone(err) && (rule.AllFiles || folder.Root || err != ERROR_ACCESS_DENIED || !SalZoneIsOthers(folder.Path)))
                    progress.Fail(err, folder.Path.c_str());
                return;
            }
            struct CHolder // closed also when there is no memory
            {
                HANDLE H;
                ~CHolder() { CloseHandle(H); }
            } holder = {h};
            if (folder.Check)
            {
                const std::wstring real = SalZoneRealPath(h);
                if (!real.empty() && !SalZoneIsBelow(real, rule.Within))
                    return; // a folder above it became a link
            }
            std::vector<LONGLONG> buffer(8192);
            std::vector<std::wstring> here;
            std::vector<CFolder> below;
            while (!progress.IsCancelled() &&
                   GetFileInformationByHandleEx(h, FileFullDirectoryInfo, buffer.data(), (DWORD)(buffer.size() * sizeof(LONGLONG))))
            {
                const BYTE* p = (const BYTE*)buffer.data();
                for (;;)
                {
                    const FILE_FULL_DIR_INFO* info = (const FILE_FULL_DIR_INFO*)p;
                    std::wstring name(info->FileName, info->FileNameLength / sizeof(WCHAR));
                    if (name != L"." && name != L"..")
                    {
                        bool isDir = (info->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                        bool changed = info->ChangeTime.QuadPart >= rule.From;
                        std::wstring path = folder.Path + name;
                        if (SalZoneIsLink(info->FileAttributes, info->EaSize)) // the tag
                            ;                                                  // it leads to another place
                        else if (!isDir)
                        {
                            if (rule.AllFiles || changed)
                                here.push_back(std::move(path));
                        }
                        else if (rule.AllFiles || (info->FileAttributes & FILE_ATTRIBUTE_RECALL_ON_OPEN) == 0) // a cloud folder nobody has opened yet
                        {
                            path += L'\\';
                            if (std::none_of(rule.Skip.begin(), rule.Skip.end(), [&](const std::wstring& skip)
                                             { return SalZoneIsBelow(path, skip); }))
                                below.push_back({std::move(path), rule.AllFiles || changed, false, false});
                        }
                    }
                    if (info->NextEntryOffset == 0)
                        break;
                    p += info->NextEntryOffset;
                }
            }
            DWORD err = GetLastError();
            progress.Step();
            if (err != ERROR_NO_MORE_FILES && folder.Changed && !progress.IsCancelled())
                progress.Fail(err, folder.Path.c_str());
            if (here.empty() && below.empty())
                return;
            struct CLock
            {
                SRWLOCK* L;
                CLock(SRWLOCK* l) : L(l) { AcquireSRWLockExclusive(L); }
                ~CLock() { ReleaseSRWLockExclusive(L); }
            } locked(&lock);
            for (std::wstring& file : here)
                files.push_back(std::move(file));
            for (CFolder& path : below)
                next.push_back(std::move(path));
        };
        SalZoneParallel(progress, level.size(), level.size() < 16 ? 1 : SAL_ZONE_WALK_THREADS, work);
        level = std::move(next);
    }
}

class CSalZoneMarker
{
public:
    CSalZoneMarker(CSalZoneProgress& progress, const CSalZoneMark& mark) : Progress(progress), Mark(mark), Zone(SalZoneOfText(mark.Data(), mark.GetSize())), VolumeID(0), FileID(0) {}
    CSalZoneMarker(const CSalZoneMarker&) = delete;
    CSalZoneMarker& operator=(const CSalZoneMarker&) = delete;

    // remembers the archive, before the program runs that may write to it or replace it
    void SetArchive(const WCHAR* archive)
    {
        // plain path: the caller gives the exact form
        HANDLE h = CreateFileW(archive, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return;
        BY_HANDLE_FILE_INFORMATION info;
        if (GetFileInformationByHandle(h, &info))
        {
            VolumeID = info.dwVolumeSerialNumber;
            FileID = IdOf(info);
        }
        CloseHandle(h);
    }

    // marks the files, each once, also when it comes again in another call (from one thread only). 'files' is put in order. 'shared':
    // other programs write there too, so a file of another user that cannot be marked is not a failed one. 'within': a file is marked only
    // when its folder really is below this one, not when a folder above it became a link ("" = not asked)
    void MarkFiles(std::vector<std::wstring>& files, bool shared = false, const std::wstring& within = std::wstring())
    {
        std::sort(files.begin(), files.end());
        files.erase(std::remove_if(files.begin(), files.end(), [&](const std::wstring& path)
                                   { return !Known.insert(path).second; }),
                    files.end());
        const size_t part = 64; // files of one folder stand side by side: the volume is asked once for them
        auto work = [&](size_t i)
        {
            CFolder folder;
            for (size_t j = i * part; j < files.size() && j < (i + 1) * part && !Progress.IsCancelled(); j++)
            {
                try
                {
                    MarkFile(files[j], folder, shared, within);
                }
                catch (const std::bad_alloc&)
                {
                    Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, files[j].c_str());
                }
            }
        };
        SalZoneParallel(Progress, (files.size() + part - 1) / part, SAL_ZONE_MARK_THREADS, work);
    }

private:
    struct CHolder
    {
        HANDLE H;
        ~CHolder() { CloseHandle(H); }
    };

    struct CFolder // what is known of the folder of the last file
    {
        std::wstring Path;
        bool HasStreams = false;
        bool HasArchive = false; // it is on the volume of the archive
        bool IsOut = false;      // it is not where it should be
    };

    static ULONGLONG IdOf(const BY_HANDLE_FILE_INFORMATION& info) { return SalZoneKnownId((ULONGLONG)info.nFileIndexHigh << 32 | info.nFileIndexLow); }

    bool IsArchive(const std::wstring& path) const // for one that cannot be opened for writing
    {
        // plain path: made of the exact form
        HANDLE h = FileID == 0 ? INVALID_HANDLE_VALUE : CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        BY_HANDLE_FILE_INFORMATION info;
        bool is = GetFileInformationByHandle(h, &info) && info.dwVolumeSerialNumber == VolumeID && IdOf(info) == FileID;
        CloseHandle(h);
        return is;
    }

    static bool IsFolder(const std::wstring& path)
    {
        // plain path: made of the exact form
        const DWORD attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    static bool IsReallyBelow(const std::wstring& folder, const std::wstring& within)
    {
        // plain path: made of the exact form
        HANDLE h = CreateFileW(folder.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return true; // the files are asked
        CHolder holder = {h};
        const std::wstring real = SalZoneRealPath(h);
        return real.empty() || SalZoneIsBelow(real, within);
    }

    void MarkFile(const std::wstring& path, CFolder& folder, bool shared, const std::wstring& within)
    {
        // plain path: made of the exact form
        HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                                  OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (!SalZoneIsGone(err) && !(shared && err == ERROR_ACCESS_DENIED && (IsFolder(path) || SalZoneIsOthers(path))) && !IsArchive(path))
                Progress.Fail(err, path.c_str());
            return;
        }
        CHolder holder = {file};

        size_t len = path.rfind(L'\\') + 1;
        if (folder.Path.size() != len || path.compare(0, len, folder.Path) != 0)
        {
            DWORD flags = 0, serial = 0;
            BOOL ok = GetVolumeInformationByHandleW(file, NULL, 0, &serial, NULL, &flags, NULL, 0);
            folder.HasStreams = !ok || (flags & FILE_NAMED_STREAMS) != 0;
            folder.HasArchive = FileID != 0 && (!ok || serial == VolumeID);
            folder.Path = path.substr(0, len);
            folder.IsOut = !within.empty() && !IsReallyBelow(folder.Path, within);
        }
        if (!folder.HasStreams || folder.IsOut)
            return; // the disk cannot hold a mark: nothing is wrong
        BY_HANDLE_FILE_INFORMATION info;
        bool known = GetFileInformationByHandle(file, &info) != FALSE;
        if (known && folder.HasArchive && info.dwVolumeSerialNumber == VolumeID && IdOf(info) == FileID)
            return;
        bool alone = known && info.nNumberOfLinks <= 1;
        if (!alone) // two threads at one file under two names would put back what the other one has changed for a while
            AcquireSRWLockExclusive(&SameFile);
        DWORD err = SalZoneMarkFile(file, path.c_str(), Mark, true, true, Zone);
        if (!alone)
            ReleaseSRWLockExclusive(&SameFile);
        if (err == ERROR_SUCCESS)
            Progress.Done();
        else if (err != ERROR_NOT_SUPPORTED && !SalZoneIsGone(err) && !(shared && err == ERROR_ACCESS_DENIED && SalZoneIsOthers(path)))
            Progress.Fail(err, path.c_str());
    }

    CSalZoneProgress& Progress;
    const CSalZoneMark& Mark;
    int Zone;
    DWORD VolumeID; // of the archive
    ULONGLONG FileID;
    std::set<std::wstring> Known; // files that had their turn
    SRWLOCK SameFile = SRWLOCK_INIT;
};

// TRUE when the open item is a folder and no link of any kind
inline bool SalZoneIsRealFolder(HANDLE h)
{
    FILE_ATTRIBUTE_TAG_INFO tag;
    return GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) &&
           (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY;
}

// opens the item itself, never what a link leads to, and only when Windows says it is in the folder 'root' (where that is, with a
// backslash at its end) or is that folder. INVALID_HANDLE_VALUE = not there, not allowed, or elsewhere
inline HANDLE SalZoneOpenBelow(const std::wstring& path, DWORD access, const std::wstring& root, DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)
{
    // plain path: made of the exact form
    HANDLE h = CreateFileW(path.c_str(), access | FILE_READ_ATTRIBUTES, share, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return h;
    bool below = false;
    try
    {
        below = SalZoneIsBelow(SalZoneRealPath(h, true), root);
    }
    catch (const std::bad_alloc&)
    {
        CloseHandle(h);
        throw;
    }
    if (!below)
    {
        CloseHandle(h);
        SetLastError(ERROR_INVALID_NAME); // it is not gone
        return INVALID_HANDLE_VALUE;
    }
    return h;
}

// the number of a file or folder on its volume
class CSalZoneNumber
{
public:
    bool Read(HANDLE h)
    {
        // the headers have it only for Windows 8 and newer, the program is compiled for an older one
        const FILE_INFO_BY_HANDLE_CLASS fileIdInfo = (FILE_INFO_BY_HANDLE_CLASS)18; // FileIdInfo
        memset(&Data, 0, sizeof(Data));
        Long = GetFileInformationByHandleEx(h, fileIdInfo, &Data, sizeof(Data)) != FALSE && IsKnown();
        BY_HANDLE_FILE_INFORMATION info;
        if (!Long && GetFileInformationByHandle(h, &info)) // some servers know only this one
        {
            Data.Volume = info.dwVolumeSerialNumber;
            Data.Number[0] = SalZoneKnownId((ULONGLONG)info.nFileIndexHigh << 32 | info.nFileIndexLow);
            Data.Number[1] = 0;
        }
        return IsKnown();
    }
    bool IsKnown() const { return (Data.Number[0] | Data.Number[1]) != 0; }
    bool operator==(const CSalZoneNumber& other) const { return Long == other.Long && memcmp(&Data, &other.Data, sizeof(Data)) == 0; }

    // opens the folder with this number; 'hint' = anything on its volume. Not over a network
    HANDLE Open(HANDLE hint) const
    {
        struct // FILE_ID_DESCRIPTOR of Windows 8 and newer
        {
            DWORD Size;
            DWORD Type;
            ULONGLONG Number[2];
        } id = {sizeof(id), Long ? 2u : 0u, {Data.Number[0], Data.Number[1]}}; // ExtendedFileIdType, FileIdType
        return OpenFileById(hint, (LPFILE_ID_DESCRIPTOR)&id, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, FILE_FLAG_BACKUP_SEMANTICS);
    }

private:
    struct
    {
        ULONGLONG Volume;
        ULONGLONG Number[2];
    } Data = {0};
    bool Long = false;
};

// TRUE = programs of 'processes' have the file open, and no other one. Windows tells it for a file of a server too: what is open on this computer
inline bool SalZoneIsHeldOnlyBy(HANDLE h, const std::vector<DWORD>& processes)
{
    // of winternl.h and newer headers: FileProcessIdsUsingFileInformation
    typedef LONG(WINAPI * FQuery)(HANDLE, void* status, void* info, ULONG size, int kind);
    static const FQuery query = (FQuery)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationFile");
    ULONG_PTR status[2], info[65] = {0}; // the number of processes and their ids
    if (query == NULL || query(h, status, info, sizeof(info), 47) != 0)
        return false;
    const ULONG count = min((ULONG)info[0], (ULONG)_countof(info) - 1);
    for (ULONG i = 0; i < count; i++)
    {
        if (std::find(processes.begin(), processes.end(), (DWORD)info[i + 1]) == processes.end())
            return false;
    }
    return count > 0;
}

// one thing in the temporary folder, as it was when the program that made it had ended
struct CSalZoneItem
{
    std::wstring Name; // below the temporary folder; a folder has a backslash at the end
    CSalZoneNumber Number;
    LONGLONG Size = 0, Created = 0, Written = 0, Changed = 0;
    DWORD Names = 0; // hard links
    bool ReadOnly = false;
    bool Held = false;  // the program, and nobody else, had it open when it was told to end
    bool Known = false; // the rest was read
    bool Done = false;  // it is gone, or it is not ours any more

    CSalZoneItem(const std::wstring& name) : Name(name) {}

    void Read(HANDLE h)
    {
        BY_HANDLE_FILE_INFORMATION info;
        FILE_BASIC_INFO basic;
        Known = GetFileInformationByHandle(h, &info) != FALSE && GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof(basic)) != FALSE;
        if (!Known)
            return;
        Number.Read(h);
        Size = (LONGLONG)info.nFileSizeHigh << 32 | info.nFileSizeLow;
        Created = basic.CreationTime.QuadPart;
        Written = basic.LastWriteTime.QuadPart;
        Changed = NoChangeTime ? 0 : basic.ChangeTime.QuadPart;
        Names = info.nNumberOfLinks;
        ReadOnly = (info.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
    }

    // a file nobody has changed. The change time cannot be set by usual programs; it also moves when another name of the same file goes
    bool IsSame(const CSalZoneItem& now) const
    {
        return Known && now.Known && Number == now.Number && Size == now.Size && Created == now.Created && Written == now.Written &&
               (Changed == now.Changed || Names != now.Names);
    }
    bool HasTimesOf(const CSalZoneItem& other) const { return Size == other.Size && Created == other.Created && Written == other.Written; }

    static inline bool NoChangeTime = false; // for the tests: as on FAT and exFAT
};

inline LONGLONG SalZoneNow()
{
    LONGLONG now;
    GetSystemTimeAsFileTime((FILETIME*)&now);
    return now;
}

#define SAL_ZONE_END_DOUBT 10000000LL // one second: the last files of a program can get a time a little later than its end

#define SAL_ZONE_END_SEEN 100000000LL // ten seconds: when nobody has looked for so long, what came last can be of a user

// when the program that wrote to the temporary folder ended; the times are of the disk
struct CSalZoneEnd
{
    LONGLONG Until = 0; // it was told to end or has ended: what is newer is not ours; 0 = just now
    LONGLONG Start = 0; // before it ran; some programs give whole seconds to what they make
    LONGLONG Clock = 0; // the time of the disk minus the time here
    // a program that is told to end does so only when its last call to a slow disk or a silent server is done: it still ran at 'Ran', was gone at 'Gone'
    LONGLONG Ran = 0;
    LONGLONG Gone = 0;

    bool IsPassed() const { return SalZoneNow() + Clock > Until; }
    // it has come or was changed after Until, or that cannot be told: FAT has no change time
    bool IsLater(const CSalZoneItem& item) const { return Until != 0 && (item.Changed == 0 ? item.Created > Until || IsPassed() : item.Changed > Until); }
    bool IsNew(const CSalZoneItem& item) const { return Until != 0 && item.Created > Until; }
    bool IsLastCall(LONGLONG time) const { return Until != 0 && Ran != 0 && Gone > Until && time >= Ran - SAL_ZONE_END_DOUBT && time <= Gone + SAL_ZONE_END_DOUBT; }
};

// the time the disk or server that holds the folder 'dir' (without a backslash at the end) gives to a change made now
inline LONGLONG SalZoneDiskTime(const std::wstring& dir)
{
    FILE_BASIC_INFO info = {0};
    // plain path: the caller gives the exact form
    HANDLE h = CreateFileW(dir.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        FILE_BASIC_INFO set = {0}; // the times stay but that of the change, which is now
        const bool ok = GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof(info)) && (set.FileAttributes = info.FileAttributes) != 0 &&
                        SetFileInformationByHandle(h, FileBasicInfo, &set, sizeof(set)) && GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof(info));
        CloseHandle(h);
        if (ok && info.ChangeTime.QuadPart != 0)
            return info.ChangeTime.QuadPart;
    }
    return SalZoneNow(); // a local disk, most likely
}

// marks what the handle has opened to be deleted; closes it. FALSE = it stays
inline bool SalZoneDeleteOpen(HANDLE h)
{
    // the headers have these only for Windows 10 1607 and newer, the program is compiled for an older one
    const FILE_INFO_BY_HANDLE_CLASS dispositionInfoEx = (FILE_INFO_BY_HANDLE_CLASS)21; // FileDispositionInfoEx
    DWORD flags = 0x1 | 0x2 | 0x10;                                                    // DELETE, POSIX_SEMANTICS, IGNORE_READONLY_ATTRIBUTE
    FILE_DISPOSITION_INFO info = {TRUE};
    const bool ok = SetFileInformationByHandle(h, dispositionInfoEx, &flags, sizeof(flags)) || SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof(info));
    CloseHandle(h);
    return ok;
}

// removes a temporary folder of the program. An archive can put links there: a link of any kind goes as a link and is never entered. Every
// item is deleted by the handle that was checked to be the listed one, below the folder; what is in doubt stays
class CSalZoneRemover
{
public:
    CSalZoneRemover(CSalZoneProgress& progress) : Progress(progress) {}

    // when the program that wrote to 'dir' has ended or was told to ('running': its processes that have not ended yet), before its files are used: what comes there
    // later, a folder that is moved there with all its times too, is not ours. Not to the end (cancelled, an error): List decides by the times alone
    void Note(const std::wstring& dir, CSalZoneProgress& progress, const CSalZoneEnd& end, const std::vector<DWORD>& running)
    {
        Noted.clear();
        NotedLater.clear();
        Folders.assign(1, CSalZoneItem(L""));
        if (Listed || !Open(dir, true))
            return;
        // FAT does not tell what was moved here while this reads: at least what is older than the program
        auto old = [&](const CSalZoneItem& item)
        { return item.Changed == 0 && end.Until != 0 && (item.Created > end.Until || item.Created < end.Start && end.IsPassed()); };
        CNoted noted, later;
        std::vector<std::wstring> folders(1);
        std::vector<std::pair<LONGLONG, std::wstring>> files; // when made
        std::vector<LONGLONG> buffer(8192);
        for (size_t i = 0; i < folders.size(); i++)
        {
            const std::wstring below = folders[i];
            CHolder folder = {SalZoneOpenBelow(Without(dir + below), FILE_LIST_DIRECTORY, Root)};
            CSalZoneItem item(L"");
            item.Read(folder.H);
            progress.Step();
            if (!item.Known || progress.IsCancelled())
                return;
            if (i > 0 && (item.Changed != 0 ? end.IsLater(item) : old(item)))
            {
                if (item.Changed != 0) // somebody has moved it here or put something into it, or the last call of the program did
                    later.emplace(below, item);
                continue;
            }
            noted.emplace(below, item);
            const bool whole = ForEach(folder.H, buffer, [&](const std::wstring& name, const CSalZoneItem& entry, bool isFolder)
                                       {
                                           if (isFolder)
                                               folders.push_back(below + name + L'\\');
                                           else if (!old(entry) && (entry.Changed != 0 || end.Until == 0 || entry.Written <= end.Until))
                                           {
                                               noted.emplace(below + name, entry);
                                               if (!running.empty())
                                                   files.emplace_back(entry.Created, below + name);
                                           } });
            if (!whole)
                return;
        }
        // the file it was just writing is one of those made last. A document somebody has open for writing looks the same, so Windows is asked whose it is
        const size_t last = min(files.size(), (size_t)8);
        std::partial_sort(files.begin(), files.begin() + last, files.end(), std::greater<>());
        for (size_t i = 0; i < last && !progress.IsCancelled(); i++)
        {
            CHolder file = {SalZoneOpenBelow(dir + files[i].second, 0, Root)};
            if (file.H == INVALID_HANDLE_VALUE || !SalZoneIsHeldOnlyBy(file.H, running))
                continue;
            CSalZoneItem& held = noted.find(files[i].second)->second;
            held.Read(file.H);
            held.Held = held.Known && held.Number.IsKnown();
        }
        if (!progress.IsCancelled())
        {
            Noted.swap(noted);
            NotedLater.swap(later);
        }
    }

    // finds what is to go in 'dir' (with a backslash at its end), once, when the program that wrote there has ended. FALSE = the folder cannot be opened now.
    // The rule for every case: the table in specs/559-cancel-retry-server/fix-log.md. In doubt a thing stays
    bool List(const std::wstring& dir, const CSalZoneEnd& end = CSalZoneEnd())
    {
        if (Listed)
            return true;
        Folders.assign(1, CSalZoneItem(L""));
        if (!Open(dir, true))
            return false;
        const bool hasNote = !Noted.empty();
        Gone = hasNote && !(Folders[0].Number == Noted.find(L"")->second.Number); // another one stands there now
        if (Gone)
            return false;
        Listed = true;
        std::vector<LONGLONG> buffer(8192);
        std::vector<std::wstring> touched; // folders the last call seems to have changed
        std::vector<CSalZoneItem*> last;   // what it can have done
        std::vector<size_t> empty;         // new empty folders
        for (size_t i = 0; i < Folders.size() && !Progress.IsCancelled(); i++)
        {
            const std::wstring below = Folders[i].Name;
            CHolder folder = {SalZoneOpenBelow(Without(dir + below), FILE_LIST_DIRECTORY, Root)};
            Progress.Step();
            if (folder.H == INVALID_HANDLE_VALUE || !SalZoneIsRealFolder(folder.H))
                continue;
            Folders[i].Read(folder.H);
            const auto noted = Noted.find(below);
            const bool known = i == 0 || noted != Noted.end();
            bool made = false; // a new empty thing is in it
            std::vector<CSalZoneItem> folders, files;
            ForEach(folder.H, buffer, [&](const std::wstring& name, const CSalZoneItem& entry, bool isFolder)
                    {
                        const std::wstring path = isFolder ? below + name + L'\\' : below + name;
                        const bool isNew = end.IsNew(entry) && (isFolder || entry.Size == 0) && end.IsLastCall(entry.Created);
                        made |= isNew;
                        if (!hasNote || !known || isNew || Noted.find(path) != Noted.end() || NotedLater.find(path) != NotedLater.end())
                            (isFolder ? folders : files).emplace_back(path); });
            bool ours = true;
            if (i > 0 && known && hasNote)
                ours = Folders[i].Number == noted->second.Number && Folders[i].Created == noted->second.Created;
            else if (i > 0 && end.IsNew(Folders[i]))
            {
                ours = false;
                if (folders.empty() && files.empty() && end.IsLastCall(Folders[i].Created))
                    empty.push_back(i);
            }
            else if (i > 0 && end.IsLater(Folders[i]))
            {
                // it can be one moved here, and nothing in it would tell; or the last call made something in it
                ours = made && Folders[i].Created >= end.Start && end.IsLastCall(Folders[i].Changed);
                if (ours)
                    touched.push_back(below);
            }
            if (!ours)
            {
                Folders[i].Done = true;
                continue;
            }
            Folders.insert(Folders.end(), folders.begin(), folders.end());
            Items.insert(Items.end(), files.begin(), files.end());
        }
        // from the file itself: a listing can be older than the file
        auto read = [&](size_t i)
        {
            CSalZoneItem& item = Items[i];
            CHolder file = {SalZoneOpenBelow(dir + item.Name, 0, Root)};
            if (file.H != INVALID_HANDLE_VALUE)
                item.Read(file.H);
            item.Done = !item.Known || end.IsLater(item);
            Progress.Step();
            const auto noted = Noted.find(item.Name);
            if (!item.Done || !item.Known || noted == Noted.end())
                return;
            // our own move takes the attribute off a read-only file and gives it back when the file is skipped then; nobody else writes to such a one
            const bool same = item.HasTimesOf(noted->second) && (item.Changed == 0 || item.ReadOnly && noted->second.Changed <= end.Until);
            // the program was writing it, and what is newer than its end is of somebody else
            const LONGLONG changed = item.Changed != 0 ? item.Changed : item.Written;
            item.Held = noted->second.Held && item.Number == noted->second.Number && end.Gone != 0 && end.Gone - end.Ran <= SAL_ZONE_END_SEEN && changed <= end.Gone + SAL_ZONE_END_DOUBT;
            item.Done = !same && !item.Held;
        };
        SalZoneParallel(Progress, Items.size(), SAL_ZONE_MARK_THREADS, read);
        CNoted().swap(Noted);
        CNoted().swap(NotedLater);
        // the program has done one last call at most. What it made then has nothing in it; anything else can be of a user
        for (CSalZoneItem& item : Items)
        {
            if (item.Done && item.Known && end.IsNew(item) && item.Size == 0 && end.IsLastCall(item.Created))
                last.push_back(&item);
        }
        for (size_t i : empty)
            last.push_back(&Folders[i]);
        if (last.size() == 1)
            last[0]->Done = false;
        for (const std::wstring& folder : touched)
        {
            if (last.size() == 1 && last[0]->Name.compare(0, folder.size(), folder) == 0)
                continue;
            for (std::vector<CSalZoneItem>* items : {&Folders, &Items})
            {
                for (CSalZoneItem& item : *items)
                    item.Done |= item.Name.compare(0, folder.size(), folder) == 0;
            }
        }
        return true;
    }

    // removes that from the same folder, which can be at another place by now. FALSE = something can go later: another program holds it
    bool Remove(const std::wstring& dir)
    {
        if (!Listed || !Open(dir, false)) // List has just said why there is no list
            return Gone;
        auto remove = [&](size_t i)
        {
            if (!Items[i].Done)
                Items[i].Done = Delete(dir + Items[i].Name, Items[i]);
            Progress.Step();
        };
        SalZoneParallel(Progress, Items.size(), SAL_ZONE_MARK_THREADS, remove);
        for (size_t i = Folders.size(); i > 0 && !Progress.IsCancelled(); i--)
        {
            if (!Folders[i - 1].Done)
                Folders[i - 1].Done = Delete(Without(dir + Folders[i - 1].Name), Folders[i - 1]);
            Progress.Step();
        }
        return Folders[0].Done;
    }

private:
    struct CHolder
    {
        HANDLE H;
        ~CHolder()
        {
            if (H != INVALID_HANDLE_VALUE)
                CloseHandle(H);
        }
    };

    typedef std::unordered_map<std::wstring, CSalZoneItem> CNoted; // by the name, as in CSalZoneItem

    static std::wstring Without(const std::wstring& dir) { return dir.substr(0, dir.size() - 1); } // the backslash at the end

    // what is in the folder 'h': each(name, times and size, is it a folder); FALSE = not all of it
    template <class F>
    static bool ForEach(HANDLE h, std::vector<LONGLONG>& buffer, F each)
    {
        while (GetFileInformationByHandleEx(h, FileFullDirectoryInfo, buffer.data(), (DWORD)(buffer.size() * sizeof(LONGLONG))))
        {
            const BYTE* p = (const BYTE*)buffer.data();
            for (;;)
            {
                const FILE_FULL_DIR_INFO* info = (const FILE_FULL_DIR_INFO*)p;
                const std::wstring name(info->FileName, info->FileNameLength / sizeof(WCHAR));
                CSalZoneItem entry(L"");
                entry.Size = info->EndOfFile.QuadPart;
                entry.Created = info->CreationTime.QuadPart;
                entry.Written = info->LastWriteTime.QuadPart;
                entry.Changed = CSalZoneItem::NoChangeTime ? 0 : info->ChangeTime.QuadPart;
                if (name != L"." && name != L"..")
                    each(name, entry, (info->FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY);
                if (info->NextEntryOffset == 0)
                    break;
                p += info->NextEntryOffset;
            }
        }
        return GetLastError() == ERROR_NO_MORE_FILES;
    }

    // finds out where the folder is; FALSE when it cannot be opened or it is not the listed one ('first': then it is to be listed), 'Gone' = for good
    bool Open(const std::wstring& dir, bool first)
    {
        Gone = false;
        Root.clear();
        // plain path: the caller gives the exact form
        CHolder top = {CreateFileW(Without(dir).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL)};
        if (top.H == INVALID_HANDLE_VALUE)
        {
            Gone = SalZoneIsGone(GetLastError());
            return false;
        }
        CSalZoneItem now(L"");
        now.Read(top.H);
        if (!now.Known)
            return false;
        Gone = !SalZoneIsRealFolder(top.H) || !first && !(Listed && now.Number == Folders[0].Number);
        if (Gone)
            return false;
        if (first)
            Folders[0] = now;
        Root = SalZoneRealPath(top.H, true);
        if (Root.empty() || Root.back() == L'\\') // not known, or a whole disk
            return false;
        Root += L'\\';
        return true;
    }

    // deletes the file, the link itself or the empty folder when it is still the listed one, whatever stands at its path by now. A read-only one too:
    // without touching its attributes, or, where the disk cannot do that (a server), with them put back by the same handle. FALSE = it can go later
    bool Delete(const std::wstring& path, const CSalZoneItem& item) const
    {
        const bool folder = item.Name.empty() || item.Name.back() == L'\\';
        for (DWORD access : {(DWORD)DELETE, (DWORD)(DELETE | FILE_WRITE_ATTRIBUTES)})
        {
            // a file nobody writes to while it is compared and deleted
            HANDLE h = SalZoneOpenBelow(path, access, Root, FILE_SHARE_READ | FILE_SHARE_DELETE | (folder ? FILE_SHARE_WRITE : 0));
            if (h == INVALID_HANDLE_VALUE)
                return SalZoneIsGone(GetLastError());
            CSalZoneItem now(L"");
            now.Read(h);
            if (folder ? !now.Known || !(now.Number == item.Number) || !SalZoneIsRealFolder(h) : !item.IsSame(now))
            {
                CloseHandle(h);
                return true;
            }
            FILE_BASIC_INFO basic;
            if (access != DELETE && GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof(basic)) && (basic.FileAttributes & FILE_ATTRIBUTE_READONLY))
            {
                FILE_BASIC_INFO set = {0}; // the times stay
                set.FileAttributes = FILE_ATTRIBUTE_NORMAL;
                FILE_DISPOSITION_INFO info = {TRUE};
                bool ok = false;
                if (SetFileInformationByHandle(h, FileBasicInfo, &set, sizeof(set)))
                {
                    ok = SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof(info)) != FALSE;
                    set.FileAttributes = basic.FileAttributes; // the file can have another name elsewhere
                    set.ChangeTime = basic.ChangeTime;         // and it is the same one in the next try
                    SetFileInformationByHandle(h, FileBasicInfo, &set, sizeof(set));
                }
                CloseHandle(h);
                return ok;
            }
            if (SalZoneDeleteOpen(h))
                return true;
        }
        return false;
    }

    CSalZoneProgress& Progress;
    bool Listed = false;
    bool Gone = false;
    std::wstring Root;                 // where the folder is, with a backslash at the end
    std::vector<CSalZoneItem> Folders; // one before those below it; the first one is the folder itself
    std::vector<CSalZoneItem> Items;   // files and links
    CNoted Noted;                      // what was there at the end of the program; empty = not known
    CNoted NotedLater;                 // folders that were changed after the end when the rest was noted: List decides
};

// the folders the program has made for the target of one unpack. One goes only when it is still the same and empty
class CSalZoneMadeFolders
{
public:
    // right after the folder was made; 'path' without a backslash at the end. Any thread
    void Add(const std::wstring& path)
    {
        CSalZoneItem folder(path);
        // plain path: the caller gives the exact form
        HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, Flags, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return;
        folder.Read(h);
        CloseHandle(h);
        if (!folder.Number.IsKnown()) // it could not be told from another one later
            return;
        AcquireSRWLockExclusive(&Lock);
        try
        {
            Folders.push_back(folder);
        }
        catch (const std::bad_alloc&)
        {
        }
        ReleaseSRWLockExclusive(&Lock);
    }

    bool IsEmpty()
    {
        AcquireSRWLockShared(&Lock);
        const bool empty = Folders.empty();
        ReleaseSRWLockShared(&Lock);
        return empty;
    }

    // removes them, those made last first; one that stays keeps those above it
    void Remove(const CSalZoneProgress& progress)
    {
        std::vector<CSalZoneItem> folders;
        AcquireSRWLockExclusive(&Lock);
        folders.swap(Folders);
        ReleaseSRWLockExclusive(&Lock);
        for (size_t i = folders.size(); i > 0; i--)
        {
            for (int tries = 5; !RemoveOne(folders[i - 1]); tries--)
            {
                if (tries == 0 || progress.IsCancelled())
                    return;
                Sleep(100); // what was in it can take a moment to go
            }
        }
    }

private:
    static const DWORD Flags = FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT;

    // FALSE = something is there
    static bool RemoveOne(const CSalZoneItem& folder)
    {
        // plain path: made of the exact form
        HANDLE h = CreateFileW(folder.Name.c_str(), DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, Flags, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return SalZoneIsGone(GetLastError());
        CSalZoneNumber now;
        if (now.Read(h) && now == folder.Number && SalZoneIsRealFolder(h))
            return SalZoneDeleteOpen(h);
        CloseHandle(h);
        return false;
    }

    SRWLOCK Lock = SRWLOCK_INIT;
    std::vector<CSalZoneItem> Folders; // whole paths
};

// gives the mark to every file below the folder 'dir' (with a backslash at its end)
inline void SalZoneMarkFolder(CSalZoneProgress& progress, CSalZoneMarker& marker, const std::wstring& dir)
{
    std::vector<std::wstring> files;
    CSalZoneWalkRule all;
    all.AllFiles = true;
    SalZoneWalk(progress, std::vector<std::wstring>(1, dir), all, files);
    marker.MarkFiles(files);
}

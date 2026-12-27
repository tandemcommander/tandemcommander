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
//     Cancel, which also ends the calls that wait for a disk or a server that does not answer.
//   - SalZoneParallel: the same work for many items on a few threads (measured: four threads take half of
//     the time over a network, more of them bring nothing).
//   - SalZoneWalk: the files and links below folders. A loop, not a recursion; links are never entered.
//   - CSalZoneMarker: marks finished files. The archive never gets the mark; a mark a file has already is
//     replaced only by a stricter one, a damaged one always.
//   - SalZoneRemoveFolder: removes a temporary folder of the program; nothing outside of it is entered, changed or deleted.
//
// All paths are in the exact form ("\\?\"). Header-only; checked by saltests (mark557_tests.inc).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <algorithm>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "salzonemark.h"

class CSalZoneProgress
{
public:
    CSalZoneProgress() : Cancelled(0), Steps(0), Marked(0), Failed(0), FirstErr(ERROR_SUCCESS) { InitializeSRWLock(&Lock); }
    CSalZoneProgress(const CSalZoneProgress&) = delete;
    CSalZoneProgress& operator=(const CSalZoneProgress&) = delete;

    // ends the work: nothing new is begun and a call that waits for an answer returns. Called again until the work has
    // ended: a thread can be just before such a call
    void Cancel()
    {
        InterlockedExchange(&Cancelled, 1);
        AcquireSRWLockShared(&Lock);
        for (HANDLE thread : Threads)
            CancelSynchronousIo(thread);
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

    // on the stack of a thread that does the work: its calls can be ended by Cancel
    class CThread
    {
    public:
        CThread(CSalZoneProgress& progress) : Progress(progress), Thread(OpenThread(THREAD_TERMINATE, FALSE, GetCurrentThreadId()))
        {
            if (Thread == NULL)
                return;
            AcquireSRWLockExclusive(&Progress.Lock);
            bool ok = true;
            try
            {
                Progress.Threads.push_back(Thread);
            }
            catch (const std::bad_alloc&)
            {
                ok = false;
            }
            ReleaseSRWLockExclusive(&Progress.Lock);
            if (!ok)
            {
                CloseHandle(Thread);
                Thread = NULL;
            }
        }
        ~CThread()
        {
            if (Thread == NULL)
                return;
            AcquireSRWLockExclusive(&Progress.Lock);
            for (size_t i = 0; i < Progress.Threads.size(); i++)
            {
                if (Progress.Threads[i] == Thread)
                {
                    Progress.Threads.erase(Progress.Threads.begin() + i);
                    break;
                }
            }
            ReleaseSRWLockExclusive(&Progress.Lock);
            CloseHandle(Thread);
        }
        CThread(const CThread&) = delete;
        CThread& operator=(const CThread&) = delete;

    private:
        CSalZoneProgress& Progress;
        HANDLE Thread;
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
    std::vector<HANDLE> Threads;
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
// just run. In doubt FALSE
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
    bool unknown = false;
    FILE_REMOTE_PROTOCOL_INFO remote;
    bool network = GetFileInformationByHandleEx(h, FileRemoteProtocolInfo, &remote, sizeof(remote)) || GetLastError() != ERROR_INVALID_PARAMETER;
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
            network = false, unknown = true; // a user of the server itself, its administrators, a user of Unix: that can be this one
    }
    CloseHandle(token);
    if (others && unknown)
    {
        // then it is of others only when the user may not make files there
        // plain path: made of the exact form
        h = CreateFileW(path.substr(0, path.find_last_of(L'\\', path.size() - 2) + 1).c_str(), FILE_ADD_FILE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        others = h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED;
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
    return others;
}

// when the folder was changed; the list of the folder above can tell an older time. 0 = cannot be told
inline LONGLONG SalZoneChangeTime(const std::wstring& path)
{
    // plain path: the caller gives the exact form
    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    FILE_BASIC_INFO info;
    LONGLONG time = h != INVALID_HANDLE_VALUE && GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof(info)) ? info.ChangeTime.QuadPart : 0;
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return time;
}

struct CSalZoneWalkRule
{
    bool AllFiles = false; // every file; else those changed from 'From' to 'To' (none when From > To, as here)
    LONGLONG From = MAXLONGLONG;
    LONGLONG To = 0;
    bool Shallow = false; // of the folders right in the first ones only those that changed are entered
    const std::vector<std::wstring>* Except = NULL; // folders that are not entered, with a backslash at the end
};

struct CSalZoneFound
{
    struct CLink
    {
        std::wstring Path;
        bool IsDir;
    };
    std::vector<std::wstring> Files;
    std::vector<CLink> Links;          // junctions, symbolic links, mounted volumes
    std::vector<std::wstring> Folders; // with a backslash at the end, a folder before those below it
};

// what is below the folders 'dirs' (each with a backslash at its end). A folder that cannot be listed is a failed one only when
// something can have been put there: 'AllFiles', one of 'dirs' or one that changed; never when only links are looked for
inline void SalZoneWalk(CSalZoneProgress& progress, const std::vector<std::wstring>& dirs, const CSalZoneWalkRule& rule, CSalZoneFound& found)
{
    struct CFolder
    {
        std::wstring Path;
        bool Changed;
        bool Root; // one of 'dirs': it is entered also when it is a link
    };
    std::vector<CFolder> level;
    for (const std::wstring& dir : dirs)
        level.push_back({dir, rule.AllFiles || rule.From <= rule.To, true}); // else only the links are wanted
    SRWLOCK lock = SRWLOCK_INIT;
    while (!level.empty() && !progress.IsCancelled())
    {
        std::vector<CFolder> next;
        auto work = [&](size_t i)
        {
            const CFolder& folder = level[i];
            // plain path: the caller gives the exact form
            HANDLE h = CreateFileW(folder.Path.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS | (folder.Root ? 0 : FILE_FLAG_OPEN_REPARSE_POINT), NULL);
            FILE_ATTRIBUTE_TAG_INFO tag;
            if (h != INVALID_HANDLE_VALUE && !folder.Root && GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) &&
                (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                CloseHandle(h);
                if (SalZoneIsLink(tag.FileAttributes, tag.ReparseTag))
                    return; // put there since the folder above was listed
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
            std::vector<LONGLONG> buffer(8192);
            CSalZoneFound here;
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
                        bool changed = info->ChangeTime.QuadPart >= rule.From && info->ChangeTime.QuadPart <= rule.To;
                        std::wstring path = folder.Path + name;
                        if (SalZoneIsLink(info->FileAttributes, info->EaSize)) // the tag
                            here.Links.push_back({path, isDir});
                        else if (!isDir)
                        {
                            if (rule.AllFiles || changed)
                                here.Files.push_back(std::move(path));
                        }
                        else if (rule.AllFiles || (info->FileAttributes & FILE_ATTRIBUTE_RECALL_ON_OPEN) == 0) // a cloud folder nobody has opened yet
                        {
                            path += L'\\';
                            bool except = false;
                            for (size_t j = 0; rule.Except != NULL && j < rule.Except->size() && !except; j++)
                                except = SalZoneIsBelow(path, (*rule.Except)[j]);
                            if (!except && rule.Shallow && folder.Root && !changed)
                            {
                                LONGLONG time = SalZoneChangeTime(path);
                                except = time < rule.From || time > rule.To;
                            }
                            if (!except)
                            {
                                here.Folders.push_back(path);
                                below.push_back({std::move(path), rule.AllFiles || changed, false});
                            }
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
            if (here.Files.empty() && here.Links.empty() && below.empty())
                return;
            struct CLock
            {
                SRWLOCK* L;
                CLock(SRWLOCK* l) : L(l) { AcquireSRWLockExclusive(L); }
                ~CLock() { ReleaseSRWLockExclusive(L); }
            } locked(&lock);
            for (std::wstring& file : here.Files)
                found.Files.push_back(std::move(file));
            for (CSalZoneFound::CLink& link : here.Links)
                found.Links.push_back(std::move(link));
            for (std::wstring& path : here.Folders)
                found.Folders.push_back(std::move(path));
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
    // other programs write there too, so a file of another user that cannot be marked is not a failed one
    void MarkFiles(std::vector<std::wstring>& files, bool shared = false)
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
                    MarkFile(files[j], folder, shared);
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
    struct CFolder // what is known of the folder of the last file
    {
        std::wstring Path;
        bool HasStreams = false;
        bool HasArchive = false; // it is on the volume of the archive
    };

    static ULONGLONG IdOf(const BY_HANDLE_FILE_INFORMATION& info) { return (ULONGLONG)info.nFileIndexHigh << 32 | info.nFileIndexLow; }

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

    void MarkFile(const std::wstring& path, CFolder& folder, bool shared)
    {
        // plain path: made of the exact form
        HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                                  OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (!SalZoneIsGone(err) && !(shared && err == ERROR_ACCESS_DENIED && SalZoneIsOthers(path)) && !IsArchive(path))
                Progress.Fail(err, path.c_str());
            return;
        }
        struct CHolder
        {
            HANDLE H;
            ~CHolder() { CloseHandle(H); }
        } holder = {file};

        size_t len = path.rfind(L'\\') + 1;
        if (folder.Path.size() != len || path.compare(0, len, folder.Path) != 0)
        {
            DWORD flags = 0, serial = 0;
            BOOL ok = GetVolumeInformationByHandleW(file, NULL, 0, &serial, NULL, &flags, NULL, 0);
            folder.HasStreams = !ok || (flags & FILE_NAMED_STREAMS) != 0;
            folder.HasArchive = FileID != 0 && (!ok || serial == VolumeID);
            folder.Path = path.substr(0, len);
        }
        if (!folder.HasStreams)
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
inline HANDLE SalZoneOpenBelow(const std::wstring& path, DWORD access, const std::wstring& root)
{
    // plain path: made of the exact form
    HANDLE h = CreateFileW(path.c_str(), access | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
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
        return INVALID_HANDLE_VALUE;
    }
    return h;
}

// deletes the file, the link itself or the empty folder that was opened and checked, whatever stands at its path by now. A read-only one
// too: without touching its attributes, or, where the disk cannot do that (a server), with the attributes put back by the same handle
inline void SalZoneDeleteBelow(const std::wstring& path, const std::wstring& root)
{
    HANDLE h = SalZoneOpenBelow(path, DELETE, root);
    if (h == INVALID_HANDLE_VALUE)
        return;
    // the headers have these only for Windows 10 1607 and newer, the program is compiled for an older one
    const FILE_INFO_BY_HANDLE_CLASS dispositionInfoEx = (FILE_INFO_BY_HANDLE_CLASS)21; // FileDispositionInfoEx
    DWORD flags = 0x1 | 0x2 | 0x10;                                                   // DELETE, POSIX_SEMANTICS, IGNORE_READONLY_ATTRIBUTE
    FILE_DISPOSITION_INFO info = {TRUE};
    BOOL ok = SetFileInformationByHandle(h, dispositionInfoEx, &flags, sizeof(flags)) || SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof(info));
    CloseHandle(h);
    if (ok || (h = SalZoneOpenBelow(path, DELETE | FILE_WRITE_ATTRIBUTES, root)) == INVALID_HANDLE_VALUE)
        return;
    FILE_BASIC_INFO basic;
    if (GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof(basic)) && (basic.FileAttributes & FILE_ATTRIBUTE_READONLY))
    {
        FILE_BASIC_INFO set = {0}; // the times stay
        set.FileAttributes = FILE_ATTRIBUTE_NORMAL;
        if (SetFileInformationByHandle(h, FileBasicInfo, &set, sizeof(set)))
        {
            SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof(info));
            set.FileAttributes = basic.FileAttributes; // the file can have another name elsewhere
            SetFileInformationByHandle(h, FileBasicInfo, &set, sizeof(set));
        }
    }
    CloseHandle(h);
}

// removes the folder 'dir' (with a backslash at its end) of the program and all below it. An archive can put links there: a link of any
// kind goes as a link and is never entered. Every folder is asked again when it is open, and every item is deleted by the handle that was
// checked to be below 'dir'; what is in doubt stays
inline void SalZoneRemoveFolder(CSalZoneProgress& progress, const std::wstring& dir)
{
    struct CHolder
    {
        HANDLE H;
        ~CHolder()
        {
            if (H != INVALID_HANDLE_VALUE)
                CloseHandle(H);
        }
    };
    std::wstring root;
    {
        // plain path: the caller gives the exact form
        CHolder top = {CreateFileW(dir.substr(0, dir.size() - 1).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL)};
        if (top.H == INVALID_HANDLE_VALUE || !SalZoneIsRealFolder(top.H))
            return;
        root = SalZoneRealPath(top.H, true);
    }
    if (root.empty() || root.back() == L'\\') // not known, or a whole disk
        return;
    root += L'\\';

    std::vector<std::wstring> folders(1, dir), items; // the folders with a backslash at the end, one before those below it
    std::vector<LONGLONG> buffer(8192);
    for (size_t i = 0; i < folders.size() && !progress.IsCancelled(); i++)
    {
        CHolder folder = {SalZoneOpenBelow(folders[i].substr(0, folders[i].size() - 1), FILE_LIST_DIRECTORY, root)};
        progress.Step();
        if (folder.H == INVALID_HANDLE_VALUE || !SalZoneIsRealFolder(folder.H))
            continue;
        while (GetFileInformationByHandleEx(folder.H, FileFullDirectoryInfo, buffer.data(), (DWORD)(buffer.size() * sizeof(LONGLONG))))
        {
            const BYTE* p = (const BYTE*)buffer.data();
            for (;;)
            {
                const FILE_FULL_DIR_INFO* info = (const FILE_FULL_DIR_INFO*)p;
                std::wstring name(info->FileName, info->FileNameLength / sizeof(WCHAR));
                if (name != L"." && name != L"..")
                {
                    if ((info->FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY)
                        folders.push_back(folders[i] + name + L'\\');
                    else
                        items.push_back(folders[i] + name);
                }
                if (info->NextEntryOffset == 0)
                    break;
                p += info->NextEntryOffset;
            }
        }
    }
    auto remove = [&](size_t i)
    {
        SalZoneDeleteBelow(items[i], root);
        progress.Step();
    };
    SalZoneParallel(progress, items.size(), SAL_ZONE_MARK_THREADS, remove);
    for (size_t i = folders.size(); i > 0 && !progress.IsCancelled(); i--)
    {
        SalZoneDeleteBelow(folders[i - 1].substr(0, folders[i - 1].size() - 1), root);
        progress.Step();
    }
}

// gives the mark to every file below the folder 'dir' (with a backslash at its end)
inline void SalZoneMarkFolder(CSalZoneProgress& progress, CSalZoneMarker& marker, const std::wstring& dir)
{
    CSalZoneFound found;
    CSalZoneWalkRule all;
    all.AllFiles = true;
    SalZoneWalk(progress, std::vector<std::wstring>(1, dir), all, found);
    marker.MarkFiles(found.Files);
}

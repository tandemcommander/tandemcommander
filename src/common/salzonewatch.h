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
// wrote it. A file that was there and was only renamed or moved (a backup the program makes) does not;
// only the search, also that of a new folder it was moved into, cannot tell this one. In doubt (a short
// name, an order of changes that says too little, a rename whose new name is not reported - ReFS does
// that when only the letter case changes) the folder is searched.
//
// Feature 557: the watch only says what changed, the marking is the work of salzonework.h. Not the folder is watched but the whole
// disk or share it is on, and only what happens in the places asked for is kept: an open folder cannot be renamed by its parent, so
// a script that puts the old version of a folder aside would fail. The root of a disk is in nobody's way, and one watch does for any
// number of places. A place that is renamed or moved is followed; what stands there afterwards is new. What was written in a place and
// moved out of it is followed too, but not to another disk (that is a copy) nor into the folders of the system, of programs, of their data
// and of temporary files; ReFS and servers give no file numbers, there only when no other change was reported in between and the name
// stayed. What comes to a place from where not all that was written to it is known is new, also when it was in a place before or has a
// followed file in it: it is searched by the time.
//
// On a local disk nothing is made in the folder: a read that stays pending means that all changes were read, and the time is the
// system's. A server reports the changes later and has a clock of its own: a file made and deleted there tells both, and the time of
// the folder is put back.
//
// All paths are in the exact form ("\\?\"). Header-only; saltests checks it (TestZoneWatch555).
//
//*****************************************************************************

#include <windows.h>
#include <process.h>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "salzonework.h"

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

#define SAL_ZONE_CLOCK_DOUBT (5 * 60 * 10000000LL) // a server that does not tell its time: a domain lets the clocks differ by 5 minutes

inline LONGLONG SalZoneNow()
{
    LONGLONG now;
    GetSystemTimeAsFileTime((FILETIME*)&now);
    return now;
}

// TRUE unless the open file or folder is on a local disk
inline bool SalZoneIsNetwork(HANDLE file)
{
    FILE_REMOTE_PROTOCOL_INFO info;
    return file != INVALID_HANDLE_VALUE &&
           (GetFileInformationByHandleEx(file, FileRemoteProtocolInfo, &info, sizeof(info)) || GetLastError() != ERROR_INVALID_PARAMETER);
}

// the time by the clock of the server the folder 'dir' (with a backslash at its end) is on: the change time of a file made and
// deleted there. 'name' NULL = any name. The time of the folder stays. 'error' (may be NULL) = why the file cannot be made
inline bool SalZoneServerTime(const std::wstring& dir, const WCHAR* name, LONGLONG* time, DWORD* error = NULL)
{
    WCHAR own[50];
    if (name == NULL)
    {
        swprintf_s(own, L"~tc%08X%08X.tm0", GetCurrentProcessId(), GetTickCount());
        name = own;
    }
    std::wstring path = dir + name;
    // plain path: the caller gives the exact form
    HANDLE folder = CreateFileW(dir.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    FILE_BASIC_INFO was, back = {0};
    bool known = folder != INVALID_HANDLE_VALUE && GetFileInformationByHandleEx(folder, FileBasicInfo, &was, sizeof(was));
    // plain path: made of the exact form
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (error != NULL)
        *error = h == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
    bool ok = false;
    if (h != INVALID_HANDLE_VALUE)
    {
        FILE_BASIC_INFO info;
        ok = GetFileInformationByHandleEx(h, FileBasicInfo, &info, sizeof(info)) && info.ChangeTime.QuadPart != 0;
        CloseHandle(h);
        if (ok)
            *time = info.ChangeTime.QuadPart;
        back.LastWriteTime = was.LastWriteTime;
        if (known)
            SetFileInformationByHandle(folder, FileBasicInfo, &back, sizeof(back));
    }
    if (folder != INVALID_HANDLE_VALUE)
        CloseHandle(folder);
    return ok;
}

// TRUE for the errors that say the user may not write there, so a program the user runs cannot either
inline bool SalZoneIsDenied(DWORD err) { return err == ERROR_ACCESS_DENIED || err == ERROR_WRITE_PROTECT || err == ERROR_NETWORK_ACCESS_DENIED; }

class CSalZoneWatch
{
public:
    struct CPlace
    {
        std::wstring Dir; // where Windows says it is, with a backslash at the end
        bool Deep;        // else only what is made right in it, and in the folders made there
        bool All;         // also what is in the folders of 'Outs'
        bool Named = false; // a path the program was given that is a file or was not there: it can be a file by now, or still not be there
    };

    bool HasNumbers() const { return Extended; } // the changes come with the file numbers

    static inline bool NoNumbers = false; // for the tests: as on ReFS and on servers

    CSalZoneWatch() : Folder(INVALID_HANDLE_VALUE), Io(NULL), Seen(NULL), Quit(NULL), Thread(NULL), Lost(true), Active(false), Network(false), ReadOnly(false), Reads(0), From(0) {}
    ~CSalZoneWatch() { Close(); }
    CSalZoneWatch(const CSalZoneWatch&) = delete;
    CSalZoneWatch& operator=(const CSalZoneWatch&) = delete;

    // the folder to be watched for the place 'dir' (with a backslash at its end): the highest one above it on the same volume that the
    // user may list. 'dir' itself when there is none
    static std::wstring GetBase(const std::wstring& dir)
    {
        DWORD volume = 0, above;
        bool known = VolumeOf(dir, 0, &volume);
        size_t end = 0; // of the root: "\\?\D:\", "\\?\UNC\server\share\"
        int parts = dir.compare(0, 8, L"\\\\?\\UNC\\") == 0 ? 6 : 4;
        for (int i = 0; i < parts && end != std::wstring::npos; i++)
            end = dir.find(L'\\', end) == std::wstring::npos ? std::wstring::npos : dir.find(L'\\', end) + 1;
        for (; known && end != std::wstring::npos && end < dir.size(); end = dir.find(L'\\', end) + 1)
        {
            if (VolumeOf(dir.substr(0, end), FILE_LIST_DIRECTORY, &above) && above == volume)
                return dir.substr(0, end);
        }
        return dir;
    }

    // call before the program runs, on a thread that lives until Stop (the system ends the calls of a thread with it). 'base': of GetBase, the same for all
    // 'places'. 'outs': folders whose changes are not wanted, unless a place is in them; 'temp': never ("" = none). Throws std::bad_alloc.
    // 'bufferSize' 0 = the usual one
    void Start(const std::wstring& base, const std::vector<CPlace>& places, const std::vector<std::wstring>& outs, const std::wstring& temp, DWORD bufferSize = 0)
    {
        Base = base;
        Places = places;
        Outs = outs;
        Temp = temp;
        // plain path: the caller gives the exact form
        Folder = CreateFileW(Base.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        std::vector<WCHAR> root(Base.size() + 10);
        // plain path: the caller gives the exact form
        Whole = GetVolumePathNameW(Base.c_str(), root.data(), (DWORD)root.size()) && _wcsicmp(root.data(), Base.c_str()) == 0;
        Network = Folder != INVALID_HANDLE_VALUE ? SalZoneIsNetwork(Folder) : Base.compare(0, 8, L"\\\\?\\UNC\\") == 0;
        From = SalZoneNow();
        if (Network && !AskTime(NULL, &From, &ReadOnly))
            From -= SAL_ZONE_CLOCK_DOUBT;
        Active = true;
        if (bufferSize == 0)
            bufferSize = Network ? SAL_ZONE_WATCH_BUFFER_NET : SAL_ZONE_WATCH_BUFFER;
        Buffer.resize(bufferSize / sizeof(LONGLONG));
        Io = CreateEventW(NULL, TRUE, FALSE, NULL);
        Seen = CreateEventW(NULL, TRUE, FALSE, NULL);
        Quit = CreateEventW(NULL, TRUE, FALSE, NULL);
        swprintf_s(LastName, L"~tc%08X%08X.tmp", GetCurrentProcessId(), GetTickCount());
        // the first call decides the size of the system's buffer; from now on nothing is missed
        Lost = false;
        if (Folder == INVALID_HANDLE_VALUE || Io == NULL || Seen == NULL || Quit == NULL || !Read(true) ||
            (Thread = (HANDLE)_beginthreadex(NULL, 0, ThreadProc, this, 0, NULL)) == NULL)
            Lost = true;
    }

    // call after the program has ended, however it ended, on the thread of Start: reads the changes to the end
    void Stop(CSalZoneProgress& progress)
    {
        if (!Active)
            return;
        Active = false;
        if (Network)
        {
            // a file of our own: once its change is reported, all the earlier ones are; and the server's time at the end
            try
            {
                LONGLONG now;
                bool denied, told = AskTime(LastName, &now, &denied);
                ReadOnly = !told && ReadOnly && denied;
                if (!told && !ReadOnly)
                    Lost = true;
            }
            catch (const std::bad_alloc&)
            {
                Lost = true;
                ReadOnly = false;
            }
            DWORD wait = WAIT_TIMEOUT;
            if (ReadOnly && !Lost)
            {
                // the user may not write there (an archive on a share of others): searching all of it for a change nobody could make would
                // be long, and would find files of others. The reports of the server are read until none has come for a second
                LONG reads = ReadAcquire(&Reads);
                for (int i = 0, quiet = 0; i < 100 && quiet < 20 && !progress.IsCancelled() && !Lost; i++)
                {
                    Sleep(50);
                    quiet = reads == ReadAcquire(&Reads) ? quiet + 1 : 0;
                    reads = ReadAcquire(&Reads);
                }
                if (!progress.IsCancelled())
                    wait = WAIT_OBJECT_0;
            }
            for (int i = 0; Thread != NULL && !Lost && i < 100 && !progress.IsCancelled() && wait != WAIT_OBJECT_0; i++)
                wait = WaitForSingleObject(Seen, 50);
            if (wait != WAIT_OBJECT_0)
                Lost = true;
        }
        StopThread();
        try
        {
            if (Halves != 0)
            {
                Lost = true;
                // ReFS does not report the new name when only its letter case changes: what was followed is still there
                for (auto gone = Gone.begin(); gone != Gone.end();)
                {
                    const LONGLONG id = gone->first;
                    const std::wstring name = gone->second.Name;
                    const bool open = gone->second.Open;
                    ++gone;
                    if (open)
                        Put(name, id, -1);
                }
            }
            FollowBase();
        }
        catch (const std::bad_alloc&)
        {
            Lost = true;
        }
        Close();
    }

    // after Stop, when nothing was lost: the files that changed, and the new folders (with a backslash at the end), to be searched for
    // files changed since GetFrom(). Throws std::bad_alloc
    void Collect(CSalZoneProgress& progress, std::vector<std::wstring>& files, std::vector<std::wstring>& folders) const
    {
        for (const auto& change : Changes)
        {
            if (progress.IsCancelled())
                break;
            if (change.second.Dir == 1 && !change.second.New) // only something in it has changed, which is reported by itself
                continue;
            std::wstring path = Base + change.first;
            if (change.second.Dir != 0)
            {
                DWORD attributes, tag;
                DWORD err = AttributesOf(path, &attributes, &tag);
                progress.Step();
                if (err != ERROR_SUCCESS)
                {
                    if (!SalZoneIsGone(err) && !(err == ERROR_ACCESS_DENIED && SalZoneIsOthers(path)))
                        progress.Fail(err, path.c_str());
                    continue;
                }
                if (SalZoneIsLink(attributes, tag))
                    continue; // a link: what it leads to was not unpacked here
                if (attributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    if (change.second.New && !IsBelowNewFolder(change.first))
                        folders.push_back(path + L'\\');
                    continue;
                }
            }
            files.push_back(std::move(path));
        }
    }

    // after Stop: TRUE when a folder was moved or renamed in the places, to them or above them. What the watch knows is followed in every
    // order of such changes that was thought of, but the places are searched as well: that does not depend on the order. Throws std::bad_alloc
    bool HasMovedFolders(CSalZoneProgress& progress) const
    {
        for (auto name = Unclear.begin(); name != Unclear.end() && !MovedFolder && !progress.IsCancelled(); ++name)
        {
            DWORD attributes, tag;
            progress.Step();
            if (AttributesOf(Base + *name, &attributes, &tag) == ERROR_SUCCESS && (attributes & FILE_ATTRIBUTE_DIRECTORY))
                return true;
        }
        return MovedFolder;
    }

    // TRUE when every change of the file or folder 'path', and of all below it, is known
    // 'named' FALSE: not in one that is only a name (CPlace::Named)
    bool Covers(const std::wstring& path, bool named = true) const
    {
        const CPlace* place = FindPlace(path, true, named);
        return place != NULL && !IsOut(path, *place);
    }

    const std::wstring& GetBase() const { return Base; }
    // after Stop: with the folders the places are in now when they were renamed
    const std::vector<CPlace>& GetPlaces() const { return Places; }
    bool HasLost() const { return Lost; } // the places have to be searched for files changed since GetFrom()
    LONGLONG GetFrom() const { return From; }

private:
    struct CEntry
    {
        bool New;        // else written to
        signed char Dir; // 1 = a folder, 0 = not, -1 = not known
    };

    struct CGone
    {
        std::wstring Name;                                  // the name it had
        bool Open = false;                                  // renamed, the new name was not reported yet
        bool Seen = false;                                  // IsSeen where it was; else it is new when it comes to a place
        std::vector<std::pair<std::wstring, CEntry>> Known; // of it (an empty name) and of what is below it, as in 'Changes'
        std::vector<CPlace> Places;                         // it is or has; 'Dir' is what follows its name and a backslash
    };

    struct CLock
    {
        SRWLOCK& L;
        CLock(SRWLOCK& l) : L(l) { AcquireSRWLockExclusive(&L); }
        ~CLock() { ReleaseSRWLockExclusive(&L); }
    };

    static bool VolumeOf(const std::wstring& dir, DWORD access, DWORD* volume)
    {
        BY_HANDLE_FILE_INFORMATION info;
        // plain path: the caller gives the exact form
        HANDLE h = CreateFileW(dir.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        bool ok = h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &info);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        if (ok)
            *volume = info.dwVolumeSerialNumber;
        return ok;
    }

    static DWORD AttributesOf(const std::wstring& path, DWORD* attributes, DWORD* tag)
    {
        WIN32_FIND_DATAW data;
        // plain path: made of the exact form
        HANDLE h = FindFirstFileW(path.c_str(), &data);
        if (h != INVALID_HANDLE_VALUE)
        {
            FindClose(h);
            *attributes = data.dwFileAttributes;
            *tag = data.dwReserved0;
            return ERROR_SUCCESS;
        }
        DWORD err = GetLastError();
        if (err != ERROR_ACCESS_DENIED)
            return err;
        // in a folder that may not be listed: asked by itself
        FILE_ATTRIBUTE_TAG_INFO info;
        // plain path: made of the exact form
        h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return GetLastError();
        if (GetFileInformationByHandleEx(h, FileAttributeTagInfo, &info, sizeof(info)))
        {
            *attributes = info.FileAttributes;
            *tag = info.ReparseTag;
            err = ERROR_SUCCESS;
        }
        CloseHandle(h);
        return err;
    }

    // SalZoneServerTime in the first place where the user may make a file; 'denied' = in none
    bool AskTime(const WCHAR* name, LONGLONG* time, bool* denied)
    {
        *denied = true;
        std::vector<std::wstring> dirs; // the thread can add a place meanwhile
        {
            CLock lock(PlacesLock);
            for (const CPlace& place : Places)
                dirs.push_back(place.Dir);
        }
        for (const std::wstring& dir : dirs)
        {
            DWORD err;
            if (SalZoneServerTime(dir, name, time, &err))
            {
                *denied = false;
                return true;
            }
            *denied &= SalZoneIsDenied(err);
        }
        return false;
    }

    // the smallest place the path is in. 'whole': all below the path has to be in it too; 'named' as in Covers
    const CPlace* FindPlace(const std::wstring& path, bool whole = false, bool named = true) const
    {
        const CPlace* found = NULL;
        for (const CPlace& place : Places)
        {
            if ((named || !place.Named) && (found == NULL || place.Dir.size() > found->Dir.size() || place.Dir.size() == found->Dir.size() && place.Deep) && SalZoneIsBelow(path, place.Dir) &&
                (place.Deep || !whole && (path.size() < place.Dir.size() || path.find(L'\\', place.Dir.size()) == std::wstring::npos)))
                found = &place;
        }
        return found;
    }

    bool IsTemp(const std::wstring& path) const { return !Temp.empty() && SalZoneIsBelow(path, Temp); }

    // TRUE in the target, of which nothing is left out, whichever other place in it the path is in
    bool IsInAll(const std::wstring& path) const
    {
        return std::any_of(Places.begin(), Places.end(), [&](const CPlace& place)
                           { return place.All && place.Deep && SalZoneIsBelow(path, place.Dir); });
    }

    // TRUE for a path of 'place' whose changes are not wanted
    bool IsOut(const std::wstring& path, const CPlace& place) const
    {
        if (IsTemp(path))
            return true;
        for (size_t i = 0; !place.All && i < Outs.size() && !IsInAll(path); i++)
        {
            if (Outs[i].size() > place.Dir.size() && SalZoneIsBelow(path, Outs[i]))
                return true;
        }
        return false;
    }

    // TRUE when the changes of 'name' are wanted
    bool IsWanted(const std::wstring& name) const
    {
        const std::wstring path = Base + name;
        const CPlace* place = FindPlace(path);
        return place != NULL ? !IsOut(path, *place) : HasNew && !IsTemp(path) && IsBelowNewFolder(name);
    }

    // TRUE when 'name' is a folder with one of the places in it
    bool HasPlace(const std::wstring& name) const
    {
        const std::wstring folder = Base + name + L'\\';
        for (const CPlace& place : Places)
        {
            if (place.Dir.size() >= folder.size() && SalZoneIsBelow(place.Dir, folder))
                return true;
        }
        return false;
    }

    // a folder came to 'name': the places in it are new with all they have
    void RenewPlaces(const std::wstring& name)
    {
        const std::wstring folder = Base + name + L'\\';
        for (const CPlace& place : Places)
        {
            if (place.Dir.size() > folder.size() && SalZoneIsBelow(place.Dir, folder))
            {
                // the letters of the rest can be others than those of the folder that was there. Not asked from the disk: an open folder
                // would stop the program from renaming one above it
                const std::wstring now = name + place.Dir.substr(folder.size() - 1, place.Dir.size() - folder.size());
                Changes[now] = {true, 1};
                if (std::find(Renewed.begin(), Renewed.end(), now) == Renewed.end())
                    Renewed.push_back(now);
            }
        }
        HasNew = true;
    }

    // 'first' = the call that decides whether the disk gives the file numbers
    bool Read(bool first)
    {
        const DWORD what = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE |
                           FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_CREATION;
        DWORD size = (DWORD)(Buffer.size() * sizeof(LONGLONG));
        memset(&Ov, 0, sizeof(Ov));
        Ov.hEvent = Io;
        if (Extended && NoNumbers)
            Extended = false;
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
        for (int after = 0;;)
        {
            HANDLE wait[] = {Io, Quit};
            DWORD size;
            // at the end what was reported is still read; a call that is pending then has nothing more to say
            if (WaitForMultipleObjects(2, wait, FALSE, INFINITE) != WAIT_OBJECT_0)
                CancelIoEx(Folder, &Ov);
            if (!GetOverlappedResult(Folder, &Ov, &size, TRUE))
            {
                if (GetLastError() != ERROR_OPERATION_ABORTED || WaitForSingleObject(Quit, 0) != WAIT_OBJECT_0)
                    Lost = true; // ERROR_NOTIFY_ENUM_DIR: the changes did not fit; aborted by somebody else
                break;
            }
            if (size == 0 || !Store()) // 0: the changes did not fit
            {
                Lost = true;
                break;
            }
            if (WaitForSingleObject(Seen, 0) == WAIT_OBJECT_0)
                break;
            // what was there at the end came with the call that was pending and with the next one: on a busy disk more would come for ever
            if (WaitForSingleObject(Quit, 0) == WAIT_OBJECT_0 && ++after == 4)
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
        bool wanted = false;
        try
        {
            const BYTE* p = (const BYTE*)Buffer.data();
            for (;;)
            {
                const FILE_NOTIFY_INFORMATION* info = (const FILE_NOTIFY_INFORMATION*)p; // both start with the offset and the action
                const FILE_NOTIFY_EXTENDED_INFORMATION* infoEx = (const FILE_NOTIFY_EXTENDED_INFORMATION*)p;
                std::wstring name(Extended ? infoEx->FileName : info->FileName, (Extended ? infoEx->FileNameLength : info->FileNameLength) / sizeof(WCHAR));
                if (_wcsicmp(name.c_str() + name.rfind(L'\\') + 1, LastName) == 0)
                {
                    SetEvent(Seen);
                    break;
                }
                switch (Store(name, info->Action, Extended ? infoEx->FileId.QuadPart : 0,
                              !Extended || infoEx->FileAttributes == 0 ? -1 : (infoEx->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0))
                {
                case 0:
                    return false;
                case 2:
                    wanted = true;
                }
                if (info->NextEntryOffset == 0)
                    break;
                p += info->NextEntryOffset;
            }
            if (wanted)
                InterlockedIncrement(&Reads);
            return true;
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
    }

    // one change: 0 = the watch cannot tell any more, 1 = nobody asked for it, 2 = kept
    int Store(std::wstring& name, DWORD action, LONGLONG id, signed char dir)
    {
        const bool moved = Moved;
        if (id == 0) // without the numbers a move is told only by two reports that follow each other
            Moved = false;
        if (!LongName(name))
        {
            // what is followed gets such a name
            auto gone = Gone.find(id);
            const bool followed = gone != Gone.end() && (id != 0 || action == FILE_ACTION_RENAMED_NEW_NAME && Halves != 0 && IsSameFolder(gone->second.Name, name));
            if (!CanBeWanted(name) && !followed)
            {
                Forget(id);
                return 1;
            }
            if (action == FILE_ACTION_REMOVED || action == FILE_ACTION_RENAMED_OLD_NAME || !IsOwnName(name))
                return 0; // known under another name, perhaps: the places are searched
        }
        switch (action)
        {
        case FILE_ACTION_MODIFIED:
        {
            if (!IsWanted(name))
            {
                Forget(id);
                return 1;
            }
            CEntry& entry = Changes.emplace(name, CEntry{false, dir}).first->second; // a new one stays new
            if (dir != -1)
                entry.Dir = dir;
            Moved = false;
            return 2;
        }

        case FILE_ACTION_REMOVED:
            if (!IsWanted(name) && !HasPlace(name) && !IsKnown(name)) // known also: it was moved out of the places
            {
                Forget(id);
                return 1;
            }
            if (id == 0 && Halves != 0) // without the numbers what the rename has taken would be lost
                return 0;
            if (HasShortUsed(name))
                return 0;
            Take(name, id, dir);
            MovedID = id;
            Moved = true;
            return 2;

        case FILE_ACTION_RENAMED_OLD_NAME:
        {
            auto taken = Gone.find(id);
            const bool again = taken != Gone.end() && taken->second.Name == name && (id != 0 || moved && MovedID == 0); // only the letter case changes, see below
            if (!IsWanted(name) && !HasPlace(name) && !IsKnown(name) && !again) // known also: it was moved out of the places
                return id == 0 && Halves != 0 && IsSameFolder(Gone[0].Name, name) ? 0 : 1; // whose the new name will be cannot be told
            if (id == 0 && Halves != 0 || HasShortUsed(name))
                return 0;
            // a change of letter case only is reported as removed, old name, new name: what was known was taken with the first
            auto gone = Gone.find(id);
            if (gone == Gone.end() || gone->second.Name != name || IsBelowNewFolder(name))
                Take(name, id, dir);
            else if (IsKnown(name)) // it was back meanwhile, or somebody wrote to it just now: the places are searched
                return 0;
            Gone[id].Open = true;
            Halves++;
            Moved = false;
            return 2;
        }

        case FILE_ACTION_RENAMED_NEW_NAME:
        {
            auto gone = Gone.find(id);
            bool open = gone != Gone.end() && gone->second.Open;
            if (open && id == 0) // a rename stays in the folder: else this is the half of another one
                open = IsSameFolder(gone->second.Name, name);
            bool places = HasPlace(name), here = IsWanted(name);
            if (!open && !here && !places)
                return 1;
            if (open)
                Halves--;
            if (open && here && !gone->second.Seen && (places || IsSeen(name, dir)))
                Renew(gone->second, dir);
            if (!open)
                Gone.erase(id); // what is known under the number is something else, or not all that was written to it is known
            if (open || here) // else only what the places have in it
                Put(name, id, dir);
            if (places)
                RenewPlaces(name);
            NoteMove(name, dir);
            Moved = false;
            return 2;
        }

        case FILE_ACTION_ADDED:
        {
            // a move to another folder is reported as removed and added, changes made by other threads can come between. Without the
            // file number (ReFS, servers) that is taken for a new entry in the places, and out of them for a move when one follows the other
            // and the name is the same
            bool places = HasPlace(name), here = IsWanted(name);
            auto gone = id != 0 || moved && MovedID == 0 && !here && !places ? Gone.find(id) : Gone.end();
            if (gone != Gone.end() && (gone->second.Open || id == 0 && !IsOtherFolder(gone->second.Name, name)))
                gone = Gone.end();
            if (gone != Gone.end() && (here || places || (!gone->second.Known.empty() || !gone->second.Places.empty()) && CanFollow(name)))
            {
                if (here && (!gone->second.Seen || !Whole || dir == 1 && !IsSeen(name, dir))) // the last: only what is made right in the place is told
                    Renew(gone->second, dir);
                Put(name, id, dir);
                NoteMove(name, dir);
            }
            else if (here || places)
            {
                Gone.erase(id);
                if (here)
                {
                    Changes[name] = {true, dir};
                    HasNew = true;
                }
            }
            else
            {
                Forget(id);
                return 1;
            }
            if (places)
                RenewPlaces(name);
            Moved = false;
            return 2;
        }
        }
        return 1;
    }

    // a folder that is moved or renamed: see HasMovedFolders
    void NoteMove(const std::wstring& name, signed char dir)
    {
        if (dir == 1)
            MovedFolder = true;
        else if (dir == -1 && !MovedFolder)
            Unclear.insert(name);
    }

    // what has the number 'id' is where nobody tells what is written to it (moved there, or by another hard link): when it comes back, it is new
    void Forget(LONGLONG id)
    {
        auto gone = id != 0 ? Gone.find(id) : Gone.end();
        if (gone != Gone.end() && !gone->second.Open)
            Gone.erase(gone);
    }

    // TRUE when changes were reported under the short name of the folder 'name', which goes now, or of one below it: which folder the
    // later ones mean cannot be told
    bool HasShortUsed(const std::wstring& name) const
    {
        return std::any_of(LongNames.begin(), LongNames.end(), [&](const auto& known)
                           { return SalZoneIsBelow(known.first.substr(0, known.first.rfind(L'\\') + 1) + known.second, name + L'\\'); });
    }

    // TRUE when all that is written to 'name', and to all below it, is reported and kept where it is now
    bool IsSeen(const std::wstring& name, signed char dir) const
    {
        const std::wstring path = Base + name;
        if (dir == 0)
            return IsWanted(name);
        const std::wstring folder = path + L'\\';
        if (SalZoneIsBelow(Temp, folder) || std::any_of(Outs.begin(), Outs.end(), [&](const std::wstring& out)
                                                        { return SalZoneIsBelow(out, folder) && !IsInAll(out); }))
            return false; // what is left out is in it
        if (Covers(path))
            return true;
        auto entry = Changes.find(name);
        return !IsTemp(path) && (entry != Changes.end() && entry->second.New || IsBelowNewFolder(name));
    }

    static bool IsSameFolder(const std::wstring& a, const std::wstring& b)
    {
        const size_t slash = b.rfind(L'\\') + 1;
        return a.rfind(L'\\') + 1 == slash && a.compare(0, slash, b, 0, slash) == 0;
    }

    // TRUE for the same name in another folder
    static bool IsOtherFolder(const std::wstring& a, const std::wstring& b)
    {
        const size_t i = a.rfind(L'\\') + 1, j = b.rfind(L'\\') + 1;
        return CompareStringOrdinal(a.c_str() + i, -1, b.c_str() + j, -1, TRUE) == CSTR_EQUAL &&
               CompareStringOrdinal(a.c_str(), (int)i, b.c_str(), (int)j, TRUE) != CSTR_EQUAL;
    }

    // what the program wrote and then moved out of the places is still its own; not in the Recycle Bin and the folders of the system
    bool CanFollow(const std::wstring& name) const
    {
        const std::wstring path = Base + name;
        if (_wcsnicmp(name.c_str(), L"$Recycle.Bin\\", 13) == 0 || IsTemp(path))
            return false;
        for (const std::wstring& out : Outs)
        {
            if (SalZoneIsBelow(path, out) && std::none_of(Places.begin(), Places.end(), [&](const CPlace& place)
                                                          { return SalZoneIsBelow(place.Dir, out) && (!place.Named || IsKnown(place.Dir.substr(Base.size(), place.Dir.size() - Base.size() - 1))); }))
                return false;
        }
        return true;
    }

    // the folders in 'name' that the program reached by their short names get the long ones. FALSE: one cannot be told any more, or the
    // last part itself can be such a name
    bool LongName(std::wstring& name)
    {
        for (size_t from = 0; SalZoneHasShortName(name.substr(from));)
        {
            size_t end = name.find(L'\\', from);
            if (end == std::wstring::npos)
                return false;
            std::wstring part = name.substr(from, end - from);
            if (SalZoneHasShortName(part))
            {
                const std::wstring folder = name.substr(0, end);
                auto known = LongNames.find(folder);
                if (known == LongNames.end())
                {
                    WIN32_FIND_DATAW data;
                    // plain path: made of the exact form
                    HANDLE find = FindFirstFileW((Base + folder).c_str(), &data);
                    if (find == INVALID_HANDLE_VALUE)
                        return false;
                    FindClose(find);
                    known = LongNames.emplace(folder, data.cFileName).first;
                }
                name.replace(from, end - from, known->second);
                end = from + known->second.size();
            }
            from = end + 1;
        }
        return true;
    }

    // TRUE when the name that looks like a short one is the only one the file has
    bool IsOwnName(const std::wstring& name) const
    {
        WIN32_FIND_DATAW data;
        // plain path: made of the exact form
        HANDLE find = FindFirstFileW((Base + name).c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
            return false;
        FindClose(find);
        return _wcsicmp(data.cFileName, name.c_str() + name.rfind(L'\\') + 1) == 0;
    }

    // for a name with a short name in it: TRUE unless it surely has nothing to do with the places
    bool CanBeWanted(const std::wstring& name) const
    {
        size_t from = 0; // where the first short name begins
        for (size_t next; (next = name.find(L'\\', from)) != std::wstring::npos && !SalZoneHasShortName(name.substr(from, next - from));)
            from = next + 1;
        const std::wstring above = Base + name.substr(0, from);
        for (const CPlace& place : Places)
        {
            const std::wstring rel = place.Dir.substr(min(Base.size(), place.Dir.size()));
            bool can = true;
            size_t i = 0, j = 0;
            while (can && i < name.size() && j < rel.size())
            {
                size_t a = min(name.find(L'\\', i), name.size()), b = min(rel.find(L'\\', j), rel.size());
                const std::wstring part = name.substr(i, a - i);
                can = SalZoneHasShortName(part) || CompareStringOrdinal(part.c_str(), -1, rel.substr(j, b - j).c_str(), -1, TRUE) == CSTR_EQUAL;
                i = a + 1;
                j = b + 1;
            }
            if (can && j >= rel.size() && !place.Deep && i < name.size() && name.find(L'\\', i) != std::wstring::npos && !IsBelowNewFolder(name))
                can = false; // deeper than what is wanted of it
            if (can && !IsOut(above, place))
                return true;
        }
        return false;
    }

    // the entry 'name' with the file number 'id' (0 = not known) is no longer there: what is known of it and of all below it goes
    // to 'Gone' - it may be a move or a rename. An entry nothing is known of was there before the start
    void Take(const std::wstring& name, LONGLONG id, signed char dir)
    {
        CGone& gone = Gone[id];
        gone.Name = name;
        gone.Seen = IsSeen(name, dir);
        gone.Open = false;
        gone.Known.clear();
        gone.Places.clear();
        const std::wstring folder = Base + name + L'\\';
        for (const CPlace& place : Places) // it is one of them or has one in it
        {
            if (SalZoneIsBelow(place.Dir, folder))
                gone.Places.push_back({place.Dir.substr(folder.size()), place.Deep, place.All, place.Named});
        }
        auto entry = Changes.find(name);
        if (entry != Changes.end())
        {
            // also one that only something changed in, in a new folder
            gone.Known.push_back(std::make_pair(std::wstring(), CEntry{entry->second.New || IsBelowNewFolder(name) || IsRenewed(name), entry->second.Dir}));
            Changes.erase(entry);
        }
        else if (IsBelowNewFolder(name) || IsRenewed(name))
            gone.Known.push_back(std::make_pair(std::wstring(), CEntry{true, -1}));
        const std::wstring below = name + L'\\';
        for (auto i = Changes.lower_bound(below); i != Changes.end() && i->first.compare(0, below.size(), below) == 0; i = Changes.erase(i))
            gone.Known.push_back(std::make_pair(i->first.substr(name.size()), i->second));
    }

    // and it is there under the name 'name', not new when it was not; an entry nobody saw go is new
    void Put(const std::wstring& name, LONGLONG id, signed char dir)
    {
        auto gone = Gone.find(id);
        if (gone == Gone.end())
        {
            Changes[name] = {true, dir};
            HasNew = true;
            return;
        }
        Changes.erase(name);
        for (const auto& i : gone->second.Known)
            Changes[name + i.first] = i.second;
        for (const CPlace& place : gone->second.Places) // followed; the old place stays one: another folder can be made there
            AddPlace({Base + name + L'\\' + place.Dir, place.Deep, place.All, place.Named});
        Gone.erase(gone);
    }

    // what comes was where not all that was written to it is known (outside of the places, perhaps with a followed file in it): it is new
    // and is searched whole by the time. The places in it stay places
    void Renew(CGone& gone, signed char dir)
    {
        gone.Known.assign(1, std::make_pair(std::wstring(), CEntry{true, dir}));
        HasNew = true;
    }

    // the watched folder is a place itself when the user may list nothing above it: nobody tells when it is renamed
    void FollowBase()
    {
        const std::wstring now = Folder == INVALID_HANDLE_VALUE ? std::wstring() : SalZoneWithSlash(SalZoneRealPath(Folder));
        if (now.size() < 2 || now.size() == Base.size() && SalZoneIsBelow(now, Base))
            return;
        for (size_t i = Places.size(); i > 0; i--)
        {
            CPlace place = Places[i - 1];
            if (SalZoneIsBelow(place.Dir, Base))
            {
                place.Dir = now + place.Dir.substr(Base.size());
                AddPlace(place);
            }
        }
        Lost = true; // what was made at the old name since then was not reported: both are searched
    }

    // each once: a folder can be renamed there and back many times
    void AddPlace(const CPlace& place)
    {
        CLock lock(PlacesLock);
        for (CPlace& known : Places)
        {
            if (known.Dir.size() == place.Dir.size() && SalZoneIsBelow(known.Dir, place.Dir))
            {
                known.Deep |= place.Deep;
                known.All |= place.All;
                known.Named &= place.Named;
                return;
            }
        }
        if (Places.size() >= 1000) // folders above each other renamed one by one, each time with all the names from before
            Lost = true;
        else
            Places.push_back(place);
    }

    void StopThread()
    {
        if (Thread == NULL)
            return;
        SetEvent(Quit);
        WaitForSingleObject(Thread, INFINITE);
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
        for (HANDLE event : {Io, Seen, Quit})
        {
            if (event != NULL)
                CloseHandle(event);
        }
        Folder = INVALID_HANDLE_VALUE;
        Io = Seen = Quit = NULL;
    }

    // TRUE when something is known of 'name' or of what is below it
    bool IsKnown(const std::wstring& name) const
    {
        const std::wstring below = name + L'\\';
        auto i = Changes.lower_bound(below);
        return Changes.count(name) != 0 || i != Changes.end() && i->first.compare(0, below.size(), below) == 0;
    }

    // TRUE for a place that came with a folder above it, in whatever letters
    bool IsRenewed(const std::wstring& name) const
    {
        return std::any_of(Renewed.begin(), Renewed.end(), [&](const std::wstring& place)
                           {
            auto entry = Changes.find(place);
            return name.size() == place.size() && SalZoneIsBelow(name, place + L'\\') && entry != Changes.end() && entry->second.New; });
    }

    // TRUE when a folder above 'name' is new: it is searched whole
    bool IsBelowNewFolder(const std::wstring& name) const
    {
        for (size_t pos = name.rfind(L'\\'); pos != std::wstring::npos && pos > 0; pos = name.rfind(L'\\', pos - 1))
        {
            auto above = Changes.find(name.substr(0, pos));
            if (above != Changes.end() && above->second.New)
                return true;
        }
        for (const std::wstring& place : Renewed) // in whatever letters
        {
            if (name.size() > place.size() + 1 && SalZoneIsBelow(name, place + L'\\')) // not itself
            {
                auto above = Changes.find(place);
                if (above != Changes.end() && above->second.New)
                    return true;
            }
        }
        return false;
    }

    std::wstring Base;                      // with a backslash at its end
    std::vector<CPlace> Places;             // the thread's until it ends, as all below; only it changes them, under 'PlacesLock'
    SRWLOCK PlacesLock = SRWLOCK_INIT;
    std::vector<std::wstring> Outs;         // with a backslash at the end
    std::wstring Temp;                      // the same; "" = none
    std::map<std::wstring, CEntry> Changes; // below 'Base'
    bool Whole = false;                     // 'Base' is the root of the disk or share; else what goes out of it and comes back is not told from a move in it
    bool HasNew = false;                    // a new one is in 'Changes', perhaps
    std::vector<std::wstring> Renewed;      // of 'Changes': places that came with a folder above them
    bool MovedFolder = false;               // a folder was moved or renamed
    std::set<std::wstring> Unclear;         // what was moved or renamed and can be a folder
    std::map<std::wstring, std::wstring> LongNames; // of folders given by a short one
    std::map<LONGLONG, CGone> Gone; // the entries that are no longer there, by the file number (several threads can rename and
                                    // delete at once); without the numbers the last one, under 0
    int Halves = 0;                 // renames whose new name was not reported. Counted, not known by the number: ReFS, which leaves the new
                                    // name of a change of letter case out, gives the number 0 for all
    bool Moved = false;             // the last change: the entry with the number 'MovedID' was removed
    LONGLONG MovedID = 0;
    std::vector<LONGLONG> Buffer;
    bool Extended = true; // the changes are FILE_NOTIFY_EXTENDED_INFORMATION
    OVERLAPPED Ov = {0};
    WCHAR LastName[50] = {0};
    HANDLE Folder;
    HANDLE Io;
    HANDLE Seen; // the change of 'LastName' was reported, or the thread has ended
    HANDLE Quit; // Stop: read what is there and end
    HANDLE Thread;
    volatile bool Lost; // the watch cannot tell
    bool Active;
    bool Network;
    bool ReadOnly;       // a server where the user may not make a file in any of the places
    volatile LONG Reads; // reports with something wanted read so far
    LONGLONG From;
};

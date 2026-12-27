// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonerun.h
//
// Features 557 and 558: the Mark of the Web for what one run of an external unpacker leaves in the target folder.
//
//   - The temporary folder: the program makes it in the target for every unpack. A command that is told to unpack there: every
//     file in it gets the mark, before the files are moved to the target.
//   - The target: a command of the user can write straight into it. What changed there gets the mark (salzonewatch.h); when the watch cannot
//     tell, the target is searched for files changed since the start, by their change time: archivers set the other times to those
//     of the archive.
//
// Only the target and what is below it is looked at. A link in it leads to another place and is not followed; a target that is
// reached through a link is the target. A target the command moves or replaces: what stands at its path at the end and the original
// folder are both searched. The original one is found by its number; when it cannot be found and was not deleted, that is a failure
// the user is told.
//
// The start is the change time of the temporary folder: the clock of the disk or server itself.
//
// Prepare is called before the program runs, Finish after it has ended, RemoveTemp when nobody needs the temporary folder: all on the same
// thread and never on the main one. Every one of them can wait for a disk or a server.
//
// All paths are in the exact form ("\\?\"). Header-only; checked by saltests (mark558_tests.inc).
//
//*****************************************************************************

#include "salzonewatch.h"

// the way the user knows it: without "\\?\"
inline std::wstring SalZonePlainPath(const std::wstring& path)
{
    if (path.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        return L"\\" + path.substr(7);
    return path.compare(0, 4, L"\\\\?\\") == 0 ? path.substr(4) : path;
}

#define SAL_ZONE_CLOCK_DOUBT (5 * 60 * 10000000LL) // when the disk does not tell its time: a domain lets the clocks differ by 5 minutes

#define SAL_ZONE_REMOVE_LONGEST 300000 // milliseconds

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

class CSalZoneRun
{
public:
    CSalZoneRun() : Unfinished(0) {}
    CSalZoneRun(const CSalZoneRun&) = delete;
    CSalZoneRun& operator=(const CSalZoneRun&) = delete;

    // set before Prepare; the folders without a backslash at the end
    CSalZoneMark Mark; // empty: nothing gets a mark
    std::wstring Archive;
    std::wstring TempFolder;
    bool UsesTemp = false; // the program unpacks into it
    std::wstring Target;   // "" = the program writes only into the temporary folder

    CSalZoneProgress Progress;
    volatile LONG Unfinished; // the target was not finished: files there can be without the mark
    CSalZoneProgress Removal; // of the temporary folder

    void Prepare()
    {
        if (Mark.IsEmpty())
            return;
        try
        {
            Marker.reset(new CSalZoneMarker(Progress, Mark));
            Marker->SetArchive(Archive.c_str());
            if (!Target.empty())
                PrepareTarget();
            Prepared = true;
        }
        catch (const std::bad_alloc&)
        {
            // it is said by Finish
        }
    }

    // 'temp' FALSE: the temporary folder is thrown away, what is in it needs no mark
    void Finish(bool temp)
    {
        if (Mark.IsEmpty())
            return;
        try
        {
            if (!Prepared)
                throw std::bad_alloc();
            if (HasTarget)
                FinishTarget();
            // after the target: when this is cancelled its files go, and none without the mark is left
            if (temp && UsesTemp)
                SalZoneMarkFolder(Progress, *Marker, SalZoneWithSlash(TempFolder));
        }
        catch (const std::bad_alloc&)
        {
            Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, (Target.empty() ? TempFolder : Target).c_str());
        }
    }

    // the temporary folder is no longer needed by anybody else. What another program holds in it (an antivirus reads new files) is tried
    // again until NoMoreTries, SAL_ZONE_REMOVE_LONGEST at most
    void RemoveTemp()
    {
        try
        {
            Watch.Stop();
            const ULONGLONG start = GetTickCount64();
            for (DWORD wait = 100; !RemoveOnce() && !Removal.IsCancelled(); wait = min(2 * wait, 5000))
            {
                for (DWORD waited = 0; waited < wait; waited += 50)
                {
                    if (ReadAcquire(&NoMoreTries) != 0 || GetTickCount64() - start >= SAL_ZONE_REMOVE_LONGEST)
                        return;
                    Sleep(50);
                }
            }
        }
        catch (const std::bad_alloc&)
        {
        }
    }
    static inline volatile LONG NoMoreTries = 0; // the program ends

    // the way the user knows a file of the target: "Z:\x", not "\\server\share\x"
    std::wstring GetShown(const std::wstring& path) const
    {
        return !TargetReal.empty() && path.size() >= TargetReal.size() && SalZoneIsBelow(path, TargetReal) ? SalZoneWithSlash(Target) + path.substr(TargetReal.size()) : path;
    }

    // for the tests
    static inline bool NoWatch = false;    // the target is always searched by the time
    static inline DWORD WatchBuffer = 0; // the size of the watch's buffer, 0 = the usual one
    bool HasLost() const { return Watch.HasLost(); }
    bool HasNumbers() const { return Watch.HasNumbers(); }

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

    static HANDLE OpenAny(const std::wstring& path) // a link is followed
    {
        // plain path: made of the exact form
        return CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    }

    // removes our temporary folder at 'dir'. FALSE = something of it stays. A folder of another number that has its name by now is not ours
    bool RemoveAt(const std::wstring& dir)
    {
        for (int i = 0;; i++)
        {
            CSalZoneNumber number;
            {
                CHolder temp = {OpenAny(dir)};
                if (temp.H == INVALID_HANDLE_VALUE)
                    return SalZoneIsGone(GetLastError());
                number.Read(temp.H);
            }
            if (i == 0 && !TempNumber.IsKnown())
                TempNumber = number;
            else if (!TempNumber.IsKnown() || !(number == TempNumber)) // when it cannot be known it is not tried again
                return true;
            if (i == 1)
                return false;
            SalZoneRemoveFolder(Removal, dir + L'\\');
        }
    }

    bool RemoveOnce()
    {
        if (!RemoveAt(TempFolder))
            return false;
        bool deleted; // it can have gone with the target the program moved
        const std::wstring target = HasTarget ? FindTarget(&deleted) : std::wstring();
        return target.empty() || RemoveAt(target + TempName.substr(0, TempName.size() - 1));
    }

    static bool IsFolder(HANDLE h)
    {
        BY_HANDLE_FILE_INFORMATION info;
        return h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &info) && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
    }

    void PrepareTarget()
    {
        InterlockedExchange(&Unfinished, 1);
        TempName = TempFolder.substr(TempFolder.rfind(L'\\') + 1) + L'\\';
        TargetReal = SalZoneWithSlash(Target);
        {
            CHolder target = {OpenAny(Target)};
            if (target.H != INVALID_HANDLE_VALUE)
            {
                if (SalZoneVolumeHasNoStreams(target.H)) // it cannot hold marks: Cancel leaves nothing behind
                {
                    InterlockedExchange(&Unfinished, 0);
                    return;
                }
                Network = SalZoneIsNetwork(target.H);
                Number.Read(target.H);
                const std::wstring real = SalZoneRealPath(target.H);
                if (!real.empty())
                    TargetReal = SalZoneWithSlash(real);
            }
        }
        HasTarget = true;
        {
            CHolder temp = {OpenAny(TempFolder)};
            FILE_BASIC_INFO info;
            if (temp.H != INVALID_HANDLE_VALUE && GetFileInformationByHandleEx(temp.H, FileBasicInfo, &info, sizeof(info)) && info.ChangeTime.QuadPart != 0)
                From = info.ChangeTime.QuadPart;
            else
            {
                GetSystemTimeAsFileTime((FILETIME*)&From);
                From -= SAL_ZONE_CLOCK_DOUBT;
            }
        }
        if (!NoWatch)
            Watch.Start(TargetReal, TempName, Network, WatchBuffer);
    }

    // reads the changes to the end
    void EndWatch()
    {
        const HANDLE seen = Watch.GetSeen();
        bool made = false, told = false;
        for (int i = 0; seen != NULL && i < 40 && !Progress.IsCancelled(); i++)
        {
            made = MakeLast(SalZoneWithSlash(TempFolder));
            if (made)
                break;
            bool deleted; // the target was moved, perhaps
            const std::wstring target = FindTarget(&deleted);
            made = !target.empty() && MakeLast(target + TempName);
            if (made || !Network || deleted || !target.empty() || WaitForSingleObject(seen, 50) == WAIT_OBJECT_0) // else a server tells it later
                break;
        }
        for (int i = 0; made && i < 100 && !told && !Progress.IsCancelled(); i++)
            told = WaitForSingleObject(seen, 50) == WAIT_OBJECT_0;
        if (!told)
            Watch.SetLost();
        Watch.Stop();
    }

    // a file in our temporary folder, gone when it is closed
    bool MakeLast(const std::wstring& temp) const
    {
        // plain path: made of the exact form
        const HANDLE h = CreateFileW((temp + Watch.GetLastName()).c_str(), GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_NEW,
                                     FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return h != INVALID_HANDLE_VALUE;
    }

    void FinishTarget()
    {
        EndWatch();
        std::wstring now; // what stands at its path
        bool same = false;
        {
            CHolder target = {OpenAny(Target)};
            if (IsFolder(target.H))
            {
                now = SalZoneWithSlash(SalZoneRealPath(target.H));
                if (now.empty())
                    now = SalZoneWithSlash(Target);
                CSalZoneNumber number;
                number.Read(target.H);
                same = !Number.IsKnown() || number == Number;
            }
        }
        std::vector<std::wstring> files, folders;
        CSalZoneWalkRule rule;
        rule.From = From;
        if (same && !Watch.HasLost() && SalZoneIsSame(now, TargetReal))
        {
            Watch.Collect(files, folders);
            rule.Within = now;
            rule.Skip.push_back(now + TempName);
        }
        else
        {
            if (!now.empty())
                folders.push_back(now);
            if (!same)
            {
                bool deleted;
                const std::wstring original = FindTarget(&deleted);
                if (!original.empty())
                    folders.push_back(original);
                else if (!deleted)
                    Progress.Fail(ERROR_PATH_NOT_FOUND, Target.c_str());
            }
            for (const std::wstring& folder : folders)
            {
                rule.Skip.push_back(folder + TempName);
                if (!SalZoneIsSame(folder, SalZoneVolumeRoot(folder)))
                    continue;
                rule.Skip.push_back(folder + L"$Recycle.Bin\\");
                rule.Skip.push_back(folder + L"System Volume Information\\");
            }
        }
        SalZoneWalk(Progress, folders, rule, files);
        Marker->MarkFiles(files, true, rule.Within);
        if (!Progress.IsCancelled() && Progress.GetFailed() == 0)
            InterlockedExchange(&Unfinished, 0);
    }

    // where the original target is now, with a backslash at the end; "" when it cannot be found: 'deleted' = because it is no more
    std::wstring FindTarget(bool* deleted)
    {
        *deleted = false;
        if (!Number.IsKnown())
        {
            *deleted = Watch.IsDeleted();
            return std::wstring();
        }
        if (!Network)
        {
            CHolder hint = {OpenAny(SalZoneVolumeRoot(TargetReal))};
            CHolder target = {hint.H != INVALID_HANDLE_VALUE ? Number.Open(hint.H) : INVALID_HANDLE_VALUE};
            if (target.H != INVALID_HANDLE_VALUE)
                return SalZoneWithSlash(SalZoneRealPath(target.H));
            *deleted = hint.H != INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_PARAMETER; // no file has this number
            return std::wstring();
        }
        std::vector<std::wstring> names = Watch.GetNames();
        names.push_back(TargetReal); // also when there is no watch
        bool known = true;
        for (const std::wstring& name : names)
        {
            CHolder target = {OpenAny(name)};
            const DWORD err = GetLastError();
            CSalZoneNumber number;
            if (IsFolder(target.H) && number.Read(target.H) && number == Number)
                return name;
            known &= target.H != INVALID_HANDLE_VALUE || SalZoneIsGone(err);
        }
        *deleted = known && Watch.IsDeleted();
        return std::wstring();
    }

    std::unique_ptr<CSalZoneMarker> Marker;
    CSalZoneWatch Watch;
    bool Prepared = false;
    bool HasTarget = false; // it is there to be marked
    bool Network = false;
    std::wstring TargetReal; // where Windows says it was before the program ran, with a backslash at the end
    std::wstring TempName;   // of the temporary folder, the same
    CSalZoneNumber Number;   // of the target
    CSalZoneNumber TempNumber;
    LONGLONG From = 0;
};

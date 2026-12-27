// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonerun.h
//
// Feature 557: the Mark of the Web for what one run of an external unpacker writes, wherever it writes.
//
// Two ways, one or both in a run:
//   - TempFolder: the program was told to unpack into our temporary folder: every file there.
//   - Folders: it writes where it likes.
//       The target, the folder of the archive and the folders its command names (salcmdpaths.h) are the places looked at:
//       what the watch reported there gets the mark (salzonewatch.h); when it cannot tell, they are searched by the time of the last
//       change. Of a place everybody writes to (a whole disk or share, the profile, a folder with those of the system in it) that the
//       command does not name whole ("D:\\%RANDOM%"), and of the folder of temporary files, only what is made right in it and in new folders counts.
//       What a script the command runs writes to a folder of its own is not known (the item: "as far as its command says where").
//       A named path that was not there before and is there after the end was made by the run and is searched, and so is what the links
//       in the target lead to. The folders of the system, of the programs' data and of temporary files are left out below a folder above
//       them that the command names or the archive is in, and no link brings the first two back (nor the third where it is in the
//       second, as Windows has it: "AppData\Local\Temp"); of one the command names itself, or the
//       archive is in, only what is new counts; a folder in one of them that is named counts whole.
//
// Prepare is called before the program runs, Finish after it has ended, both on the same thread and never on the main
// one: a server that does not answer holds them. All paths are in the exact form ("\\?\"). Header-only; saltests checks it.
//
//*****************************************************************************

#include <initializer_list>
#include <map>
#include <memory>
#include <set>

#include "salcmdpaths.h"
#include "salzonewatch.h"

// "\\?\D:\x" -> "D:\x", "\\?\UNC\s\x" -> "\\s\x"
inline std::wstring SalZonePlainPath(const std::wstring& path)
{
    if (path.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        return L"\\" + path.substr(7);
    return path.compare(0, 4, L"\\\\?\\") == 0 ? path.substr(4) : path;
}

// the way Windows reads the plain path (".", "..", a dot at the end), in the exact form and without a backslash at the end ("D:\\new\\" is the same
// folder as "D:\\new"; a whole disk keeps it); "" when it cannot be read
inline std::wstring SalZoneExactPath(const std::wstring& plain)
{
    // plain path: the program that is run reads it the same way
    DWORD size = GetFullPathNameW(plain.c_str(), 0, NULL, NULL);
    if (size == 0)
        return std::wstring();
    std::wstring full(size, 0);
    // plain path: the program that is run reads it the same way
    size = GetFullPathNameW(plain.c_str(), size, &full[0], NULL);
    full.resize(size < full.size() ? size : 0);
    if (full.compare(0, 4, L"\\\\?\\") == 0 || full.compare(0, 4, L"\\\\.\\") == 0 || full.empty())
        return std::wstring();
    if (full.back() == L'\\' && full.size() > 3)
        full.pop_back();
    return full.compare(0, 2, L"\\\\") == 0 ? L"\\\\?\\UNC" + full.substr(1) : L"\\\\?\\" + full;
}

// the same as a program reads it that gives Windows the exact form (7-Zip): a dot or a space at the end of a name is a part of it, "D:\\Corp. Inc.\\a"
inline std::wstring SalZoneLiteralPath(const std::wstring& plain)
{
    std::vector<std::wstring> names;
    const bool server = plain.compare(0, 2, L"\\\\") == 0;
    const size_t least = server ? 2 : 1; // the server and the share, or the disk
    for (size_t i = server ? 2 : 0; i < plain.size();)
    {
        const size_t end = min(plain.find_first_of(L"\\/", i), plain.size());
        std::wstring name = plain.substr(i, end - i);
        i = end + 1;
        if (name == L".." && names.size() > least)
            names.pop_back();
        else if (!name.empty() && name != L"." && name != L"..")
            names.push_back(std::move(name));
    }
    if (names.size() < least || !server && (names[0].size() != 2 || names[0][1] != L':'))
        return std::wstring();
    std::wstring path = server ? L"\\\\?\\UNC" : L"\\\\?";
    for (const std::wstring& name : names)
        path += L'\\' + name;
    return !server && names.size() == 1 ? path + L'\\' : path;
}

// where Windows says the folder is, with a backslash at the end; as it was given when that cannot be told
inline std::wstring SalZoneRealFolder(const std::wstring& folder)
{
    // plain path: the caller gives the exact form
    HANDLE h = CreateFileW(folder.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return folder;
    std::wstring real;
    try
    {
        real = SalZoneWithSlash(SalZoneRealPath(h));
    }
    catch (const std::bad_alloc&)
    {
        CloseHandle(h);
        throw;
    }
    CloseHandle(h);
    return real.empty() ? folder : real;
}

// adds the folders these variables of the environment name, with a backslash at the end: as they are and where Windows says they are
inline void SalZoneFoldersOf(std::initializer_list<const WCHAR*> names, std::vector<std::wstring>& folders)
{
    for (const WCHAR* name : names)
    {
        std::wstring value(GetEnvironmentVariableW(name, NULL, 0), 0);
        if (value.size() < 4)
            continue;
        value.resize(GetEnvironmentVariableW(name, &value[0], (DWORD)value.size()));
        if (value.size() < 3 || value[1] != L':' && value.compare(0, 2, L"\\\\") != 0)
            continue;
        const std::wstring folder = SalZoneWithSlash(SalZoneExactPath(value));
        if (folder.empty())
            continue;
        std::vector<std::wstring> paths = {folder, SalZoneRealFolder(folder)};
        if (wcscmp(name, L"LOCALAPPDATA") == 0) // "AppData\LocalLow" has no variable
        {
            paths.push_back(folder.substr(0, folder.size() - 1) + L"Low\\");
            paths.push_back(SalZoneRealFolder(paths.back()));
        }
        for (const std::wstring& path : paths)
        {
            if (std::find(folders.begin(), folders.end(), path) == folders.end())
                folders.push_back(path);
        }
    }
}

#define SAL_ZONE_NAMES_MAX 100 // every change on the disk is compared with them

class CSalZoneRun
{
public:
    CSalZoneRun() : Elsewhere(0), Prepared(false), NoMemory(false), Start(0), Marker(NULL) {}
    ~CSalZoneRun() { delete Marker; }
    CSalZoneRun(const CSalZoneRun&) = delete;
    CSalZoneRun& operator=(const CSalZoneRun&) = delete;

    // set before Prepare
    CSalZoneMark Mark;
    std::wstring Archive;
    std::wstring TempFolder; // "" = none
    std::wstring Target;     // the folder unpacked into, watched also when the program was told to use the temporary one; "" with a command of the program's own
    std::wstring Command;    // the expanded command line; "" = one of the program's own, that writes nowhere else
    std::wstring WorkDir;    // the folder it runs in

    CSalZoneProgress Progress;
    volatile LONG Elsewhere;  // not every place outside of the temporary folder was finished: files there can be without the mark
    CSalZoneProgress Removal; // of the temporary folder

    void Prepare()
    {
        InterlockedExchange(&Elsewhere, Target.empty() ? 0 : 1);
        try
        {
            Marker = new CSalZoneMarker(Progress, Mark);
            Marker->SetArchive(Archive.c_str());
            SalZoneFoldersOf({L"SystemRoot", L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432", L"ProgramData", L"APPDATA", L"LOCALAPPDATA"}, System);
            Common = System;
            SalZoneFoldersOf({L"TMP", L"TEMP"}, Common); // the folders of the system and of temporary files are nobody's own
            Outs = Common;
            SalZoneFoldersOf({L"USERPROFILE"}, Common);
            if (!TempFolder.empty())
                TempReal = SalZoneRealFolder(SalZoneWithSlash(TempFolder));
            if (!Target.empty())
            {
                LinkExcept = System;
                Without(LinkExcept, SalZoneWithSlash(Target));
                Without(LinkExcept, SalZoneRealFolder(SalZoneWithSlash(Target)));
                AddPlace(Target, pkTarget);
                AddPlace(Archive.substr(0, Archive.rfind(L'\\') + 1), pkNamed);
            }
            if (!Command.empty())
            {
                ReadNames();
                for (const auto& found : Found)
                    AddPlace(found.first, found.second ? pkNamed : pkGuessed);
                for (const std::wstring& path : Late)
                    AddName(path);
                for (const CNamedFile& file : Files)
                {
                    if (!SalCmdIsProgram(file.Path))
                        AddName(file.Path);
                }
            }
            if (Places.empty() && Late.empty() && Files.empty()) // no disk that can hold marks: Cancel leaves nothing behind
                InterlockedExchange(&Elsewhere, 0);
            Start = SalZoneNow();
            StartWatches();
            Prepared = true;
        }
        catch (const std::bad_alloc&)
        {
            NoMemory = true;
        }
    }

    // 'temp' FALSE: the temporary folder is thrown away, what is in it needs no mark
    void Finish(bool temp)
    {
        try
        {
            if (NoMemory || !Prepared)
                Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, Target.empty() ? TempFolder.c_str() : Target.c_str());
            for (auto& watch : Watches)
                watch->Stop(Progress);
            if (Marker == NULL)
                return;

            std::vector<std::wstring> links; // in the target
            for (auto& watch : Watches)
                FinishWatch(*watch, links);
            for (const CNamedFile& file : Files)
            {
                CStamp now;
                if (Progress.IsCancelled())
                    break;
                if (!now.Read(file.Path))
                    Search(file.Path, NULL); // a folder by now
                else if (!now.IsSame(file.Before) && !IsKnown(now.Real))
                    MarkOne(now.Real);
            }
            for (const std::wstring& path : Late)
            {
                if (!Progress.IsCancelled())
                    Search(path, NULL);
            }
            while (!links.empty() && !Progress.IsCancelled()) // it comes last, it can be long
            {
                std::wstring path = std::move(links.back());
                links.pop_back();
                Search(path, &links);
            }
            if (Prepared && !NoMemory && !Progress.IsCancelled() && Progress.GetFailed() == 0)
                InterlockedExchange(&Elsewhere, 0);

            // after all the others: when this is cancelled its files go, and none without the mark is left
            if (temp && !TempFolder.empty())
                SalZoneMarkFolder(Progress, *Marker, SalZoneWithSlash(TempFolder));
        }
        catch (const std::bad_alloc&)
        {
            Progress.Fail(ERROR_NOT_ENOUGH_MEMORY, Target.empty() ? TempFolder.c_str() : Target.c_str());
        }
    }

    // the temporary folder is no longer needed by anybody else
    void RemoveTemp()
    {
        try
        {
            if (!TempFolder.empty())
                SalZoneRemoveFolder(Removal, SalZoneWithSlash(TempFolder));
        }
        catch (const std::bad_alloc&)
        {
        }
    }

    // the way the user knows a file of a place: "Z:\x", not "\\server\share\x"
    std::wstring GetShown(const std::wstring& path) const
    {
        const CPlace* best = NULL;
        for (const CPlace& place : Places)
        {
            if (SalZoneIsBelow(path, place.Real) && path.size() >= place.Real.size() && (best == NULL || place.Real.size() > best->Real.size()))
                best = &place;
        }
        return best != NULL ? best->Dir + path.substr(best->Real.size()) : path;
    }

    // for the tests
    static inline bool OnlyWatch = false; // without the search after a folder was moved: what the watch itself knows
    size_t GetPlaceCount() const { return Places.size(); }
    size_t GetWatchCount() const { return Watches.size(); }
    bool HasLost() const { return !Watches.empty() && Watches[0]->HasLost(); }
    bool HasNumbers() const { return !Watches.empty() && Watches[0]->HasNumbers(); }

private:
    enum CPlaceKind
    {
        pkTarget,
        pkNamed,  // the folder of the archive, one the command names
        pkGuessed // the command names something in it, not known whole
    };

    struct CPlace
    {
        std::wstring Dir;  // as it was given, with a backslash at the end
        std::wstring Real; // where Windows says it is, the same
        bool Deep;         // else only what is made right in it
        bool All;          // the target: also the folders of the system in it
        FILETIME Time;     // of the folder, for one that cannot be listed
    };

    struct CStamp // of a file
    {
        std::wstring Real;
        LONGLONG ChangeTime = 0;
        DWORD Volume = 0, High = 0, Low = 0;

        bool Read(const std::wstring& path)
        {
            CHolder file = {OpenAny(path)};
            FILE_BASIC_INFO basic;
            BY_HANDLE_FILE_INFORMATION info;
            if (file.H == INVALID_HANDLE_VALUE || !GetFileInformationByHandleEx(file.H, FileBasicInfo, &basic, sizeof(basic)) || !GetFileInformationByHandle(file.H, &info) ||
                (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || SalZoneVolumeHasNoStreams(file.H))
                return false;
            ChangeTime = basic.ChangeTime.QuadPart;
            Volume = info.dwVolumeSerialNumber;
            High = info.nFileIndexHigh;
            Low = info.nFileIndexLow;
            Real = SalZoneRealPath(file.H);
            return !Real.empty();
        }
        bool IsSame(const CStamp& other) const { return ChangeTime == other.ChangeTime && Volume == other.Volume && High == other.High && Low == other.Low; }
    };

    struct CNamedFile
    {
        std::wstring Path;
        CStamp Before;
    };

    struct CHolder
    {
        HANDLE H;
        ~CHolder()
        {
            if (H != INVALID_HANDLE_VALUE)
                CloseHandle(H);
        }
    };

    static HANDLE OpenAny(const std::wstring& path, DWORD access = FILE_READ_ATTRIBUTES) // a file or a folder, a link is followed
    {
        // plain path: made of the exact form
        return CreateFileW(path.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    }

    static FILETIME TimeOf(const std::wstring& folder) // also of one that cannot be opened
    {
        WIN32_FILE_ATTRIBUTE_DATA data;
        // plain path: the exact form, without the backslash
        return GetFileAttributesExW(folder.substr(0, folder.size() - 1).c_str(), GetFileExInfoStandard, &data) ? data.ftLastWriteTime : FILETIME{0};
    }

    static bool IsBelowAny(const std::wstring& path, const std::vector<std::wstring>& folders)
    {
        for (const std::wstring& folder : folders)
        {
            if (SalZoneIsBelow(path, folder))
                return true;
        }
        return false;
    }

    // out of the list what is at 'dir' or above it: 'dir' itself was asked for
    static void Without(std::vector<std::wstring>& list, const std::wstring& dir)
    {
        for (size_t i = list.size(); i > 0; i--)
        {
            if (SalZoneIsBelow(dir, list[i - 1]))
                list.erase(list.begin() + (i - 1));
        }
    }

    // TRUE for a place everybody writes to: a whole disk or share, the profile, the folder of temporary files, one with a folder of the system in it
    bool IsCommon(const std::wstring& folder) const
    {
        if (folder.size() <= 7)
            return true;
        if (folder.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        {
            size_t share = folder.find(L'\\', 8);
            size_t end = share == std::wstring::npos ? share : folder.find(L'\\', share + 1);
            if (end == std::wstring::npos || end + 1 == folder.size())
                return true;
        }
        for (const std::wstring& common : Common)
        {
            if (SalZoneIsBelow(common, folder))
                return true;
        }
        return false;
    }

    // TRUE when the changes of the file or folder and of all below it were told by a watch, or it was searched
    bool IsKnown(const std::wstring& real) const
    {
        for (const auto& watch : Watches)
        {
            if (watch->Covers(real, false))
                return true;
        }
        return IsBelowAny(real, Seen);
    }

    void MarkOne(const std::wstring& path)
    {
        std::vector<std::wstring> files(1, path);
        Marker->MarkFiles(files, true);
    }

    void AddPlace(const std::wstring& dir, CPlaceKind kind)
    {
        CPlace place;
        place.Dir = SalZoneWithSlash(dir);
        place.Real = SalZoneRealFolder(place.Dir);
        if (!TempFolder.empty() && SalZoneIsBelow(place.Real, TempReal))
            return;
        place.All = kind == pkTarget;
        place.Deep = place.All || kind == pkNamed && std::none_of(Outs.begin(), Outs.end(), [&](const std::wstring& common)
                                                                  { return place.Real.size() == common.size() && SalZoneIsBelow(place.Real, common); }) ||
                     kind == pkGuessed && !IsCommon(place.Real) && !IsCommon(place.Dir);
        for (CPlace& other : Places)
        {
            if (other.Real.size() == place.Real.size() && SalZoneIsBelow(other.Real, place.Real))
            {
                other.Deep |= place.Deep;
                other.All |= place.All;
                return;
            }
        }
        {
            CHolder h = {OpenAny(place.Real)};
            if (h.H != INVALID_HANDLE_VALUE && SalZoneVolumeHasNoStreams(h.H))
                return; // it cannot hold marks
        }
        place.Time = TimeOf(place.Real);
        Places.push_back(std::move(place));
    }

    // a file the command names, or a path that is not there yet, is watched as well: what is written there can get another name. After the
    // end both are still looked at by the time
    void AddName(const std::wstring& path)
    {
        size_t end = path.rfind(L'\\'); // of the lowest folder above it that is there
        std::wstring above;
        while (end != std::wstring::npos && end >= 6) // "\\\\?\\D:\\new"
        {
            // plain path: the exact form
            DWORD attrs = GetFileAttributesW(path.substr(0, end + 1).c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES)
            {
                above = SalZoneRealFolder(path.substr(0, end + 1));
                break;
            }
            if (!SalZoneIsGone(GetLastError()))
                return;
            end = path.rfind(L'\\', end - 1);
        }
        if (above.empty() || Names.size() >= SAL_ZONE_NAMES_MAX || !TempFolder.empty() && SalZoneIsBelow(above, TempReal))
            return;
        CHolder h = {OpenAny(above)};
        if (h.H == INVALID_HANDLE_VALUE || SalZoneVolumeHasNoStreams(h.H))
            return;
        Names.push_back({above + path.substr(end + 1) + L'\\', above});
    }

    void StartWatches()
    {
        std::vector<std::pair<std::wstring, std::vector<CSalZoneWatch::CPlace>>> bases; // that of the target first
        for (const CPlace& place : Places)
        {
            const std::wstring base = CSalZoneWatch::GetBase(place.Real);
            auto of = std::find_if(bases.begin(), bases.end(), [&](const auto& known)
                                   { return known.first.size() == base.size() && SalZoneIsBelow(base, known.first); });
            if (of == bases.end())
                of = bases.insert(bases.end(), {base, std::vector<CSalZoneWatch::CPlace>()});
            of->second.push_back({place.Real, place.Deep, place.All});
        }
        for (const auto& name : Names)
        {
            const std::wstring base = CSalZoneWatch::GetBase(name.second);
            auto of = std::find_if(bases.begin(), bases.end(), [&](const auto& known)
                                   { return known.first.size() == base.size() && SalZoneIsBelow(base, known.first); });
            if (of == bases.end())
                of = bases.insert(bases.end(), {base, std::vector<CSalZoneWatch::CPlace>()});
            of->second.push_back({name.first, true, false, true});
        }
        for (const auto& base : bases)
        {
            Watches.push_back(std::unique_ptr<CSalZoneWatch>(new CSalZoneWatch));
            Watches.back()->Start(base.first, base.second, Outs, TempFolder.empty() ? std::wstring() : TempReal);
        }
    }

    // what the watch of one disk or share told
    void FinishWatch(const CSalZoneWatch& watch, std::vector<std::wstring>& links)
    {
        CSalZoneFound found;
        CSalZoneWalkRule rule;
        rule.From = watch.GetFrom();
        rule.To = MAXLONGLONG; // a scanner can have touched the file since: that must not cost it the mark
        std::vector<std::wstring> except;
        rule.Except = &except;
        {
            // also when the watch cannot tell any more: what it told before is true, and only it knows what was moved out of the places
            if (!TempFolder.empty())
                except.push_back(TempReal);
            std::vector<std::wstring> folders;
            watch.Collect(Progress, found.Files, folders);
            SalZoneWalk(Progress, folders, rule, found); // the new ones
        }
        const bool moved = !OnlyWatch && watch.HasMovedFolders(Progress); // not where only what is new counts: every program writes there
        for (const CSalZoneWatch::CPlace& place : watch.GetPlaces())
        {
            const std::vector<std::wstring> dirs(1, place.Dir);
            except.clear();
            if (place.Named && ((!watch.HasLost() && !moved) || !IsRealFolder(place.Dir)))
                continue;
            if ((watch.HasLost() || moved && place.Deep) && !IsClosed(place.Dir)) // in doubt a file of another program gets the mark rather than one of this one does not
            {
                if (!place.All)
                {
                    except = Outs;
                    Without(except, place.Dir);
                }
                if (!TempFolder.empty())
                    except.push_back(TempReal);
                rule.Shallow = !place.Deep;
                SalZoneWalk(Progress, dirs, rule, found);
            }
            if (!place.All)
                continue;
            except = LinkExcept;
            if (!TempFolder.empty())
                except.push_back(TempReal);
            CSalZoneWalkRule none; // no files
            none.Except = &except;
            CSalZoneFound inTarget;
            SalZoneWalk(Progress, dirs, none, inTarget);
            for (CSalZoneFound::CLink& link : inTarget.Links)
                links.push_back(std::move(link.Path));
        }
        Marker->MarkFiles(found.Files, true);
    }

    static bool IsRealFolder(const std::wstring& dir) // not a file, not a link, and there
    {
        // plain path: the exact form, without the backslash
        CHolder h = {CreateFileW(dir.substr(0, dir.size() - 1).c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL)};
        return h.H != INVALID_HANDLE_VALUE && SalZoneIsRealFolder(h.H);
    }

    // TRUE for a folder that cannot be listed and in which nothing was made: there is nothing to be told
    bool IsClosed(const std::wstring& dir)
    {
        CHolder h = {OpenAny(dir, FILE_LIST_DIRECTORY)};
        if (h.H != INVALID_HANDLE_VALUE || GetLastError() != ERROR_ACCESS_DENIED)
            return false;
        const FILETIME now = TimeOf(dir);
        for (const CPlace& place : Places)
        {
            if (place.Real == dir)
                return CompareFileTime(&now, &place.Time) == 0;
        }
        return false;
    }

    // TRUE when the named path became a link to one of the folders of the system, which it is not in itself
    bool LeadsToSystem(const std::wstring& path, const std::wstring& real) const
    {
        const size_t name = path.rfind(L'\\') + 1;
        const std::wstring is = SalZoneRealFolder(path.substr(0, name)) + path.substr(name);
        return std::any_of(System.begin(), System.end(), [&](const std::wstring& folder)
                           { return SalZoneIsBelow(real, folder) && !SalZoneIsBelow(is, folder); });
    }

    // a named path that was not there before ('links' NULL), or a link in the target: the files changed since the start.
    // 'links' gets the links met on the way
    void Search(const std::wstring& path, std::vector<std::wstring>* links)
    {
        CHolder h = {OpenAny(path)};
        if (h.H == INVALID_HANDLE_VALUE)
            return; // not there, a link to nowhere, or the user may not go there
        FILE_BASIC_INFO info;
        std::wstring real = SalZoneRealPath(h.H);
        if (real.empty() || !GetFileInformationByHandleEx(h.H, FileBasicInfo, &info, sizeof(info)) || SalZoneVolumeHasNoStreams(h.H))
            return;
        bool isDir = (info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (isDir)
            real = SalZoneWithSlash(real);
        if (links != NULL ? IsBelowAny(real, LinkExcept) : LeadsToSystem(path, real))
            return; // a link never leads to the folders of the system
        bool known = IsKnown(real);
        if (known && (links == NULL || !isDir))
            return;
        if (!Walked.insert(links != NULL ? real : real + L'|').second) // of a named path the links are not looked for
            return;
        CSalZoneFound found;
        CSalZoneWalkRule rule; // no files: of a known folder only the links in it are looked for
        if (!known)
        {
            rule.From = Start;
            rule.To = MAXLONGLONG;
            if (SalZoneIsNetwork(h.H)) // the times are those of the server
            {
                LONGLONG there;
                if (SalZoneServerTime(isDir ? real : real.substr(0, real.rfind(L'\\') + 1), NULL, &there))
                    rule.From += there - SalZoneNow() - 20000000; // two seconds for the way there
                else
                    rule.From -= SAL_ZONE_CLOCK_DOUBT;
            }
        }
        if (!isDir)
        {
            if (info.ChangeTime.QuadPart >= rule.From && info.ChangeTime.QuadPart <= rule.To)
                MarkOne(real);
            return;
        }
        std::vector<std::wstring> except = links != NULL ? LinkExcept : System;
        if (links == NULL)
            Without(except, real);
        if (!TempFolder.empty())
        {
            except.push_back(SalZoneWithSlash(TempFolder));
            except.push_back(TempReal);
        }
        for (const std::wstring& seen : Seen)
        {
            if (SalZoneIsBelow(real, seen))
                continue;
            except.push_back(seen); // those in it
            if (links != NULL && SalZoneIsBelow(seen, real))
                links->push_back(seen); // for the links there
        }
        for (const CPlace& place : Places)
        {
            if (known || !place.Deep || SalZoneIsBelow(real, place.Real))
                continue;
            except.push_back(place.Real); // the same
            if (links != NULL && SalZoneIsBelow(place.Real, real))
                links->push_back(place.Real);
        }
        if (!known)
            Seen.push_back(real);
        rule.Except = &except;
        SalZoneWalk(Progress, std::vector<std::wstring>(1, real), rule, found);
        if (links != NULL)
        {
            for (CSalZoneFound::CLink& link : found.Links)
                links->push_back(std::move(link.Path));
        }
        Marker->MarkFiles(found.Files, true);
    }

    // the paths the command names: folders are places, files are compared, the rest is looked at after the end
    void ReadNames()
    {
        std::vector<CSalCommandPath> paths;
        SalCommandNames(SalCommandText(Command, SalZonePlainPath(WorkDir)), SalZonePlainPath(WorkDir), paths, [&]
                        { return Progress.IsCancelled(); });
        auto read = [&](const CSalCommandPath& path, bool literal) // FALSE when it was cancelled
        {
            for (const std::wstring& form : path.Forms) // the longest one that is there is the one meant; it can make any of the others
            {
                if (Progress.IsCancelled()) // before the program runs: it does not run
                    return false;
                const std::wstring windows = SalZoneExactPath(form), exact = literal ? SalZoneLiteralPath(form) : windows;
                std::wstring server;
                if (exact.empty())
                    continue;
                if (exact.compare(0, 8, L"\\\\?\\UNC\\") == 0) // one that does not answer is asked once, not for every path there
                    server = exact.substr(8, exact.find(L'\\', 8) - 8);
                if (!server.empty() && Silent.count(server) != 0)
                    continue;
                // plain path: the exact form
                DWORD attrs = GetFileAttributesW(exact.c_str());
                if (attrs == INVALID_FILE_ATTRIBUTES)
                {
                    DWORD err = GetLastError();
                    if (!server.empty() && (err == ERROR_BAD_NETPATH || err == ERROR_NETWORK_UNREACHABLE || err == ERROR_HOST_UNREACHABLE || err == ERROR_SEM_TIMEOUT || err == ERROR_UNEXP_NET_ERR))
                        Silent.insert(server);
                    else
                        Late.insert(exact);
                    continue;
                }
                CNamedFile file;
                file.Path = exact;
                CHolder there = {OpenAny(exact)};
                if (there.H == INVALID_HANDLE_VALUE && SalZoneIsGone(GetLastError()))
                    Late.insert(exact); // a link to nowhere: the program can make what it leads to
                else if (attrs & FILE_ATTRIBUTE_DIRECTORY)
                    Found[exact] |= !(path.Part && &form == &path.Forms.back());
                else if (exact != Archive && !(literal && exact == windows) && file.Before.Read(exact))
                    Files.push_back(std::move(file));
                break;
            }
            return true;
        };
        for (const CSalCommandPath& path : paths)
        {
            if (!read(path, false))
                return;
            // which of the two the program does is not known: both are looked at
            if (std::any_of(path.Forms.begin(), path.Forms.end(), [](const std::wstring& form)
                            { return SalZoneLiteralPath(form) != SalZoneExactPath(form); }) &&
                !read(path, true))
                return;
        }
    }

    std::vector<std::unique_ptr<CSalZoneWatch>> Watches; // one of every disk or share; that of the target is the first one
    std::vector<CPlace> Places;                          // the target is the first one
    std::vector<std::pair<std::wstring, std::wstring>> Names; // paths of AddName, with a backslash at the end, and the folder above that was there
    std::map<std::wstring, bool> Found;                  // folders that are named; TRUE = whole
    std::vector<std::wstring> System;          // folders of the system and of the programs' data
    std::vector<std::wstring> Common;          // and those everybody writes to
    std::vector<std::wstring> Outs;            // 'System' and the folders of temporary files: left out below a place
    std::vector<std::wstring> LinkExcept;      // 'System' without what the target lies in
    std::vector<CNamedFile> Files;             // that were there before the run
    std::set<std::wstring> Late;               // paths that were not: looked at after the end
    std::set<std::wstring> Silent;             // servers that do not answer
    std::set<std::wstring> Walked;             // folders and files searched
    std::vector<std::wstring> Seen;            // folders searched, where Windows says they are
    std::wstring TempReal;                     // the temporary folder, where Windows says it is
    bool Prepared;
    bool NoMemory;
    LONGLONG Start;
    CSalZoneMarker* Marker;
};

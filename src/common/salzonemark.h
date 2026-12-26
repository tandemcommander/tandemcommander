// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salzonemark.h
//
// Feature 554: the Mark of the Web of an archive is given to the files unpacked from it.
//
// Windows keeps where a downloaded file came from in its alternate data stream "Zone.Identifier"
// ("[ZoneTransfer]", ZoneId, often ReferrerUrl and HostUrl). Protected View, the block of macros
// and SmartScreen look there, so a file unpacked without it passed as a file of this computer.
//
//   - CSalZoneMark reads the mark of the archive: the bytes as they are. A mark that is there and
//     cannot be read counts as "from the Internet" (fail closed), one longer than 64 KB is replaced
//     by a short one with the same zone.
//   - SalZoneMarkFile gives it to a file that is open. Measured (probe/ads_facts.py): sharing is
//     per stream, so it works while the file is open for writing with share 0; a read-only file
//     refuses it, so the bit is taken off through the open handle and put back.
//   - Only a volume with FILE_NAMED_STREAMS gets it: a WSL share (9P) opens the stream's name too,
//     and leaves a separate file beside every unpacked one.
//   - SalZoneMarkFolder gives it to every file below a folder (an external archiver's output); a
//     loop, not a recursion, and links are not entered. Times and attributes stay as they were.
//
// The paths are given in the exact form (\\?\...). Header-only, wide API only; checked by saltests.
//
//*****************************************************************************

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define SAL_ZONE_MARK_MAX 65536 // a mark has some hundred bytes; a longer one is not copied to every file

#define SAL_ZONE_INTERNET 3

// TRUE when the error of opening the stream says that the file has no mark; 'noStreams' = the volume
// has no named streams at all. Any other error: the mark is there and could not be read.
inline bool SalZoneMarkIsMissing(DWORD err, bool noStreams)
{
    switch (err)
    {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_NAME: // FAT and exFAT
    case ERROR_BAD_PATHNAME:
    case ERROR_INVALID_PARAMETER:
    case ERROR_INVALID_FUNCTION:
    case ERROR_NOT_SUPPORTED:
        return true;
    }
    return noStreams;
}

// The Windows setting "Do not preserve zone information in file attachments" (SaveZoneInformation):
// 1 = do not preserve, 2 = preserve. The computer's value wins, then the user's; anything else says
// nothing. TRUE = no marks are written.
inline bool SalZonePolicyDropsMark(bool machineSet, DWORD machine, bool userSet, DWORD user)
{
    if (machineSet && (machine == 1 || machine == 2))
        return machine == 1;
    return userSet && user == 1;
}

// the zone (0 to 4) a mark's text names in its section [ZoneTransfer], SAL_ZONE_INTERNET when none can be read
inline int SalZoneOfText(const char* text, size_t size)
{
    bool inSection = false;
    size_t i = 0;
    while (i < size)
    {
        while (i < size && (text[i] == '\r' || text[i] == '\n' || text[i] == ' ' || text[i] == '\t'))
            i++;
        size_t end = i;
        while (end < size && text[end] != '\r' && text[end] != '\n')
            end++;
        const char* s = text + i;
        size_t len = end - i;
        while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t'))
            len--;
        if (len > 0 && s[0] == '[')
            inSection = len == 14 && _strnicmp(s, "[ZoneTransfer]", 14) == 0;
        else if (inSection && len > 6 && _strnicmp(s, "ZoneId", 6) == 0)
        {
            size_t j = 6;
            while (j < len && (s[j] == ' ' || s[j] == '\t'))
                j++;
            if (j < len && s[j] == '=')
            {
                j++;
                while (j < len && (s[j] == ' ' || s[j] == '\t'))
                    j++;
                return j + 1 == len && s[j] >= '0' && s[j] <= '4' ? s[j] - '0' : SAL_ZONE_INTERNET;
            }
        }
        i = end;
    }
    return SAL_ZONE_INTERNET;
}

// "<path>:Zone.Identifier", malloc'ed; NULL when memory is low
inline WCHAR* SalZoneStreamPathAlloc(const WCHAR* path)
{
    static const WCHAR stream[] = L":Zone.Identifier";
    size_t len = wcslen(path);
    WCHAR* p = (WCHAR*)malloc(len * sizeof(WCHAR) + sizeof(stream));
    if (p != NULL)
    {
        memcpy(p, path, len * sizeof(WCHAR));
        memcpy(p + len, stream, sizeof(stream));
    }
    return p;
}

// TRUE when the volume of the open file says it has no named streams
inline bool SalZoneVolumeHasNoStreams(HANDLE file)
{
    DWORD flags = 0;
    return GetVolumeInformationByHandleW(file, NULL, 0, NULL, NULL, &flags, NULL, 0) &&
           (flags & FILE_NAMED_STREAMS) == 0;
}

class CSalZoneMark
{
public:
    CSalZoneMark() : Heap(NULL), Size(0) { Short[0] = 0; }
    ~CSalZoneMark() { free(Heap); }
    CSalZoneMark(const CSalZoneMark&) = delete;
    CSalZoneMark& operator=(const CSalZoneMark&) = delete;

    bool IsEmpty() const { return Size == 0; }
    const char* Data() const { return Heap != NULL ? Heap : Short; }
    DWORD GetSize() const { return Size; }

    void Clear()
    {
        free(Heap);
        Heap = NULL;
        Size = 0;
    }

    void SetZone(int zone)
    {
        Clear();
        strcpy_s(Short, "[ZoneTransfer]\r\nZoneId=3\r\n");
        Short[23] = (char)('0' + zone);
        Size = (DWORD)strlen(Short);
    }

    // the mark of the file 'path' (exact form); empty when it has none
    void Read(const WCHAR* path)
    {
        Clear();
        WCHAR* name = SalZoneStreamPathAlloc(path);
        char* data = (char*)malloc(SAL_ZONE_MARK_MAX + 1);
        if (name == NULL || data == NULL)
            SetZone(SAL_ZONE_INTERNET);
        else
        {
            HANDLE h = OpenExisting(name, GENERIC_READ);
            if (h == INVALID_HANDLE_VALUE)
            {
                DWORD err = GetLastError();
                if (!SalZoneMarkIsMissing(err, false) && !SalZoneMarkIsMissing(err, ArchiveHasNoStreams(path)))
                    SetZone(SAL_ZONE_INTERNET);
            }
            else
            {
                DWORD got = 0, part = 0;
                BOOL ok = TRUE;
                while (got <= SAL_ZONE_MARK_MAX &&
                       (ok = ReadFile(h, data + got, SAL_ZONE_MARK_MAX + 1 - got, &part, NULL)) != FALSE && part > 0)
                    got += part;
                CloseHandle(h);
                if (!ok)
                    SetZone(SAL_ZONE_INTERNET);
                else if (got > SAL_ZONE_MARK_MAX)
                {
                    while (got > 0 && data[got - 1] != '\n' && data[got - 1] != '\r')
                        got--; // the last line may be cut
                    SetZone(SalZoneOfText(data, got));
                }
                else if (got > 0)
                {
                    Heap = data;
                    Size = got;
                    data = NULL;
                }
            }
        }
        free(name);
        free(data);
    }

private:
    static HANDLE OpenExisting(const WCHAR* name, DWORD access)
    {
        // plain path: the caller gives the exact form
        return CreateFileW(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    }

    // also when the archive itself cannot be opened: then nothing is unpacked from it
    static bool ArchiveHasNoStreams(const WCHAR* path)
    {
        HANDLE h = OpenExisting(path, 0);
        if (h == INVALID_HANDLE_VALUE)
            return true;
        bool none = SalZoneVolumeHasNoStreams(h);
        CloseHandle(h);
        return none;
    }

    char* Heap;
    char Short[32];
    DWORD Size;
};

// Gives the mark to the file 'path' (exact form), which is open as 'file' with the right to write its
// attributes. 'keepTimes': its times are put back (a finished file); else they are left to the one who
// is writing the file - times set through its handle would stop following the writes.
// ERROR_SUCCESS, ERROR_NOT_SUPPORTED (a volume without named streams) or the error.
inline DWORD SalZoneMarkFile(HANDLE file, const WCHAR* path, const CSalZoneMark& mark, bool keepTimes)
{
    if (mark.IsEmpty())
        return ERROR_SUCCESS;
    if (SalZoneVolumeHasNoStreams(file))
        return ERROR_NOT_SUPPORTED;
    WCHAR* name = SalZoneStreamPathAlloc(path);
    if (name == NULL)
        return ERROR_NOT_ENOUGH_MEMORY;

    FILE_BASIC_INFO was;
    bool known = GetFileInformationByHandleEx(file, FileBasicInfo, &was, sizeof(was)) != FALSE;
    bool readOnly = known && (was.FileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
    if (known && was.FileAttributes == 0)
        was.FileAttributes = FILE_ATTRIBUTE_NORMAL; // 0 would mean "leave them"
    if (readOnly)
    {
        FILE_BASIC_INFO off = {0}; // a time of 0 is left as it is
        off.FileAttributes = was.FileAttributes & ~FILE_ATTRIBUTE_READONLY;
        if (off.FileAttributes == 0)
            off.FileAttributes = FILE_ATTRIBUTE_NORMAL;
        SetFileInformationByHandle(file, FileBasicInfo, &off, sizeof(off));
    }

    DWORD err = ERROR_SUCCESS;
    HANDLE h;
    for (int i = 0;; i++)
    {
        // OPEN_ALWAYS, not CREATE_ALWAYS: that one is refused for a hidden or system file
        // plain path: the caller gives the exact form
        h = CreateFileW(name, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        err = h == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        if (err != ERROR_SHARING_VIOLATION || i == 4)
            break;
        Sleep(20); // an antivirus program looking at the new file
    }
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        if (!WriteFile(h, mark.Data(), mark.GetSize(), &written, NULL) || !SetEndOfFile(h))
            err = GetLastError();
        else if (written != mark.GetSize())
            err = ERROR_DISK_FULL;
        CloseHandle(h);
    }
    free(name);

    if (readOnly || known && keepTimes)
    {
        FILE_BASIC_INFO back = {0};
        if (keepTimes)
            back = was;
        back.FileAttributes = was.FileAttributes;
        if (!SetFileInformationByHandle(file, FileBasicInfo, &back, sizeof(back)) && err == ERROR_SUCCESS)
            err = GetLastError();
    }
    return err;
}

// Gives the mark to every file below the folder 'dir' (exact form). Returns the number of files and
// folders it could not do (0 also on a volume without named streams), '*firstErr' the first error.
inline int SalZoneMarkFolder(const WCHAR* dir, const CSalZoneMark& mark, DWORD* firstErr)
{
    struct CItem
    {
        CItem* Next;
        WCHAR Path[1];
    };
    struct CJoin
    {
        static CItem* Make(const WCHAR* path, const WCHAR* name)
        {
            size_t len = wcslen(path), add = wcslen(name);
            CItem* item = (CItem*)malloc(sizeof(CItem) + (len + 1 + add + 2) * sizeof(WCHAR));
            if (item == NULL)
                return NULL;
            item->Next = NULL;
            memcpy(item->Path, path, len * sizeof(WCHAR));
            if (add > 0)
            {
                item->Path[len++] = L'\\';
                memcpy(item->Path + len, name, add * sizeof(WCHAR));
            }
            item->Path[len + add] = 0;
            return item;
        }
    };

    *firstErr = ERROR_SUCCESS;
    if (mark.IsEmpty())
        return 0;
    int failed = 0;
    auto fail = [&failed, firstErr](DWORD err)
    {
        if (failed++ == 0)
            *firstErr = err;
    };
    CItem* todo = CJoin::Make(dir, L"");
    if (todo == NULL)
        fail(ERROR_NOT_ENOUGH_MEMORY);
    while (todo != NULL)
    {
        CItem* folder = todo;
        todo = folder->Next;
        size_t len = wcslen(folder->Path);
        wcscpy_s(folder->Path + len, 3, L"\\*"); // Make left the room
        WIN32_FIND_DATAW data;
        // plain path: the caller gives the exact form
        HANDLE find = FindFirstFileW(folder->Path, &data);
        DWORD err = find == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        folder->Path[len] = 0;
        if (find == INVALID_HANDLE_VALUE)
        {
            if (err != ERROR_FILE_NOT_FOUND)
                fail(err);
            free(folder);
            continue;
        }
        do
        {
            if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
                continue;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(data.dwReserved0))
                continue; // a link: what it leads to was not unpacked here
            CItem* item = CJoin::Make(folder->Path, data.cFileName);
            if (item == NULL)
            {
                fail(ERROR_NOT_ENOUGH_MEMORY);
                continue;
            }
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                item->Next = todo;
                todo = item;
                continue;
            }
            // plain path: the caller gives the exact form
            HANDLE file = CreateFileW(item->Path, FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                                      FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            if (file == INVALID_HANDLE_VALUE)
                fail(GetLastError());
            else
            {
                err = SalZoneMarkFile(file, item->Path, mark, true);
                CloseHandle(file);
                if (err != ERROR_SUCCESS && err != ERROR_NOT_SUPPORTED)
                    fail(err);
            }
            free(item);
        } while (FindNextFileW(find, &data));
        err = GetLastError();
        if (err != ERROR_NO_MORE_FILES)
            fail(err);
        FindClose(find);
        free(folder);
    }
    return failed;
}

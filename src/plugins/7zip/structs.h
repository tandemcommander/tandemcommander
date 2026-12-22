// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "Common/MyString.h"
#include "Common/StringConvert.h"

// Plugin interface 104: every char* name/path crossing the Salamander
// interface is UTF-8, while 7za works with UTF-16 (UString/BSTR). Use these
// two helpers at that boundary - 7za's GetUnicodeString()/GetAnsiString()
// default to CP_ACP and would mangle (or drop) any non-ASCII name.
// feature 089: names are WTF-8 (feature 066) - a name with an unpaired UTF-16
// surrogate must come through unchanged in both directions, so the shared
// plug-in converters (splunicode.h) are used; 7za's own conversion is kept
// only as the fallback for bytes that are not UTF-8 at all (as before).
inline UString U8ToUString(const char* u8)
{
    WCHAR* w = SplU8ToWAlloc(u8);
    if (w == NULL)
        return MultiByteToUnicodeString(u8 != NULL ? u8 : "", CP_UTF8);
    UString s(w);
    free(w);
    return s;
}
inline AString UStringToU8(const UString& s)
{
    char* u8 = SplWToU8Alloc(s.Ptr());
    if (u8 == NULL)
        return UnicodeStringToMultiByte(s, CP_UTF8);
    AString a(u8);
    free(u8);
    return a;
}

// feature 087: empties a string that held a password. SecureZeroMemory over the
// text cannot be optimised away; Wipe_and_Empty then clears the rest of the buffer.
inline void WipeUString(UString& s)
{
    if (s.Len() != 0)
        SecureZeroMemory(s.GetBuf(), s.Len() * sizeof(wchar_t));
    s.Wipe_and_Empty();
}

struct CUpdateInfo
{
    bool NewData;
    bool NewProperties;

    bool ExistsInArchive;
    int ArchiveItemIndex;

    bool ExistsOnDisk;
    int FileItemIndex;
    bool IsAnti;

    // feature 113: a file on disk that replaces an archived item (overwrite answered Yes / All);
    // the item is not on the update list, so the file must be stored - it cannot be skipped
    bool Replaces = false;
};

// used in updatecallback
struct CFileItem
{
    UINT32 Attributes;
    FILETIME CreationTime;
    FILETIME LastAccessTime;
    FILETIME LastWriteTime;
    UINT64 Size;
    UString Name;
    UString FullPath;
    bool IsDir;

    BOOL CanDelete; // TRUE if Overwrite was chosen when updating the archive, otherwise FALSE

    // 'sourcePath', 'archiveRoot' and 'name' are UTF-8 strings from the interface
    CFileItem(const char* sourcePath, const char* archiveRoot, const char* name, DWORD attr, UINT64 size, FILETIME lastWrite, bool isDir)
    {
        // if archiveRoot is empty, the name must not start with a backslash '\'
        if (strlen(archiveRoot) > 0)
            Name = U8ToUString(archiveRoot) + UString(L"\\") + U8ToUString(name);
        else
            Name = U8ToUString(name);

        // feature 528: a root ("C:\") already ends with the backslash
        size_t sourceLen = strlen(sourcePath);
        BOOL slash = sourceLen == 0 || sourcePath[sourceLen - 1] != '\\';
        FullPath = U8ToUString(sourcePath) + UString(slash ? L"\\" : L"") + U8ToUString(name);
        Attributes = attr;
        Size = size;
        LastWriteTime = CreationTime = LastAccessTime = lastWrite;
        IsDir = isDir;

        CanDelete = FALSE;
    }
};

// used in extractcallback
struct CArchiveItem
{
    UString NameInArchive; // in the archive (i.e. including the path)
    UString Name;
    DWORD Attr;
    FILETIME LastWrite;
    UINT64 Size;
    bool IsDir;
    UINT32 Idx;
    bool NameIsStoredName; // feature 089: 'Name' (the cleaned name) equals the name stored in the archive

    CArchiveItem(UINT32 idx, UString name, UINT64 size, DWORD attr, FILETIME lastWrite, bool isDir,
                 bool nameIsStoredName = true)
    {
        Idx = idx;
        NameIsStoredName = nameIsStoredName;
        //    NameInArchive = nameInArchive;
        Name = name;
        Size = size;
        Attr = attr;
        LastWrite = lastWrite;
        IsDir = isDir;
    }
};

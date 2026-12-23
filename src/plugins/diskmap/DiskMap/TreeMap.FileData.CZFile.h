// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "Utils.Array.h"
#include "System.WorkerThread.h"
#include <new>
//#include <stdio.h>

#define ARRAY_BLOCKSIZE_CFILELIST 64
#define MAXREPORTEDFILES 256

#define FILESIZE_DATA 0
#define FILESIZE_REAL 1
#define FILESIZE_DISK 2

#define MYNULL ((TCHAR*)-1)

class CZFile;
class CZDirectory;

// 545: what the shell says about the item 'path' (UTF-8). The shell does not take the \\?\ form (it returned
// nothing: the file type was missing in every tooltip) and reads the plain form of 'a.' as 'a': an item with
// such a name, or with a longer path than the shell takes, is asked about by its name and kind only
inline DWORD_PTR ZShellInfoU8(const char* path, SHFILEINFOW* shfi, UINT flags)
{
    WCHAR* wPath = SplU8ToWAlloc(path);
    if (wPath == NULL)
        return 0;
    DWORD_PTR ret;
    if ((flags & SHGFI_USEFILEATTRIBUTES) == 0 && !SalPathWin32AltersW(wPath) && wcslen(wPath) < MAX_PATH)
    {
        // plain path: a name Windows reads as another one was left out above
        ret = SHGetFileInfoW(wPath, 0, shfi, sizeof(*shfi), flags);
    }
    else
    {
        WCHAR* wExact = wcschr(wPath, L'\\') != NULL ? SplU8ToWExtAlloc(path) : NULL; // a bare name: only its text
        DWORD attr = wExact != NULL ? GetFileAttributesW(wExact) : INVALID_FILE_ATTRIBUTES;
        free(wExact);
        BOOL dir = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const WCHAR* slash = wcsrchr(wPath, L'\\');
        const WCHAR* name = slash != NULL && slash[1] != 0 ? slash + 1 : wPath;
        // plain path: only the text of the name counts (SHGFI_USEFILEATTRIBUTES), no file is looked at
        ret = SHGetFileInfoW(name, dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, shfi, sizeof(*shfi),
                             flags | SHGFI_USEFILEATTRIBUTES);
    }
    free(wPath);
    return ret;
}

class CZFile
{
protected:
    TCHAR* _name;
    TCHAR* _ext; //points to the dot or NULL
    size_t _namelen;
    INT64 _datasize;
    INT64 _realsize;
    INT64 _disksize;
    CZDirectory* _parent;

    FILETIME _createtime;
    FILETIME _modifytime;

    // feature 211: the full or relative name, *ok FALSE when a part does not fit (the callers give 0)
    size_t GetNameAux(CZDirectory* root, TCHAR* buff, size_t size, BOOL* ok);

public:
    CZFile(CZDirectory* parent, TCHAR const* name, INT64 datasize, INT64 realsize, INT64 disksize, FILETIME* createtime, FILETIME* modifytime)
    {
        this->_parent = parent;
        this->_namelen = _tcslen(name);
        this->_name = (TCHAR*)malloc((this->_namelen + 1) * sizeof TCHAR);
        if (this->_name == NULL)
            throw std::bad_alloc(); // feature 514: ends the scan (CZRoot::PopulateThreadProc)
        _tcscpy(this->_name, name);

        this->_datasize = datasize;
        this->_realsize = realsize;
        this->_disksize = disksize;

        if (createtime)
            this->_createtime = *createtime;
        if (modifytime)
            this->_modifytime = *modifytime;

        this->_ext = MYNULL;
    }
    virtual ~CZFile()
    {
        free(this->_name);
    }
    TCHAR const* GetName() { return this->_name; }
    size_t GetNameLen() { return this->_namelen; }
    TCHAR* GetExt()
    {
        if (this->_ext != MYNULL)
            return this->_ext;
        else
            return CalcExt();
    }
    virtual TCHAR* CalcExt()
    {
        //this->_ext = _tcsrchr(this->_name, '.');
        this->_ext = this->_name + this->_namelen; //points to the null terminator
        while (--this->_ext != this->_name && *this->_ext != '.')
            ;
        if (*this->_ext != '.')
            this->_ext = NULL;
        return this->_ext;
    }
    FILETIME* GetCreateTime() { return &this->_createtime; }
    FILETIME* GetModifyTime() { return &this->_modifytime; }
    size_t GetFullName(TCHAR* buff, size_t size);
    size_t GetRelativeName(CZDirectory* root, TCHAR* buff, size_t size);
    CZDirectory* GetParent() { return this->_parent; }

    /*CWorkerThread *BeginAsyncIconLoad(HWND owner, UINT msg)
	{
		CWorkerThread *mythread = new CWorkerThread(
			NULL,
			CZIconLoader::IconLoadThreadProc,
			this, 
			owner, 
			msg, 
			this,
			FALSE);
		return mythread;
	}*/

    // 'displayName'/'typeName' receive UTF-8 output (the tree stores UTF-8 names since plugin
    // interface 104); the query goes through the W shell API so Unicode names work
    void LoadFileInfo(TCHAR* displayName, TCHAR* typeName)
    {
        SHFILEINFOW shfi;
        TCHAR path[3 * MAX_PATH + 1]; // UTF-8 path (up to 3 bytes per character)
        UINT flags = 0;
        if (displayName)
        {
            flags |= SHGFI_DISPLAYNAME;
            displayName[0] = TEXT('\0');
        }
        if (typeName)
        {
            flags |= SHGFI_TYPENAME;
            typeName[0] = TEXT('\0');
        }
        if (flags)
        {
            this->GetFullName(path, ARRAYSIZE(path));
            // a path that does not fit: by the text of the name only (the name alone would be looked up in the
            // current folder of the process)
            DWORD_PTR result = path[0] != 0 ? ZShellInfoU8(path, &shfi, flags)
                                            : ZShellInfoU8(this->_name, &shfi, flags | SHGFI_USEFILEATTRIBUTES);

            if (result != 0)
            {
                // caller buffers: displayName >= 3*MAX_PATH, typeName is _sftype[80] (MAX_TYPELEN);
                // SplWToU8 safely truncates (empties the buffer) if a name does not fit
                if (displayName)
                    SplWToU8(shfi.szDisplayName, displayName, 3 * MAX_PATH);
                if (typeName)
                    SplWToU8(shfi.szTypeName, typeName, 80);
            }
        }
    }

    //INT64 GetSize() { return this->_datasize; }
    INT64 GetSizeEx(int sizeid = FILESIZE_REAL)
    {
        switch (sizeid)
        {
        case FILESIZE_DATA:
            return this->_datasize;
        case FILESIZE_REAL:
            return this->_realsize;
        case FILESIZE_DISK:
            return this->_disksize;
        default:
            return -1;
        }
    }
    virtual BOOL IsDirectory() { return FALSE; }
};

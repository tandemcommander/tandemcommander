// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salreopen.h
//
// Feature 559: a read or write failed and the user pressed Retry. The handle can be dead (the network connection it was opened
// over has gone), so the file is opened again and the work goes on where it stopped - in the same file, with all that was written so far.
// Until then a file that had been created was created again, that is emptied, and its beginning was zeros.
//
// CSalMadeFile: a file that could not be finished is removed only as long as its path leads to it.
//
// Header-only; checked by saltests (reopen559_tests.inc).
//
//*****************************************************************************

#include <windows.h>

#include "salsamefile.h"

class CSalReopen
{
public:
    // before the handle is closed for the first time. 'pos' = where the read or write that failed had begun
    void Remember(HANDLE file, LONGLONG pos)
    {
        LARGE_INTEGER size;
        Needed = GetFileSizeEx(file, &size) && size.QuadPart < pos ? size.QuadPart : pos; // the caller can have moved behind the end
        BY_HANDLE_FILE_INFORMATION info;
        if (GetFileInformationByHandle(file, &info)) // else what is known from before is still right
        {
            Info = info;
            Known = true;
        }
    }

    // opens the file at 'path' (the exact form) as it is, at the position 'pos'. INVALID_HANDLE_VALUE: GetLastError() says why;
    // ERROR_FILE_INVALID = it is another file by now, or it has lost some of its data
    HANDLE Open(const WCHAR* path, DWORD access, DWORD share, DWORD flagsAndAttributes, LONGLONG pos) const
    {
        // plain path: the caller gives the exact form
        HANDLE file = CreateFileW(path, access, share, NULL, OPEN_EXISTING, flagsAndAttributes, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return file;
        BY_HANDLE_FILE_INFORMATION now;
        LARGE_INTEGER size, to;
        to.QuadPart = pos;
        DWORD err = ERROR_SUCCESS;
        if (!GetFileSizeEx(file, &size) && Known) // else a disk or another device, which has no size
            err = GetLastError();
        else if (Known && size.QuadPart < Needed ||
                 Known && GetFileInformationByHandle(file, &now) &&
                     (now.dwVolumeSerialNumber != Info.dwVolumeSerialNumber || now.nFileIndexHigh != Info.nFileIndexHigh || now.nFileIndexLow != Info.nFileIndexLow))
            err = ERROR_FILE_INVALID;
        else if (!SetFilePointerEx(file, to, NULL, FILE_BEGIN))
            err = GetLastError();
        if (err == ERROR_SUCCESS)
            return file;
        CloseHandle(file);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

private:
    LONGLONG Needed = 0; // so many bytes the file has to have
    bool Known = false;
    BY_HANDLE_FILE_INFORMATION Info = {0};
};

// a file the program has made: when it cannot be finished, it is to be removed - unless its path leads to another file by now (another disk under the
// same letter, a file somebody has put there). In doubt it stays
class CSalMadeFile
{
public:
    void Made(HANDLE file) { SalFileIdentityFromHandle(file, &Id); } // right after it was made

    BOOL Remove(const WCHAR* path) const // the exact form
    {
        // plain path: the caller gives the exact form
        const HANDLE file = CreateFileW(path, DELETE | FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return FALSE;
        CSalFileIdentity now;
        BOOL ok = SalFileIdentityFromHandle(file, &now) && SalFileIdMatch(Id, now) == simEqual;
        if (ok)
        {
            FILE_BASIC_INFO basic = {0}; // times: not changed
            basic.FileAttributes = FILE_ATTRIBUTE_NORMAL;
            if (now.Attr & FILE_ATTRIBUTE_READONLY)
                SetFileInformationByHandle(file, FileBasicInfo, &basic, sizeof(basic));
            FILE_DISPOSITION_INFO remove = {TRUE};
            ok = SetFileInformationByHandle(file, FileDispositionInfo, &remove, sizeof(remove));
        }
        CloseHandle(file);
        return ok;
    }

private:
    CSalFileIdentity Id = {0};
};

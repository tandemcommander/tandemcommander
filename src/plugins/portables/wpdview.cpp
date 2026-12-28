// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdview.cpp
	Feature 562: F3 and Enter on a file of a device (see wpdview.h).
*/

#include "precomp.h"
#include "wpdview.h"
#include "globals.h"
#include "lang/lang.rh"
#include "../../common/salwpdrules.h"
#include <splunicode.h>

// The copies opened by Enter: the program that has them open cannot be asked when it is done with them, so
// they stay until the plug-in is unloaded. A manual-reset event, as the disk cache wants its locks.
static HANDLE s_openedLock = nullptr;
static volatile LONG s_onceOnly = 0;

// a new file of ours that does not become the copy
static void DropFile(const char* pathU8)
{
    WCHAR* path = SplU8ToWExtAlloc(pathU8); // exactly this name (545)
    if (path == nullptr)
        return;
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(path);
    free(path);
}

// the file 'info' whole into the new or empty file 'targetU8'; a failure leaves no file. S_FALSE = the device
// ended the file early
static HRESULT CopyWhole(CWpdObjects& obj, const CWpdObjectInfo& info, const char* targetU8, ULONGLONG& size, bool& localError)
{
    localError = false;
    size = 0;
    HRESULT hr = obj.OpenRead(info.Id);
    if (FAILED(hr))
        return hr;
    WCHAR* path = SplU8ToWExtAlloc(targetU8); // exactly this name (545)
    HANDLE h = INVALID_HANDLE_VALUE;
    if (path != nullptr)
        h = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    else
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    if (h == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        localError = true;
        free(path);
        obj.CloseStream();
        return hr;
    }
    for (;;)
    {
        ULONG got = 0;
        hr = obj.Read(got);
        if (FAILED(hr) || got == 0) // (only no data is the end, a short read is not)
            break;
        DWORD written = 0;
        if (!WriteFile(h, obj.Data(), got, &written, nullptr) || written != got)
        {
            DWORD e = GetLastError();
            hr = HRESULT_FROM_WIN32(e != ERROR_SUCCESS ? e : ERROR_DISK_FULL);
            localError = true;
            break;
        }
        size += got;
    }
    obj.CloseStream();
    if (SUCCEEDED(hr))
        hr = info.HasSize && size != info.Size ? S_FALSE : S_OK;
    if (hr == S_OK && info.HasTime)
        SetFileTime(h, nullptr, nullptr, &info.LastWrite);
    if (!CloseHandle(h) && hr == S_OK)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        localError = true;
    }
    if (hr == S_OK) // for reading only: a program says so instead of saving changes nobody would send back
        SetFileAttributesW(path, FILE_ATTRIBUTE_READONLY);
    else
        DropFile(targetU8);
    free(path);
    return hr;
}

// Is the copy in the cache still what was read from the device? A program can have changed it (after clearing the
// read-only attribute); shown again it would look like the file on the phone.
static bool CopyIsUntouched(const char* pathU8, const CWpdObjectInfo& info)
{
    WCHAR* path = SplU8ToWExtAlloc(pathU8); // exactly this name (545)
    if (path == nullptr)
        return false;
    WIN32_FILE_ATTRIBUTE_DATA d;
    BOOL read = GetFileAttributesExW(path, GetFileExInfoStandard, &d);
    free(path);
    if (!read || (d.dwFileAttributes & FILE_ATTRIBUTE_READONLY) == 0)
        return false;
    ULARGE_INTEGER size, now, was;
    size.LowPart = d.nFileSizeLow;
    size.HighPart = d.nFileSizeHigh;
    if (info.HasSize && size.QuadPart != info.Size)
        return false;
    now.LowPart = d.ftLastWriteTime.dwLowDateTime;
    now.HighPart = d.ftLastWriteTime.dwHighDateTime;
    was.LowPart = info.LastWrite.dwLowDateTime;
    was.HighPart = info.LastWrite.dwHighDateTime;
    // (FAT keeps the time in steps of two seconds)
    return !info.HasTime || (now.QuadPart > was.QuadPart ? now.QuadPart - was.QuadPart : was.QuadPart - now.QuadPart) <= 20000000;
}

static void ShowFailure(HWND parent, const std::string& disp, HRESULT hr, bool localError)
{
    if (hr == FX_E_CANCELLED)
        return;
    std::string text = hr == S_FALSE ? std::string(WpdText(IDS_ERRINCOMPLETE))
                                     : WpdFormat(localError ? IDS_ERRLOCALWRITE : IDS_ERRREAD, WpdErrorTextU8(hr));
    SalamanderGeneral->DialogError(parent, BUTTONS_OK, disp.c_str(), text.c_str(), WpdText(IDS_ERRTITLE));
}

// What the panel's item is now, its key in the disk cache and the name of the copy.
struct CWpdCopy
{
    std::string Disp; // the item's whole path, for messages
    CWpdObjectInfo Info;
    std::string Key;
    std::string LocalName;

    // the copy under Key was changed; it stays (it may be open), the file is read again beside it
    void UseAnotherKey()
    {
        Key += "|once" + std::to_string(InterlockedIncrement(&s_onceOnly));
    }
};

static HRESULT PrepareCopy(CWpdObjects& obj, const CWpdSelItem& item, CWpdCopy& copy)
{
    HRESULT hr = obj.OpenResult();
    if (SUCCEEDED(hr))
        hr = WpdGetPanelItem(obj, item, false, copy.Info);
    if (FAILED(hr))
        return hr;
    std::string id;
    char* idU8 = SplWToU8Alloc(copy.Info.Id.c_str());
    if (idU8 == nullptr)
        return E_OUTOFMEMORY;
    id = idU8;
    free(idU8);
    copy.Key = SalWpdCacheKey(copy.Disp, id, copy.Info.HasSize, copy.Info.Size, copy.Info.HasTime, copy.Info.LastWrite);
    if (copy.Key.empty())
    {
        copy.Key = copy.Disp + "|" + id;
        copy.UseAnotherKey();
    }
    // the cache limits the whole path of a plug-in's copy to MAX_PATH bytes; it is "<temp>\SALxxxx.tmp\<name>"
    size_t used = 24;
    WCHAR temp[MAX_PATH + 1];
    DWORD n = GetTempPathW(_countof(temp), temp);
    if (n > 0 && n < _countof(temp))
    {
        char* u8 = SplWToU8Alloc(temp);
        used += u8 != nullptr ? strlen(u8) : (size_t)n * 3;
        free(u8);
    }
    copy.LocalName = SalWpdLocalName(item.NameU8.c_str(), used + 40 < MAX_PATH ? MAX_PATH - used : 40);
    return S_OK;
}

void WpdViewFile(HWND parent, CSalamanderForViewFileOnFSAbstract* salamander, const CWpdSelItem& item, const std::string& displayDir)
{
    CWpdCopy copy;
    copy.Disp = displayDir + "\\" + item.NameU8;
    std::unique_ptr<CWpdWait> wait(new CWpdWait(WpdFormat(IDS_WAITCOPYFROM, copy.Disp)));
    CWpdObjects obj(item.Device);
    HRESULT hr = PrepareCopy(obj, item, copy);
    if (SUCCEEDED(hr) && wait->Pressed())
        hr = FX_E_CANCELLED;
    wait.reset(); // before any message
    if (FAILED(hr))
    {
        ShowFailure(parent, copy.Disp, hr, false);
        return;
    }

    BOOL exists = FALSE;
    const char* name = salamander->AllocFileNameInCache(parent, copy.Key.c_str(), copy.LocalName.c_str(), nullptr, exists);
    if (name != nullptr && exists && !CopyIsUntouched(name, copy.Info))
    {
        salamander->FreeFileNameInCache(copy.Key.c_str(), TRUE, FALSE, CQuadWord(0, 0), nullptr, FALSE, FALSE);
        copy.UseAnotherKey();
        exists = FALSE;
        name = salamander->AllocFileNameInCache(parent, copy.Key.c_str(), copy.LocalName.c_str(), nullptr, exists);
    }
    if (name == nullptr)
        return; // (it has said why)
    ULONGLONG size = 0;
    bool localError = false;
    if (!exists)
    {
        wait.reset(new CWpdWait(WpdFormat(IDS_WAITCOPYFROM, copy.Disp)));
        hr = CopyWhole(obj, copy.Info, name, size, localError);
        wait.reset();
        if (hr != S_OK)
            ShowFailure(parent, copy.Disp, hr, localError);
    }
    HANDLE lock = nullptr;
    BOOL lockOwner = FALSE;
    if ((exists || hr == S_OK) && !salamander->OpenViewer(parent, name, &lock, &lockOwner))
    {
        lock = nullptr;
        lockOwner = FALSE;
    }
    salamander->FreeFileNameInCache(copy.Key.c_str(), exists, hr == S_OK, CQuadWord().SetUI64(size), lock, lockOwner,
                                    FALSE); // (a viewer need not hold a lock: the copy stays as long as the cache keeps it)
}

void WpdOpenFile(HWND parent, const CWpdSelItem& item, const std::string& displayDir)
{
    CWpdCopy copy;
    copy.Disp = displayDir + "\\" + item.NameU8;
    if (s_openedLock == nullptr)
        s_openedLock = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (s_openedLock == nullptr)
    {
        ShowFailure(parent, copy.Disp, HRESULT_FROM_WIN32(GetLastError()), true);
        return;
    }

    const char* name = nullptr;
    bool localError = false;
    HRESULT hr;
    {
        CWpdWait wait(WpdFormat(IDS_WAITCOPYFROM, copy.Disp));
        CWpdObjects obj(item.Device);
        hr = PrepareCopy(obj, item, copy);
        bool cached = SUCCEEDED(hr) && SalamanderGeneral->GetFileFromCache(copy.Key.c_str(), name, s_openedLock);
        if (cached && !CopyIsUntouched(name, copy.Info))
        {
            copy.UseAnotherKey();
            cached = false;
        }
        if (SUCCEEDED(hr) && !cached)
        {
            name = nullptr;
            CSalMaxPathBuffer temp;
            DWORD err = ERROR_NOT_ENOUGH_MEMORY;
            ULONGLONG size = 0;
            if (temp.Get() == nullptr || !SalamanderGeneral->SalGetTempFileName(nullptr, "WPD", temp.Get(), TRUE, &err))
            {
                hr = HRESULT_FROM_WIN32(err);
                localError = true;
            }
            else
            {
                hr = CopyWhole(obj, copy.Info, temp.Get(), size, localError);
                if (hr != S_OK)
                    DropFile(temp.Get()); // (a request that failed before the first byte leaves the empty file)
                else if (!SalamanderGeneral->MoveFileToCache(copy.Key.c_str(), copy.LocalName.c_str(), nullptr, temp.Get(),
                                                             CQuadWord().SetUI64(size), nullptr) ||
                         !SalamanderGeneral->GetFileFromCache(copy.Key.c_str(), name, s_openedLock))
                {
                    DropFile(temp.Get()); // (gone when it was moved)
                    name = nullptr;
                    hr = E_FAIL;
                    localError = true;
                }
            }
        }
        if (SUCCEEDED(hr) && wait.Pressed()) // Cancel at the very end: nothing is started
            hr = FX_E_CANCELLED;
    }
    if (hr != S_OK || name == nullptr)
    {
        ShowFailure(parent, copy.Disp, hr, localError);
        return;
    }
    std::string path = name;
    size_t slash = path.rfind('\\');
    if (slash == std::string::npos)
        return;
    std::string file = path.substr(slash + 1);
    path.resize(slash);
    SalamanderGeneral->ExecuteAssociation(parent, path.c_str(), file.c_str());
}

void WpdReleaseCopies(const char* fsName)
{
    if (s_openedLock != nullptr)
        SalamanderGeneral->UnlockFileInCache(s_openedLock);
    SalamanderGeneral->RemoveFilesFromCache((std::string(fsName) + ":").c_str());
    if (s_openedLock != nullptr)
    {
        CloseHandle(s_openedLock);
        s_openedLock = nullptr;
    }
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>
#include <aclapi.h>

#include "handles.h"
#include "salunicode.h"
#include "salpath.h"
#include "salpathbuf.h" // feature 525
#include "salfileio.h"
#include "saldllpath.h" // feature 560
#include "salmoveback.h" // feature 281
#include "salanswer.h"   // feature 559
#include <map>
#include <vector>

#pragma comment(lib, "mpr.lib") // feature 520: the WNet wrappers (also when saltests links this file)

// frees the converted path while keeping the API call's last error
static void SalFreeKeepLastError(WCHAR* w)
{
    DWORD err = GetLastError();
    free(w);
    SetLastError(err);
}

// feature 559: when the calling thread has an object of CSalAnswering, the calls that follow are made by its helper thread, so that the windows
// answer meanwhile and a server that does not answer can be given up (ERROR_CANCELLED). Else, and on every other thread, they are made here.
// SalDeleteFile and the operations with two paths always are

//*****************************************************************************
//
// SalFindFirstFile / SalFindNextFile / SalFindClose
//

struct CFound559
{
    HANDLE Find;
    BOOL Ok;
    WIN32_FIND_DATAW Data;
};

// the listings opened in a scope: read by parts, each file by a call of its own would be slow (measured: 30 us)
struct CListing559
{
    std::vector<WIN32_FIND_DATAW> Items;
    size_t Pos = 0;
    DWORD Err = ERROR_SUCCESS; // why there is nothing more
};
typedef std::shared_ptr<CListing559> CListingPtr559; // NULL = nothing was read yet, or no memory
typedef std::map<HANDLE, CListingPtr559> CListings559;

static CListings559* GetListings559()
{
    CSalAnswering* scope = CSalAnswering::Get();
    if (scope->Listings == NULL)
        scope->Listings = std::make_shared<CListings559>();
    return (CListings559*)scope->Listings.get();
}

static CListingPtr559 ReadListing559(HANDLE find)
{
    CListingPtr559 part;
    try
    {
        part = std::make_shared<CListing559>();
    }
    catch (const std::bad_alloc&)
    {
        return part;
    }
    const DWORD start = GetTickCount();
    WIN32_FIND_DATAW data;
    do
    {
        if (!FindNextFileW(find, &data))
        {
            part->Err = GetLastError();
            break;
        }
        try
        {
            part->Items.push_back(data);
        }
        catch (const std::bad_alloc&)
        {
            part->Err = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
    } while (part->Items.size() < 500 && GetTickCount() - start < 50);
    return part;
}

HANDLE SalFindFirstFile(const char* u8pattern, WIN32_FIND_DATAW* data)
{
    CFound559 found;
    if (CSalAnswering::Path<CFound559>(
            {INVALID_HANDLE_VALUE}, &found, u8pattern, [](const char* path)
            { CFound559 r = {}; r.Find = SalFindFirstFile(path, &r.Data); return r; },
            [](CFound559& r)
            { if (r.Find != INVALID_HANDLE_VALUE) HANDLES(FindClose(r.Find)); }))
    {
        const DWORD err = GetLastError();
        *data = found.Data;
        try
        {
            if (found.Find != INVALID_HANDLE_VALUE)
                (*GetListings559())[found.Find] = CListingPtr559();
        }
        catch (const std::bad_alloc&) // read file by file
        {
        }
        SetLastError(err);
        return found.Find;
    }
    WCHAR* w = SalPathToWExtAlloc(u8pattern);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE h = HANDLES_Q(FindFirstFileW(w, data));
    SalFreeKeepLastError(w);
    return h;
}

BOOL SalFindNextFile(HANDLE find, WIN32_FIND_DATAW* data)
{
    if (CSalAnswering::Get() == NULL)
        return FindNextFileW(find, data);
    CListings559* listings = (CListings559*)CSalAnswering::Get()->Listings.get();
    const CListings559::iterator it = listings != NULL ? listings->find(find) : CListings559::iterator();
    if (listings != NULL && it != listings->end())
    {
        if (CSalAnswering::IsGivenUp())
        {
            SetLastError(ERROR_CANCELLED);
            return FALSE;
        }
        CListingPtr559& part = it->second;
        if (part == NULL || part->Pos >= part->Items.size() && part->Err == ERROR_SUCCESS)
        {
            part = CSalAnswering::Call<CListingPtr559>(CListingPtr559(), [find]
                                                       { return ReadListing559(find); });
            if (part == NULL)
            {
                SetLastError(CSalAnswering::IsGivenUp() ? ERROR_CANCELLED : ERROR_NOT_ENOUGH_MEMORY);
                return FALSE;
            }
        }
        if (part->Pos < part->Items.size())
        {
            *data = part->Items[part->Pos++];
            return TRUE;
        }
        SetLastError(part->Err);
        return FALSE;
    }
    const CFound559 failed = {};
    const CFound559 found = CSalAnswering::Call<CFound559>(failed, [find]
                                                           { CFound559 r = {}; r.Ok = FindNextFileW(find, &r.Data); return r; });
    if (found.Ok)
        *data = found.Data;
    return found.Ok;
}

BOOL SalFindClose(HANDLE find)
{
    if (CSalAnswering::Get() == NULL)
        return HANDLES(FindClose(find));
    if (CSalAnswering::Get()->Listings != NULL)
        ((CListings559*)CSalAnswering::Get()->Listings.get())->erase(find);
    if (CSalAnswering::Later([find]
                             { HANDLES(FindClose(find)); }))
        return TRUE;
    return CSalAnswering::Call<BOOL>(FALSE, [find]
                                     { return HANDLES(FindClose(find)); });
}

void SalConvertFindDataW(const WIN32_FIND_DATAW* w, WIN32_FIND_DATA* a,
                         char* nameU8, int nameU8Size, char* dosNameU8, int dosNameU8Size)
{
    if (a != NULL)
    {
        a->dwFileAttributes = w->dwFileAttributes;
        a->ftCreationTime = w->ftCreationTime;
        a->ftLastAccessTime = w->ftLastAccessTime;
        a->ftLastWriteTime = w->ftLastWriteTime;
        a->nFileSizeHigh = w->nFileSizeHigh;
        a->nFileSizeLow = w->nFileSizeLow;
        a->dwReserved0 = w->dwReserved0;
        a->dwReserved1 = w->dwReserved1;
        a->cFileName[0] = 0;          // names are NOT kept in the legacy view,
        a->cAlternateFileName[0] = 0; // they live in nameU8/dosNameU8
    }
    // SalWToU8 is total since feature 066 (unpaired surrogates travel as
    // WTF-8), so it fails only for a too-small buffer; the lenient WinAPI
    // call remains as a last-resort fail-safe only
    if (nameU8 != NULL &&
        SalWToU8(w->cFileName, -1, nameU8, nameU8Size) == 0 &&
        // encoding-check: allow lossy-lenient-at-intake - last-resort fail-safe
        // after the total SalWToU8; reachable only on a too-small buffer (066)
        WideCharToMultiByte(CP_UTF8, 0, w->cFileName, -1, nameU8, nameU8Size, NULL, NULL) == 0)
        nameU8[0] = 0;
    if (dosNameU8 != NULL &&
        SalWToU8(w->cAlternateFileName, -1, dosNameU8, dosNameU8Size) == 0 &&
        // encoding-check: allow lossy-lenient-at-intake - last-resort fail-safe
        // after the total SalWToU8; reachable only on a too-small buffer (066)
        WideCharToMultiByte(CP_UTF8, 0, w->cAlternateFileName, -1, dosNameU8, dosNameU8Size, NULL, NULL) == 0)
        dosNameU8[0] = 0;
}

//*****************************************************************************
//
// SalCreateFile
//

HANDLE SalCreateFile(const char* u8path, DWORD desiredAccess, DWORD shareMode,
                     LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                     DWORD flagsAndAttributes, HANDLE templateFile)
{
    HANDLE h559;
    if (securityAttributes == NULL && templateFile == NULL &&
        CSalAnswering::Path<HANDLE>(
            INVALID_HANDLE_VALUE, &h559, u8path, [=](const char* path)
            { return SalCreateFile(path, desiredAccess, shareMode, NULL, creationDisposition, flagsAndAttributes, NULL); },
            [](HANDLE& h)
            { if (h != INVALID_HANDLE_VALUE) HANDLES(CloseHandle(h)); }))
        return h559;
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE h = HANDLES_Q(CreateFileW(w, desiredAccess, shareMode, securityAttributes,
                                     creationDisposition, flagsAndAttributes, templateFile));
    SalFreeKeepLastError(w);
    return h;
}

HANDLE SalCreateFileNH(const char* u8path, DWORD desiredAccess, DWORD shareMode,
                       LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                       DWORD flagsAndAttributes, HANDLE templateFile)
{
    HANDLE h559;
    if (securityAttributes == NULL && templateFile == NULL &&
        CSalAnswering::Path<HANDLE>(
            INVALID_HANDLE_VALUE, &h559, u8path, [=](const char* path)
            { return SalCreateFileNH(path, desiredAccess, shareMode, NULL, creationDisposition, flagsAndAttributes, NULL); },
            [](HANDLE& h)
            { if (h != INVALID_HANDLE_VALUE) NOHANDLES(CloseHandle(h)); }))
        return h559;
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE h = NOHANDLES(CreateFileW(w, desiredAccess, shareMode, securityAttributes,
                                     creationDisposition, flagsAndAttributes, templateFile));
    SalFreeKeepLastError(w);
    return h;
}

//*****************************************************************************
//
// SalCreateProcess
//

BOOL SalCreateProcess(const char* u8AppName, const char* u8CmdLine,
                      LPSECURITY_ATTRIBUTES processAttrs, LPSECURITY_ATTRIBUTES threadAttrs,
                      BOOL inheritHandles, DWORD creationFlags, LPVOID environment,
                      const char* u8CurrentDir, STARTUPINFOA* siA, PROCESS_INFORMATION* pi)
{
    if (CSalAnswering::Get() != NULL && processAttrs == NULL && threadAttrs == NULL && environment == NULL && siA != NULL && pi != NULL)
    {
        struct CResult
        {
            BOOL Ret;
            PROCESS_INFORMATION Pi;
        } r559 = {FALSE};
        try
        {
            const std::string app(u8AppName != NULL ? u8AppName : ""), cmd(u8CmdLine != NULL ? u8CmdLine : ""), dir(u8CurrentDir != NULL ? u8CurrentDir : "");
            const bool hasApp = u8AppName != NULL, hasCmd = u8CmdLine != NULL, hasDir = u8CurrentDir != NULL;
            const STARTUPINFOA si = *siA;
            r559 = CSalAnswering::Call<CResult>(
                r559, [=]
                {
                CResult r = {};
                STARTUPINFOA own = si;
                r.Ret = SalCreateProcess(hasApp ? app.c_str() : NULL, hasCmd ? cmd.c_str() : NULL, NULL, NULL, inheritHandles, creationFlags, NULL,
                                         hasDir ? dir.c_str() : NULL, &own, &r.Pi);
                return r; },
                [](CResult& r)
                {
                if (!r.Ret)
                    return;
                TerminateProcess(r.Pi.hProcess, 255); // nobody waits for it
                HANDLES(CloseHandle(r.Pi.hThread));
                HANDLES(CloseHandle(r.Pi.hProcess)); });
            if (r559.Ret)
                *pi = r559.Pi;
            return r559.Ret;
        }
        catch (const std::bad_alloc&) // as without the scope
        {
        }
    }
    WCHAR* appW = u8AppName == NULL ? NULL : SalU8ToWAlloc(u8AppName, -1);
    WCHAR* cmdW = u8CmdLine == NULL ? NULL : SalU8ToWAlloc(u8CmdLine, -1); // CreateProcessW may modify it
    WCHAR* dirW = u8CurrentDir == NULL ? NULL : SalU8ToWAlloc(u8CurrentDir, -1);
    if ((u8AppName != NULL && appW == NULL) || (u8CmdLine != NULL && cmdW == NULL) ||
        (u8CurrentDir != NULL && dirW == NULL))
    {
        free(appW);
        free(cmdW);
        free(dirW);
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }

    STARTUPINFOW siW;
    memset(&siW, 0, sizeof(siW));
    siW.cb = sizeof(siW);
    if (siA != NULL)
    { // copy the non-string fields (lpDesktop/lpTitle are not used by our call sites)
        siW.dwX = siA->dwX;
        siW.dwY = siA->dwY;
        siW.dwXSize = siA->dwXSize;
        siW.dwYSize = siA->dwYSize;
        siW.dwXCountChars = siA->dwXCountChars;
        siW.dwYCountChars = siA->dwYCountChars;
        siW.dwFillAttribute = siA->dwFillAttribute;
        siW.dwFlags = siA->dwFlags;
        siW.wShowWindow = siA->wShowWindow;
        siW.hStdInput = siA->hStdInput;
        siW.hStdOutput = siA->hStdOutput;
        siW.hStdError = siA->hStdError;
    }

    BOOL ret = CreateProcessW(appW, cmdW, processAttrs, threadAttrs, inheritHandles,
                              creationFlags, environment, dirW, &siW, pi);
    DWORD err = GetLastError();
    free(appW);
    free(cmdW);
    free(dirW);
    if (ret && pi != NULL)
    {
        if (pi->hProcess != NULL)
            HANDLES_ADD(__htProcess, __hoCreateProcess, pi->hProcess);
        if (pi->hThread != NULL)
            HANDLES_ADD(__htThread, __hoCreateProcess, pi->hThread);
    }
    SetLastError(err);
    return ret;
}

//*****************************************************************************
//
// SalShellExecuteEx
//

BOOL SalShellExecuteEx(SHELLEXECUTEINFOA* seiA)
{
    if (seiA == NULL)
        return FALSE;

    WCHAR* verbW = seiA->lpVerb == NULL ? NULL : SalU8ToWAlloc(seiA->lpVerb, -1);
    WCHAR* fileW = seiA->lpFile == NULL ? NULL : SalU8ToWAlloc(seiA->lpFile, -1);
    WCHAR* paramsW = seiA->lpParameters == NULL ? NULL : SalU8ToWAlloc(seiA->lpParameters, -1);
    WCHAR* dirW = seiA->lpDirectory == NULL ? NULL : SalU8ToWAlloc(seiA->lpDirectory, -1);
    WCHAR* classW = (seiA->fMask & SEE_MASK_CLASSNAME) && seiA->lpClass != NULL ? SalU8ToWAlloc(seiA->lpClass, -1) : NULL;

    BOOL convOK = (seiA->lpVerb == NULL || verbW != NULL) &&
                  (seiA->lpFile == NULL || fileW != NULL) &&
                  (seiA->lpParameters == NULL || paramsW != NULL) &&
                  (seiA->lpDirectory == NULL || dirW != NULL);

    BOOL ret = FALSE;
    if (convOK)
    {
        SHELLEXECUTEINFOW seiW;
        memset(&seiW, 0, sizeof(seiW));
        seiW.cbSize = sizeof(seiW);
        seiW.fMask = seiA->fMask;
        seiW.hwnd = seiA->hwnd;
        seiW.lpVerb = verbW;
        seiW.lpFile = fileW;
        seiW.lpParameters = paramsW;
        seiW.lpDirectory = dirW;
        seiW.nShow = seiA->nShow;
        seiW.lpIDList = seiA->lpIDList;
        seiW.lpClass = classW;
        seiW.hkeyClass = seiA->hkeyClass;
        seiW.dwHotKey = seiA->dwHotKey;
        seiW.hIcon = seiA->hIcon;
        seiW.hProcess = seiA->hProcess;

        ret = ShellExecuteExW(&seiW);

        seiA->hInstApp = seiW.hInstApp; // copy the output fields back
        seiA->hProcess = seiW.hProcess;
        seiA->hIcon = seiW.hIcon;
    }
    else
        SetLastError(ERROR_INVALID_NAME);

    DWORD err = GetLastError();
    free(verbW);
    free(fileW);
    free(paramsW);
    free(dirW);
    free(classW);
    SetLastError(err);
    return ret;
}

//*****************************************************************************
//
// single-path operations
//

typedef BOOL(WINAPI* FSalPathOpW)(LPCWSTR);

static BOOL SalPathOp(const char* u8path, FSalPathOpW op)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = op(w);
    SalFreeKeepLastError(w);
    return ret;
}

// feature 170: the program's own files under an install folder outside the code page
static HINSTANCE SalLoadLibraryImpl(const char* u8path, BOOL quiet)
{
    // the plain wide path (no \\?\ prefix: the loader resolves the library's dependencies from
    // its folder; the program's folder is below MAX_PATH - GetModuleFileNameW gave it)
    WCHAR* w = u8path != NULL ? SalU8ToWAlloc(u8path) : NULL;
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return NULL;
    }
    // feature 560: only a full path (a name would be searched for); the library's own imports come
    // from its folder and System32 (the runtime beside the program is loaded already)
    SalDllPathNormalize(w);
    if (!SalDllPathIsFull(w))
    {
        free(w);
        SetLastError(ERROR_BAD_PATHNAME);
        return NULL;
    }
    HINSTANCE h = quiet ? HANDLES_Q(LoadLibraryExW(w, NULL, SAL_DLL_LOAD_OWN)) : HANDLES(LoadLibraryExW(w, NULL, SAL_DLL_LOAD_OWN));
    SalFreeKeepLastError(w);
    return h;
}

HINSTANCE SalLoadLibrary(const char* u8path) { return SalLoadLibraryImpl(u8path, FALSE); }
HINSTANCE SalLoadLibraryQ(const char* u8path) { return SalLoadLibraryImpl(u8path, TRUE); }

BOOL SalGetModuleDirU8(HMODULE module, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    WCHAR pathW[MAX_PATH * 2];
    DWORD len = GetModuleFileNameW(module, pathW, _countof(pathW));
    if (len == 0 || len >= _countof(pathW))
        return FALSE;
    WCHAR* slash = wcsrchr(pathW, L'\\');
    if (slash == NULL)
        return FALSE;
    slash[1] = 0;
    if (SalWToU8(pathW, -1, buf, bufSize) == 0)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

BOOL SalGetModuleFileNameU8(HMODULE module, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    WCHAR pathW[MAX_PATH * 2];
    DWORD len = GetModuleFileNameW(module, pathW, _countof(pathW));
    if (len == 0 || len >= _countof(pathW)) // not read, or cut by the call: never shown cut
        return FALSE;
    if (SalWToU8(pathW, -1, buf, bufSize) == 0)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

BOOL SalDeleteFile(const char* u8path)
{
    return SalPathOp(u8path, DeleteFileW);
}

BOOL SalRemoveDirectory(const char* u8path)
{
    BOOL ret;
    if (CSalAnswering::Later(u8path, SalRemoveDirectory)) // it goes when the server answers again
        return TRUE;
    if (CSalAnswering::Path<BOOL>(FALSE, &ret, u8path, SalRemoveDirectory))
        return ret;
    return SalPathOp(u8path, RemoveDirectoryW);
}

BOOL SalCreateDirectory(const char* u8path, LPSECURITY_ATTRIBUTES securityAttributes)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    if (CSalAnswering::Get() != NULL && securityAttributes == NULL)
    {
        try
        {
            const std::wstring path(w);
            const CSalAnswering::CFolderMade made = CSalAnswering::GetFolderMade();
            const BOOL ok = CSalAnswering::Call<BOOL>(
                FALSE, [path, made]
                {
                const BOOL r = CreateDirectoryW(path.c_str(), NULL);
                const DWORD err = GetLastError();
                if (r && made)
                    made(path.c_str());
                SetLastError(err);
                return r; },
                [path](BOOL& r)
                {
                if (r) // nobody knows of it
                    RemoveDirectoryW(path.c_str()); });
            SalFreeKeepLastError(w);
            return ok;
        }
        catch (const std::bad_alloc&) // as without the scope
        {
        }
    }
    BOOL ret = CreateDirectoryW(w, securityAttributes);
    SalFreeKeepLastError(w);
    return ret;
}

//*****************************************************************************
//
// two-path operations
//

BOOL SalMoveFile(const char* u8from, const char* u8to)
{
    if (!SalMoveFileEx(u8from, u8to, 0))
    {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED)
        { // Novell issue: MoveFile fails for files with the read-only attribute
            DWORD attr = SalGetFileAttributes(u8from);
            if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY))
            {
                SalSetFileAttributes(u8from, FILE_ATTRIBUTE_ARCHIVE);
                if (SalMoveFileEx(u8from, u8to, 0))
                {
                    SalSetFileAttributes(u8to, attr);
                    return TRUE;
                }
                err = GetLastError();
                SalSetFileAttributes(u8from, attr);
            }
            SetLastError(err);
        }
        return FALSE;
    }
    return TRUE;
}

BOOL SalMoveFileBack(const char* u8from, const char* u8to)
{
    // feature 281: the rule shared with the plug-ins (salmoveback.h)
    DWORD err = ERROR_SUCCESS;
    BOOL ok = SalMoveBackRetry([u8from, u8to](DWORD* e)
                               {
                                   if (SalMoveFile(u8from, u8to))
                                       return TRUE;
                                   *e = GetLastError();
                                   return FALSE; },
                               &err);
    if (!ok)
        SetLastError(err);
    return ok;
}

BOOL SalMoveFileEx(const char* u8from, const char* u8to, DWORD flags)
{
    WCHAR* wf = SalPathToWExtAlloc(u8from);
    WCHAR* wt = SalPathToWExtAlloc(u8to);
    BOOL ret = FALSE;
    if (wf == NULL || wt == NULL)
        SetLastError(ERROR_INVALID_NAME);
    else
        ret = flags == 0 ? MoveFileW(wf, wt) : MoveFileExW(wf, wt, flags);
    DWORD err = GetLastError();
    free(wf);
    free(wt);
    SetLastError(err);
    return ret;
}

BOOL SalCopyFile(const char* u8from, const char* u8to, BOOL failIfExists)
{
    WCHAR* wf = SalPathToWExtAlloc(u8from);
    WCHAR* wt = SalPathToWExtAlloc(u8to);
    BOOL ret = FALSE;
    if (wf == NULL || wt == NULL)
        SetLastError(ERROR_INVALID_NAME);
    else
        ret = CopyFileW(wf, wt, failIfExists);
    DWORD err = GetLastError();
    free(wf);
    free(wt);
    SetLastError(err);
    return ret;
}

//*****************************************************************************
//
// SalGetShortPathName
//

BOOL SalGetShortPathName(const char* u8path, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (CSalAnswering::Get() != NULL)
    {
        try
        {
            const std::shared_ptr<std::string> name = std::make_shared<std::string>((size_t)bufSize, '\0');
            BOOL ok;
            if (CSalAnswering::Path<BOOL>(FALSE, &ok, u8path, [name](const char* path)
                                          { return SalGetShortPathName(path, name->data(), (int)name->size()); }))
            {
                if (ok) // else the call can still write there
                    memcpy(buf, name->data(), bufSize);
                return ok;
            }
        }
        catch (const std::bad_alloc&) // as without the scope
        {
        }
    }
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 1> shortW; // feature 525: whole - a deep path stays long even in 8.3 names
    if (shortW == NULL)
    {
        free(w);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    DWORD res = GetShortPathNameW(w, shortW, shortW.Size());
    SalFreeKeepLastError(w);
    if (res == 0 || res >= (DWORD)shortW.Size())
        return FALSE;
    char* u8 = SalPathFromWAlloc(shortW); // strips the \\?\ prefix
    if (u8 == NULL)
        return FALSE;
    BOOL ret = (int)strlen(u8) < bufSize;
    if (ret)
        strcpy(buf, u8);
    free(u8);
    return ret;
}

//*****************************************************************************
//
// attributes
//

DWORD SalGetFileAttributes(const char* u8path)
{
    DWORD attr559;
    if (CSalAnswering::Path<DWORD>(INVALID_FILE_ATTRIBUTES, &attr559, u8path, SalGetFileAttributes))
        return attr559;
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_FILE_ATTRIBUTES;
    }
    DWORD ret = GetFileAttributesW(w);
    SalFreeKeepLastError(w);
    return ret;
}

BOOL SalSetFileAttributes(const char* u8path, DWORD attributes)
{
    BOOL ok559;
    if (CSalAnswering::Path<BOOL>(FALSE, &ok559, u8path, [attributes](const char* path)
                                  { return SalSetFileAttributes(path, attributes); }))
        return ok559;
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = SetFileAttributesW(w, attributes);
    SalFreeKeepLastError(w);
    return ret;
}

BOOL SalGetFileAttributesEx(const char* u8path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    struct CResult
    {
        BOOL Ret;
        WIN32_FILE_ATTRIBUTE_DATA Data;
    } r559 = {FALSE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8path, [](const char* path)
                                     { CResult r = {}; r.Ret = SalGetFileAttributesEx(path, &r.Data); return r; }))
    {
        if (r559.Ret)
            *data = r559.Data;
        return r559.Ret;
    }
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = GetFileAttributesExW(w, GetFileExInfoStandard, data);
    SalFreeKeepLastError(w);
    return ret;
}

DWORD SalGetCompressedFileSize(const char* u8path, DWORD* hi)
{
    struct CResult
    {
        DWORD Ret;
        DWORD Hi;
    } r559 = {INVALID_FILE_SIZE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8path, [](const char* path)
                                     { CResult r = {}; r.Ret = SalGetCompressedFileSize(path, &r.Hi); return r; }))
    {
        if (hi != NULL)
            *hi = r559.Hi;
        return r559.Ret;
    }
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_FILE_SIZE;
    }
    DWORD ret = GetCompressedFileSizeW(w, hi);
    SalFreeKeepLastError(w);
    return ret;
}

WCHAR* SalFolderToWAlloc(const char* u8folder)
{
    // the whole path: as is while it is shorter than MAX_PATH UTF-16 units (the form the caller
    // built, e.g. "C:\"), the \\?\ form from MAX_PATH on (the W calls need it there) - never cut
    WCHAR* w = u8folder != NULL ? SalU8ToWAlloc(u8folder) : NULL;
    if (w != NULL && wcslen(w) >= MAX_PATH)
    {
        BOOL trailing = w[wcslen(w) - 1] == L'\\';
        free(w);
        w = SalPathToWExtAlloc(u8folder);
        size_t l = w != NULL ? wcslen(w) : 0;
        if (w != NULL && trailing && l > 0 && w[l - 1] != L'\\')
        {
            // the canonical \\?\ form drops the trailing backslash; the volume calls need it back
            WCHAR* w2 = (WCHAR*)realloc(w, (l + 2) * sizeof(WCHAR));
            if (w2 == NULL)
                free(w);
            else
            {
                w2[l] = L'\\';
                w2[l + 1] = 0;
            }
            w = w2;
        }
    }
    return w;
}

BOOL SalGetVolumeNameForVolumeMountPointU8(const char* u8mountPoint, char* volumeName, int volumeNameSize)
{
    if (volumeName == NULL || volumeNameSize <= 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    volumeName[0] = 0;
    if (u8mountPoint == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    WCHAR* w = SalFolderToWAlloc(u8mountPoint);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    WCHAR volW[MAX_PATH]; // "\\?\Volume{GUID}\" is 49 units
    BOOL ret = GetVolumeNameForVolumeMountPointW(w, volW, _countof(volW));
    SalFreeKeepLastError(w);
    if (!ret)
        return FALSE;
    if (SalWToU8(volW, -1, volumeName, volumeNameSize) == 0)
    {
        volumeName[0] = 0;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    return TRUE;
}

DWORD SalGetNamedSecurityInfo(const char* u8path, SECURITY_INFORMATION si,
                              PSID* owner, PSID* group, PACL* dacl, PACL* sacl,
                              PSECURITY_DESCRIPTOR* sd)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
        return ERROR_INVALID_NAME;
    DWORD ret = GetNamedSecurityInfoW(w, SE_FILE_OBJECT, si, owner, group, dacl, sacl, sd);
    free(w);
    return ret;
}

DWORD SalSetNamedSecurityInfo(const char* u8path, SECURITY_INFORMATION si,
                              PSID owner, PSID group, PACL dacl, PACL sacl)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
        return ERROR_INVALID_NAME;
    DWORD ret = SetNamedSecurityInfoW(w, SE_FILE_OBJECT, si, owner, group, dacl, sacl);
    free(w);
    return ret;
}

BOOL SalEncryptFile(const char* u8path)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = EncryptFileW(w);
    SalFreeKeepLastError(w);
    return ret;
}

BOOL SalDecryptFile(const char* u8path)
{
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = DecryptFileW(w, 0);
    SalFreeKeepLastError(w);
    return ret;
}

//*****************************************************************************
//
// feature 103: file identity and the temporary-name route (UTF-8 facade)
//

BOOL SalGetFileIdentity(const char* u8path, BOOL linkItself, CSalFileIdentity* id, BOOL volumeTraits)
{
    struct CResult
    {
        BOOL Ret;
        CSalFileIdentity Id;
    } r559 = {FALSE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8path, [linkItself, volumeTraits](const char* path)
                                     { CResult r = {}; r.Ret = SalGetFileIdentity(path, linkItself, &r.Id, volumeTraits); return r; }))
    {
        if (r559.Ret)
            *id = r559.Id;
        else
            SalFileIdentityClear(id);
        return r559.Ret;
    }
    SalFileIdentityClear(id);
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
        return FALSE;
    BOOL ret = SalGetFileIdentityW(w, linkItself, id, volumeTraits);
    free(w);
    return ret;
}

// feature 107: the folder holding the last component of 'u8path' (a drive or share root keeps its
// backslash) and that component's name as the folder stores it; FALSE when either cannot be read
static BOOL SalGetEntryOfPath(const char* u8path, CSalFileIdentity* dirId, WCHAR* storedName, int storedNameSize)
{
    SalFileIdentityClear(dirId);
    storedName[0] = 0;
    const char* slash = strrchr(u8path, '\\');
    if (slash == NULL || slash[1] == 0)
        return FALSE;
    int len = (int)(slash - u8path);
    char* dir = (char*)malloc(len + 2);
    if (dir == NULL)
        return FALSE;
    memcpy(dir, u8path, len);
    dir[len] = 0;
    int backslashes = 0;
    for (int i = 0; i < len; i++)
    {
        if (dir[i] == '\\')
            backslashes++;
    }
    if ((len == 2 && dir[1] == ':') || (len > 2 && dir[0] == '\\' && dir[1] == '\\' && backslashes < 4))
    { // "C:" -> "C:\", "\\server\share" -> "\\server\share\"
        dir[len] = '\\';
        dir[len + 1] = 0;
    }
    BOOL dirOk = SalGetFileIdentity(dir, FALSE, dirId, TRUE); // with the snapshot tag
    free(dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = SalFindFirstFile(u8path, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    HANDLES(FindClose(h));
    lstrcpynW(storedName, fd.cFileName, storedNameSize);
    return dirOk;
}

int SalSameDirEntryU8(const char* u8src, const char* u8tgt)
{
    CSalFileIdentity srcDir, tgtDir;
    WCHAR srcName[MAX_PATH], tgtName[MAX_PATH]; // cFileName is MAX_PATH
    BOOL srcOk = SalGetEntryOfPath(u8src, &srcDir, srcName, MAX_PATH);
    BOOL tgtOk = SalGetEntryOfPath(u8tgt, &tgtDir, tgtName, MAX_PATH);
    return SalSameDirEntry(srcDir, tgtDir, srcOk ? srcName : NULL, tgtOk ? tgtName : NULL);
}

BOOL SalNamesLooselyEqualU8(const char* u8a, const char* u8b)
{
    if (SalNameEqualOrdinalCI(u8a, -1, u8b, -1))
        return TRUE;
    BOOL ret = FALSE;
    WCHAR* wa = SalU8ToWAlloc(u8a);
    WCHAR* wb = SalU8ToWAlloc(u8b);
    WCHAR* na = wa != NULL ? SalNormalizeNFCAlloc(wa) : NULL;
    WCHAR* nb = wb != NULL ? SalNormalizeNFCAlloc(wb) : NULL;
    if (na != NULL && nb != NULL)
        ret = CompareStringOrdinal(na, -1, nb, -1, TRUE) == CSTR_EQUAL;
    free(na);
    free(nb);
    free(wa);
    free(wb);
    return ret;
}

char* SalGetFinalPathU8Alloc(const char* u8path)
{
    char* final559;
    if (CSalAnswering::Path<char*>(NULL, &final559, u8path, SalGetFinalPathU8Alloc, [](char*& r)
                                   { free(r); }))
        return final559;
    WCHAR* w = SalPathToWExtAlloc(u8path);
    if (w == NULL)
        return NULL;
    HANDLE h = CreateFileW(w, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    char* ret = SalGetFinalPathOfHandleU8Alloc(h);
    CloseHandle(h);
    return ret;
}

char* SalGetFinalPathOfHandleU8Alloc(HANDLE h)
{
    char* ret = NULL;
    DWORD need = GetFinalPathNameByHandleW(h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (need > 0 && need < 0x10000)
    {
        WCHAR* buf = (WCHAR*)malloc((need + 1) * sizeof(WCHAR));
        if (buf != NULL)
        {
            DWORD got = GetFinalPathNameByHandleW(h, buf, need + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
            if (got > 0 && got <= need)
            {
                const WCHAR* p = buf;
                if (wcsncmp(p, L"\\\\?\\UNC\\", 8) == 0)
                {
                    p += 6; // "\\?\UNC\server" -> "\\server" (the two characters before 'server' become "\\")
                    buf[6] = L'\\';
                    buf[7] = L'\\';
                }
                else if (wcsncmp(p, L"\\\\?\\", 4) == 0)
                    p += 4;
                ret = SalWToU8Alloc(p);
            }
            free(buf);
        }
    }
    return ret;
}

char* SalCanonicalBelowServerU8Alloc(const char* path)
{
    if (path == NULL)
        return NULL;
    const char* rest;
    BOOL unc = path[0] == '\\' && path[1] == '\\';
    if (unc)
    {
        const char* s = strchr(path + 2, '\\'); // after "\\server" (with @SSL / @port, any spelling)
        if (s == NULL || s[1] == 0)
            return NULL;
        rest = s + 1;
        // the WebDAV redirector's root of a server ("\\host@port\DavWWWRoot\share\...") is the server
        if (_strnicmp(rest, "DavWWWRoot", 10) == 0 && (rest[10] == '\\' || rest[10] == 0))
            rest += rest[10] == 0 ? 10 : 11;
        if (*rest == 0)
            return NULL;
    }
    else
    {
        if (path[0] == 0 || path[1] != ':')
            return NULL;
        rest = path;
    }
    size_t len = strlen(rest);
    if (len > 3 && rest[len - 1] == '\\')
        len--;
    char* ret = (char*)malloc(len + 3);
    if (ret == NULL)
        return NULL;
    int pos = 0;
    if (unc)
    {
        ret[pos++] = '\\';
        ret[pos++] = '\\';
    }
    memcpy(ret + pos, rest, len);
    ret[pos + len] = 0;
    return ret;
}

BOOL SalPathsBelowServerLooselyEqualU8(const char* u8a, const char* u8b)
{
    char* fa = SalGetFinalPathU8Alloc(u8a); // a mapped drive letter, a SUBST letter, a link resolved
    char* fb = SalGetFinalPathU8Alloc(u8b);
    char* ca = SalCanonicalBelowServerU8Alloc(fa);
    char* cb = SalCanonicalBelowServerU8Alloc(fb);
    BOOL ret;
    if (ca != NULL && cb != NULL)
        ret = SalNamesLooselyEqualU8(ca, cb);
    else
    { // a side that cannot be resolved: the folder names decide (fail closed - a "maybe")
        const char* na = strrchr(u8a, '\\');
        const char* nb = strrchr(u8b, '\\');
        ret = SalNamesLooselyEqualU8(na != NULL ? na + 1 : u8a, nb != NULL ? nb + 1 : u8b);
    }
    free(ca);
    free(cb);
    free(fa);
    free(fb);
    return ret;
}

CSalViaTempResult SalRenameViaTempNameU8(const char* u8src, const char* u8tgt,
                                         char* tmpName, int tmpNameSize, DWORD* err)
{
    auto move = [](const char* from, const char* to, DWORD* e) -> BOOL
    {
        if (SalMoveFile(from, to))
            return TRUE;
        *e = GetLastError();
        return FALSE;
    };
    return SalRenameViaTempName(u8src, u8tgt, move, tmpName, tmpNameSize, GetTickCount() / 10, err);
}

//*****************************************************************************
//
// Feature 520: wide twins of the code-page calls the compiler refuses in the core
//

UINT SalGetDriveTypeU8(const char* u8root)
{
    UINT type559;
    if (CSalAnswering::Path<UINT>(DRIVE_NO_ROOT_DIR, &type559, u8root, SalGetDriveTypeU8))
        return type559;
    WCHAR* w = SalFolderToWAlloc(u8root);
    if (w == NULL && u8root != NULL) // NULL = the current drive, as Windows takes it
    {
        SetLastError(ERROR_INVALID_NAME);
        return DRIVE_NO_ROOT_DIR;
    }
    UINT type = GetDriveTypeW(w);
    SalFreeKeepLastError(w);
    return type;
}

// the system folder 'get' gives (GetSystemDirectoryW / GetWindowsDirectoryW) as UTF-8
static BOOL SalGetSysFolderU8(UINT(WINAPI* get)(LPWSTR, UINT), char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    WCHAR pathW[MAX_PATH * 2];
    UINT len = get(pathW, _countof(pathW));
    if (len == 0 || len >= _countof(pathW))
        return FALSE;
    if (SalWToU8(pathW, -1, buf, bufSize) == 0)
    {
        buf[0] = 0;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    return TRUE;
}

BOOL SalGetSystemDirectoryU8(char* buf, int bufSize)
{
    return SalGetSysFolderU8(GetSystemDirectoryW, buf, bufSize);
}

BOOL SalGetWindowsDirectoryU8(char* buf, int bufSize)
{
    return SalGetSysFolderU8(GetWindowsDirectoryW, buf, bufSize);
}

BOOL SalGetDiskFreeSpaceExU8(const char* u8path, ULARGE_INTEGER* availBytes, ULARGE_INTEGER* totalBytes,
                             ULARGE_INTEGER* freeBytes)
{
    struct CResult
    {
        BOOL Ret;
        ULARGE_INTEGER Avail, Total, Free;
    } r559 = {FALSE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8path, [](const char* path)
                                     { CResult r = {}; r.Ret = SalGetDiskFreeSpaceExU8(path, &r.Avail, &r.Total, &r.Free); return r; }))
    {
        if (r559.Ret && availBytes != NULL)
            *availBytes = r559.Avail;
        if (r559.Ret && totalBytes != NULL)
            *totalBytes = r559.Total;
        if (r559.Ret && freeBytes != NULL)
            *freeBytes = r559.Free;
        return r559.Ret;
    }
    WCHAR* w = SalFolderToWAlloc(u8path);
    if (w == NULL && u8path != NULL) // NULL = the current drive, as Windows takes it
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = GetDiskFreeSpaceExW(w, availBytes, totalBytes, freeBytes);
    SalFreeKeepLastError(w);
    return ret;
}

BOOL SalGetDiskFreeSpaceU8(const char* u8root, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                           LPDWORD freeClusters, LPDWORD totalClusters)
{
    struct CResult
    {
        BOOL Ret;
        DWORD D[4];
    } r559 = {FALSE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8root, [](const char* path)
                                     { CResult r = {}; r.Ret = SalGetDiskFreeSpaceU8(path, &r.D[0], &r.D[1], &r.D[2], &r.D[3]); return r; }))
    {
        LPDWORD out[4] = {sectorsPerCluster, bytesPerSector, freeClusters, totalClusters};
        for (int i = 0; r559.Ret && i < 4; i++)
        {
            if (out[i] != NULL)
                *out[i] = r559.D[i];
        }
        return r559.Ret;
    }
    WCHAR* w = SalFolderToWAlloc(u8root);
    if (w == NULL && u8root != NULL) // NULL = the current drive, as Windows takes it
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    BOOL ret = GetDiskFreeSpaceW(w, sectorsPerCluster, bytesPerSector, freeClusters, totalClusters);
    SalFreeKeepLastError(w);
    return ret;
}

BOOL SalGetVolumeInformationU8(const char* u8root, char* volName, DWORD volNameSize, LPDWORD serial,
                               LPDWORD maxComponent, LPDWORD fsFlags, char* fsName, DWORD fsNameSize)
{
    struct CResult
    {
        BOOL Ret;
        DWORD Serial, Max, Flags;
        char Vol[1024], Fs[1024];
    } r559 = {FALSE};
    if (CSalAnswering::Path<CResult>(r559, &r559, u8root, [](const char* path)
                                     { CResult r = {}; r.Ret = SalGetVolumeInformationU8(path, r.Vol, sizeof(r.Vol), &r.Serial, &r.Max, &r.Flags, r.Fs, sizeof(r.Fs)); return r; }))
    {
        if (!r559.Ret)
            return FALSE;
        if (serial != NULL)
            *serial = r559.Serial;
        if (maxComponent != NULL)
            *maxComponent = r559.Max;
        if (fsFlags != NULL)
            *fsFlags = r559.Flags;
        // a text that does not fit is empty, as below
        if (volName != NULL && volNameSize > 0)
            strcpy_s(volName, volNameSize, strlen(r559.Vol) < volNameSize ? r559.Vol : "");
        if (fsName != NULL && fsNameSize > 0)
            strcpy_s(fsName, fsNameSize, strlen(r559.Fs) < fsNameSize ? r559.Fs : "");
        return r559.Ret;
    }
    WCHAR* w = SalFolderToWAlloc(u8root);
    if (w == NULL && u8root != NULL) // NULL = the current drive, as Windows takes it
    {
        SetLastError(ERROR_INVALID_NAME);
        return FALSE;
    }
    WCHAR volW[MAX_PATH + 1];
    WCHAR fsW[MAX_PATH + 1];
    BOOL ret = GetVolumeInformationW(w, volName != NULL ? volW : NULL, volName != NULL ? _countof(volW) : 0,
                                     serial, maxComponent, fsFlags,
                                     fsName != NULL ? fsW : NULL, fsName != NULL ? _countof(fsW) : 0);
    SalFreeKeepLastError(w);
    if (!ret)
        return FALSE;
    // a text that does not fit is emptied rather than left indeterminate (never cut)
    if (volName != NULL && volNameSize > 0 && SalWToU8(volW, -1, volName, (int)volNameSize) == 0)
        volName[0] = 0;
    if (fsName != NULL && fsNameSize > 0 && SalWToU8(fsW, -1, fsName, (int)fsNameSize) == 0)
        fsName[0] = 0;
    return TRUE;
}

DWORD SalWNetGetConnectionU8(const char* u8local, char* remoteName, int remoteNameSize)
{
    if (remoteName == NULL || remoteNameSize <= 0)
        return ERROR_INVALID_PARAMETER;
    remoteName[0] = 0;
    WCHAR localW[MAX_PATH];
    if (u8local == NULL || SalU8ToW(u8local, -1, localW, _countof(localW)) == 0)
        return ERROR_INVALID_NAME;
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 1> remoteW; // feature 525: a drive may be mapped to a deep folder of a share
    if (remoteW == NULL)
        return ERROR_NOT_ENOUGH_MEMORY;
    DWORD sizeW = remoteW.Size();
    DWORD err = WNetGetConnectionW(localW, remoteW, &sizeW);
    if (err != NO_ERROR)
        return err;
    if (SalWToU8(remoteW, -1, remoteName, remoteNameSize) == 0)
    {
        remoteName[0] = 0;
        return ERROR_MORE_DATA;
    }
    return NO_ERROR;
}

BOOL SalGetPathFromIDListW(LPCITEMIDLIST pidl, WCHAR* path, int pathSize)
{
    path[0] = 0;
    if (!SHGetPathFromIDListEx(pidl, path, pathSize, GPFIDL_DEFAULT) || path[0] == 0)
    {
        path[0] = 0;
        return FALSE;
    }
    // measured: a path of 260 units and more comes with the \\?\ prefix or in its short (8.3) form
    if (wcschr(path, L'~') != NULL)
    {
        // asked in the \\?\ form: a plain path loses a dot or a space at its end and names another item
        const WCHAR* prefix = L"";
        const WCHAR* rest = path;
        if (path[0] == L'\\' && path[1] == L'\\')
        {
            if (path[2] != L'?' && path[2] != L'.')
            {
                prefix = L"\\\\?\\UNC";
                rest = path + 1; // "\server\share..."
            }
        }
        else if (path[0] != 0 && path[1] == L':')
            prefix = L"\\\\?\\";
        CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 1> longPath;
        CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 16> asked;
        if (longPath != NULL && asked != NULL && wcslen(prefix) + wcslen(rest) < (size_t)asked.Size())
        {
            wcscpy(asked, prefix);
            wcscat(asked, rest);
            DWORD len = GetLongPathNameW(asked, longPath, longPath.Size());
            if (len != 0 && len < (DWORD)longPath.Size() && len < (DWORD)pathSize)
                wcscpy(path, longPath); // else the short form, which names the same item
        }
    }
    if (wcsncmp(path, L"\\\\?\\UNC\\", 8) == 0)
        memmove(path + 1, path + 7, (wcslen(path + 7) + 1) * sizeof(WCHAR)); // "\\server\share..."
    else if (wcsncmp(path, L"\\\\?\\", 4) == 0 && path[4] != 0 && path[5] == L':')
        memmove(path, path + 4, (wcslen(path + 4) + 1) * sizeof(WCHAR));
    return TRUE;
}

BOOL SalGetPathFromIDListU8(LPCITEMIDLIST pidl, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (pidl == NULL)
        return FALSE;
    // feature 525: any length
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 1> pathW;
    if (pathW == NULL)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    if (!SalGetPathFromIDListW(pidl, pathW, pathW.Size()))
        return FALSE;
    if (SalWToU8(pathW, -1, buf, bufSize) == 0)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

DWORD SalEnumNetDisksU8(DWORD scope, DWORD usage, FSalNetDiskU8 fn, void* ctx)
{
    HANDLE hEnum;
    DWORD err = WNetOpenEnumW(scope, RESOURCETYPE_DISK, usage, NULL, &hEnum);
    if (err != NO_ERROR)
        return err;
    DWORD result = NO_ERROR; // a failed enumeration step ends the list quietly (as before 520)
    DWORD bufSize = 16384;
    NETRESOURCEW* buf = (NETRESOURCEW*)malloc(bufSize);
    if (buf == NULL)
        result = ERROR_NOT_ENOUGH_MEMORY;
    BOOL go = buf != NULL;
    while (go)
    {
        DWORD count = 0xFFFFFFFF; // as many as fit
        DWORD size = bufSize;
        DWORD e = WNetEnumResourceW(hEnum, &count, buf, &size);
        if (e == ERROR_MORE_DATA && size > bufSize) // one entry does not fit: a larger buffer
        {
            NETRESOURCEW* larger = (NETRESOURCEW*)realloc(buf, size);
            if (larger == NULL)
            {
                result = ERROR_NOT_ENOUGH_MEMORY;
                break;
            }
            buf = larger;
            bufSize = size;
            continue;
        }
        if (e != NO_ERROR || count == 0)
            break;
        for (DWORD i = 0; go && i < count; i++)
        {
            char* local = buf[i].lpLocalName != NULL ? SalWToU8Alloc(buf[i].lpLocalName) : NULL;
            char* remote = buf[i].lpRemoteName != NULL ? SalWToU8Alloc(buf[i].lpRemoteName) : NULL;
            char* provider = buf[i].lpProvider != NULL ? SalWToU8Alloc(buf[i].lpProvider) : NULL;
            // a name that could not be converted (no memory) is skipped rather than shown changed
            if ((buf[i].lpLocalName == NULL || local != NULL) && (buf[i].lpRemoteName == NULL || remote != NULL) &&
                (buf[i].lpProvider == NULL || provider != NULL))
            {
                go = fn(local, remote, provider, ctx);
            }
            free(local);
            free(remote);
            free(provider);
        }
    }
    free(buf);
    WNetCloseEnum(hEnum);
    return result;
}

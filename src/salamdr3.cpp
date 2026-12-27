// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "mainwnd.h"
#include "usermenu.h"
#include "plugins.h"
#include "fileswnd.h"
#include "cfgdlg.h"
#include "dialogs.h"
#include "zip.h" // feature 153: CSalamanderDirectory (a listing for the Archive Update marks)
#include "pack.h"
#include "execute.h"
#include "shellib.h"
#include "menu.h"
#include "salpctpath.h" // feature 238
#include "salarcedit.h" // feature 108
#include "salshortname.h" // feature 204
#include "common/sallonglimits.h" // feature 524
#include "salsafereplace.h"        // feature 524: Copy Selected To replaces a long target safely
#include "common/salpathfits.h" // feature 525
#include "salanswer.h"          // feature 559

CUserMenuIconBkgndReader UserMenuIconBkgndReader;

// ****************************************************************************

BOOL SalPathAppend(char* path, const char* name, int pathSize)
{
    if (path == NULL || name == NULL)
    {
        TRACE_E("Unexpected situation in SalPathAppend()");
        return FALSE;
    }
    if (*name == '\\')
        name++;
    int l = (int)strlen(path);
    if (l > 0 && path[l - 1] == '\\')
        l--;
    if (*name != 0)
    {
        int n = (int)strlen(name);
        if (l + 1 + n < pathSize) // do we still fit even with the terminating null?
        {
            if (l != 0)
                path[l] = '\\';
            else
                l = -1;
            memcpy(path + l + 1, name, n + 1);
        }
        else
            return FALSE;
    }
    else
        path[l] = 0;
    return TRUE;
}

// ****************************************************************************

BOOL SalPathAddBackslash(char* path, int pathSize)
{
    if (path == NULL)
    {
        TRACE_E("Unexpected situation in SalPathAddBackslash()");
        return FALSE;
    }
    int l = (int)strlen(path);
    if (l > 0 && path[l - 1] != '\\')
    {
        if (l + 1 < pathSize)
        {
            path[l] = '\\';
            path[l + 1] = 0;
        }
        else
            return FALSE;
    }
    return TRUE;
}

// ****************************************************************************

void SalPathRemoveBackslash(char* path)
{
    if (path == NULL)
    {
        TRACE_E("Unexpected situation in SalPathRemoveBackslash()");
        return;
    }
    int l = (int)strlen(path);
    if (l > 0 && path[l - 1] == '\\')
        path[l - 1] = 0;
}

void SalPathStripPath(char* path)
{
    if (path == NULL)
    {
        TRACE_E("Unexpected situation in SalPathStripPath()");
        return;
    }
    char* name = strrchr(path, '\\');
    if (name != NULL)
        memmove(path, name + 1, strlen(name + 1) + 1);
}

void SalPathRemoveExtension(char* path)
{
    if (path == NULL)
    {
        TRACE_E("Unexpected situation in SalPathRemoveExtension()");
        return;
    }

    int len = (int)strlen(path);
    char* iterator = path + len - 1;
    while (iterator >= path)
    {
        if (*iterator == '.')
        {
            //      if (iterator != path && *(iterator - 1) != '\\')  // ".cvspass" in Windows is treated as an extension ...
            *iterator = 0;
            break;
        }
        if (*iterator == '\\')
            break;
        iterator--;
    }
}

BOOL SalPathAddExtension(char* path, const char* extension, int pathSize)
{
    if (path == NULL || extension == NULL)
    {
        TRACE_E("Unexpected situation in SalPathAddExtension()");
        return FALSE;
    }

    int len = (int)strlen(path);
    char* iterator = path + len - 1;
    while (iterator >= path)
    {
        if (*iterator == '.')
        {
            //      if (iterator != path && *(iterator - 1) != '\\')  // ".cvspass" is considered an extension in Windows ...
            return TRUE; // the extension already exists
                         //      break;  // no point searching any further
        }
        if (*iterator == '\\')
            break;
        iterator--;
    }

    int extLen = (int)strlen(extension);
    if (len + extLen < pathSize)
    {
        memcpy(path + len, extension, extLen + 1);
        return TRUE;
    }
    else
        return FALSE;
}

BOOL SalPathRenameExtension(char* path, const char* extension, int pathSize)
{
    if (path == NULL || extension == NULL)
    {
        TRACE_E("Unexpected situation in SalPathRenameExtension()");
        return FALSE;
    }

    int len = (int)strlen(path);
    char* iterator = path + len - 1;
    while (iterator >= path)
    {
        if (*iterator == '.')
        {
            //      if (iterator != path && *(iterator - 1) != '\\')  // ".cvspass" in Windows is treated as an extension ...
            //      {
            len = (int)(iterator - path);
            break; // the extension already exists -> overwrite it
                   //      }
                   //      break;
        }
        if (*iterator == '\\')
            break;
        iterator--;
    }

    int extLen = (int)strlen(extension);
    if (len + extLen < pathSize)
    {
        memcpy(path + len, extension, extLen + 1);
        return TRUE;
    }
    else
        return FALSE;
}

const char* SalPathFindFileName(const char* path)
{
    if (path == NULL)
    {
        TRACE_E("Unexpected situation in SalPathFindFileName()");
        return NULL;
    }

    int len = (int)strlen(path);
    const char* iterator = path + len - 2;
    while (iterator >= path)
    {
        if (*iterator == '\\')
            return iterator + 1;
        iterator--;
    }
    return path;
}

// ****************************************************************************

BOOL SalFitWorkingDirU8(const char* folder, char* out, int outSize, BOOL allowAncestor)
{
    if (out == NULL || outSize <= 0)
        return FALSE;
    out[0] = 0;
    if (folder == NULL || folder[0] == 0)
        return FALSE;
    char* shortU8 = NULL;
    if (!SalPathFitsU8(folder, SAL_PATHFIT_WORKDIR))
    {
        // the short form, asked through the extended form (the long folder itself is longer than
        // a classic path); NULL when the volume keeps no short names
        WCHAR* ext = SalPathToWExtAlloc(folder);
        if (ext != NULL)
        {
            DWORD need = GetShortPathNameW(ext, NULL, 0);
            if (need > 0)
            {
                WCHAR* shortW = (WCHAR*)malloc(need * sizeof(WCHAR));
                if (shortW != NULL)
                {
                    DWORD got = GetShortPathNameW(ext, shortW, need);
                    if (got > 0 && got < need)
                        shortU8 = SalPathFromWAlloc(shortW);
                    free(shortW);
                }
            }
            free(ext);
        }
    }
    int choice = SalWorkingDirChoice(folder, shortU8);
    const char* chosen = choice == SAL_WORKDIR_FOLDER ? folder : (choice == SAL_WORKDIR_SHORT ? shortU8 : NULL);
    BOOL ok = FALSE;
    if (chosen != NULL && (int)strlen(chosen) < outSize)
    {
        memcpy(out, chosen, strlen(chosen) + 1);
        ok = TRUE;
    }
    else if (chosen == NULL && allowAncestor)
    {
        // a program whose every path is absolute runs in the deepest folder above that fits
        int len = SalWorkingDirAncestorLen(folder);
        if (len > 0 && len < outSize)
        {
            memcpy(out, folder, len);
            out[len] = 0;
            ok = TRUE;
        }
    }
    if (shortU8 != NULL)
        free(shortU8);
    return ok;
}

WCHAR* SalClassicPathWAlloc(const char* pathU8)
{
    if (pathU8 == NULL || pathU8[0] == 0)
        return NULL;
    if (SalPathFitsU8(pathU8, SAL_PATHFIT_CLASSIC))
        return SalU8ToWAlloc(pathU8);
    // the short form, asked through the extended form; NULL when the volume keeps no short names
    WCHAR* ret = NULL;
    WCHAR* ext = SalPathToWExtAlloc(pathU8);
    if (ext != NULL)
    {
        DWORD need = GetShortPathNameW(ext, NULL, 0);
        if (need > 0)
        {
            WCHAR* shortW = (WCHAR*)malloc(need * sizeof(WCHAR));
            if (shortW != NULL)
            {
                DWORD got = GetShortPathNameW(ext, shortW, need);
                char* shortU8 = got > 0 && got < need ? SalPathFromWAlloc(shortW) : NULL; // without \\?\.
                if (shortU8 != NULL)
                {
                    if (SalPathFitsU8(shortU8, SAL_PATHFIT_CLASSIC))
                        ret = SalU8ToWAlloc(shortU8);
                    free(shortU8);
                }
                free(shortW);
            }
        }
        free(ext);
    }
    return ret;
}

BOOL SalGetTempFileName(const char* path, const char* prefix, char* tmpName, BOOL file, int tmpNameSize)
{
    // the result with its terminator must fit this many bytes (feature 097: the caller's buffer;
    // feature 525: also in the TEMP folder)
    int limit = tmpNameSize;
    const int tmpDirMax = 3 * (MAX_PATH + 2); // the TEMP and the system folder as UTF-8
    CSalHeapString tmpDirBuf;                 // the folder, the prefix and "XXXXXXXX.tmp" always fit
    if (!tmpDirBuf.Copy(path != NULL ? path : "", (path != NULL ? 0 : tmpDirMax) + strlen(prefix) + 20))
    {
        TRACE_E(LOW_MEMORY);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    char* tmpDir = tmpDirBuf.Get();
    if (path == NULL)
    {
        // W API + convert: the A variants return CP_ACP bytes, which the
        // UTF-8-consuming SalCreateFile/SalCreateDirectory below reject for a
        // non-ASCII %TEMP% (feature 063, contract C5)
        WCHAR tmpDirW[MAX_PATH + 2]; // GetTempPathW gives at most MAX_PATH + 1 units (measured: with a longer TMP the call itself hangs)
        DWORD tmpDirLen = GetTempPathW(_countof(tmpDirW), tmpDirW);
        if (tmpDirLen >= _countof(tmpDirW))
        {
            tmpDirLen = 0; // nothing was stored
            SetLastError(ERROR_BUFFER_OVERFLOW);
        }
        if (tmpDirLen == 0 ||
            SalWToU8(tmpDirW, -1, tmpDir, tmpDirMax) == 0)
        {
            DWORD err = GetLastError();
            TRACE_E("Unable to get TEMP directory.");
            SetLastError(err);
            return FALSE;
        }
        if (SalGetFileAttributes(tmpDir) == 0xFFFFFFFF)
        {
            SalMessageBox(NULL, LoadStrU8(IDS_TMPDIRERROR), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            UINT sysDirLen = GetSystemDirectoryW(tmpDirW, _countof(tmpDirW));
            if (sysDirLen == 0 || sysDirLen >= _countof(tmpDirW) ||
                SalWToU8(tmpDirW, -1, tmpDir, tmpDirMax) == 0)
            {
                DWORD err = GetLastError();
                TRACE_E("Unable to get system directory.");
                SetLastError(err);
                return FALSE;
            }
        }
    }

    char* s = tmpDir + strlen(tmpDir);
    if (s > tmpDir && *(s - 1) != '\\')
        *s++ = '\\';
    while (*prefix != 0)
        *s++ = *prefix++;

    if ((s - tmpDir) + 8 < limit) // enough room to append "XXXX.tmp"
    {
        DWORD randNum = (GetTickCount() & 0xFFF);
        while (1)
        {
            sprintf(s, "%X.tmp", randNum++);
            if (file) // file
            {
                HANDLE h = SalCreateFile(tmpDir, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                         FILE_ATTRIBUTE_NORMAL, NULL);
                if (h != INVALID_HANDLE_VALUE)
                {
                    HANDLES(CloseHandle(h));
                    strcpy(tmpName, tmpDir); // we copy the result
                    return TRUE;
                }
            }
            else // directory
            {
                if (SalCreateDirectory(tmpDir, NULL))
                {
                    strcpy(tmpName, tmpDir); // we copy the result
                    return TRUE;
                }
            }
            DWORD err = GetLastError();
            if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS)
            {
                TRACE_E("Unable to create temporary " << (file ? "file" : "directory") << ": " << GetErrorText(err));
                SetLastError(err);
                return FALSE;
            }
        }
    }
    else
    {
        TRACE_E("Too long file name in SalGetTempFileName().");
        SetLastError(ERROR_BUFFER_OVERFLOW);
        return FALSE;
    }
}

// ****************************************************************************

int HandleFileException(EXCEPTION_POINTERS* e, char* fileMem, DWORD fileMemSize)
{
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) // an in-page error always means a file error
    {
        return EXCEPTION_EXECUTE_HANDLER; // run the __except block
    }
    else
    {
        if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&    // access violation signals a file error only when the failing address falls within the file
            (e->ExceptionRecord->NumberParameters >= 2 &&                         // we have something to test
             e->ExceptionRecord->ExceptionInformation[1] >= (ULONG_PTR)fileMem && // pointer to the fault is within the mapped file
             e->ExceptionRecord->ExceptionInformation[1] < ((ULONG_PTR)fileMem) + fileMemSize))
        {
            return EXCEPTION_EXECUTE_HANDLER; // we run the __except block
        }
        else
        {
            return EXCEPTION_CONTINUE_SEARCH; // we pass the exception further... up the call stack
        }
    }
}

// ****************************************************************************

BOOL SalRemovePointsFromPath(char* afterRoot)
{
    char* d = afterRoot; // pointer just past the root path
    while (*d != 0)
    {
        while (*d != 0 && *d != '.')
            d++;
        if (*d == '.')
        {
            if (d == afterRoot || d > afterRoot && *(d - 1) == '\\') // '.' right after the root path or "\."
            {
                if (*(d + 1) == '.' && (*(d + 2) == '\\' || *(d + 2) == 0)) // ".."
                {
                    char* l = d - 1;
                    while (l > afterRoot && *(l - 1) != '\\')
                        l--;
                    if (l >= afterRoot) // removing the directory and ".."
                    {
                        if (*(d + 2) == 0)
                            *l = 0;
                        else
                            memmove(l, d + 3, strlen(d + 3) + 1);
                        d = l;
                    }
                    else
                        return FALSE; // cannot remove ".."
                }
                else
                {
                    if (*(d + 1) == '\\' || *(d + 1) == 0) // "."
                    {
                        if (*(d + 1) == 0)
                            *d = 0;
                        else
                            memmove(d, d + 2, strlen(d + 2) + 1);
                    }
                    else
                        d++;
                }
            }
            else
                d++;
        }
    }
    return TRUE;
}

BOOL SalRemovePointsFromPath(WCHAR* afterRoot)
{
    WCHAR* d = afterRoot; // pointer just past the root path
    while (*d != 0)
    {
        while (*d != 0 && *d != L'.')
            d++;
        if (*d == L'.')
        {
            if (d == afterRoot || d > afterRoot && *(d - 1) == L'\\') // '.' right after the root path or "\."
            {
                if (*(d + 1) == L'.' && (*(d + 2) == L'\\' || *(d + 2) == 0)) // ".."
                {
                    WCHAR* l = d - 1;
                    while (l > afterRoot && *(l - 1) != L'\\')
                        l--;
                    if (l >= afterRoot) // removing the directory and ".."
                    {
                        if (*(d + 2) == 0)
                            *l = 0;
                        else
                            memmove(l, d + 3, sizeof(WCHAR) * (lstrlenW(d + 3) + 1));
                        d = l;
                    }
                    else
                        return FALSE; // cannot remove ".."
                }
                else
                {
                    if (*(d + 1) == L'\\' || *(d + 1) == 0) // "."
                    {
                        if (*(d + 1) == 0)
                            *d = 0;
                        else
                            memmove(d, d + 2, sizeof(WCHAR) * (lstrlenW(d + 2) + 1));
                    }
                    else
                        d++;
                }
            }
            else
                d++;
        }
    }
    return TRUE;
}

BOOL SalGetFullName(char* name, int* errTextID, const char* curDir, char* nextFocus,
                    BOOL* callNethood, int nameBufSize, BOOL allowRelPathWithSpaces, int nextFocusSize)
{
    CALL_STACK_MESSAGE5("SalGetFullName(%s, , %s, , , %d, %d)", name, curDir, nameBufSize, allowRelPathWithSpaces);
    int err = 0;

    int rootOffset = 3; // offset to the beginning of the directory part of the path (3 for "c:\path")
    char* s = name;
    while (*s >= 1 && *s <= ' ')
        s++;
    if (*s == '\\' && *(s + 1) == '\\') // UNC (\\server\share\...)
    {                                   // trim spaces at the beginning of the path
        if (s != name)
            memmove(name, s, strlen(s) + 1);
        s = name + 2;
        if (*s == '.' || *s == '?')
            err = IDS_PATHISINVALID; // paths like \\?\Volume{6e76293d-1828-11df-8f3c-806e6f6e6963}\ and \\.\PhysicalDisk5\ are simply not supported here
        else
        {
            if (*s == 0 || *s == '\\')
            {
                if (callNethood != NULL)
                    *callNethood = *s == 0;
                err = IDS_SERVERNAMEMISSING;
            }
            else
            {
                while (*s != 0 && *s != '\\')
                    s++; // skipping the server name
                if (*s == '\\')
                    s++;
                if (!SalUNCRootFitsU8(name, *(s - 1) == '\\' && s > name + 2 ? s - 1 : s))
                    err = IDS_TOOLONGPATH; // feature 187: too long to be a server name ("a server name is missing" before)
                else
                {
                    if (*s == 0 || *s == '\\')
                    {
                        if (callNethood != NULL)
                            *callNethood = *s == 0 && (*(s - 1) != '.' || *(s - 2) != '\\') && (*(s - 1) != '\\' || *(s - 2) != '.' || *(s - 3) != '\\'); // not "\\." or "\\.\" (the beginning of a path like "\\.\C:\")
                        err = IDS_SHARENAMEMISSING;
                    }
                    else
                    {
                        while (*s != 0 && *s != '\\')
                            s++; // skipping the share name
                        if (!SalUNCRootFitsU8(name, s))
                            err = IDS_TOOLONGPATH; // feature 187: too long to be a share name (+1 for the trailing backslash); it said "a share name is missing" and offered the share list
                        if (*s == '\\')
                            s++;
                    }
                }
            }
        }
    }
    else // path specified by drive letter (c:\...)
    {
        if (*s != 0)
        {
            if (*(s + 1) == ':') // "c:..."
            {
                if (*(s + 2) == '\\') // "c:\..."
                {                     // trim spaces at the beginning of the path
                    if (s != name)
                        memmove(name, s, strlen(s) + 1);
                }
                else // "c:path..."
                {
                    int l1 = (int)strlen(s + 2); // length of the remainder ("path...")
                    if (LowerCase[*s] >= 'a' && LowerCase[*s] <= 'z')
                    {
                        const char* head;
                        if (curDir != NULL && LowerCase[curDir[0]] == LowerCase[*s])
                            head = curDir;
                        else
                            head = DefaultDir[LowerCase[*s] - 'a'];
                        int l2 = (int)strlen(head);
                        if (head[l2 - 1] != '\\')
                            l2++; // leave room for '\\'
                        if (l1 + l2 >= nameBufSize)
                            err = IDS_TOOLONGPATH;
                        else // build the full path
                        {
                            memmove(name + l2, s + 2, l1 + 1);
                            *(name + l2 - 1) = '\\';
                            memmove(name, head, l2 - 1);
                        }
                    }
                    else
                        err = IDS_INVALIDDRIVE;
                }
            }
            else
            {
                if (curDir != NULL)
                {
                    // for relative paths without a leading '\\', do not treat spaces as mistakes when 'allowRelPathWithSpaces' is enabled
                    // (a directory or file name can start with a space even though Windows and other softwares,
                    // Salamander included, try to prevent it)
                    if (allowRelPathWithSpaces && *s != '\\')
                        s = name;
                    int l1 = (int)strlen(s);
                    if (*s == '\\') // "\path...."
                    {
                        if (curDir[0] == '\\' && curDir[1] == '\\') // UNC
                        {
                            const char* root = curDir + 2;
                            while (*root != 0 && *root != '\\')
                                root++;
                            root++; // '\\'
                            while (*root != 0 && *root != '\\')
                                root++;
                            if (l1 + (root - curDir) >= nameBufSize)
                                err = IDS_TOOLONGPATH;
                            else // build the path starting from the root of the current drive
                            {
                                memmove(name + (root - curDir), s, l1 + 1);
                                memmove(name, curDir, root - curDir);
                            }
                            rootOffset = (int)(root - curDir) + 1;
                        }
                        else
                        {
                            if (l1 + 2 >= nameBufSize)
                                err = IDS_TOOLONGPATH;
                            else
                            {
                                memmove(name + 2, s, l1 + 1);
                                name[0] = curDir[0];
                                name[1] = ':';
                            }
                        }
                    }
                    else // "path..."
                    {
                        if (nextFocus != NULL)
                        {
                            char* test = name;
                            while (*test != 0 && *test != '\\')
                                test++;
                            if (*test == 0 && (int)strlen(name) < nextFocusSize)
                                strcpy(nextFocus, name);
                        }

                        int l2 = (int)strlen(curDir);
                        if (curDir[l2 - 1] != '\\')
                            l2++;
                        if (l1 + l2 >= nameBufSize)
                            err = IDS_TOOLONGPATH;
                        else
                        {
                            memmove(name + l2, s, l1 + 1);
                            name[l2 - 1] = '\\';
                            memmove(name, curDir, l2 - 1);
                        }
                    }
                }
                else
                    err = IDS_INCOMLETEFILENAME;
            }
            s = name + rootOffset;
        }
        else
        {
            name[0] = 0;
            err = IDS_EMPTYNAMENOTALLOWED;
        }
    }

    if (err == 0) // removal of '.' and '..' from the path
    {
        if (!SalRemovePointsFromPath(s))
            err = IDS_PATHISINVALID;
    }

    if (err == 0) // removal of any unwanted trailing backslash from the string
    {
        int l = (int)strlen(name);
        if (l > 1 && name[1] == ':') // path type "c:\path"
        {
            if (l > 3) // not a root path
            {
                if (name[l - 1] == '\\')
                    name[l - 1] = 0; // trim the backslash
            }
            else
            {
                name[2] = '\\'; // root path, backslash required ("c:\")
                name[3] = 0;
            }
        }
        else
        {
            if (name[0] == '\\' && name[1] == '\\' && name[2] == '.' && name[3] == '\\' && name[4] != 0 && name[5] == ':') // path like "\\.\C:\"
            {
                if (l > 7) // not a root path
                {
                    if (name[l - 1] == '\\')
                        name[l - 1] = 0; // trim the backslash
                }
                else
                {
                    name[6] = '\\'; // root path, backslash required ("\\.\C:\")
                    name[7] = 0;
                }
            }
            else // UNC path
            {
                if (l > 0 && name[l - 1] == '\\')
                    name[l - 1] = 0; // trim the backslash
            }
        }
    }

    if (errTextID != NULL)
        *errTextID = err;

    return err == 0;
}

// ****************************************************************************

TDirectArray<HANDLE> AuxThreads(10, 5);

void AuxThreadBody(BOOL add, HANDLE thread, BOOL testIfFinished)
{
    // Prevent re-entrance
    static CCriticalSection cs;
    CEnterCriticalSection enterCS(cs);

    static BOOL finished = FALSE;
    if (!finished) // after calling TerminateAuxThreads(), we no longer accept anything
    {
        if (add)
        {
            // remove threads that have already finished from the array
            for (int i = 0; i < AuxThreads.Count; i++)
            {
                DWORD code;
                if (!GetExitCodeThread(AuxThreads[i], &code) || code != STILL_ACTIVE)
                { // the thread has already finished
                    HANDLES(CloseHandle(AuxThreads[i]));
                    AuxThreads.Delete(i);
                    i--;
                }
            }
            BOOL skipAdd = FALSE;
            if (testIfFinished)
            {
                DWORD code;
                if (!GetExitCodeThread(thread, &code) || code != STILL_ACTIVE)
                { // the thread has already finished
                    HANDLES(CloseHandle(thread));
                    skipAdd = TRUE;
                }
            }
            // add the new thread
            if (!skipAdd)
                AuxThreads.Add(thread);
        }
        else
        {
            finished = TRUE;
            for (int i = 0; i < AuxThreads.Count; i++)
            {
                HANDLE t = AuxThreads[i];
                DWORD code;
                if (GetExitCodeThread(t, &code) && code == STILL_ACTIVE)
                { // the thread is still running, we terminate it
                    CallStk_TerminateThread(t, 666);  // feature 218
                    WaitForSingleObject(t, INFINITE); // wait until the thread actually terminates, it sometimes takes a while
                }
                HANDLES(CloseHandle(t));
            }
            AuxThreads.DestroyMembers();
        }
    }
    else
        TRACE_E("AuxThreadBody(): calling after TerminateAuxThreads() is not supported! add=" << add);
}

void AddAuxThread(HANDLE thread, BOOL testIfFinished)
{
    AuxThreadBody(TRUE, thread, testIfFinished);
}

void TerminateAuxThreads()
{
    AuxThreadBody(FALSE, NULL, FALSE);
}

// ****************************************************************************

/*
#define STOPREFRESHSTACKSIZE 50

class CStopRefreshStack
{
  protected:
    DWORD CallerCalledFromArr[STOPREFRESHSTACKSIZE];  // array of return addresses of functions from which BeginStopRefresh() was called
    DWORD CalledFromArr[STOPREFRESHSTACKSIZE];        // array of addresses from which BeginStopRefresh() was called
    int Count;                                        // number of elements in the previous two arrays
    int Ignored;                                      // number of BeginStopRefresh() calls we had to ignore (STOPREFRESHSTACKSIZE too small -> consider increasing it)

  public:
    CStopRefreshStack() {Count = 0; Ignored = 0;}
    ~CStopRefreshStack() {CheckIfEmpty(3);} // three BeginStopRefresh() calls are OK: for both panels BeginStopRefresh() is called, and the third comes from WM_USER_CLOSE_MAINWND (invoked first)

    void Push(DWORD caller_called_from, DWORD called_from);
    void Pop(DWORD caller_called_from, DWORD called_from);
    void CheckIfEmpty(int checkLevel);
};

void
CStopRefreshStack::Push(DWORD caller_called_from, DWORD called_from)
{
  if (Count < STOPREFRESHSTACKSIZE)
  {
    CallerCalledFromArr[Count] = caller_called_from;
    CalledFromArr[Count] = called_from;
    Count++;
  }
  else
  {
    Ignored++;
    TRACE_E("CStopRefreshStack::Push(): you should increase STOPREFRESHSTACKSIZE! ignored=" << Ignored);
  }
}

void
CStopRefreshStack::Pop(DWORD caller_called_from, DWORD called_from)
{
  if (Ignored == 0)
  {
    if (Count > 0)
    {
      Count--;
      if (CallerCalledFromArr[Count] != caller_called_from)
      {
        TRACE_E("CStopRefreshStack::Pop(): strange situation: BeginCallerCalledFrom!=StopCallerCalledFrom - BeginCalledFrom,StopCalledFrom");
        TRACE_E("CStopRefreshStack::Pop(): strange situation: 0x" << std::hex <<
                CallerCalledFromArr[Count] << "!=0x" << caller_called_from << " - 0x" <<
                CalledFromArr[Count] << ",0x" << called_from << std::dec);
      }
    }
    else TRACE_E("CStopRefreshStack::Pop(): unexpected call!");
  }
  else Ignored--;
}

void
CStopRefreshStack::CheckIfEmpty(int checkLevel)
{
  if (Count > checkLevel)
  {
    TRACE_E("CStopRefreshStack::CheckIfEmpty(" << checkLevel << "): listing remaining BeginStopRefresh calls: CallerCalledFrom,CalledFrom");
    int i;
    for (i = 0; i < Count; i++)
    {
      TRACE_E("CStopRefreshStack::CheckIfEmpty():: 0x" << std::hex <<
              CallerCalledFromArr[i] << ",0x" << CalledFromArr[i] << std::dec);
    }
  }
}

CStopRefreshStack StopRefreshStack;
*/

void BeginStopRefresh(BOOL debugSkipOneCaller, BOOL debugDoNotTestCaller)
{
    /*
#ifdef _DEBUG     // we test whether BeginStopRefresh() and EndStopRefresh() are called from the same function (based on the return address of the calling function -> it will not detect a "mistake" when two different functions are both called from the same function)
  DWORD *register_ebp;
  __asm mov register_ebp, ebp
  DWORD called_from, caller_called_from;
  __try
  {
    called_from = *(DWORD*)((char*)register_ebp + 4);

if this code ever needs to be revived, keep in mind it can be replaced (x86 and x64):
    called_from = *(DWORD_PTR *)_AddressOfReturnAddress();

    if (debugSkipOneCaller) caller_called_from = *(DWORD*)((char*)(*(DWORD *)(*register_ebp)) + 4);
    else caller_called_from = *(DWORD*)((char*)(*register_ebp) + 4);
  }
  __except (EXCEPTION_EXECUTE_HANDLER)
  {
    called_from = -1;
    caller_called_from = -1;
  }
  StopRefreshStack.Push(debugDoNotTestCaller ? 0 : caller_called_from, called_from);
#endif // _DEBUG
*/

    //  if (StopRefresh == 0) TRACE_I("Begin stop refresh mode");
    StopRefresh++;
}

void EndStopRefresh(BOOL postRefresh, BOOL debugSkipOneCaller, BOOL debugDoNotTestCaller)
{
    /*
#ifdef _DEBUG     // we test whether BeginStopRefresh() and EndStopRefresh() are called from the same function (based on the return address of the calling function -> it will not detect a "mistake" when two different functions are both called from the same function)
  DWORD *register_ebp;
  __asm mov register_ebp, ebp
  DWORD called_from, caller_called_from;
  __try
  {
    called_from = *(DWORD*)((char*)register_ebp + 4);

if this code ever needs to be revived, keep in mind it can be replaced (x86 and x64):
    called_from = *(DWORD_PTR *)_AddressOfReturnAddress();

    if (debugSkipOneCaller) caller_called_from = *(DWORD*)((char*)(*(DWORD *)(*register_ebp)) + 4);
    else caller_called_from = *(DWORD*)((char*)(*register_ebp) + 4);
  }
  __except (EXCEPTION_EXECUTE_HANDLER)
  {
    called_from = -1;
    caller_called_from = -1;
  }
  StopRefreshStack.Pop(debugDoNotTestCaller ? 0 : caller_called_from, called_from);
#endif // _DEBUG
*/

    if (StopRefresh < 1)
    {
        TRACE_E("Incorrect call to EndStopRefresh().");
        StopRefresh = 0;
    }
    else
    {
        if (--StopRefresh == 0)
        {
            //      TRACE_I("End stop refresh mode");
            // if we blocked any refresh, give it a chance to run now
            if (postRefresh && MainWindow != NULL)
            {
                if (MainWindow->LeftPanel != NULL)
                {
                    PostMessage(MainWindow->LeftPanel->HWindow, WM_USER_SM_END_NOTIFY, 0, 0);
                }
                if (MainWindow->RightPanel != NULL)
                {
                    PostMessage(MainWindow->RightPanel->HWindow, WM_USER_SM_END_NOTIFY, 0, 0);
                }
            }

            if (MainWindow != NULL && MainWindow->NeedToResentDispachChangeNotif &&
                !AlreadyInPlugin) // if it is still inside a plug-in, posting the notification is pointless
            {
                MainWindow->NeedToResentDispachChangeNotif = FALSE;

                // post a request to broadcast path change notifications
                HANDLES(EnterCriticalSection(&TimeCounterSection));
                int t1 = MyTimeCounter++;
                HANDLES(LeaveCriticalSection(&TimeCounterSection));
                PostMessage(MainWindow->HWindow, WM_USER_DISPACHCHANGENOTIF, 0, t1);
            }
        }
    }
}

// ****************************************************************************

void BeginStopIconRepaint()
{
    StopIconRepaint++;
}

void EndStopIconRepaint(BOOL postRepaint)
{
    if (StopIconRepaint > 0)
    {
        if (--StopIconRepaint == 0 && PostAllIconsRepaint)
        {
            if (postRepaint && MainWindow != NULL)
            {
                PostMessage(MainWindow->HWindow, WM_USER_REPAINTALLICONS, 0, 0);
            }
            PostAllIconsRepaint = FALSE;
        }
    }
    else
    {
        TRACE_E("Incorrect call to EndStopIconRepaint().");
        StopIconRepaint = 0;
    }
}

// ****************************************************************************

void BeginStopStatusbarRepaint()
{
    StopStatusbarRepaint++;
}

void EndStopStatusbarRepaint()
{
    if (StopStatusbarRepaint > 0)
    {
        if (--StopStatusbarRepaint == 0 && PostStatusbarRepaint)
        {
            PostStatusbarRepaint = FALSE;
            PostMessage(MainWindow->HWindow, WM_USER_REPAINTSTATUSBARS, 0, 0);
        }
    }
    else
    {
        TRACE_E("Incorrect call to EndStopStatusbarRepaint().");
        StopStatusbarRepaint = 0;
    }
}

// ****************************************************************************

BOOL CanChangeDirectory()
{
    if (ChangeDirectoryAllowed == 0)
        return TRUE;
    else
    {
        ChangeDirectoryRequest = TRUE;
        return FALSE;
    }
}

// ****************************************************************************

void AllowChangeDirectory(BOOL allow)
{
    if (allow)
    {
        if (ChangeDirectoryAllowed == 0)
        {
            TRACE_E("Incorrect call to AllowChangeDirectory().");
            return;
        }
        if (--ChangeDirectoryAllowed == 0)
        {
            if (ChangeDirectoryRequest)
                SetCurrentDirectoryToSystem();
            ChangeDirectoryRequest = FALSE;
        }
    }
    else
        ChangeDirectoryAllowed++;
}

// ****************************************************************************

void SetCurrentDirectoryToSystem()
{
    char buf[MAX_PATH];
    SalGetSystemDirectoryU8(buf, MAX_PATH);
    SalSetCurrentDirectoryU8(buf);
}

BOOL SalPercentPathExistsLiterally(const char* path, const char* baseDir)
{
    if (path == NULL || strchr(path, '%') == NULL)
        return FALSE;
    // the path made absolute (salpctpath.h); a network path (and a drive-relative "X:name") is not
    // checked - a server that does not answer would stall here, before the cancellable check of
    // ChangeDir (review): expanded. (A local folder that is a link to a share is checked.)
    int kind = SalPercentPathKind(path);
    // a relative path that starts with a defined variable ("%APPDATA%\\x") is the variable -
    // programs create stray folders named "%APPDATA%"; such a folder stays reachable as ".\\%APPDATA%"
    // (second review of 238)
    if (kind == 3 && path[0] == '%')
    {
        const char* end = strchr(path + 1, '%');
        if (end != NULL && end > path + 1)
        {
            char name[256];
            int nameLen = (int)(end - path - 1);
            if (nameLen < (int)sizeof(name))
            {
                memcpy(name, path + 1, nameLen);
                name[nameLen] = 0;
                char value[8];
                if (SalGetEnvVarU8(name, value, sizeof(value)) != 0) // defined (any length)
                    return FALSE;
            }
        }
    }
    const char* head = NULL;
    int headLen = 0;
    const char* sep = "";
    if (kind == 1)
        ;
    else if (kind == 3 && baseDir != NULL && SalPercentPathKind(baseDir) == 1)
    {
        head = baseDir;
        headLen = (int)strlen(baseDir);
        if (headLen > 0 && baseDir[headLen - 1] != '\\')
            sep = "\\";
    }
    else if (kind == 4 && baseDir != NULL && SalPercentPathKind(baseDir) == 1)
    {
        head = baseDir; // its drive ("C:")
        headLen = 2;
    }
    else
        return FALSE;
    size_t total = (size_t)headLen + strlen(sep) + strlen(path) + 1;
    char* abs = (char*)malloc(total);
    if (abs == NULL)
        return FALSE;
    memcpy(abs, head != NULL ? head : "", headLen);
    strcpy(abs + headLen, sep);
    strcat(abs, path);
    WCHAR root[4] = {(WCHAR)(unsigned char)abs[0], L':', L'\\', 0};
    BOOL exists = FALSE;
    if (GetDriveTypeW(root) != DRIVE_REMOTE) // a mapped network drive: as a network path
    {
        abs[SalPercentPrefixLen(abs)] = 0; // up to the last component holding a '%' ("p%OS%q\\a.zip\\x")
        exists = SalGetFileAttributes(abs) != INVALID_FILE_ATTRIBUTES;
    }
    free(abs);
    return exists;
}

BOOL SalSetCurrentDirectoryU8(const char* path)
{
    if (CSalAnswering::Get() != NULL) // feature 559: that call can take minutes and it only makes things faster
    {
        CSalAnswering::CDirect direct;
        SetCurrentDirectoryToSystem();
        return TRUE;
    }
    WCHAR* w = SalU8ToWAlloc(path);
    BOOL ok = w != NULL && SetCurrentDirectoryW(w);
    free(w);
    return ok;
}

// ****************************************************************************

// feature 212: is the directory 'dir' (UTF-8) a link that is never walked? Asked without a
// trailing backslash ("x\" would ask what the link points at); fails closed: attributes that
// cannot be read count as a link, except for a folder that is not there
static BOOL IsDirLinkToKeepClosed(const char* dir)
{
    char* name = _strdup(dir);
    if (name == NULL)
        return TRUE; // cannot tell: never walked
    size_t len = strlen(name);
    while (len > 3 && name[len - 1] == '\\') // "C:\" stays
        name[--len] = 0;
    DWORD attr = SalGetFileAttributes(name);
    BOOL link;
    if (attr == INVALID_FILE_ATTRIBUTES)
    {
        DWORD err = GetLastError();
        link = err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND;
    }
    else
    {
        link = (attr & FILE_ATTRIBUTE_DIRECTORY) && (attr & FILE_ATTRIBUTE_REPARSE_POINT) &&
               DeleteAsDirLink(name);
    }
    free(name);
    return link;
}

void _RemoveTemporaryDir(const char* dir, int depth = 0)
{
    // feature 068 (F-P1-04): 'dir' is UTF-8 (SalGetTempFileName / plugin
    // service RemoveTemporaryDir), but the enumeration and the deletes were the
    // ANSI calls, so under a non-ASCII %TEMP% nothing was ever found or removed
    // - while ClearReadOnlyAttr on the same line already used the UTF-8 facade.
    // The whole walk now goes through the facade.
    // feature 260: the path on the heap - the disk cache's copies may have more than MAX_PATH bytes
    // of UTF-8 now (a name of 90 CJK letters); the walk skipped them, so the start-up cleanup of a
    // crashed session's SAL*.tmp folders left such a copy and its folder behind for good. The
    // MAX_PATH test also bounded the recursion (about 130 levels); the depth bound keeps that (review
    // of 260: thousands of nested folders would overflow the stack) - deeper content stays on disk
    const int maxDepth = 128;
    size_t dirLen = strlen(dir);
    if (depth > maxDepth || dirLen + 2 + SAL_FIND_NAME_U8 > SAL_MAX_PATH_UTF8)
        return; // deeper than any path the program builds
    char* path = (char*)malloc(dirLen + 2 + SAL_FIND_NAME_U8);
    if (path == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    WIN32_FIND_DATAW fileW;
    char nameU8[SAL_FIND_NAME_U8];
    strcpy(path, dir);
    char* end = path + dirLen;
    if (*(end - 1) != '\\')
        *end++ = '\\';
    strcpy(end, "*");
    HANDLE find = SalFindFirstFile(path, &fileW); // registers with HANDLES itself
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            SalConvertFindDataW(&fileW, NULL, nameU8, sizeof(nameU8), NULL, 0);
            if (nameU8[0] != 0 && strcmp(nameU8, "..") && strcmp(nameU8, "."))
            {
                strcpy(end, nameU8);
                ClearReadOnlyAttr(path, fileW.dwFileAttributes);
                if (fileW.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    // feature 212: a junction / directory symbolic link (DeleteAsDirLink, fail
                    // closed) is removed as a link - the walk went through it and deleted the
                    // files of its TARGET
                    if ((fileW.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && DeleteAsDirLink(path))
                        SalRemoveDirectory(path);
                    else
                        _RemoveTemporaryDir(path, depth + 1);
                }
                else
                    SalDeleteFile(path);
            }
        } while (SalFindNextFile(find, &fileW));
        SalFindClose(find);
    }
    *(end - 1) = 0;
    SalRemoveDirectory(path);
    free(path);
}

void RemoveTemporaryDir(const char* dir)
{
    CALL_STACK_MESSAGE2("RemoveTemporaryDir(%s)", dir);
    // feature 212: 'dir' itself a link (a plugin's service call) - only the link is removed
    if (IsDirLinkToKeepClosed(dir))
    {
        ClearReadOnlyAttr(dir);
        SalRemoveDirectory(dir);
        return;
    }
    // feature 068 (F-P1-04): 'dir' is UTF-8 - the wide call (feature 520: without the code-page
    // retry; the current directory only makes it faster, the deletion works without it)
    SalSetCurrentDirectoryU8(dir); // so it runs faster (the system prefers the current directory)
    // feature 524: also a folder of MAX_PATH bytes or more (the walk keeps the path on the heap since
    // 260) - an external archiver's temporary folder in a long target was left behind with its files
    _RemoveTemporaryDir(dir);
    SetCurrentDirectoryToSystem(); // we must leave it, otherwise it cannot be deleted

    ClearReadOnlyAttr(dir);
    SalRemoveDirectory(dir);
}

// ****************************************************************************

void _RemoveEmptyDirs(const char* dir, int depth = 0)
{
    // feature 525: the path on the heap as in _RemoveTemporaryDir (folders whose path has MAX_PATH
    // bytes or more were left behind); the same bound of the recursion
    const int maxDepth = 128;
    size_t dirLen = strlen(dir);
    if (depth > maxDepth || dirLen + 2 + SAL_FIND_NAME_U8 > SAL_MAX_PATH_UTF8)
        return; // deeper than any path the program builds
    char* path = (char*)malloc(dirLen + 2 + SAL_FIND_NAME_U8);
    if (path == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    // feature 068 (F-P1-04): the ANSI twin of _RemoveTemporaryDir - converted
    // with it so both walks agree on the encoding of 'dir'
    WIN32_FIND_DATAW fileW;
    char nameU8[SAL_FIND_NAME_U8];
    strcpy(path, dir);
    char* end = path + strlen(path);
    if (*(end - 1) != '\\')
        *end++ = '\\';
    strcpy(end, "*");
    HANDLE find = SalFindFirstFile(path, &fileW); // registers with HANDLES itself
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            SalConvertFindDataW(&fileW, NULL, nameU8, sizeof(nameU8), NULL, 0);
            if (nameU8[0] != 0 && strcmp(nameU8, "..") && strcmp(nameU8, "."))
            {
                if (fileW.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    strcpy(end, nameU8);
                    ClearReadOnlyAttr(path, fileW.dwFileAttributes);
                    // feature 212: a link is removed as a link, never walked (the empty folders
                    // of its TARGET were removed)
                    if ((fileW.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && DeleteAsDirLink(path))
                        SalRemoveDirectory(path);
                    else
                        _RemoveEmptyDirs(path, depth + 1);
                }
            }
        } while (SalFindNextFile(find, &fileW));
        SalFindClose(find);
    }
    *(end - 1) = 0;
    SalRemoveDirectory(path);
    free(path);
}

void RemoveEmptyDirs(const char* dir)
{
    CALL_STACK_MESSAGE2("RemoveEmptyDirs(%s)", dir);
    if (IsDirLinkToKeepClosed(dir)) // feature 212: only the link is removed (see _RemoveEmptyDirs)
    {
        ClearReadOnlyAttr(dir);
        SalRemoveDirectory(dir);
        return;
    }
    // feature 068 (F-P1-04): 'dir' is UTF-8 - see RemoveTemporaryDir
    SalSetCurrentDirectoryU8(dir); // so it runs faster (the system prefers the current directory)
    _RemoveEmptyDirs(dir);
    SetCurrentDirectoryToSystem(); // we must leave it, otherwise it cannot be deleted

    ClearReadOnlyAttr(dir);
    SalRemoveDirectory(dir);
}

// ****************************************************************************

// feature 131: the error text for the caller's buffer; a text that does not fit ends at a whole
// character (cut inside one it would not be valid UTF-8 and would be shown through the code page)
static void CopyDirErrText(char* errBuf, int errBufSize, const char* text)
{
    if (errBufSize <= 0)
        return;
    BOOL cut = (int)strlen(text) >= errBufSize;
    strncpy_s(errBuf, errBufSize, text, _TRUNCATE);
    if (cut)
        SalU8TrimIncompleteTail(errBuf);
}

// feature 204: the unpack's target folder (a heap copy), read by plug-ins' worker threads as well
static SRWLOCK UnpackRootLock = SRWLOCK_INIT;
static char* UnpackRoot = NULL;

CUnpackRootScope::CUnpackRootScope(const char* targetDir)
{
    char* copy = targetDir != NULL ? DupStr(targetDir) : NULL;
    AcquireSRWLockExclusive(&UnpackRootLock);
    Prev = UnpackRoot;
    UnpackRoot = copy;
    ReleaseSRWLockExclusive(&UnpackRootLock);
}

CUnpackRootScope::~CUnpackRootScope()
{
    AcquireSRWLockExclusive(&UnpackRootLock);
    char* mine = UnpackRoot;
    UnpackRoot = Prev;
    ReleaseSRWLockExclusive(&UnpackRootLock);
    free(mine);
}

void CMovedAsideLeft::Set(const char* path, DWORD err)
{
    free(Path);
    Path = path != NULL ? DupStr(path) : NULL; // NULL (low memory): the trace stays the only record
    if (path != NULL && Path == NULL)
        TRACE_E("CMovedAsideLeft::Set(): low memory, not reported: " << path);
    Err = err;
}

// feature 281: a visible, enabled top-level window with a caption (never a tool tip)
static BOOL CALLBACK FindMovedAsideOwner(HWND hwnd, LPARAM lParam)
{
    if (IsWindowVisible(hwnd) && IsWindowEnabled(hwnd) &&
        (GetWindowLongPtr(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
    {
        *(HWND*)lParam = hwnd;
        return FALSE;
    }
    return TRUE;
}

HWND GetMovedAsideReportParent()
{
    // a window of the calling thread only: it is disabled while the message is up (no re-entry
    // into a plug-in's dialog); another thread's window is never the owner from a worker thread
    DWORD tid = GetCurrentThreadId();
    HWND fg = GetForegroundWindow();
    if (fg != NULL && GetWindowThreadProcessId(fg, NULL) == tid && IsWindowEnabled(fg))
        return fg;
    HWND found = NULL;
    EnumThreadWindows(tid, FindMovedAsideOwner, (LPARAM)&found);
    if (found != NULL)
    {
        HWND popup = GetLastActivePopup(found);
        if (popup != NULL && GetWindowThreadProcessId(popup, NULL) == tid && IsWindowVisible(popup) &&
            IsWindowEnabled(popup))
        {
            found = popup;
        }
        return found;
    }
    if (tid == MainThreadID && MainWindow != NULL)
        return MainWindow->HWindow;
    return NULL;
}

BOOL FormatMovedAsideLeft(CSalHeapString& text, const CMovedAsideLeft* left)
{
    // Quick Rename's form since 221: "Path: "...\salNNN"\nError: reason" - the path whole (the
    // error dialog's name field cut a long one with an ellipsis: review of 281)
    return left->Path != NULL && text.Printf(LoadStrU8(IDS_PATHERRORFORMAT), left->Path, GetErrorText(left->Err));
}

void ReportMovedAsideLeft(HWND parent, CMovedAsideLeft* left)
{
    if (left == NULL || left->Path == NULL)
        return;
    if (UnattendedClose || CriticalShutdown) // feature 080: nothing is shown - nobody to tell
        TRACE_E("ReportMovedAsideLeft(): during a close, not shown: " << left->Path);
    else
    {
        if (parent == NULL)
            parent = GetMovedAsideReportParent();
        CSalHeapString text; // the path may be long - never cut
        SalMessageBox(parent, FormatMovedAsideLeft(text, left) ? text.Get() : left->Path,
                      LoadStrU8(IDS_ERRORRENAMINGFILE), MB_OK | MB_ICONEXCLAMATION);
    }
    left->Clear();
}

BOOL MakeUnpackFoldersOwn(const char* path, BOOL lastIsFolder, DWORD* err, CMovedAsideLeft* left)
{
    *err = ERROR_SUCCESS;
    AcquireSRWLockShared(&UnpackRootLock);
    char* root = UnpackRoot != NULL ? DupStr(UnpackRoot) : NULL;
    ReleaseSRWLockShared(&UnpackRootLock);
    if (root == NULL)
        return TRUE; // no unpack in progress
    int rootBytes = 0;
    BOOL below = SalPathIsWithinOrdinalCI(path, root, &rootBytes);
    free(root);
    if (!below)
        return TRUE;
    // the temporary folder's own components are never the members': an unpack to "C:\" while a
    // plug-in writes to a %TEMP% given in short form ("C:\Users\PAVEL~1.STU\...") would move the
    // profile folder aside - the walk starts below the temporary folder then
    WCHAR tempW[MAX_PATH + 1];
    char tempU8[3 * MAX_PATH + 4];
    int tempBytes = 0;
    DWORD tempLen = GetTempPathW(_countof(tempW), tempW);
    if (tempLen > 0 && tempLen < _countof(tempW) && SalWToU8(tempW, -1, tempU8, sizeof(tempU8)) > 0 &&
        SalPathIsWithinOrdinalCI(path, tempU8, &tempBytes) && tempBytes > rootBytes)
    {
        rootBytes = tempBytes;
    }
    int len = (int)strlen(path);
    char* prefix = (char*)malloc(len + 1);
    if (prefix == NULL)
    {
        *err = ERROR_NOT_ENOUGH_MEMORY;
        return FALSE;
    }
    BOOL ok = TRUE;
    int i = rootBytes;
    while (i < len)
    {
        if (path[i] == '\\')
        {
            i++;
            continue;
        }
        int start = i;
        while (i < len && path[i] != '\\')
            i++;
        if (i == len && !lastIsFolder)
            break; // a file's own name: its create handles that clash (feature 203)
        if (!SalNameCanBeShortName(path + start, i - start))
            continue; // never another entry's short name: not looked up
        memcpy(prefix, path, i);
        prefix[i] = 0;
        WIN32_FIND_DATAW dataW;
        HANDLE find = SalFindFirstFile(prefix, &dataW); // registers with HANDLES itself
        if (find == INVALID_HANDLE_VALUE)
            break; // the rest does not exist yet: it is created under the members' own names
        HANDLES(FindClose(find));
        char longU8[SAL_FIND_NAME_U8];
        char shortU8[SAL_FIND_DOSNAME_U8];
        SalConvertFindDataW(&dataW, NULL, longU8, sizeof(longU8), shortU8, sizeof(shortU8));
        if (SalNameIsOnlyShortNameOf(path + start, i - start, longU8, shortU8))
        {
            DWORD e = ERROR_SUCCESS;
            if (!SalCreateDirectoryEx(prefix, &e, left)) // the other entry moved aside and back (feature 203; 281: where it stayed)
            {
                TRACE_I("MakeUnpackFoldersOwn(): unable to make the member's own folder " << prefix);
                *err = SalShortNameClashError(e);
                ok = FALSE;
                break;
            }
        }
    }
    free(prefix);
    return ok;
}

// feature 525: the text 'textID' with the whole 'name' (it was cut at MAX_PATH + 200 bytes); the name
// alone when memory is low
static const char* FormatDirText(CSalHeapString& text, int textID, const char* name)
{
    return text.Printf(LoadStrU8(textID), name) ? text.Get() : name;
}

BOOL CheckAndCreateDirectory(const char* dir, HWND parent, BOOL quiet, char* errBuf,
                             int errBufSize, char* newDir, BOOL noRetryButton,
                             BOOL manualCrDir)
{
    CALL_STACK_MESSAGE2("CheckAndCreateDirectory(%s)", dir);
    HWND givenParent = parent; // feature 281: the owner of the "left aside" message
AGAIN:
    if (parent == NULL)
        parent = MainWindow->HWindow;
    if (newDir != NULL)
        newDir[0] = 0;
    int dirLen = (int)strlen(dir);
    if (dirLen >= SAL_MAX_PATH_UTF8) // beyond even the long-path maximum
    {
        if (errBuf != NULL)
            strncpy_s(errBuf, errBufSize, LoadStrU8(IDS_TOOLONGNAME), _TRUNCATE);
        else
            SalMessageBox(parent, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    CSalHeapString textBuf; // for 'buf'
    const char* buf;        // error texts
    DWORD ownErr;
    CMovedAsideLeft left;
    BOOL own = MakeUnpackFoldersOwn(dir, TRUE, &ownErr, &left); // feature 204: never into another folder by its short name
    // feature 281: the other folder could not get its name back - said in every mode (quiet, an
    // error buffer): it is not this create's error but where the user's folder is now
    ReportMovedAsideLeft(givenParent, &left);
    if (CSalAnswering::IsGivenUp()) // feature 559: nothing is said
        return FALSE;
    if (!own)
    {
        buf = FormatDirText(textBuf, IDS_CREATEDIRFAILED, dir);
        if (errBuf != NULL)
            CopyDirErrText(errBuf, errBufSize, buf);
        else
        {
            CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(ownErr), !noRetryButton,
                              noRetryButton ? IDD_ERROR3 : 0);
            if (dlg.Execute() == IDRETRY)
                goto AGAIN;
        }
        return FALSE;
    }
    DWORD attrs = SalGetFileAttributes(dir);
    if (attrs == 0xFFFFFFFF)      // probably does not exist, we allow it to be created
    {
        char root[SAL_ROOT_PATH_SIZE];
        GetRootPath(root, dir, _countof(root));
        if (dirLen <= (int)strlen(root)) // the directory is a root directory
        {
            buf = FormatDirText(textBuf, IDS_CREATEDIRFAILED, dir);
            if (errBuf != NULL)
                CopyDirErrText(errBuf, errBufSize, buf);
            else
                SalMessageBox(parent, buf, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        CSalMaxPathBuffer name; // working path
        if (name == NULL)
        {
            TRACE_E(LOW_MEMORY);
            buf = FormatDirText(textBuf, IDS_CREATEDIRFAILED, dir);
            if (errBuf != NULL)
                CopyDirErrText(errBuf, errBufSize, buf);
            else
                SalMessageBox(parent, buf, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        int msgBoxRet = IDCANCEL;
        if (!quiet)
        {
            // if the user did not suppress it, we show information about the missing directory
            if (Configuration.CnfrmCreateDir)
            {
                char title[300];
                CSalHeapString text;
                char checkText[800];
                sprintf(title, LoadStrU8(IDS_QUESTION));
                sprintf(checkText, LoadStrU8(IDS_DONTSHOWAGAINCD));
                BOOL dontShow = !Configuration.CnfrmCreateDir;

                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = parent;
                params.Flags = MSGBOXEX_OKCANCEL | MSGBOXEX_ICONQUESTION | MSGBOXEX_HINT;
                params.Caption = title;
                params.Text = FormatDirText(text, IDS_CREATEDIRECTORY, dir);
                params.CheckBoxText = checkText;
                params.CheckBoxValue = &dontShow;
                msgBoxRet = SalMessageBoxEx(&params);

                Configuration.CnfrmCreateDir = !dontShow;
            }
            else
                msgBoxRet = IDOK;
        }
        if (quiet || msgBoxRet == IDOK)
        {
            strcpy(name, dir);
            char* s;
            while (1) // find the first existing directory
            {
                s = strrchr(name, '\\');
                if (s == NULL)
                {
                    buf = FormatDirText(textBuf, IDS_CREATEDIRFAILED, dir);
                    if (errBuf != NULL)
                        CopyDirErrText(errBuf, errBufSize, buf);
                    else
                        SalMessageBox(parent, buf, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    return FALSE;
                }
                if (s - name > (int)strlen(root))
                    *s = 0;
                else
                {
                    strcpy(name, root);
                    break; // we have reached the root directory
                }
                attrs = SalGetFileAttributes(name);
                if (CSalAnswering::IsGivenUp())
                    return FALSE;
                if (attrs != 0xFFFFFFFF) // the name exists
                {
                    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
                        break; // we will build from this directory
                    else       // it is a file, that would not work ...
                    {
                        // feature 131: UTF-8 like the name (the reader of errBuf, the ZIP plug-in,
                        // takes UTF-8 since feature 130)
                        buf = FormatDirText(textBuf, IDS_NAMEUSEDFORFILE, name);
                        if (errBuf != NULL)
                            CopyDirErrText(errBuf, errBufSize, buf);
                        else
                        {
                            if (noRetryButton)
                            {
                                CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(ERROR_ALREADY_EXISTS), FALSE, IDD_ERROR3);
                                dlg.Execute();
                            }
                            else
                            {
                                CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(ERROR_ALREADY_EXISTS), TRUE);
                                if (dlg.Execute() == IDRETRY)
                                    goto AGAIN;
                                // SalMessageBox(parent, buf, LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            }
                        }
                        return FALSE;
                    }
                }
            }
            s = name + strlen(name) - 1;
            if (*s != '\\')
            {
                *++s = '\\';
                *++s = 0;
            }
            const char* st = dir + strlen(name);
            if (*st == '\\')
                st++;
            int len = (int)strlen(name);
            BOOL first = TRUE;
            while (*st != 0)
            {
                BOOL invalidName = manualCrDir && *st <= ' '; // leading spaces are undesirable only when creating directories manually (Windows allows it, but it is potentially dangerous)
                const char* slash = strchr(st, '\\');
                if (slash == NULL)
                    slash = st + strlen(st);
                memcpy(name + len, st, slash - st);
                name[len += (int)(slash - st)] = 0;
                if (name[len - 1] <= ' ' || name[len - 1] == '.')
                    invalidName = TRUE; // trailing spaces and dots are undesirable in the created directory name
            AGAIN2:
                if (invalidName || !SalCreateDirectory(name, NULL))
                {
                    DWORD lastErr = invalidName ? ERROR_INVALID_NAME : GetLastError();
                    if (CSalAnswering::IsGivenUp())
                        return FALSE;
                    buf = FormatDirText(textBuf, IDS_CREATEDIRFAILED, name); // feature 131, as above
                    if (errBuf != NULL)
                        CopyDirErrText(errBuf, errBufSize, buf);
                    else
                    {
                        if (noRetryButton)
                        {
                            CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(lastErr), FALSE, IDD_ERROR3);
                            dlg.Execute();
                        }
                        else
                        {
                            CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(lastErr), TRUE);
                            if (dlg.Execute() == IDRETRY)
                                goto AGAIN2;
                            //              SalMessageBox(parent, buf, LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                    }
                    return FALSE;
                }
                else
                {
                    if (first && newDir != NULL)
                        strcpy(newDir, name);
                    first = FALSE;
                }
                name[len++] = '\\';
                if (*slash == '\\')
                    slash++;
                st = slash;
            }
            return TRUE;
        }
        return FALSE;
    }
    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        return TRUE;
    else // it is a file, that would not work ...
    {
        buf = FormatDirText(textBuf, IDS_NAMEUSEDFORFILE, dir); // feature 131: UTF-8 like the name
        if (errBuf != NULL)
            CopyDirErrText(errBuf, errBufSize, buf);
        else
        {
            if (noRetryButton)
            {
                CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(ERROR_ALREADY_EXISTS), FALSE, IDD_ERROR3);
                dlg.Execute();
            }
            else
            {
                CFileErrorDlg dlg(parent, LoadStrU8(IDS_ERRORCREATINGDIR), dir, GetErrorText(ERROR_ALREADY_EXISTS), TRUE);
                if (dlg.Execute() == IDRETRY)
                    goto AGAIN;
                //        SalMessageBox(parent, buf, LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
        }
        return FALSE;
    }
}

//
// ****************************************************************************
// CToolTipWindow
//

LRESULT
CToolTipWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == TTM_WINDOWFROMPOINT)
        return (LRESULT)ToolWindow;
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CPathHistoryItem
//

CPathHistoryItem::CPathHistoryItem(int type, const char* pathOrArchiveOrFSName,
                                   const char* archivePathOrFSUserPart, HICON hIcon,
                                   CPluginFSInterfaceAbstract* pluginFS)
{
    Type = type;
    HIcon = hIcon;
    PluginFS = NULL;

    TopIndex = -1;
    FocusedName = NULL;

    if (Type == 0) // drive
    {
        char root[SAL_ROOT_PATH_SIZE];
        GetRootPath(root, pathOrArchiveOrFSName, _countof(root));
        const char* e = pathOrArchiveOrFSName + strlen(pathOrArchiveOrFSName);
        if ((int)strlen(root) < e - pathOrArchiveOrFSName || // not a root path
            pathOrArchiveOrFSName[0] == '\\')                // it is a UNC path
        {
            if (*(e - 1) == '\\')
                e--;
            PathOrArchiveOrFSName = (char*)malloc((e - pathOrArchiveOrFSName) + 1);
            if (PathOrArchiveOrFSName != NULL)
            {
                memcpy(PathOrArchiveOrFSName, pathOrArchiveOrFSName, e - pathOrArchiveOrFSName);
                PathOrArchiveOrFSName[e - pathOrArchiveOrFSName] = 0;
            }
        }
        else // it is a standard root path (c:\)
        {
            PathOrArchiveOrFSName = DupStr(root);
        }
        if (PathOrArchiveOrFSName == NULL)
        {
            TRACE_E(LOW_MEMORY);
            if (PathOrArchiveOrFSName != NULL)
                free(PathOrArchiveOrFSName);
            PathOrArchiveOrFSName = NULL;
            HIcon = NULL;
        }
        ArchivePathOrFSUserPart = NULL;
    }
    else
    {
        if (Type == 1 || Type == 2) // archive or FS (just copies of both strings)
        {
            if (Type == 2)
                PluginFS = pluginFS;
            PathOrArchiveOrFSName = DupStr(pathOrArchiveOrFSName);
            ArchivePathOrFSUserPart = DupStr(archivePathOrFSUserPart);
            if (PathOrArchiveOrFSName == NULL || ArchivePathOrFSUserPart == NULL)
            {
                TRACE_E(LOW_MEMORY);
                if (PathOrArchiveOrFSName != NULL)
                    free(PathOrArchiveOrFSName);
                if (ArchivePathOrFSUserPart != NULL)
                    free(ArchivePathOrFSUserPart);
                PathOrArchiveOrFSName = NULL;
                ArchivePathOrFSUserPart = NULL;
                HIcon = NULL;
            }
        }
        else
            TRACE_E("CPathHistoryItem::CPathHistoryItem(): unknown 'type'");
    }
}

CPathHistoryItem::~CPathHistoryItem()
{
    if (FocusedName != NULL)
        free(FocusedName);
    if (PathOrArchiveOrFSName != NULL)
        free(PathOrArchiveOrFSName);
    if (ArchivePathOrFSUserPart != NULL)
        free(ArchivePathOrFSUserPart);
    if (HIcon != NULL)
        HANDLES(DestroyIcon(HIcon));
}

void CPathHistoryItem::ChangeData(int topIndex, const char* focusedName)
{
    TopIndex = topIndex;
    if (FocusedName != NULL)
    {
        if (focusedName != NULL && strcmp(FocusedName, focusedName) == 0)
            return; // no change -> done
        free(FocusedName);
    }
    if (focusedName != NULL)
        FocusedName = DupStr(focusedName);
    else
        FocusedName = NULL;
}

void CPathHistoryItem::GetPath(char* buffer, int bufferSize)
{
    char* origBuffer = buffer;
    int origBufferSize = bufferSize;
    if (bufferSize == 0)
        return;
    if (PathOrArchiveOrFSName == NULL)
    {
        buffer[0] = 0;
        return;
    }
    int l = (int)strlen(PathOrArchiveOrFSName) + 1;
    if (l > bufferSize)
        l = bufferSize;
    memcpy(buffer, PathOrArchiveOrFSName, l - 1);
    buffer[l - 1] = 0;
    if (Type == 1 || Type == 2) // archive or FS
    {
        buffer += l - 1;
        bufferSize -= l - 1;
        char* s = ArchivePathOrFSUserPart;
        if (*s != 0 || Type == 2)
        {
            if (bufferSize >= 2) // append '\\' or ':'
            {
                *buffer++ = Type == 1 ? '\\' : ':';
                *buffer = 0;
                bufferSize--;
            }
            l = (int)strlen(s) + 1;
            if (l > bufferSize)
                l = bufferSize;
            memcpy(buffer, s, l - 1);
            buffer[l - 1] = 0;
        }
    }

    // we must duplicate every '&', otherwise they will become underlines
    DuplicateAmpersands(origBuffer, origBufferSize); // feature 525: the size of the whole buffer (the rest was given: '&' of a long archive path stayed single)
}

HICON
CPathHistoryItem::GetIcon()
{
    return HIcon;
}

BOOL DuplicateAmpersands(char* buffer, int bufferSize, BOOL skipFirstAmpersand)
{
    if (buffer == NULL)
    {
        TRACE_E("Unexpected situation (1) in DuplicateAmpersands()");
        return FALSE;
    }
    char* s = buffer;
    int l = (int)strlen(buffer);
    if (l >= bufferSize)
    {
        TRACE_E("Unexpected situation (2) in DuplicateAmpersands()");
        return FALSE;
    }
    BOOL ret = TRUE;
    BOOL first = TRUE;
    while (*s != 0)
    {
        if (*s == '&')
        {
            if (!(skipFirstAmpersand && first))
            {
                if (l + 1 < bufferSize)
                {
                    memmove(s + 1, s, l - (s - buffer) + 1); // duplicate '&'
                    l++;
                    s++;
                }
                else // no room, truncate the buffer
                {
                    ret = FALSE;
                    memmove(s + 1, s, l - (s - buffer)); // duplicate '&' and cut off one character
                    buffer[l] = 0;
                    s++;
                }
            }
            first = FALSE;
        }
        s++;
    }
    return ret;
}

void RemoveAmpersands(char* text)
{
    if (text == NULL)
    {
        TRACE_E("Unexpected situation in RemoveAmpersands().");
        return;
    }
    char* s = text;
    while (*s != 0 && *s != '&')
        s++;
    if (*s != 0)
    {
        char* d = s;
        while (*s != 0)
        {
            if (*s != '&')
                *d++ = *s++;
            else
            {
                if (*(s + 1) == '&')
                    *d++ = *s++; // replace "&&" with '&'
                s++;
            }
        }
        *d = 0;
    }
}

BOOL CPathHistoryItem::Execute(CFilesWindow* panel)
{
    BOOL ret = TRUE; // by default we report success
    if (PathOrArchiveOrFSName != NULL) // data are valid
    {
        int failReason;
        BOOL clear = TRUE;
        if (Type == 0) // drive
        {
            if (!panel->ChangePathToDisk(panel->HWindow, PathOrArchiveOrFSName, TopIndex, FocusedName, NULL,
                                         TRUE, FALSE, FALSE, &failReason))
            {
                if (failReason == CHPPFR_CANNOTCLOSEPATH)
                {
                    ret = FALSE;   // we remain in place
                    clear = FALSE; // no jump, no need to clear stored top indices
                }
            }
        }
        else
        {
            if (Type == 1) // archive
            {
                BOOL refusedTooLong = FALSE;
                if (!panel->ChangePathToArchive(PathOrArchiveOrFSName, ArchivePathOrFSUserPart, TopIndex,
                                                FocusedName, FALSE, NULL, TRUE, &failReason, FALSE, FALSE, TRUE,
                                                &refusedTooLong))
                {
                    // feature 097: also when the path was refused as too long for this archive's
                    // handler (the panel was not touched) - the history stays as it is. Only that
                    // refusal: an archive that is gone must let the history move on as before.
                    if (failReason == CHPPFR_CANNOTCLOSEPATH || refusedTooLong)
                    {
                        ret = FALSE;   // we remain in place
                        clear = FALSE; // no jump, no need to clear stored top indices
                    }
                    else
                    {
                        if (failReason == CHPPFR_SHORTERPATH || failReason == CHPPFR_FILENAMEFOCUSED)
                        {
                            CSalHeapString errText; // feature 525: the in-archive path whole
                            SalMessageBox(panel->HWindow, FormatDirText(errText, IDS_PATHINARCHIVENOTFOUND, ArchivePathOrFSUserPart), LoadStrU8(IDS_ERRORCHANGINGDIR),
                                          MB_OK | MB_ICONEXCLAMATION);
                        }
                    }
                }
            }
            else
            {
                if (Type == 2) // FS
                {
                    BOOL done = FALSE;
                    // if the FS interface where the path was last opened is known, try to
                    // find it among the detached ones and reuse it
                    if (MainWindow != NULL && PluginFS != NULL && // when the FS interface is known
                        (!panel->Is(ptPluginFS) ||                // and if it is not currently in the panel
                         !panel->GetPluginFS()->Contains(PluginFS)))
                    {
                        CDetachedFSList* list = MainWindow->DetachedFSList;
                        int i;
                        for (i = 0; i < list->Count; i++)
                        {
                            if (list->At(i)->Contains(PluginFS))
                            {
                                done = TRUE;
                                // we try to switch to the requested path (it was there last time, no need to test IsOurPath),
                                // and attach the detached FS at the same time
                                if (!panel->ChangePathToDetachedFS(i, TopIndex, FocusedName, TRUE, &failReason,
                                                                   PathOrArchiveOrFSName, ArchivePathOrFSUserPart))
                                {
                                    if (failReason == CHPPFR_CANNOTCLOSEPATH)
                                    {
                                        ret = FALSE;   // we remain in place
                                        clear = FALSE; // no jump, no need to clear stored top indices
                                    }
                                }

                                break; // done, no further match with PluginFS is possible
                            }
                        }
                    }

                    // if the previous part failed and the FS interface in the panel cannot list the path,
                    // we try to find a detached FS interface that can list it (to avoid opening a new FS unnecessarily)
                    int fsNameIndex;
                    BOOL convertPathToInternalDummy = FALSE;
                    if (!done && MainWindow != NULL &&
                        (!panel->Is(ptPluginFS) || // the FS interface in the panel cannot list the path
                         !panel->GetPluginFS()->Contains(PluginFS) &&
                             !panel->IsPathFromActiveFS(PathOrArchiveOrFSName, ArchivePathOrFSUserPart,
                                                        (int)strlen(ArchivePathOrFSUserPart) + 1, // not converted
                                                        fsNameIndex, convertPathToInternalDummy)))
                    {
                        CDetachedFSList* list = MainWindow->DetachedFSList;
                        int i;
                        for (i = 0; i < list->Count; i++)
                        {
                            if (list->At(i)->IsPathFromThisFS(PathOrArchiveOrFSName, ArchivePathOrFSUserPart))
                            {
                                done = TRUE;
                                // we try to switch to the requested path while attaching the detached FS
                                if (!panel->ChangePathToDetachedFS(i, TopIndex, FocusedName, TRUE, &failReason,
                                                                   PathOrArchiveOrFSName, ArchivePathOrFSUserPart))
                                {
                                    if (failReason == CHPPFR_SHORTERPATH) // almost success (the path was only shortened) (CHPPFR_FILENAMEFOCUSED cannot occur here)
                                    {                                     // refresh the record about the FS interface
                                        if (panel->Is(ptPluginFS))
                                            PluginFS = panel->GetPluginFS()->GetInterface();
                                    }
                                    if (failReason == CHPPFR_CANNOTCLOSEPATH)
                                    {
                                        ret = FALSE;   // remain in place
                                        clear = FALSE; // no jump, no need to clear stored top indices
                                    }
                                }
                                else // full success
                                {    // refresh the record about the FS interface
                                    if (panel->Is(ptPluginFS))
                                        PluginFS = panel->GetPluginFS()->GetInterface();
                                }

                                break;
                            }
                        }
                    }

                    // if nothing else works, we open a new FS interface or just change the path on the active FS interface
                    if (!done)
                    {
                        if (!panel->ChangePathToPluginFS(PathOrArchiveOrFSName, ArchivePathOrFSUserPart, TopIndex,
                                                         FocusedName, FALSE, 2, NULL, TRUE, &failReason))
                        {
                            if (failReason == CHPPFR_SHORTERPATH ||   // almost success (the path was only shortened)
                                failReason == CHPPFR_FILENAMEFOCUSED) // almost success (the path only changed to a file and that file was focused)
                            {                                         // refresh the record about the FS interface
                                if (panel->Is(ptPluginFS))
                                    PluginFS = panel->GetPluginFS()->GetInterface();
                            }
                            if (failReason == CHPPFR_CANNOTCLOSEPATH)
                            {
                                ret = FALSE;   // we remain in place
                                clear = FALSE; // no jump, no need to clear stored top indices
                            }
                        }
                        else // full success
                        {    // refresh the record about the FS interface
                            if (panel->Is(ptPluginFS))
                                PluginFS = panel->GetPluginFS()->GetInterface();
                        }
                    }
                }
            }
        }
        if (clear)
            panel->TopIndexMem.Clear(); // long jump
    }
    UpdateWindow(MainWindow->HWindow);
    return ret;
}

BOOL CPathHistoryItem::IsTheSamePath(CPathHistoryItem& item, CPluginFSInterfaceEncapsulation* curPluginFS)
{
    if (Type == item.Type)
    {
        if (Type == 0) // drive
        {
            // feature 097: the whole paths (they were compared through two 520-byte copies, so two
            // paths equal in their first 519 bytes were "the same")
            if (SalNameEqualOrdinalCI(PathOrArchiveOrFSName, -1, item.PathOrArchiveOrFSName, -1)) // feature 092: the file system's rule
                return TRUE;
        }
        else
        {
            if (Type == 1) // archive
            {
                if (SalNameEqualOrdinalCI(PathOrArchiveOrFSName, -1, item.PathOrArchiveOrFSName, -1) && // the archive file is case-insensitive
                    strcmp(ArchivePathOrFSUserPart, item.ArchivePathOrFSUserPart) == 0)                 // the path inside the archive is case-sensitive
                {
                    return TRUE;
                }
            }
            else
            {
                if (Type == 2) // FS
                {
                    if (StrICmp(PathOrArchiveOrFSName, item.PathOrArchiveOrFSName) == 0) // the FS name is case-insensitive
                    {
                        if (strcmp(ArchivePathOrFSUserPart, item.ArchivePathOrFSUserPart) == 0) // the FS user part is case-sensitive
                            return TRUE;
                        if (curPluginFS != NULL && // we handle the scenario where both FS user parts match because the FS returns TRUE from IsCurrentPath for them (we would generally need to implement a method to compare two FS user parts, but that feels excessive just for history purposes; maybe later...)
                            StrICmp(PathOrArchiveOrFSName, curPluginFS->GetPluginFSName()) == 0)
                        {
                            int fsNameInd = curPluginFS->GetPluginFSNameIndex();
                            if (curPluginFS->IsCurrentPath(fsNameInd, fsNameInd, ArchivePathOrFSUserPart) &&
                                curPluginFS->IsCurrentPath(fsNameInd, fsNameInd, item.ArchivePathOrFSUserPart))
                            {
                                return TRUE;
                            }
                        }
                    }
                }
            }
        }
    }
    return FALSE;
}

//
// ****************************************************************************
// CPathHistory
//

CPathHistory::CPathHistory(BOOL dontChangeForwardIndex) : Paths(10, 5)
{
    ForwardIndex = -1;
    Lock = FALSE;
    DontChangeForwardIndex = dontChangeForwardIndex;
    NewItem = NULL;
}

CPathHistory::~CPathHistory()
{
    if (NewItem != NULL)
        delete NewItem;
}

void CPathHistory::ClearHistory()
{
    Paths.DestroyMembers();

    if (NewItem != NULL)
    {
        delete NewItem;
        NewItem = NULL;
    }
}

void CPathHistory::ClearPluginFSFromHistory(CPluginFSInterfaceAbstract* fs)
{
    if (NewItem != NULL && NewItem->PluginFS == fs)
    {
        NewItem->PluginFS = NULL; // the FS was just closed -> reset to NULL
    }
    int i;
    for (i = 0; i < Paths.Count; i++)
    {
        CPathHistoryItem* item = Paths[i];
        if (item->Type == 2 && item->PluginFS == fs)
            item->PluginFS = NULL; // the FS was just closed -> reset to NULL
    }
}

// feature 525: a menu grows as wide as its texts - a very long path is shown with its middle left out (the
// item opens the whole one); 'shown' has 2 * MAX_PATH bytes, the length these menus have always shown whole
static char* HistoryMenuText(char* path, char* shown)
{
    if (!SalU8EllipsizeMiddle(path, shown, 2 * MAX_PATH))
        return path;
    // every '&' of 'path' is doubled: where the cut split a pair, the odd one goes (it would underline a letter)
    char* d = shown;
    for (const char* s = shown; *s != 0;)
    {
        if (*s == '&')
        {
            if (s[1] == '&')
            {
                *d++ = '&';
                *d++ = '&';
                s += 2;
            }
            else
                s++;
        }
        else
            *d++ = *s++;
    }
    *d = 0;
    return shown;
}

void CPathHistory::FillBackForwardPopupMenu(CMenuPopup* popup, BOOL forward)
{
    // Item IDs must be in the <1..?> range
    CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8> buffer; // feature 525: both parts of a path whole
    char shown[2 * MAX_PATH];
    if (buffer == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }

    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING;
    mii.Type = MENU_TYPE_STRING;

    if (forward)
    {
        if (ForwardIndex != -1)
        {
            int id = 1;
            int i;
            for (i = ForwardIndex; i < Paths.Count; i++)
            {
                Paths[i]->GetPath(buffer, buffer.Size());
                mii.String = HistoryMenuText(buffer, shown);
                mii.ID = id++;
                popup->InsertItem(-1, TRUE, &mii);
            }
        }
    }
    else
    {
        int id = 2;
        int count = (ForwardIndex == -1) ? Paths.Count : ForwardIndex;
        int i;
        for (i = count - 2; i >= 0; i--)
        {
            Paths[i]->GetPath(buffer, buffer.Size());
            mii.String = HistoryMenuText(buffer, shown);
            mii.ID = id++;
            popup->InsertItem(-1, TRUE, &mii);
        }
    }
}

void CPathHistory::FillHistoryPopupMenu(CMenuPopup* popup, DWORD firstID, int maxCount,
                                        BOOL separator)
{
    CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8> buffer; // feature 525: both parts of a path whole
    char shown[2 * MAX_PATH];
    if (buffer == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }

    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING | MENU_MASK_ICON;
    mii.Type = MENU_TYPE_STRING;

    int firstIndex = popup->GetItemCount();

    int added = 0; // number of added items

    int id = firstID;
    int count = (ForwardIndex == -1) ? Paths.Count : ForwardIndex;
    int i;
    for (i = count - 1; i >= 0; i--)
    {
        if (maxCount != -1 && added >= maxCount)
            break;
        Paths[i]->GetPath(buffer, buffer.Size());
        mii.String = HistoryMenuText(buffer, shown);
        mii.HIcon = Paths[i]->GetIcon();
        mii.ID = id++;
        popup->InsertItem(-1, TRUE, &mii);
        added++;
    }

    if (added > 0)
        popup->AssignHotKeys();

    if (separator && added > 0)
    {
        // insert the separator
        mii.Mask = MENU_MASK_TYPE;
        mii.Type = MENU_TYPE_SEPARATOR;
        popup->InsertItem(firstIndex, TRUE, &mii);
    }
}

void CPathHistory::Execute(int index, BOOL forward, CFilesWindow* panel, BOOL allItems, BOOL removeItem)
{
    if (Lock)
        return;
    // feature 454: Back / Forward walk the panel's own history of tree roots - each step re-roots
    // (a reveal would leave ForwardIndex out of step with the panel); the directory history
    // (Alt+F12) still reveals a folder below the root (FR-021)
    CTreeRerootScope rerootScope(panel != NULL && panel->PathHistory == this ? panel : NULL);

    CPathHistoryItem* item = NULL; // if the path should be removed, keep a pointer for later lookup

    BOOL change = TRUE;
    if (forward)
    {
        if (HasForward())
        {
            if (ForwardIndex + index - 1 < Paths.Count)
            {
                Lock = TRUE;
                item = Paths[ForwardIndex + index - 1];
                change = item->Execute(panel);
                if (!change)
                    item = NULL; // failed to change the path => keep it in the history
                Lock = FALSE;
            }
            if (change && !DontChangeForwardIndex)
                ForwardIndex = ForwardIndex + index;
            if (ForwardIndex >= Paths.Count)
                ForwardIndex = -1;
        }
    }
    else
    {
        index--; // because numbering starts at 2 in FillPopupMenu
        if (HasBackward() || allItems && HasPaths())
        {
            int count = ((ForwardIndex == -1) ? Paths.Count : ForwardIndex) - 1;
            if (count - index >= 0) // there is a destination (not the last item)
            {
                if (count - index < Paths.Count)
                {
                    Lock = TRUE;
                    item = Paths[count - index];
                    change = item->Execute(panel);
                    if (!change)
                        item = NULL; // failed to change the path => keep it in the history
                    Lock = FALSE;
                }
                if (change && !DontChangeForwardIndex)
                    ForwardIndex = count - index + 1;
            }
        }
    }
    IdleRefreshStates = TRUE; // force a status-variable check on the next Idle

    if (NewItem != NULL)
    {
        AddPathUnique(NewItem->Type, NewItem->PathOrArchiveOrFSName, NewItem->ArchivePathOrFSUserPart,
                      NewItem->HIcon, NewItem->PluginFS, NULL);
        NewItem->HIcon = NULL; // AddPathUnique now owns the responsibility for destroying the icon
        delete NewItem;
        NewItem = NULL;
    }
    if (removeItem && item != NULL)
    {
        if (DontChangeForwardIndex)
        {
            // remove the executed item from the list
            Lock = TRUE;
            int i;
            for (i = 0; i < Paths.Count; i++)
            {
                if (Paths[i] == item)
                {
                    Paths.Delete(i);
                    break;
                }
            }
            Lock = FALSE;
        }
        else
        {
            TRACE_E("Path removing is not supported for this setting.");
        }
    }
}

void CPathHistory::ChangeActualPathData(int type, const char* pathOrArchiveOrFSName,
                                        const char* archivePathOrFSUserPart,
                                        CPluginFSInterfaceAbstract* pluginFS,
                                        CPluginFSInterfaceEncapsulation* curPluginFS,
                                        int topIndex, const char* focusedName)
{
    if (Paths.Count > 0)
    {
        CPathHistoryItem n(type, pathOrArchiveOrFSName, archivePathOrFSUserPart, NULL, pluginFS);
        CPathHistoryItem* n2 = NULL;
        if (ForwardIndex != -1)
        {
            if (ForwardIndex > 0)
                n2 = Paths[ForwardIndex - 1];
            else
                TRACE_E("Unexpected situation in CPathHistory::ChangeActualPathData");
        }
        else
            n2 = Paths[Paths.Count - 1];

        if (n2 != NULL && n.IsTheSamePath(*n2, curPluginFS)) // same paths -> update the data
            n2->ChangeData(topIndex, focusedName);
    }
}

void CPathHistory::RemoveActualPath(int type, const char* pathOrArchiveOrFSName,
                                    const char* archivePathOrFSUserPart,
                                    CPluginFSInterfaceAbstract* pluginFS,
                                    CPluginFSInterfaceEncapsulation* curPluginFS)
{
    if (Lock)
        return;
    if (Paths.Count > 0)
    {
        if (ForwardIndex == -1)
        {
            CPathHistoryItem n(type, pathOrArchiveOrFSName, archivePathOrFSUserPart, NULL, pluginFS);
            CPathHistoryItem* n2 = Paths[Paths.Count - 1];
            if (n.IsTheSamePath(*n2, curPluginFS)) // same paths -> remove the record
                Paths.Delete(Paths.Count - 1);
        }
        else
            TRACE_E("Unexpected situation in CPathHistory::RemoveActualPath(): ForwardIndex != -1");
    }
}

void CPathHistory::AddPath(int type, const char* pathOrArchiveOrFSName, const char* archivePathOrFSUserPart,
                           CPluginFSInterfaceAbstract* pluginFS, CPluginFSInterfaceEncapsulation* curPluginFS)
{
    if (Lock)
        return;

    CPathHistoryItem* n = new CPathHistoryItem(type, pathOrArchiveOrFSName, archivePathOrFSUserPart,
                                               NULL, pluginFS);
    if (n == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    if (Paths.Count > 0)
    {
        CPathHistoryItem* n2 = NULL;
        if (ForwardIndex != -1)
        {
            if (ForwardIndex > 0)
                n2 = Paths[ForwardIndex - 1];
            else
                TRACE_E("Unexpected situation in CPathHistory::AddPath");
        }
        else
            n2 = Paths[Paths.Count - 1];

        if (n2 != NULL && n->IsTheSamePath(*n2, curPluginFS))
        {
            delete n;
            return; // same paths -> nothing to do
        }
    }

    // the path really needs to be added ...
    if (ForwardIndex != -1)
    {
        while (Paths.IsGood() && ForwardIndex < Paths.Count)
        {
            Paths.Delete(ForwardIndex);
        }
        ForwardIndex = -1;
    }
    while (Paths.IsGood() && Paths.Count > PATH_HISTORY_SIZE)
    {
        Paths.Delete(0);
    }
    Paths.Add(n);
    if (!Paths.IsGood())
    {
        delete n;
        Paths.ResetState();
    }
}

void CPathHistory::AddPathUnique(int type, const char* pathOrArchiveOrFSName, const char* archivePathOrFSUserPart,
                                 HICON hIcon, CPluginFSInterfaceAbstract* pluginFS,
                                 CPluginFSInterfaceEncapsulation* curPluginFS)
{
    CPathHistoryItem* n = new CPathHistoryItem(type, pathOrArchiveOrFSName, archivePathOrFSUserPart,
                                               hIcon, pluginFS);
    if (Lock)
    {
        if (NewItem != NULL)
        {
            TRACE_E("Unexpected situation in CPathHistory::AddPathUnique()");
            delete NewItem;
        }
        NewItem = n;
        return;
    }

    if (n == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (hIcon != NULL)
            HANDLES(DestroyIcon(hIcon)); // must destroy the icon
        return;
    }
    if (Paths.Count > 0)
    {
        int i;
        for (i = 0; i < Paths.Count; i++)
        {
            CPathHistoryItem* item = Paths[i];

            if (n->IsTheSamePath(*item, curPluginFS))
            {
                if (type == 2 && pluginFS != NULL)
                { // FS case: replace pluginFS (so that the path is opened in the last filesystem of this path)
                    item->PluginFS = pluginFS;
                }
                delete n;
                if (i < Paths.Count - 1)
                {
                    // move the path to the top of the list
                    Paths.Add(item);
                    if (Paths.IsGood())
                        Paths.Detach(i); // if the addition succeeded, remove the original entry
                    if (!Paths.IsGood())
                        Paths.ResetState();
                }
                return; // same paths -> nothing to do
            }
        }
    }

    // the path really needs to be added ...
    if (ForwardIndex != -1)
    {
        while (Paths.IsGood() && ForwardIndex < Paths.Count)
        {
            Paths.Delete(ForwardIndex);
        }
        ForwardIndex = -1;
    }
    while (Paths.IsGood() && Paths.Count > PATH_HISTORY_SIZE)
    {
        Paths.Delete(0);
    }
    Paths.Add(n);
    if (!Paths.IsGood())
    {
        delete n;
        Paths.ResetState();
    }
}

void CPathHistory::SaveToRegistry(HKEY hKey, const char* name, BOOL onlyClear)
{
    HKEY historyKey;
    if (CreateKey(hKey, name, historyKey))
    {
        ClearKey(historyKey);

        if (!onlyClear) // if we are not just clearing the key, store the history values
        {
            int index = 0;
            char buf[10];
            int i;
            for (i = 0; i < Paths.Count; i++)
            {
                CPathHistoryItem* item = Paths[i];
                if (item->PathOrArchiveOrFSName == NULL) // low memory when it was added
                    continue;
                CSalHeapString both;                            // feature 525: both parts whole
                const char* path = item->PathOrArchiveOrFSName; // the saved text
                switch (item->Type)
                {
                case 0: // drive
                    break;

                // archive & FS: use ':' character to separate the two parts of the path
                // during loading, determine the path type based on this character
                case 1: // archive
                case 2: // FS
                {
                    if (!both.Printf("%s:%s", item->PathOrArchiveOrFSName,
                                     item->ArchivePathOrFSUserPart != NULL ? item->ArchivePathOrFSUserPart : ""))
                    {
                        TRACE_E(LOW_MEMORY);
                        continue; // not saved, never cut
                    }
                    path = both.Get();
                    if (strlen(path) >= SAL_MAX_PATH_UTF8)
                        continue; // feature 528: longer than any reader of a location takes - left out, never cut
                    break;
                }
                default:
                {
                    TRACE_E("CPathHistory::SaveToRegistry() uknown path type");
                    continue;
                }
                }
                itoa(index + 1, buf, 10);
                SetValue(historyKey, buf, REG_SZ, path, (DWORD)strlen(path) + 1);
                index++;
            }
        }
        CloseKey(historyKey);
    }
}

void CPathHistory::LoadFromRegistry(HKEY hKey, const char* name)
{
    ClearHistory();
    HKEY historyKey;
    if (OpenKey(hKey, name, historyKey))
    {
        CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8 + 1> path; // mirrors the save side: both parts and ':'
        if (path == NULL)
        {
            TRACE_E(LOW_MEMORY);
            CloseKey(historyKey);
            return;
        }
        char fsName[MAX_PATH];
        const char* pathOrArchiveOrFSName = path;
        const char* archivePathOrFSUserPart = NULL;
        char buf[10];
        int type;
        int i;
        for (i = 0;; i++)
        {
            itoa(i + 1, buf, 10);
            if (GetValue(historyKey, buf, REG_SZ, path, path.Size()))
            {
                if (strlen(path) >= 2)
                {
                    // the path can be of type
                    // 0 (drive): "C:\???" or "\\server\???"
                    // 1 (archive): "C:\???:" or "\\server\???:"
                    // 2 (FS): "XY:???"
                    type = -1; // do not add
                    if ((path[0] == '\\' && path[1] == '\\') || path[1] == ':')
                    {
                        // this is type==0 (drive) or type==1 (archive)
                        pathOrArchiveOrFSName = path;
                        char* separator = strchr(path + 2, ':');
                        if (separator == NULL)
                        {
                            type = 0;
                            archivePathOrFSUserPart = NULL;
                        }
                        else
                        {
                            *separator = 0;
                            type = 1;
                            archivePathOrFSUserPart = separator + 1;
                        }
                    }
                    else
                    {
                        // candidate for an FS path
                        if (IsPluginFSPath(path, fsName, &archivePathOrFSUserPart))
                        {
                            pathOrArchiveOrFSName = fsName;
                            type = 2;
                        }
                    }
                    if (type != -1)
                        AddPath(type, pathOrArchiveOrFSName, archivePathOrFSUserPart, NULL, NULL);
                    else
                        TRACE_E("CPathHistory::LoadFromRegistry() invalid path: " << path.Get());
                }
            }
            else
                break;
        }
        CloseKey(historyKey);
    }
}

//
// ****************************************************************************
// CUserMenuIconData
//

CUserMenuIconData::CUserMenuIconData(const char* fileName, DWORD iconIndex, const char* umCommand)
{
    FileName = DupStr(fileName); // feature 524: the icon file is loaded whole (strcpy_s ended the program beyond MAX_PATH)
    if (FileName == NULL)
        TRACE_E(LOW_MEMORY);
    IconIndex = iconIndex;
    UMCommand = DupStr(umCommand); // feature 516: a path of up to SAL_MAX_PATH_W - 1 units (strcpy_s ended the program beyond MAX_PATH)
    if (UMCommand == NULL)
        TRACE_E(LOW_MEMORY);
    LoadedIcon = NULL;
}

CUserMenuIconData::~CUserMenuIconData()
{
    free(FileName);
    free(UMCommand);
    if (LoadedIcon != NULL)
    {
        HANDLES(DestroyIcon(LoadedIcon));
        LoadedIcon = NULL;
    }
}

void CUserMenuIconData::Clear()
{
    if (FileName != NULL)
        FileName[0] = 0;
    IconIndex = -1;
    if (UMCommand != NULL)
        UMCommand[0] = 0;
    LoadedIcon = NULL;
}

//
// ****************************************************************************
// CUserMenuIconDataArr
//

HICON
CUserMenuIconDataArr::GiveIconForUMI(const char* fileName, DWORD iconIndex, const char* umCommand)
{
    CALL_STACK_MESSAGE1("CUserMenuIconDataArr::GiveIconForUMI(, ,)");
    for (int i = 0; i < Count; i++)
    {
        CUserMenuIconData* item = At(i);
        if (item->IconIndex == iconIndex &&
            item->FileName != NULL && strcmp(item->FileName, fileName) == 0 &&
            item->UMCommand != NULL && strcmp(item->UMCommand, umCommand) == 0)
        {
            HICON icon = item->LoadedIcon; // set LoadedIcon to NULL; otherwise DestroyIcon() would deallocate it
            item->Clear();                 // avoid compressing the array when deleting (slow and unnecessary); just clear the item so it can be skipped faster during searching
            return icon;
        }
    }
    TRACE_E("CUserMenuIconDataArr::GiveIconForUMI(): unexpected situation: item not found!");
    return NULL;
}

//
// ****************************************************************************
// CUserMenuIconBkgndReader
//

CUserMenuIconBkgndReader::CUserMenuIconBkgndReader()
{
    SysColorsChanged = FALSE;
    HANDLES(InitializeCriticalSection(&CS));
    IconReaderThreadUID = 1;
    CurIRThreadIDIsValid = FALSE;
    CurIRThreadID = -1;
    AlreadyStopped = FALSE;
    UserMenuIconsInUse = 0;
    UserMenuIIU_BkgndReaderData = NULL;
    UserMenuIIU_ThreadID = 0;
}

CUserMenuIconBkgndReader::~CUserMenuIconBkgndReader()
{
    if (UserMenuIIU_BkgndReaderData != NULL) // they truly are no longer needed, release them now
    {
        delete UserMenuIIU_BkgndReaderData;
        UserMenuIIU_BkgndReaderData = NULL;
    }
    HANDLES(DeleteCriticalSection(&CS));
}

// feature 069 (F-P1-22): a user-menu icon location is a UTF-8 configuration
// value (CUserMenuItem::FileName / the "file,index" form of Icon), so the ANSI
// ExtractIconEx re-read those bytes through the legacy code page and returned
// no icon for every executable under a non-ASCII path - while the icon PICKER
// in the very same feature already did it correctly (dialogs3.cpp:2317).  Same
// idiom as there: extract via the W API (feature 520: a location that cannot be
// converted has no icon - the code-page call read other bytes than the user's path)
// feature 524: ExtractIconExW reads a file of at most MAX_PATH - 1 UTF-16 units (research R3) - a
// longer one through its short (8.3) form (SalClassicPathWAlloc), else no icon
static UINT ExtractOneIconU8(const char* fileName, int iconIndex, HICON* icon)
{
    WCHAR* fileNameW = SalClassicPathWAlloc(fileName);
    if (fileNameW == NULL)
        return 0;
    UINT ret = ExtractIconExW(fileNameW, iconIndex, NULL, icon, 1);
    free(fileNameW);
    return ret;
}

unsigned BkgndReadingIconsThreadBody(void* param)
{
    CALL_STACK_MESSAGE1("BkgndReadingIconsThreadBody()");
    SetThreadNameInVCAndTrace("UMIconReader");
    TRACE_I("Begin");
    // required so GetFileOrPathIconAux works (it relies on COM/OLE stuff)
    if (OleInitialize(NULL) != S_OK)
        TRACE_E("Error in OleInitialize.");

    CUserMenuIconDataArr* bkgndReaderData = (CUserMenuIconDataArr*)param;
    DWORD threadID = bkgndReaderData->GetIRThreadID();

    for (int i = 0; UserMenuIconBkgndReader.IsCurrentIRThreadID(threadID) && i < bkgndReaderData->Count; i++)
    {
        CUserMenuIconData* item = bkgndReaderData->At(i);
        HICON umIcon;
        if (item->FileName != NULL && item->FileName[0] != 0 &&
            SalGetFileAttributes(item->FileName) != INVALID_FILE_ATTRIBUTES && // accessibility check (instead of CheckPath)
            ExtractOneIconU8(item->FileName, item->IconIndex, &umIcon) == 1)
        {
            HANDLES_ADD(__htIcon, __hoLoadImage, umIcon); // add the 'umIcon' handle to HANDLES
        }
        else
        {
            umIcon = NULL;
            if (item->UMCommand != NULL && item->UMCommand[0] != 0)
            { // if the previous attempt failed, try to obtain the icon from the system
                DWORD attrs = SalGetFileAttributes(item->UMCommand);
                if (attrs != INVALID_FILE_ATTRIBUTES) // accessibility check (instead of CheckPath)
                {
                    umIcon = GetFileOrPathIconAux(item->UMCommand, FALSE,
                                                  (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)));
                }
            }
        }
        item->LoadedIcon = umIcon; // store the result: the loaded icon or NULL if it failed
    }

    UserMenuIconBkgndReader.ReadingFinished(threadID, bkgndReaderData);
    OleUninitialize();
    TRACE_I("End");
    return 0;
}

unsigned BkgndReadingIconsThreadEH(void* param)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return BkgndReadingIconsThreadBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread BkgndReadingIconsThread: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // a harder exit (this one still performs some calls)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI BkgndReadingIconsThread(void* param)
{
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    return BkgndReadingIconsThreadEH(param);
}

void CUserMenuIconBkgndReader::StartBkgndReadingIcons(CUserMenuIconDataArr* bkgndReaderData)
{
    CALL_STACK_MESSAGE1("CUserMenuIconBkgndReader::StartBkgndReadingIcons()");
    HANDLE thread = NULL;
    HANDLES(EnterCriticalSection(&CS));
    CurIRThreadIDIsValid = FALSE;
    if (!AlreadyStopped && bkgndReaderData != NULL && bkgndReaderData->Count > 0)
    {
        DWORD newThreadID = IconReaderThreadUID++;
        bkgndReaderData->SetIRThreadID(newThreadID);
        thread = HANDLES(CreateThread(NULL, 0, BkgndReadingIconsThread, bkgndReaderData, 0, NULL));
        if (thread != NULL)
        {
            // the main thread runs at a higher priority; to keep icons loading as fast as it was before moving work to a background thread,
            // boost the priority here as well
            SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL);

            bkgndReaderData = NULL; // they are handed over to the thread, do not release them here
            CurIRThreadIDIsValid = TRUE;
            CurIRThreadID = newThreadID;
            AddAuxThread(thread); // if the thread does not finish in time, kill it before shutting down the app
        }
        else
            TRACE_E("CUserMenuIconBkgndReader::StartBkgndReadingIcons(): unable to start thread for reading user menu icons.");
    }
    if (bkgndReaderData != NULL)
        delete bkgndReaderData;
    HANDLES(LeaveCriticalSection(&CS));

    // we pause briefly; if the icons load quickly, the "simple" variants will not be shown at all (less flickering)
    // additionally, some users also reported that due to the current simultaneous loading of icons into the panel,
    // loading icons into the user menu is significantly slowed down, causing the icons
    // on the user menu toolbar to appear with a large delay, which is ugly.
    // This delay should prevent that (it will simply handle only slow loading of user menu icons, which is the goal of this whole tasker).
    if (thread != NULL)
    {
        //    TRACE_I("Waiting for finishing of thread for reading user menu icons...");
        BOOL finished = WaitForSingleObject(thread, 500) == WAIT_OBJECT_0;
        //    TRACE_I("Thread for reading user menu icons is " << (finished ? "FINISHED." : "still running..."));
    }
}

void CUserMenuIconBkgndReader::EndProcessing()
{
    CALL_STACK_MESSAGE1("CUserMenuIconBkgndReader::EndProcessing()");
    HANDLES(EnterCriticalSection(&CS));
    CurIRThreadIDIsValid = FALSE;
    AlreadyStopped = TRUE;
    HANDLES(LeaveCriticalSection(&CS));
}

BOOL CUserMenuIconBkgndReader::IsCurrentIRThreadID(DWORD threadID)
{
    CALL_STACK_MESSAGE2("CUserMenuIconBkgndReader::IsCurrentIRThreadID(%d)", threadID);
    HANDLES(EnterCriticalSection(&CS));
    BOOL ret = CurIRThreadIDIsValid && CurIRThreadID == threadID;
    HANDLES(LeaveCriticalSection(&CS));
    return ret;
}

BOOL CUserMenuIconBkgndReader::IsReadingIcons()
{
    CALL_STACK_MESSAGE1("CUserMenuIconBkgndReader::IsReadingIcons()");
    HANDLES(EnterCriticalSection(&CS));
    BOOL ret = CurIRThreadIDIsValid;
    HANDLES(LeaveCriticalSection(&CS));
    return ret;
}

void CUserMenuIconBkgndReader::ReadingFinished(DWORD threadID, CUserMenuIconDataArr* bkgndReaderData)
{
    CALL_STACK_MESSAGE2("CUserMenuIconBkgndReader::ReadingFinished(%d,)", threadID);
    HANDLES(EnterCriticalSection(&CS));
    BOOL ok = CurIRThreadIDIsValid && CurIRThreadID == threadID;
    HWND mainWnd = ok ? MainWindow->HWindow : NULL;
    HANDLES(LeaveCriticalSection(&CS));

    if (ok) // the User Menu is still waiting for these icons
        PostMessage(mainWnd, WM_USER_USERMENUICONS_READY, (WPARAM)bkgndReaderData, (LPARAM)threadID);
    else
        delete bkgndReaderData;
}

void CUserMenuIconBkgndReader::BeginUserMenuIconsInUse()
{
    CALL_STACK_MESSAGE1("CUserMenuIconBkgndReader::BeginUserMenuIconsInUse()");
    HANDLES(EnterCriticalSection(&CS));
    UserMenuIconsInUse++;
    if (UserMenuIconsInUse > 2)
        TRACE_E("CUserMenuIconBkgndReader::BeginUserMenuIconsInUse(): unexpected situation, report to Petr!");
    HANDLES(LeaveCriticalSection(&CS));
}

BOOL CUserMenuIconBkgndReader::AreUserMenuIconsInUse()
{
    HANDLES(EnterCriticalSection(&CS));
    BOOL ret = UserMenuIconsInUse > 0;
    HANDLES(LeaveCriticalSection(&CS));
    return ret;
}

BOOL CUserMenuIconBkgndReader::EnterCSIfUMIconsNotInUse()
{
    HANDLES(EnterCriticalSection(&CS));
    if (UserMenuIconsInUse == 0)
        return TRUE;
    HANDLES(LeaveCriticalSection(&CS));
    return FALSE;
}

void CUserMenuIconBkgndReader::LeaveCSUMIconsNotInUse()
{
    HANDLES(LeaveCriticalSection(&CS));
}

void CUserMenuIconBkgndReader::EndUserMenuIconsInUse()
{
    CALL_STACK_MESSAGE1("CUserMenuIconBkgndReader::EndUserMenuIconsInUse()");
    HANDLES(EnterCriticalSection(&CS));
    if (UserMenuIconsInUse == 0)
        TRACE_E("CUserMenuIconBkgndReader::EndUserMenuIconsInUse(): unexpected situation, report to Petr!");
    else
    {
        UserMenuIconsInUse--;
        if (UserMenuIconsInUse == 0 && UserMenuIIU_BkgndReaderData != NULL)
        { // last lock released: if there is pending data to process, send it
            if (CurIRThreadIDIsValid && CurIRThreadID == UserMenuIIU_ThreadID)
            {
                PostMessage(MainWindow->HWindow, WM_USER_USERMENUICONS_READY,
                            (WPARAM)UserMenuIIU_BkgndReaderData, (LPARAM)UserMenuIIU_ThreadID);
            }
            else // nobody needs the data anymore, just release it
                delete UserMenuIIU_BkgndReaderData;
            UserMenuIIU_BkgndReaderData = NULL;
            UserMenuIIU_ThreadID = 0;
        }
    }
    HANDLES(LeaveCriticalSection(&CS));
}

BOOL CUserMenuIconBkgndReader::EnterCSIfCanUpdateUMIcons(CUserMenuIconDataArr** bkgndReaderData, DWORD threadID)
{
    CALL_STACK_MESSAGE2("CUserMenuIconBkgndReader::EnterCSIfCanUpdateUMIcons(, %d)", threadID);
    HANDLES(EnterCriticalSection(&CS));
    BOOL ret = FALSE;
    if (CurIRThreadIDIsValid && CurIRThreadID == threadID)
    {
        if (UserMenuIconsInUse > 0)
        {
            if (UserMenuIIU_BkgndReaderData != NULL) // release any previously stored data (e.g. entering the config dialog mid-load, then changing colors and coming here again)
                delete UserMenuIIU_BkgndReaderData;
            UserMenuIIU_BkgndReaderData = *bkgndReaderData;
            UserMenuIIU_ThreadID = threadID;
            *bkgndReaderData = NULL; // the caller handed over the data; we'll release them later ourselves
        }
        else
        {
            ret = TRUE;
            TRACE_I("Updating user menu icons to results from reading thread no. " << threadID);
        }
    }
    if (!ret)
        HANDLES(LeaveCriticalSection(&CS));
    return ret;
}

void CUserMenuIconBkgndReader::LeaveCSAfterUMIconsUpdate()
{
    CurIRThreadIDIsValid = FALSE; // the icons are now handed over to the user menu (IsReadingIcons() must return FALSE)
    HANDLES(LeaveCriticalSection(&CS));
}

//
// ****************************************************************************
// CUserMenuItem
//

CUserMenuItem::CUserMenuItem(char* name, char* umCommand, char* arguments, char* initDir, char* icon,
                             int throughShell, int closeShell, int useWindow, int showInToolbar, CUserMenuItemType type,
                             CUserMenuIconDataArr* bkgndReaderData)
{
    UMIcon = NULL;
    ItemName = UMCommand = Arguments = InitDir = Icon = NULL;
    ThroughShell = throughShell;
    CloseShell = closeShell;
    UseWindow = useWindow;
    ShowInToolbar = showInToolbar;
    Type = type;
    Set(name, umCommand, arguments, initDir, icon);
    if (Type == umitItem || Type == umitSubmenuBegin)
        GetIconHandle(bkgndReaderData, FALSE);
}

CUserMenuItem::CUserMenuItem()
{
    UMIcon = NULL;
    ItemName = UMCommand = Arguments = InitDir = Icon = NULL;
    ThroughShell = TRUE;
    CloseShell = TRUE;
    UseWindow = TRUE;
    ShowInToolbar = TRUE;
    Type = umitItem;
    static char emptyBuffer[] = "";
    static char nameBuffer[] = "\"$(Name)\"";
    static char fullPathBuffer[] = "$(FullPath)";
    Set(emptyBuffer, emptyBuffer, nameBuffer, fullPathBuffer, emptyBuffer);
}

CUserMenuItem::CUserMenuItem(CUserMenuItem& item, CUserMenuIconDataArr* bkgndReaderData)
{
    UMIcon = NULL;
    ItemName = UMCommand = Arguments = InitDir = Icon = NULL;
    ThroughShell = item.ThroughShell;
    CloseShell = item.CloseShell;
    UseWindow = item.UseWindow;
    ShowInToolbar = item.ShowInToolbar;
    Type = item.Type;
    Set(item.ItemName, item.UMCommand, item.Arguments, item.InitDir, item.Icon);
    if (Type == umitItem)
    {
        if (bkgndReaderData == NULL) // this is a copy for the config dialog; do not propagate newly loaded icons (wait until the dialog ends)
        {
            UMIcon = DuplicateIcon(NULL, item.UMIcon); // GetIconHandle() unnecessarily slowed things down.
            if (UMIcon != NULL)                        // add the 'UMIcon' handle to HANDLES
                HANDLES_ADD(__htIcon, __hoLoadImage, UMIcon);
        }
        else
            GetIconHandle(bkgndReaderData, FALSE);
    }
    if (Type == umitSubmenuBegin)
    {
        if (item.UMIcon != HGroupIcon)
            TRACE_E("CUserMenuItem::CUserMenuItem(): unexpected submenu item icon.");
        UMIcon = HGroupIcon;
    }
}

CUserMenuItem::~CUserMenuItem()
{
    // umitSubmenuBegin shares a single icon
    if (UMIcon != NULL && Type != umitSubmenuBegin)
        HANDLES(DestroyIcon(UMIcon));
    if (ItemName != NULL)
        free(ItemName);
    if (UMCommand != NULL)
        free(UMCommand);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);
    if (Icon != NULL)
        free(Icon);
}

BOOL CUserMenuItem::Set(char* name, char* umCommand, char* arguments, char* initDir, char* icon)
{
    char* itemName = (char*)malloc(strlen(name) + 1);
    char* commandName = (char*)malloc(strlen(umCommand) + 1);
    char* argumentsName = (char*)malloc(strlen(arguments) + 1);
    char* initDirName = (char*)malloc(strlen(initDir) + 1);
    char* iconName = (char*)malloc(strlen(icon) + 1);
    if (itemName == NULL || commandName == NULL ||
        argumentsName == NULL || initDirName == NULL || iconName == NULL)
    {
        TRACE_E(LOW_MEMORY);
        free(itemName); // feature 516: the blocks that were allocated leaked
        free(commandName);
        free(argumentsName);
        free(initDirName);
        free(iconName);
        return FALSE;
    }

    strcpy(itemName, name);
    strcpy(commandName, umCommand);
    strcpy(argumentsName, arguments);
    strcpy(initDirName, initDir);
    strcpy(iconName, icon);

    if (ItemName != NULL)
        free(ItemName);
    if (UMCommand != NULL)
        free(UMCommand);
    if (Arguments != NULL)
        free(Arguments);
    if (InitDir != NULL)
        free(InitDir);
    if (Icon != NULL)
        free(Icon);

    ItemName = itemName;
    UMCommand = commandName;
    Arguments = argumentsName;
    InitDir = initDirName;
    Icon = iconName;
    return TRUE;
}

void CUserMenuItem::SetType(CUserMenuItemType type)
{
    if (Type != type)
    {
        if (type == umitSubmenuBegin)
        {
            // switching to the shared icon, remove the allocated one
            if (UMIcon != NULL)
            {
                HANDLES(DestroyIcon(UMIcon));
                UMIcon = NULL;
            }
        }
        if (Type == umitSubmenuBegin)
            UMIcon = NULL; // leaving the shared icon
    }
    Type = type;
}

BOOL CUserMenuItem::GetIconHandle(CUserMenuIconDataArr* bkgndReaderData, BOOL getIconsFromReader)
{
    if (Type == umitSubmenuBegin)
    {
        UMIcon = HGroupIcon;
        return TRUE;
    }

    if (UMIcon != NULL)
    {
        HANDLES(DestroyIcon(UMIcon));
        UMIcon = NULL;
    }

    if (Type == umitSeparator) // separator has no icon
        return TRUE;

    // try to extract the icon from the specified file (feature 524: whole - the configuration keeps
    // it whole; a MAX_PATH copy overran)
    CSalMaxPathBuffer fileNameBuf;
    char emptyFileName[1] = {0};
    char* fileName = fileNameBuf.Get() != NULL ? fileNameBuf.Get() : emptyFileName;
    fileName[0] = 0;
    DWORD iconIndex = -1;
    if (MainWindow != NULL && Icon != NULL && Icon[0] != 0 && fileNameBuf.Get() != NULL)
    {
        // Icon has the format "file name,resID"
        // break it down
        char* iterator = Icon + strlen(Icon) - 1;
        while (iterator > Icon && *iterator != ',')
            iterator--;
        if (iterator > Icon && *iterator == ',' && iterator - Icon < fileNameBuf.Size())
        {
            strncpy(fileName, Icon, iterator - Icon);
            fileName[iterator - Icon] = 0;
            iterator++;
            iconIndex = atoi(iterator);
        }
    }

    if (bkgndReaderData == NULL && fileName[0] != 0 && // we have to load icons right here
        MainWindow->GetActivePanel() != NULL &&
        MainWindow->GetActivePanel()->CheckPath(FALSE, fileName) == ERROR_SUCCESS &&
        ExtractOneIconU8(fileName, iconIndex, &UMIcon) == 1)
    {
        HANDLES_ADD(__htIcon, __hoLoadImage, UMIcon); // add the 'UMIcon' handle to HANDLES
        return TRUE;
    }

    // if the previous method failed, try to obtain the icon from the system
    // feature 516: the command is a path of up to SAL_MAX_PATH_W - 1 units - expanded whole (into
    // MAX_PATH bytes a longer one got the default icon)
    CSalMaxPathBuffer umCommandBuf;
    char emptyCommand[1] = {0};
    char* umCommand = umCommandBuf.Get() != NULL ? umCommandBuf.Get() : emptyCommand;
    if (umCommandBuf.Get() != NULL && MainWindow != NULL && UMCommand != NULL && UMCommand[0] != 0 &&
        ExpandCommand(MainWindow->HWindow, UMCommand, umCommand, umCommandBuf.Size(), TRUE))
    {
        while (strlen(umCommand) > 2 && CutDoubleQuotesFromBothSides(umCommand))
            ;
    }
    else
        umCommand[0] = 0;

    if (bkgndReaderData == NULL && umCommand[0] != 0 && // we have to load icons right here
        MainWindow->GetActivePanel() != NULL &&
        MainWindow->GetActivePanel()->CheckPath(FALSE, umCommand) == ERROR_SUCCESS)
    {
        DWORD attrs = SalGetFileAttributes(umCommand);
        UMIcon = GetFileOrPathIconAux(umCommand, FALSE,
                                      (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)));
        if (UMIcon != NULL)
            return TRUE;
    }

    if (bkgndReaderData != NULL)
    {
        if (getIconsFromReader) // icons are already loaded, just take the right one
        {
            UMIcon = bkgndReaderData->GiveIconForUMI(fileName, iconIndex, umCommand);
            if (UMIcon != NULL)
                return TRUE;
        }
        else // request loading the required icon
            bkgndReaderData->Add(new CUserMenuIconData(fileName, iconIndex, umCommand));
    }

    // retrieve the default icon from shell32.dll
    UMIcon = SalLoadImage(2, 1, IconSizes[ICONSIZE_16], IconSizes[ICONSIZE_16], IconLRFlags);
    return TRUE;
}

BOOL CUserMenuItem::GetHotKey(char* key)
{
    if (ItemName == NULL || Type == umitSeparator)
        return FALSE;
    char* iterator = ItemName;
    while (*iterator != 0)
    {
        if (*iterator == '&' && *(iterator + 1) != 0 && *(iterator + 1) != '&')
        {
            *key = *(iterator + 1);
            return TRUE;
        }
        iterator++;
    }
    return FALSE;
}

//
// ****************************************************************************
// CUserMenuItems
//

BOOL CUserMenuItems::LoadUMI(CUserMenuItems& source, BOOL readNewIconsOnBkgnd)
{
    // feature 516 (second opinion of review 3): the copies are made first and replace the items only
    // when all of them exist - the items were destroyed first and a failed copy (NULL, or without its
    // texts, now that they can be 98 KB) emptied or cut the menu, which the configuration then saved
    CUserMenuIconDataArr* bkgndReaderData = readNewIconsOnBkgnd ? new CUserMenuIconDataArr() : NULL;
    CUserMenuItems copies(source.Count > 0 ? source.Count : 1, 50); // deletes what it holds
    BOOL ok = !readNewIconsOnBkgnd || bkgndReaderData != NULL;
    int i;
    for (i = 0; ok && i < source.Count; i++)
    {
        CUserMenuItem* item = new CUserMenuItem(*source[i], bkgndReaderData);
        if (item == NULL || !item->IsGood())
        {
            if (item != NULL)
                delete item;
            ok = FALSE;
            break;
        }
        copies.Add(item);
        if (!copies.IsGood())
        {
            copies.ResetState();
            delete item;
            ok = FALSE;
        }
    }
    if (!ok)
    {
        TRACE_E(LOW_MEMORY);
        if (bkgndReaderData != NULL)
            delete bkgndReaderData;
        return FALSE; // the items stay as they were
    }
    // the copies are appended in one step (all or nothing) and only then the old items are deleted -
    // a growth that fails leaves the menu as it was (review 4: adding them one by one after
    // DestroyMembers could cut it)
    int oldCount = Count;
    if (copies.Count > 0)
    {
        Add(copies.GetData(), copies.Count);
        if (!IsGood())
        {
            ResetState();
            TRACE_E(LOW_MEMORY);
            if (bkgndReaderData != NULL)
                delete bkgndReaderData;
            return FALSE; // the items stay as they were; 'copies' deletes the copies
        }
        copies.DetachMembers(); // now owned here
    }
    if (oldCount > 0)
        Delete(0, oldCount);
    if (readNewIconsOnBkgnd)
        UserMenuIconBkgndReader.StartBkgndReadingIcons(bkgndReaderData); // NOTE: this call releases 'bkgndReaderData'
    return ok;
}

int CUserMenuItems::GetSubmenuEndIndex(int index)
{
    int level = 1;
    int i;
    for (i = index + 1; i < Count; i++)
    {
        CUserMenuItem* item = At(i);
        if (item->Type == umitSubmenuBegin)
            level++;
        else
        {
            if (item->Type == umitSubmenuEnd)
            {
                level--;
                if (level == 0)
                    return i;
            }
        }
    }
    return -1;
}

//****************************************************************************
//
// Mouse Wheel support
//

// Default values for SPI_GETWHEELSCROLLLINES and
// SPI_GETWHEELSCROLLCHARS
#define DEFAULT_LINES_TO_SCROLL 3
#define DEFAULT_CHARS_TO_SCROLL 3

// handle of the old mouse hook procedure
HHOOK HOldMouseWheelHookProc = NULL;
BOOL MouseWheelMSGThroughHook = FALSE;
DWORD MouseWheelMSGTime = 0;
BOOL GotMouseWheelScrollLines = FALSE;
BOOL GotMouseWheelScrollChars = FALSE;

UINT GetMouseWheelScrollLines()
{
    static UINT uCachedScrollLines;

    // if we've already got it and we're not refreshing,
    // return what we've already got

    if (GotMouseWheelScrollLines)
        return uCachedScrollLines;

    // see if we can find the mouse window

    GotMouseWheelScrollLines = TRUE;

    static UINT msgGetScrollLines;
    static WORD nRegisteredMessage = 0;

    if (nRegisteredMessage == 0)
    {
        msgGetScrollLines = ::RegisterWindowMessage(MSH_SCROLL_LINES);
        if (msgGetScrollLines == 0)
            nRegisteredMessage = 1; // couldn't register!  never try again
        else
            nRegisteredMessage = 2; // it worked: use it
    }

    if (nRegisteredMessage == 2)
    {
        HWND hwMouseWheel = NULL;
        hwMouseWheel = FindWindow(MSH_WHEELMODULE_CLASS, MSH_WHEELMODULE_TITLE);
        if (hwMouseWheel && msgGetScrollLines)
        {
            uCachedScrollLines = (UINT)::SendMessage(hwMouseWheel, msgGetScrollLines, 0, 0);
            return uCachedScrollLines;
        }
    }

    // couldn't use the window -- try system settings
    uCachedScrollLines = DEFAULT_LINES_TO_SCROLL;
    ::SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &uCachedScrollLines, 0);

    return uCachedScrollLines;
}

#define SPI_GETWHEELSCROLLCHARS 0x006C

UINT GetMouseWheelScrollChars()
{
    static UINT uCachedScrollChars;
    if (GotMouseWheelScrollChars)
        return uCachedScrollChars;

    if (WindowsVistaAndLater)
    {
        if (!SystemParametersInfo(SPI_GETWHEELSCROLLCHARS, 0, &uCachedScrollChars, 0))
            uCachedScrollChars = DEFAULT_CHARS_TO_SCROLL;
    }
    else
        uCachedScrollChars = DEFAULT_CHARS_TO_SCROLL;
    GotMouseWheelScrollChars = TRUE;
    return uCachedScrollChars;
}

BOOL PostMouseWheelMessage(MSG* pMSG)
{
    // find the window under the mouse cursor
    HWND hWindow = WindowFromPoint(pMSG->pt);
    if (hWindow != NULL)
    {
        char className[101];
        className[0] = 0;
        if (GetClassName(hWindow, className, 100) != 0)
        {
            // some Synaptics touchpad versions (for example on HP notebooks) display their own window with a scroll icon
            // under the cursor; in that case, we do not route the message to the "proper" window below the cursor
            // because the touchpad handles it on its own
            // https://forum.altap.cz/viewtopic.php?f=24&t=6039
            if (strcmp(className, "SynTrackCursorWindowClass") == 0 || strcmp(className, "Syn Visual Class") == 0)
            {
                //TRACE_I("Synaptics touchpad detected className="<<className);
                hWindow = pMSG->hwnd;
            }
            else
            {
                DWORD winProcessId = 0;
                GetWindowThreadProcessId(hWindow, &winProcessId);
                if (winProcessId != GetCurrentProcessId()) // sending WM_USER_* outside our process makes no sense
                    hWindow = pMSG->hwnd;
            }
        }
        else
        {
            TRACE_E("GetClassName() failed!");
            hWindow = pMSG->hwnd;
        }
        // if this is a scrollbar with a parent window, post the message to the parent.
        // Scrollbars in the panels are not subclassed, so this is currently the only way
        // for the panel to learn about the wheel when the cursor is over the scroll bar.
        className[0] = 0;
        if (GetClassName(hWindow, className, 100) == 0 || StrICmp(className, "scrollbar") == 0)
        {
            HWND hParent = GetParent(hWindow);
            if (hParent != NULL)
                hWindow = hParent;
        }
        PostMessage(hWindow, pMSG->message == WM_MOUSEWHEEL ? WM_USER_MOUSEWHEEL : WM_USER_MOUSEHWHEEL, pMSG->wParam, pMSG->lParam);
    }
    return TRUE;
}

// hook procedure for mouse messages
LRESULT CALLBACK MenuWheelHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    //  CALL_STACK_MESSAGE4("MenuWheelHookProc(%d, 0x%IX, 0x%IX)", nCode, wParam, lParam);
    LRESULT retValue = 0;

    retValue = CallNextHookEx(HOldMouseWheelHookProc, nCode, wParam, lParam);

    if (nCode < 0)
        return retValue;

    MSG* pMSG = (MSG*)lParam;
    MessagesKeeper.Add(pMSG); // keep a message history in case Salamander crashes

    // we only care about WM_MOUSEWHEEL and WM_MOUSEHWHEEL
    //
    // 7 Oct 2009 - AS253_B1_IB34: Manison reported that horizontal scrolling did not work for him on Windows Vista.
    // It worked for me (through this hook). After installing Intellipoint drivers v7 (previously I had no special drivers installed on Vista x64)
    // WM_MOUSEHWHEEL messages stopped flowing through here and went directly into the Salamander panels.
    // Therefore, I disabled this path and we will handle the messages only in the panel.
    // Note: we could probably cut off WM_MOUSEWHEEL handling in the same way, but I do not want to risk breaking something on older OSes
    // (we can revisit this when moving to Windows 2000 and later).
    // Note 2: if it turns out we must capture WM_MOUSEHWHEEL via this hook as well, we should implemenent runtime detection that the messages
    // pass through here and then disable their processing in the panels and the command line.

    // 30 Nov 2012 - a user appeared on the forum for whom WM_MOUSEHWHEEL does not get through the message hook (the same as previously with Manison in the case of WM_MOUSEHWHEEL):
    // https://forum.altap.cz/viewtopic.php?f=24&t=6039
    // so from now on, we will also capture the message in each window that might receive it (depending on focus)
    // and then route it so it is delivered to the window under the cursor, just as we always did.

    // currently we let both WM_MOUSEWHEEL and WM_MOUSEHWHEEL pass through and wait for feedback from beta testers

    if ((pMSG->message != WM_MOUSEWHEEL && pMSG->message != WM_MOUSEHWHEEL) || (wParam == PM_NOREMOVE))
        return retValue;

    // if the message arrived "recently" through the other channel, ignore this one
    if (!MouseWheelMSGThroughHook && MouseWheelMSGTime != 0 && (GetTickCount() - MouseWheelMSGTime < MOUSEWHEELMSG_VALID))
        return retValue;
    MouseWheelMSGThroughHook = TRUE;
    MouseWheelMSGTime = GetTickCount();

    PostMouseWheelMessage(pMSG);

    return retValue;
}

BOOL InitializeMenuWheelHook()
{
    // setup hook for mouse messages
    DWORD threadID = GetCurrentThreadId();
    HOldMouseWheelHookProc = SetWindowsHookEx(WH_GETMESSAGE, // HANDLES cannot manage this!
                                              MenuWheelHookProc,
                                              NULL, threadID);
    return (HOldMouseWheelHookProc != NULL);
}

BOOL ReleaseMenuWheelHook()
{
    // unhook mouse messages
    if (HOldMouseWheelHookProc != NULL)
    {
        UnhookWindowsHookEx(HOldMouseWheelHookProc); // HANDLES cannot manage this!
        HOldMouseWheelHookProc = NULL;
    }
    return TRUE;
}

//
// *****************************************************************************
// CFileTimeStampsItem
//

CFileTimeStampsItem::CFileTimeStampsItem()
{
    DosFileName = FileName = SourcePath = ZIPRoot = NULL;
    memset(&LastWrite, 0, sizeof(LastWrite));
    FileSize = CQuadWord(0, 0);
    Attr = 0;
    memset(&Arc, 0, sizeof(Arc)); // feature 153: nothing known
    ChangedInArchive = FALSE;
}

CFileTimeStampsItem::~CFileTimeStampsItem()
{
    if (ZIPRoot != NULL)
        free(ZIPRoot);
    if (SourcePath != NULL)
        free(SourcePath);
    if (FileName != NULL)
        free(FileName);
    if (DosFileName != NULL)
        free(DosFileName);
    DosFileName = FileName = SourcePath = ZIPRoot = NULL;
}

BOOL CFileTimeStampsItem::Set(const char* zipRoot, const char* sourcePath, const char* fileName,
                              const char* dosFileName, const FILETIME& lastWrite, const CQuadWord& fileSize,
                              DWORD attr)
{
    if (*zipRoot == '\\')
        zipRoot++;
    ZIPRoot = DupStr(zipRoot);
    if (ZIPRoot != NULL) // zip-root has no '\\' at the beginning or at the end.
    {
        int l = (int)strlen(ZIPRoot);
        if (l > 0 && ZIPRoot[l - 1] == '\\')
            ZIPRoot[l - 1] = 0;
    }
    SourcePath = DupStr(sourcePath);
    if (SourcePath != NULL) // ensure the source path has no trailing '\\'
    {
        int l = (int)strlen(SourcePath);
        if (l > 0 && SourcePath[l - 1] == '\\')
            SourcePath[l - 1] = 0;
    }
    FileName = DupStr(fileName);
    if (dosFileName[0] != 0)
        DosFileName = DupStr(dosFileName);
    LastWrite = lastWrite;
    FileSize = fileSize;
    Attr = attr;
    return ZIPRoot != NULL && SourcePath != NULL && FileName != NULL &&
           (DosFileName != NULL || dosFileName[0] == 0);
}

//
// *****************************************************************************
// CFileTimeStamps
//

CFileTimeStampsAddResult
CFileTimeStamps::AddFile(const char* zipFile, const char* zipRoot, const char* sourcePath,
                         const char* fileName, const char* dosFileName,
                         const FILETIME& lastWrite, const CQuadWord& fileSize, DWORD attr,
                         const CFileTimeStampsArcStamp* arc)
{
    // feature 112: three results - "already tracked" and "failed" were one FALSE, and the caller then
    // released the copy from the disk cache: on low memory it was deleted under the editor
    BOOL zipFileSetHere = FALSE;
    if (ZIPFile.IsEmpty())
    {
        if (!ZIPFile.Set(zipFile)) // feature 097: the archive name whole (was strcpy into char[MAX_PATH])
        {
            TRACE_E(LOW_MEMORY);
            return ftsarFailed;
        }
        zipFileSetHere = TRUE;
    }
    else
    {
        if (strcmp(zipFile, ZIPFile.Get()) != 0)
        {
            TRACE_E("Unexpected situation in CFileTimeStamps::AddFile().");
            return ftsarFailed;
        }
    }

    CFileTimeStampsItem* item = new CFileTimeStampsItem;
    if (item == NULL ||
        !item->Set(zipRoot, sourcePath, fileName, dosFileName, lastWrite, fileSize, attr))
    {
        if (item != NULL)
            delete item;
        TRACE_E(LOW_MEMORY);
        if (zipFileSetHere && List.Count == 0)
            ZIPFile.Clear();
        return ftsarFailed;
    }
    if (arc != NULL) // feature 153
        item->Arc = *arc;

    // test whether it is already present (performed after constructing the item because the strings were adjusted - '\\')
    // feature 108: "present" = the same temporary copy on disk, by the file system's rule (salarcedit.h).
    // The byte fold made two members whose UTF-8 names fold together on the code page (CP1250:
    // "ĥ.txt" and "Ĺ.txt", "Ítem.txt" and "Ýtem.txt") one item: the second edit was not
    // tracked, and the caller then released its copy from the disk cache - deleted under the editor
    int i;
    for (i = 0; i < List.Count; i++)
    {
        CFileTimeStampsItem* item2 = List[i];
        if (SalEditedCopyIsSame(item->SourcePath, item->FileName, item2->SourcePath, item2->FileName))
        {
            delete item;
            return ftsarAlreadyTracked; // already present, do not add another one
        }
    }

    List.Add(item);
    if (!List.IsGood())
    {
        delete item;
        List.ResetState();
        TRACE_E(LOW_MEMORY);
        if (zipFileSetHere && List.Count == 0)
            ZIPFile.Clear();
        return ftsarFailed;
    }
    return ftsarAdded;
}

void CFileTimeStamps::RemoveLastAdded()
{
    if (List.Count > 0)
        List.Delete(List.Count - 1); // AddFile() appends
    else
        TRACE_E("CFileTimeStamps::RemoveLastAdded(): the list is empty.");
    if (List.Count == 0)
        ZIPFile.Clear();
}

struct CFileTimeStampsEnum2Info
{
    TIndirectArray<CFileTimeStampsItem>* PackList;
    int Index;
};

const char* WINAPI FileTimeStampsEnum2(HWND parent, int enumFiles, const char** dosName, BOOL* isDir,
                                       CQuadWord* size, DWORD* attr, FILETIME* lastWrite, void* param,
                                       int* errorOccured)
{ // we enumerate only files, so enumFiles can be ignored entirely
    if (errorOccured != NULL)
        *errorOccured = SALENUM_SUCCESS;
    CFileTimeStampsEnum2Info* data = (CFileTimeStampsEnum2Info*)param;

    if (enumFiles == -1)
    {
        if (dosName != NULL)
            *dosName = NULL;
        if (isDir != NULL)
            *isDir = FALSE;
        if (size != NULL)
            *size = CQuadWord(0, 0);
        if (attr != NULL)
            *attr = 0;
        if (lastWrite != NULL)
            memset(lastWrite, 0, sizeof(FILETIME));
        data->Index = 0;
        return NULL;
    }

    if (data->Index < data->PackList->Count)
    {
        CFileTimeStampsItem* item = data->PackList->At(data->Index++);
        if (dosName != NULL)
            *dosName = (item->DosFileName == NULL) ? item->FileName : item->DosFileName;
        if (isDir != NULL)
            *isDir = FALSE;
        if (size != NULL)
            *size = item->FileSize;
        if (attr != NULL)
            *attr = item->Attr;
        if (lastWrite != NULL)
            *lastWrite = item->LastWrite;
        return item->FileName;
    }
    else
        return NULL;
}

void CFileTimeStamps::AddFilesToListBox(HWND list)
{
    int i;
    for (i = 0; i < List.Count; i++)
    {
        // feature 096: in MAX_PATH the name of a file deep in the archive did not fit and the list
        // showed only its folder; feature 275: the line on the heap - F4 takes paths inside the archive
        // of 520+ bytes now (a folder part of up to 255 bytes + a name of up to 765), and the
        // 3 * MAX_PATH buffer dropped the name of such a member again (the append's result was
        // ignored). On low memory the bare name keeps the line (the buttons use the list's indexes)
        CSalHeapString line;
        const char* buf = List[i]->FileName;
        if (line.Copy(List[i]->ZIPRoot, strlen(List[i]->FileName) + 2) &&
            SalPathAppend(line.Get(), List[i]->FileName, line.Size()))
        {
            buf = line.Text();
        }
        // feature 153: a file whose member another program changed in the archive since the F4 says
        // so - "Update" replaces that change (the list keeps the order of List: the buttons use indexes)
        CSalHeapString marked;
        if (List[i]->ChangedInArchive && marked.Printf(LoadStrU8(IDS_ARCUPDATECHANGEDINARC), buf))
            SalListBoxAddStringU8(list, marked.Text());
        else
            SalListBoxAddStringU8(list, buf); // names are UTF-8 (feature 010)
    }

    // feature 153 (review): the list has a horizontal scroll bar, but it never scrolled - nothing set
    // the extent; the whole of a long line (a deep name, the mark of a changed member) is reachable now
    HDC dc = GetDC(list);
    if (dc != NULL)
    {
        HGDIOBJ oldFont = SelectObject(dc, (HFONT)SendMessage(list, WM_GETFONT, 0, 0));
        int widest = 0;
        int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
        for (i = 0; i < count; i++)
        {
            int len = (int)SendMessageW(list, LB_GETTEXTLEN, i, 0);
            if (len <= 0)
                continue;
            WCHAR* text = (WCHAR*)malloc((len + 1) * sizeof(WCHAR));
            if (text == NULL)
                break;
            SIZE sz;
            if (SendMessageW(list, LB_GETTEXT, i, (LPARAM)text) > 0 && GetTextExtentPoint32W(dc, text, len, &sz) && sz.cx > widest)
                widest = sz.cx;
            free(text);
        }
        SelectObject(dc, oldFont);
        ReleaseDC(list, dc);
        SendMessage(list, LB_SETHORIZONTALEXTENT, widest + 2 * GetSystemMetrics(SM_CXEDGE) + 4, 0);
    }
}

void CFileTimeStamps::Remove(int* indexes, int count)
{
    int i;
    for (i = 0; i < count; i++)
    {
        int index = indexes[count - i - 1];   // remove from the end—less shifting and no index changes
        if (index < List.Count && index >= 0) // just to be safe
        {
            List.Delete(index);
        }
    }
}

BOOL CDynamicStringImp::Add(const char* str, int len)
{
    if (len == -1)
        len = (int)strlen(str);
    else
    {
        if (len == -2)
            len = (int)strlen(str) + 1;
    }
    if (Length + len >= Allocated)
    {
        char* text = (char*)realloc(Text, Length + len + 100);
        if (text == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
        Allocated = Length + len + 100;
        Text = text;
    }
    memcpy(Text + Length, str, len);
    Length += len;
    Text[Length] = 0;
    return TRUE;
}

void CDynamicStringImp::DetachData()
{
    Text = NULL;
    Allocated = 0;
    Length = 0;
}

// feature 524: one edited file the shell's copy cannot take (its source or target is longer than
// MAX_PATH - 1 UTF-16 units) is copied by the program: an existing target is replaced only after the
// user's Yes (No keeps it, nothing is created) and only by a complete copy (a temporary file beside it
// and SalReplaceWithTempW - a failed copy leaves the old file as it was); a new target never replaces
// a file that appeared meanwhile; the target's missing folders are created; a failure is reported.
// Returns FALSE when the copy did not happen (refused, kept, failed)
static BOOL CopyEditedFileLongU8(HWND parent, const char* from, const char* to)
{
    CSalHeapString dir;
    if (!dir.Copy(to))
    {
        SalMessageBox(parent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    char* d = dir.Get();
    // the root ("X:\" or "\\server\share\") is never created
    int rootLen = 0;
    if (d[0] != 0 && d[1] == ':' && d[2] == '\\')
        rootLen = 3;
    else if (d[0] == '\\' && d[1] == '\\')
    {
        const char* s = strchr(d + 2, '\\');
        s = s != NULL ? strchr(s + 1, '\\') : NULL;
        rootLen = s != NULL ? (int)(s - d) + 1 : 0;
    }
    char* nameStart = strrchr(d, '\\');
    if (rootLen == 0 || nameStart == NULL || nameStart - d < rootLen - 1)
    {
        CSalHeapString text;
        text.Printf("%s\n\n%s", to, GetErrorText(ERROR_INVALID_NAME));
        SalMessageBox(parent, text.Size() > 0 ? text.Get() : to, LoadStrU8(IDS_ERRORCREATINGFILE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    // an existing target first: the user's No keeps it and creates nothing
    DWORD attrs = SalGetFileAttributes(to);
    BOOL replace = FALSE;
    if (attrs != INVALID_FILE_ATTRIBUTES)
    {
        if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        {
            CSalHeapString text;
            text.Printf("%s\n\n%s", to, GetErrorText(ERROR_ACCESS_DENIED));
            SalMessageBox(parent, text.Size() > 0 ? text.Get() : to, LoadStrU8(IDS_ERRORCREATINGFILE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        CSalHeapString question;
        question.Printf(LoadStrU8(IDS_FILEALREADYEXIST), to);
        if (SalMessageBox(parent, question.Size() > 0 ? question.Get() : to, LoadStrU8(IDS_CONFIRMFILEOVERWRITING),
                          MB_YESNO | MB_ICONQUESTION) != IDYES)
            return FALSE; // kept
        replace = TRUE;
    }
    *nameStart = 0; // 'd' is the target's folder
    char* s = d + rootLen;
    while (!replace && *s != 0) // a replaced file's folder exists
    {
        char* end = strchr(s, '\\');
        char saved = end != NULL ? *end : 0;
        if (end != NULL)
            *end = 0;
        if (SalGetFileAttributes(d) == INVALID_FILE_ATTRIBUTES && !SalCreateDirectory(d, NULL) &&
            GetLastError() != ERROR_ALREADY_EXISTS)
        {
            DWORD err = GetLastError();
            CSalHeapString text;
            text.Printf(LoadStrU8(IDS_CREATEDIRFAILED), d);
            CSalHeapString text2;
            text2.Printf("%s\n\n%s", text.Size() > 0 ? text.Get() : d, GetErrorText(err));
            SalMessageBox(parent, text2.Size() > 0 ? text2.Get() : d, LoadStrU8(IDS_ERRORCREATINGDIR), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        if (end == NULL)
            break;
        *end = saved;
        s = end + 1;
    }
    DWORD err = NO_ERROR;
    if (!replace)
    {
        // a new file: one that appeared since the check is never replaced unasked
        if (!SalCopyFile(from, to, TRUE))
            err = GetLastError();
    }
    else
    {
        // CLAUDE.md (feature 105): the new content complete in a temporary file beside the target,
        // then it takes the target's place - a failed copy leaves the old file untouched
        WCHAR* toW = SalPathToWExtAlloc(to);
        WCHAR* fromW = SalPathToWExtAlloc(from);
        WCHAR* tmpW = NULL;
        HANDLE h = INVALID_HANDLE_VALUE;
        if (toW == NULL || fromW == NULL)
            err = ERROR_NOT_ENOUGH_MEMORY;
        else if (SalCreateTempNextToW(toW, L"tce", &tmpW, &h, &err))
        {
            CloseHandle(h);
            CSalReplaceResult r = srrFailedKept;
            if (!CopyFileW(fromW, tmpW, FALSE))
                err = GetLastError();
            else
                r = SalReplaceWithTempW(toW, tmpW, TRUE, FALSE, &err);
            if (r == srrFailedKept)
                DeleteFileW(tmpW); // the target stays as it was
            else if (r == srrLeftAtTemp)
            {
                // the target is gone and the new content stayed in the temporary file: name it
                char* tmpU8 = SalWToU8Alloc(tmpW);
                CSalHeapString text;
                text.Printf("%s\n\n%s", tmpU8 != NULL ? tmpU8 : "", GetErrorText(err));
                SalMessageBox(parent, text.Size() > 0 ? text.Get() : to, LoadStrU8(IDS_ERRORCREATINGFILE), MB_OK | MB_ICONEXCLAMATION);
                free(tmpU8);
                free(tmpW);
                free(toW);
                free(fromW);
                return FALSE;
            }
            if (r == srrDone)
                err = NO_ERROR;
            else if (err == NO_ERROR)
                err = ERROR_GEN_FAILURE;
            free(tmpW);
        }
        else if (err == NO_ERROR)
            err = ERROR_GEN_FAILURE;
        free(toW);
        free(fromW);
    }
    if (err != NO_ERROR)
    {
        CSalHeapString text;
        text.Printf("%s\n\n%s", to, GetErrorText(err));
        SalMessageBox(parent, text.Size() > 0 ? text.Get() : to, LoadStrU8(IDS_ERRORCREATINGFILE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    return TRUE;
}

void CFileTimeStamps::CopyFilesTo(HWND parent, int* indexes, int count, const char* initPath)
{
    CALL_STACK_MESSAGE3("CFileTimeStamps::CopyFilesTo(, , %d, %s)", count, initPath);
    // feature 524: the target folder of any length the picker returns (it was MAX_PATH bytes)
    CSalMaxPathBuffer pathBuf;
    char* path = pathBuf.Get();
    if (count > 0 && path != NULL &&
        GetTargetDirectory(parent, parent, LoadStrU8(IDS_BROWSEARCUPDATE),
                           LoadStrU8(IDS_BROWSEARCUPDATETEXT), path, FALSE, initPath, pathBuf.Size()))
    {
        CDynamicStringImp fromStr, toStr;   // UTF-8: the legacy fallback
        CDynamicStringImp fromStrW, toStrW; // UTF-16: the operational pair
        BOOL ok = TRUE;
        BOOL wideOk = TRUE;
        BOOL shellHasItems = FALSE;
        BOOL shellAborted = FALSE;
        // feature 524: an item whose source or target the shell's call cannot take (longer than
        // MAX_PATH - 1 units) is copied by the program after the shell's copy (it was "too long name"
        // and nothing was copied)
        TIndirectArray<char> longFrom(8, 8, dtNoDelete), longTo(8, 8, dtNoDelete); // freed below
        int i;
        for (i = 0; i < count; i++)
        {
            int index = indexes[i];
            if (index < List.Count && index >= 0) // just to be safe
            {
                CFileTimeStampsItem* item = List[index];
                // feature 260: the names on the heap - the disk cache's copies may have more than
                // MAX_PATH bytes of UTF-8 now (char[MAX_PATH] refused every such copy); "too long"
                // is what the shell's call cannot take: a wide path over MAX_PATH - 1 units
                CSalHeapString nameBuf, toBuf;
                if (!nameBuf.Copy(item->SourcePath, strlen(item->FileName) + 2) ||
                    !toBuf.Copy(path, strlen(item->ZIPRoot) + strlen(item->FileName) + 3))
                {
                    TRACE_E(LOW_MEMORY);
                    ok = FALSE;
                    continue;
                }
                char* name = nameBuf.Get();
                char* to = toBuf.Get();
                BOOL joined = SalPathAppend(name, item->FileName, nameBuf.Size());
                joined &= SalPathAppend(to, item->ZIPRoot, toBuf.Size());
                joined &= SalPathAppend(to, item->FileName, toBuf.Size());
                if (!joined) // the buffers hold the whole names (Copy's reserve): never
                {
                    ok = FALSE;
                    continue;
                }
                if (!SalPathFitsU8(name, SAL_PATHFIT_CLASSIC) || !SalPathFitsU8(to, SAL_PATHFIT_CLASSIC))
                {
                    char* f = DupStr(name);
                    char* t = DupStr(to);
                    if (f == NULL || t == NULL)
                    {
                        free(f);
                        free(t);
                        ok = FALSE;
                        continue;
                    }
                    longFrom.Add(f);
                    longTo.Add(t);
                    if (!longFrom.IsGood() || !longTo.IsGood())
                    {
                        ok = FALSE;
                        break;
                    }
                    continue;
                }
                shellHasItems = TRUE;
                ok &= fromStr.Add(name, (int)strlen(name) + 1);
                // feature 069 (F-P1-20): the names come from SalGetTempFileName
                // and CFileData, i.e. UTF-8, and the ANSI SHFileOperation
                // re-read those bytes through the code page - the copy silently
                // did nothing and the edit stayed in the temporary file.  Build
                // the wide multi-string alongside; CDynamicStringImp is a byte
                // buffer, so the UTF-16 elements are appended as their bytes.
                WCHAR nameW[MAX_PATH];
                if (SalU8ToW(name, -1, nameW, _countof(nameW)) != 0)
                    wideOk &= fromStrW.Add((char*)nameW, (int)(wcslen(nameW) + 1) * (int)sizeof(WCHAR));
                else
                    wideOk = FALSE;

                name = to;
                ok &= toStr.Add(name, (int)strlen(name) + 1);
                if (SalU8ToW(name, -1, nameW, _countof(nameW)) != 0)
                    wideOk &= toStrW.Add((char*)nameW, (int)(wcslen(nameW) + 1) * (int)sizeof(WCHAR));
                else
                    wideOk = FALSE;
            }
        }
        fromStr.Add("\0", 2); // append two extra nulls just in case (no Add call needed, this works too)
        toStr.Add("\0", 2);   // append two extra nulls just in case (no Add call needed, this works too)
        if (wideOk)
        {                                          // the wide multi-string ends
            wideOk &= fromStrW.Add("\0\0\0", 4); // with two WCHAR NULs
            wideOk &= toStrW.Add("\0\0\0", 4);
        }

        if (ok && shellHasItems)
        {
            CShellExecuteWnd shellExecuteWnd;
            HWND hSEW = shellExecuteWnd.Create(parent, "SEW: CFileTimeStamps::CopyFilesTo");
            char title[300];
            lstrcpyn(title, LoadStrU8(IDS_BROWSEARCUPDATE), _countof(title)); // make a copy; LoadStr is used by other threads as well
            // perform the actual copying - it is wonderfully easy, though it does crash for some users now and then ;-)
            CALL_STACK_MESSAGE1("CFileTimeStamps::CopyFilesTo::SHFileOperation");
            int foRes;
            BOOL foAborted;
            if (wideOk) // feature 069 (F-P1-20): the wide call addresses the real
            {           // names, exactly as fileswn8.cpp does for the Recycle Bin
                WCHAR titleW[100];
                SHFILEOPSTRUCTW fow;
                fow.hwnd = hSEW;
                fow.wFunc = FO_COPY;
                fow.pFrom = (LPCWSTR)fromStrW.Text;
                fow.pTo = (LPCWSTR)toStrW.Text;
                fow.fFlags = FOF_SIMPLEPROGRESS | FOF_NOCONFIRMMKDIR | FOF_MULTIDESTFILES;
                fow.fAnyOperationsAborted = FALSE;
                fow.hNameMappings = NULL;
                lstrcpynW(titleW, CSalShownText(title).Text, _countof(titleW));
                fow.lpszProgressTitle = titleW;
                foRes = SHFileOperationW(&fow);
                foAborted = fow.fAnyOperationsAborted;
                shellAborted = foAborted;
            }
            else // feature 520: a name that cannot be converted is refused - the code-page call copied
            {    // other bytes than the user's names (another file, or none)
                foRes = ERROR_INVALID_NAME;
                foAborted = FALSE;
            }
            // the result used to be discarded outright.  There is no translated
            // string for "the copy failed" and inventing one would touch all
            // eight shipped languages, so it is traced rather than shown - what
            // this fix removes is the CAUSE of the silent failure (the encoding)
            if (foRes != 0 || foAborted)
                TRACE_E("CFileTimeStamps::CopyFilesTo: SHFileOperation failed, res=" << foRes << ", aborted=" << foAborted);
        }
        // feature 524: the long ones, one by one (a refusal or a failure is shown for each); a copy the
        // user cancelled in the shell's progress copies nothing more
        if (ok)
        {
            for (i = 0; i < longFrom.Count && !shellAborted; i++)
                CopyEditedFileLongU8(parent, longFrom[i], longTo[i]);
        }
        else
            SalMessageBox(parent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        for (i = 0; i < longFrom.Count; i++)
            free(longFrom[i]);
        for (i = 0; i < longTo.Count; i++)
            free(longTo[i]);
    }
}

BOOL GetArchiveFileStamp153(const char* archive, FILETIME& time, CQuadWord& size)
{
    HANDLE file = SalCreateFile(archive, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD err = NO_ERROR;
    SalGetFileSize(file, size, err);
    BOOL ok = err == NO_ERROR && GetFileTime(file, NULL, NULL, &time);
    HANDLES(CloseHandle(file));
    return ok;
}

static unsigned __int64 FileTimeValue153(const FILETIME& t)
{
    return ((unsigned __int64)t.dwHighDateTime << 32) | t.dwLowDateTime;
}

void CFileTimeStamps::MarkChangedInArchive(HWND parent)
{
    CALL_STACK_MESSAGE1("CFileTimeStamps::MarkChangedInArchive()");
    FILETIME nowTime;
    CQuadWord nowSize(0, 0);
    memset(&nowTime, 0, sizeof(nowTime));
    BOOL nowKnown = GetArchiveFileStamp153(ZIPFile.Get(), nowTime, nowSize);
    if (!nowKnown)
    {
        // review: the archive cannot be read now (locked, a share away, deleted) - "changed in the
        // archive" would mislead; the packing that follows reports the failure itself
        for (int k = 0; k < List.Count; k++)
            List[k]->ChangedInArchive = FALSE;
        return;
    }

    // the archive as it is now - listed once, only when some item's archive changed since its F4
    CSalamanderDirectory* dir = NULL;
    CPluginDataInterfaceAbstract* pluginData = NULL;
    CPluginData* plugin = NULL;
    BOOL listed = FALSE, listTried = FALSE;
    int i;
    for (i = 0; i < List.Count; i++)
    {
        CFileTimeStampsItem* item = List[i];
        item->ChangedInArchive = FALSE;
        if (!item->Arc.MemberKnown)
            continue; // nothing to compare with
        if (!SalArchiveChangedSinceEdit(item->Arc.ArchiveKnown, FileTimeValue153(item->Arc.ArchiveTime),
                                        item->Arc.ArchiveSize.Value, nowKnown, FileTimeValue153(nowTime),
                                        nowSize.Value))
        {
            continue; // the archive file is the one of the F4
        }
        if (!listTried)
        {
            listTried = TRUE;
            dir = new CSalamanderDirectory(FALSE);
            if (dir != NULL && nowKnown)
            {
                dir->AllocAddCache();
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                CreateSafeWaitWindow(LoadStrU8(IDS_LISTINGARCHIVE), NULL, 2000, FALSE, parent);
                listed = PackList(Panel, ZIPFile.Get(), *dir, pluginData, plugin);
                DestroySafeWaitWindow();
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                dir->FreeAddCache();
            }
        }
        CSalEditedMemberNow now = semnUnknown;
        CFileData* member = NULL;
        if (listed)
        {
            CFilesArray* files = dir->GetFiles(item->ZIPRoot);
            if (files == NULL)
                now = semnMissing; // its folder is gone
            else
            {
                int exact = 0, byRule = 0;
                CFileData* exactF = NULL;
                CFileData* ruleF = NULL;
                int k;
                for (k = 0; k < files->Count; k++)
                {
                    CFileData* f = &files->At(k);
                    if (strcmp(f->Name, item->FileName) == 0)
                    {
                        exact++;
                        exactF = f;
                    }
                    else if (SalNameEqualOrdinalCI(f->Name, f->NameLen, item->FileName, -1))
                    {
                        byRule++;
                        ruleF = f;
                    }
                }
                now = SalEditedMemberFound(exact, byRule);
                member = exact == 1 ? exactF : ruleF;
            }
        }
        item->ChangedInArchive = SalEditedMemberChangedInArchive(
            now, FileTimeValue153(item->Arc.MemberTime), item->Arc.MemberSize.Value,
            member != NULL ? FileTimeValue153(member->LastWrite) : 0, member != NULL ? member->Size.Value : 0);
    }

    if (dir != NULL) // the listing's plug-in data released as CSalShExtPastedData does (salshlib.cpp)
    {
        // review: only after a successful listing - a plug-in whose ListArchive fails may leave
        // 'pluginData' pointing at what it deleted already (7zip.cpp; the contract ignores it then,
        // and the panel's failed listing only deletes the directory, fileswn2.cpp)
        if (listed && pluginData != NULL && plugin != NULL)
        {
            CPluginDataInterfaceEncapsulation data(pluginData, plugin->DLLName, plugin->Version,
                                                   plugin->GetPluginInterface()->GetInterface(), plugin->BuiltForVersion);
            BOOL releaseFiles = data.CallReleaseForFiles();
            BOOL releaseDirs = data.CallReleaseForDirs();
            if (releaseFiles || releaseDirs)
                dir->ReleasePluginData(data, releaseFiles, releaseDirs);
            CPluginInterfaceEncapsulation pluginIface(data.GetPluginInterface(), data.GetBuiltForVersion());
            pluginIface.ReleasePluginDataInterface(data.GetInterface());
        }
        dir->Clear(NULL);
        delete dir;
    }
}

void CFileTimeStamps::CheckAndPackAndClear(HWND parent, BOOL* someFilesChanged, BOOL* archMaybeUpdated)
{
    CALL_STACK_MESSAGE1("CFileTimeStamps::CheckAndPackAndClear()");
    //--- remove files that have not changed from the list
    BeginStopRefresh();
    if (someFilesChanged != NULL)
        *someFilesChanged = FALSE;
    if (archMaybeUpdated != NULL)
        *archMaybeUpdated = FALSE;
    WIN32_FIND_DATAW data;
    int i;
    for (i = List.Count - 1; i >= 0; i--)
    {
        CFileTimeStampsItem* item = List[i];
        // feature 260: the copy's path whole - the disk cache takes paths of up to 259 UTF-16 units
        // (up to 777 bytes) now; the 620-byte buffer cut them (_TRUNCATE), the look found "nothing
        // there" and dropped the edit as unchanged
        CSalHeapString bufStr;
        if (!bufStr.Copy(item->SourcePath, 1 + strlen(item->FileName)))
        {
            TRACE_E(LOW_MEMORY);
            if (item->Attr == 0xFFFFFFFF) // kept: offered for the update rather than forgotten
            {
                item->Attr = FILE_ATTRIBUTE_NORMAL;
                item->FileSize = CQuadWord(0, 0);
            }
            continue;
        }
        char* buf = bufStr.Get();
        strcat(buf, "\\");
        strcat(buf, item->FileName);
        BOOL kill = TRUE;
        // feature 096: the path is UTF-8 - the code-page FindFirstFile did not find a file
        // with a non-ASCII name, the item was dropped as "unchanged", and the edit was lost
        // without a word (every release since the names became UTF-8 in feature 004)
        HANDLE find = SalFindFirstFile(buf, &data);
        if (find == INVALID_HANDLE_VALUE)
        {
            // only "it is not there" may drop the item; any other failure (access denied,
            // drive not ready, network path, a name that cannot be converted) keeps it, so
            // that a file we cannot look at is offered for the update instead of being
            // forgotten
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND &&
                err != ERROR_NO_MORE_FILES && err != ERROR_INVALID_DRIVE &&
                err != ERROR_DIRECTORY && err != ERROR_BAD_PATHNAME)
            {
                TRACE_E("CFileTimeStamps::CheckAndPackAndClear: unable to look at the edited file, error " << err);
                if (item->Attr == 0xFFFFFFFF) // never seen either: give the packer sane values
                {
                    item->Attr = FILE_ATTRIBUTE_NORMAL;
                    item->FileSize = CQuadWord(0, 0);
                }
                kill = FALSE;
            }
        }
        else
        {
            HANDLES(FindClose(find));
            if (CompareFileTime(&data.ftLastWriteTime, &item->LastWrite) != 0 ||    // timestamps differ
                CQuadWord(data.nFileSizeLow, data.nFileSizeHigh) != item->FileSize) // sizes differ
            {
                item->FileSize = CQuadWord(data.nFileSizeLow, data.nFileSizeHigh); // use the new size
                item->LastWrite = data.ftLastWriteTime;
                item->Attr = data.dwFileAttributes;
                kill = FALSE;
            }
        }
        if (kill)
        {
            List.Delete(i);
        }
    }

    if (List.Count > 0)
    {
        if (someFilesChanged != NULL)
            *someFilesChanged = TRUE;
        // during a critical shutdown we pretend the updated files do not exist; we cannot re-pack them into the archive,
        // but we must not delete them either — after startup, the user must still have a chance to manually pack the updated files into the archive
        if (!CriticalShutdown)
        {
            MarkChangedInArchive(parent); // feature 153: before the dialog lists the files
            CArchiveUpdateDlg dlg(parent, this, Panel);
            BOOL showDlg = TRUE;
            while (showDlg)
            {
                showDlg = FALSE;
                if (dlg.Execute() == IDOK)
                {
                    if (archMaybeUpdated != NULL)
                        *archMaybeUpdated = TRUE;
                    //--- pack the modified files, grouped by identical zip root and source path
                    TIndirectArray<CFileTimeStampsItem> packList(10, 5); // list of all entries with the same zip root and source path
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                    while (!showDlg && List.Count > 0)
                    {
                        CFileTimeStampsItem* item1 = List[0];
                        char *r1, *s1;
                        if (item1 != NULL)
                        {
                            r1 = item1->ZIPRoot;
                            s1 = item1->SourcePath;
                            packList.Add(item1);
                            List.Detach(0);
                        }
                        for (i = List.Count - 1; i >= 0; i--) // quadratic complexity should not be an issue here
                        {                                     // iterate backwards because Detach is easier that way
                            CFileTimeStampsItem* item2 = List[i];
                            char* r2 = item2->ZIPRoot;
                            char* s2 = item2->SourcePath;
                            // identical zip root (case-sensitive comparison required - update test\A.txt and
                            // Test\b.txt must not run simultaneously) and identical source path (feature 108:
                            // the file system's rule, not the byte fold)
                            if (SalEditedCopiesPackTogether(r1, s1, r2, s2))
                            {
                                packList.Add(item2);
                                List.Detach(i);
                            }
                        }

                        // invoke pack for packList
                        BOOL loop = TRUE;
                        while (loop)
                        {
                            CFileTimeStampsEnum2Info data2;
                            data2.PackList = &packList;
                            data2.Index = 0;
                            SalSetCurrentDirectoryU8(s1); // feature 096: 's1' is UTF-8 (520: no code-page retry)
                            // feature 145: never into the file the archive's name leads to NOW when that is
                            // another place than where it led at the open (a re-pointed SUBST or network
                            // letter: the edit of one archive's member replaced the other archive's member);
                            // refused like a failed pack - "try again?" (after pointing the letter back) or
                            // the Archive Update dialog to copy the edited files to a folder
                            if (Panel->CheckPath(TRUE, NULL, ERROR_SUCCESS, TRUE, parent) == ERROR_SUCCESS &&
                                !Panel->ArchiveNameLeadsElsewhere(ZIPFile.Get(), NULL) &&
                                PackCompress(parent, Panel, ZIPFile.Get(), r1, FALSE, s1, FileTimeStampsEnum2, &data2))
                            {
                                loop = FALSE;
                                Panel->RereadZIPArchiveFinalPath(); // feature 145 (review), see there
                            }
                            else
                            {
                                loop = SalMessageBox(parent, LoadStrU8(IDS_UPDATEFAILED),
                                                     LoadStrU8(IDS_QUESTION), MB_YESNO | MB_ICONQUESTION) == IDYES;
                                if (!loop) // "Cancel": detach files from the disk cache, otherwise they would be deleted
                                {
                                    List.Add(packList.GetData(), packList.Count);
                                    packList.DetachMembers();
                                    showDlg = TRUE; // show the Archive Update dialog again (with the remaining files)
                                }
                            }
                            SetCurrentDirectoryToSystem();
                        }

                        packList.DestroyMembers();
                    }
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                }
            }
        }
    }

    List.DestroyMembers();
    ZIPFile.Clear();
    EndStopRefresh();
}

//****************************************************************************
//
// CTopIndexMem
//

void CTopIndexMem::Push(const char* path, int topIndex)
{
    // check whether 'path' follows 'Path' (path == Path + "\\name")
    const char* s = path + strlen(path);
    if (s > path && *(s - 1) == '\\')
        s--;
    BOOL ok;
    if (s == path)
        ok = FALSE;
    else
    {
        if (s > path && *s == '\\')
            s--;
        while (s > path && *s != '\\')
            s--;

        int l = (int)strlen(Path);
        if (l > 0 && Path[l - 1] == '\\')
            l--;
        // feature 092: no byte-length test - Push and FindAndPop use the same rule
        ok = SalNameEqualOrdinalCI(path, (int)(s - path), Path, l);
    }

    if (ok) // it follows -> remember the next top index
    {
        if (TopIndexesCount == TOP_INDEX_MEM_SIZE) // it is necessary to drop the first stored top index
        {
            int i;
            for (i = 0; i < TOP_INDEX_MEM_SIZE - 1; i++)
                TopIndexes[i] = TopIndexes[i + 1];
            TopIndexesCount--;
        }
        strcpy(Path, path);
        TopIndexes[TopIndexesCount++] = topIndex;
    }
    else // not sequential -> first top index in the series
    {
        strcpy(Path, path);
        TopIndexesCount = 1;
        TopIndexes[0] = topIndex;
    }
}

BOOL CTopIndexMem::FindAndPop(const char* path, int& topIndex)
{
    // determine whether 'path' matches Path (path == Path)
    int l1 = (int)strlen(path);
    if (l1 > 0 && path[l1 - 1] == '\\')
        l1--;
    int l2 = (int)strlen(Path);
    if (l2 > 0 && Path[l2 - 1] == '\\')
        l2--;
    if (SalNameEqualOrdinalCI(path, l1, Path, l2))
    {
        if (TopIndexesCount > 0)
        {
            char* s = Path + strlen(Path);
            if (s > Path && *(s - 1) == '\\')
                s--;
            if (s > Path && *s == '\\')
                s--;
            while (s > Path && *s != '\\')
                s--;
            *s = 0;
            topIndex = TopIndexes[--TopIndexesCount];
            return TRUE;
        }
        else // we no longer have this value (it was never stored or was dropped due to low memory)
        {
            Clear();
            return FALSE;
        }
    }
    else // querying a different path -> clear the memory because a long jump occurred
    {
        Clear();
        return FALSE;
    }
}

//*****************************************************************************

CFileHistory::CFileHistory()
    : Files(10, 10)
{
}

void CFileHistory::ClearHistory()
{
    Files.DestroyMembers();
}

BOOL CFileHistory::AddFile(CFileHistoryItemTypeEnum type, DWORD handlerID, const char* fileName)
{
    CALL_STACK_MESSAGE4("CFileHistory::AddFile(%d, %u, %s)", type, handlerID, fileName);

    // search existing items to see if the item being added is already present
    int i;
    for (i = 0; i < Files.Count; i++)
    {
        CFileHistoryItem* item = Files[i];
        if (item->Equal(type, handlerID, fileName))
        {
            // if it is, just bring it to the top
            if (i > 0)
            {
                Files.Detach(i);
                if (!Files.IsGood())
                    Files.ResetState(); // cannot fail; it only reports an out-of-memory condition when shrinking the array
                Files.Insert(0, item);
                if (!Files.IsGood())
                {
                    Files.ResetState();
                    delete item;
                    return FALSE;
                }
            }
            return TRUE;
        }
    }

    // item does not exist — insert it at the top
    CFileHistoryItem* item = new CFileHistoryItem(type, handlerID, fileName);
    if (item == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (!item->IsGood())
    {
        delete item;
        return FALSE;
    }
    Files.Insert(0, item);
    if (!Files.IsGood())
    {
        Files.ResetState();
        delete item;
        return FALSE;
    }
    // trim the list to 30 entries
    if (Files.Count > 30)
        Files.Delete(30);

    return TRUE;
}

BOOL CFileHistory::FillPopupMenu(CMenuPopup* popup)
{
    CALL_STACK_MESSAGE1("CFileHistory::FillPopupMenu()");

    // add the menu items
    CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8> name; // the full name, its '&' doubled, and the way it is opened
    if (name == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_ICON | MENU_MASK_STRING;
    mii.Type = MENU_TYPE_STRING;
    mii.String = name;
    int i;
    for (i = 0; i < Files.Count; i++)
    {
        CFileHistoryItem* item = Files[i];

        // separate the name from the path with '\t' character so it appears in a separate column
        lstrcpyn(name, item->FileName, name.Size() - 4); // FileName is a full long-path (feature 027); reserve room for the shift + \t
        char* ptr = strrchr(name, '\\');
        if (ptr == NULL)
            return FALSE;
        memmove(ptr + 1, ptr, lstrlen(ptr) + 1);
        *(ptr + 1) = '\t';
        const char* text = "";
        // duplicate '&' so it is not rendered as an underline
        DuplicateAmpersands(name, name.Size());

        mii.HIcon = item->HIcon;
        switch (item->Type)
        {
        case fhitView:
            text = LoadStrU8(IDS_FILEHISTORY_VIEW);
            break;
        case fhitEdit:
            text = LoadStrU8(IDS_FILEHISTORY_EDIT);
            break;
        case fhitOpen:
            text = LoadStrU8(IDS_FILEHISTORY_OPEN);
            break;
        default:
            TRACE_E("Unknown Type=" << item->Type);
        }
        int nameLen = lstrlen(name);
        _snprintf_s(name + nameLen, name.Size() - nameLen, _TRUNCATE, "\t(%s)", text); // append the way the file is opened (feature 027: bounded)
        mii.ID = i + 1;
        popup->InsertItem(-1, TRUE, &mii);
    }
    if (i > 0)
    {
        popup->SetStyle(MENU_POPUP_THREECOLUMNS); // the first two columns are left-aligned
        popup->AssignHotKeys();
    }
    return TRUE;
}

BOOL CFileHistory::Execute(int index)
{
    CALL_STACK_MESSAGE2("CFileHistory::Execute(%d)", index);
    if (index < 1 || index > Files.Count)
    {
        TRACE_E("Index is out of range");
        return FALSE;
    }
    return Files[index - 1]->Execute();
    return TRUE;
}

BOOL CFileHistory::HasItem()
{
    return Files.Count > 0;
}

//****************************************************************************
//
// Directory editline/combobox support
//

#define DIRECTORY_COMMAND_BROWSE 1    // browse directory
#define DIRECTORY_COMMAND_LEFT 3      // path from the left panel
#define DIRECTORY_COMMAND_RIGHT 4     // path from the right panel
#define DIRECTORY_COMMAND_HOTPATHF 5  // first hot path
#define DIRECTORY_COMMAND_HOTPATHL 35 // last hot path

BOOL SetEditOrComboText(HWND hWnd, const char* text)
{
    char className[31];
    className[0] = 0;
    if (GetClassName(hWnd, className, 30) == 0)
    {
        TRACE_E("GetClassName failed on hWnd=0x" << hWnd);
        return FALSE;
    }

    HWND hEdit;
    if (StrICmp(className, "edit") != 0)
    {
        hEdit = GetWindow(hWnd, GW_CHILD);
        if (hEdit == NULL ||
            GetClassName(hEdit, className, 30) == 0 ||
            StrICmp(className, "edit") != 0)
        {
            TRACE_E("Edit window was not found hWnd=0x" << hWnd);
            return FALSE;
        }
    }
    else
        hEdit = hWnd;

    SalSetWindowTextU8(hEdit, text); // paths are UTF-8 (feature 010)
    SendMessage(hEdit, EM_SETSEL, 0, -1);
    return TRUE;
}

DWORD TrackDirectoryMenu(HWND hDialog, int buttonID, BOOL selectMenuItem)
{
    RECT r;
    GetWindowRect(GetDlgItem(hDialog, buttonID), &r);

    CMenuPopup popup;
    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING | MENU_MASK_STATE;
    mii.Type = MENU_TYPE_STRING;
    mii.State = 0;

    MENU_ITEM_INFO miiSep;
    miiSep.Mask = MENU_MASK_TYPE;
    miiSep.Type = MENU_TYPE_SEPARATOR;

    /* Used by the export_mnu.py script, which generates salmenu.mnu for Translator.
       Keep it synchronized with the InsertItem() calls below...
MENU_TEMPLATE_ITEM CopyMoveBrowseMenu[] =
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_PATHMENU_BROWSE
  {MNTT_IT, IDS_PATHMENU_LEFT
  {MNTT_IT, IDS_PATHMENU_RIGHT
  {MNTT_PE, 0
};
*/

    mii.ID = DIRECTORY_COMMAND_BROWSE;
    mii.String = LoadStrU8(IDS_PATHMENU_BROWSE);
    popup.InsertItem(0xFFFFFFFF, TRUE, &mii);

    //  mii.ID = 2;
    //  mii.String = "Tree...\tCtrl+T";
    //  popup.InsertItem(0xFFFFFFFF, TRUE, &mii);

    popup.InsertItem(0xFFFFFFFF, TRUE, &miiSep);

    mii.ID = DIRECTORY_COMMAND_LEFT;
    mii.String = LoadStrU8(IDS_PATHMENU_LEFT);
    popup.InsertItem(0xFFFFFFFF, TRUE, &mii);

    mii.ID = DIRECTORY_COMMAND_RIGHT;
    mii.String = LoadStrU8(IDS_PATHMENU_RIGHT);
    popup.InsertItem(0xFFFFFFFF, TRUE, &mii);

    // append hot paths if any exist
    DWORD firstID = DIRECTORY_COMMAND_HOTPATHF;
    MainWindow->HotPaths.FillHotPathsMenu(&popup, firstID, FALSE, FALSE, FALSE, TRUE);

    DWORD flags = MENU_TRACK_RETURNCMD;
    if (selectMenuItem)
    {
        popup.SetSelectedItemIndex(0);
        flags |= MENU_TRACK_SELECT;
    }
    return popup.Track(flags, r.right, r.top, hDialog, &r);
}

DWORD OnKeyDownHandleSelectAll(DWORD keyCode, HWND hDialog, int editID)
{
    // since Windows Vista, SelectAll works properly by default, so we leave Select All enabled there.
    if (WindowsVistaAndLater)
        return FALSE;

    BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
    BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (controlPressed && !shiftPressed && !altPressed)
    {
        if (keyCode == 'A')
        {
            // select all
            HWND hChild = GetDlgItem(hDialog, editID);
            if (hChild != NULL)
            {
                char className[30];
                GetClassName(hChild, className, 29);
                className[29] = 0;
                BOOL combo = (stricmp(className, "combobox") == 0);
                if (combo)
                    SendMessage(hChild, CB_SETEDITSEL, 0, MAKELPARAM(0, -1));
                else
                    SendMessage(hChild, EM_SETSEL, 0, -1);
                return TRUE;
            }
        }
    }
    return FALSE;
}

void InvokeDirectoryMenuCommand(DWORD cmd, HWND hDialog, int editID, int editBufSize);

void OnDirectoryButton(HWND hDialog, int editID, int editBufSize, int buttonID, WPARAM wParam, LPARAM lParam)
{
    BOOL selectMenuItem = LOWORD(lParam);
    DWORD cmd = TrackDirectoryMenu(hDialog, buttonID, selectMenuItem);
    InvokeDirectoryMenuCommand(cmd, hDialog, editID, editBufSize);
}

DWORD OnDirectoryKeyDown(DWORD keyCode, HWND hDialog, int editID, int editBufSize, int buttonID)
{
    BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
    BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (!controlPressed && !shiftPressed && altPressed && keyCode == VK_RIGHT)
    {
        OnDirectoryButton(hDialog, editID, editBufSize, buttonID, MAKELPARAM(buttonID, 0), MAKELPARAM(TRUE, 0));
        return TRUE;
    }
    if (controlPressed && !shiftPressed && !altPressed)
    {
        switch (keyCode)
        {
        case 'B':
        {
            InvokeDirectoryMenuCommand(DIRECTORY_COMMAND_BROWSE, hDialog, editID, editBufSize);
            return TRUE;
        }

        case 219: // '['
        case 221: // ']'
        {
            InvokeDirectoryMenuCommand((keyCode == 219) ? DIRECTORY_COMMAND_LEFT : DIRECTORY_COMMAND_RIGHT, hDialog, editID, editBufSize);
            return TRUE;
        }

        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
        case '0':
        {
            int index = keyCode == '0' ? 9 : keyCode - '1';
            InvokeDirectoryMenuCommand(DIRECTORY_COMMAND_HOTPATHF + index, hDialog, editID, editBufSize);
            return TRUE;
        }
        }
    }
    return FALSE;
}

void InvokeDirectoryMenuCommand(DWORD cmd, HWND hDialog, int editID, int editBufSize)
{
    CSalMaxPathBuffer pathBuf; // feature 524: a panel's location or hot path whole (was 2 * MAX_PATH bytes)
    char* path = pathBuf.Get();
    if (path == NULL)
        return;
    BOOL setPathToEdit = FALSE;
    switch (cmd)
    {
    case 0:
    {
        return;
    }

    case DIRECTORY_COMMAND_BROWSE:
    {
        // browse
        // feature 251: never browse from a cut path; feature 524: the field and the picked folder at
        // any length (the field's own size is checked below)
        if (!DlgItemTextFitsU8(hDialog, editID, NULL, pathBuf.Size()))
            return;
        SalGetDlgItemTextU8(hDialog, editID, path, pathBuf.Size()); // paths are UTF-8 (feature 010)
        char caption[100];
        SalGetWindowTextU8(hDialog, caption, 100); // use the same caption as the dialog
        if (GetTargetDirectory(hDialog, hDialog, caption, LoadStrU8(IDS_BROWSETARGETDIRECTORY), path, FALSE, path,
                               pathBuf.Size()))
            setPathToEdit = TRUE;
        break;
    }

        //    case 2:
        //    {
        //      // tree
        //      break;
        //    }

    case DIRECTORY_COMMAND_LEFT:
    case DIRECTORY_COMMAND_RIGHT:
    {
        // left/right panel directory
        CFilesWindow* panel = (cmd == DIRECTORY_COMMAND_LEFT) ? MainWindow->LeftPanel : MainWindow->RightPanel;
        if (panel != NULL)
        {
            // feature 097: a location that does not fit 'path' is refused, never offered cut
            if (panel->GetGeneralPath(path, pathBuf.Size(), TRUE) || (int)strlen(path) != pathBuf.Size() - 1)
                setPathToEdit = TRUE;
            else
                SalMessageBox(hDialog, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        }
        break;
    }

    default:
    {
        // hot path
        if (cmd >= DIRECTORY_COMMAND_HOTPATHF && cmd <= DIRECTORY_COMMAND_HOTPATHL)
        {
            if (MainWindow->GetExpandedHotPath(hDialog, cmd - DIRECTORY_COMMAND_HOTPATHF, path, pathBuf.Size()))
                setPathToEdit = TRUE;
        }
        else
            TRACE_E("Unknown cmd=" << cmd);
    }
    }
    if (setPathToEdit)
    {
        if ((int)strlen(path) >= editBufSize)
        {
            // feature 097: a path that does not fit the dialog's field is not inserted cut (the
            // dialog would use the cut path on OK)
            SalMessageBox(hDialog, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        }
        else
            SetEditOrComboText(GetDlgItem(hDialog, editID), path);
    }
}

//****************************************************************************
//
// CKeyForwarder
//

class CKeyForwarder : public CWindow
{
protected:
    BOOL SkipCharacter; // prevents a beep for keys we process
    HWND HDialog;       // dialog that will receive WM_USER_KEYDOWN
    int CtrlID;         // identifier forwarded via WM_USER_KEYDOWN

public:
    // feature 015: 'unicodeWnd' must match the subclassed control's current
    // Unicode state - AttachToWindow uses SetWindowLongPtr(A/W) accordingly, and
    // the ANSI variant would flip a Unicode control (e.g. a combo edit in a
    // Unicode dialog) to ANSI, turning non-ANSI text into '?'.
    CKeyForwarder(HWND hDialog, int ctrlID, BOOL unicodeWnd, CObjectOrigin origin = ooAllocated);

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
};

CKeyForwarder::CKeyForwarder(HWND hDialog, int ctrlID, BOOL unicodeWnd, CObjectOrigin origin)
    : CWindow(origin
#ifndef _UNICODE
              ,
              unicodeWnd
#endif // _UNICODE
      )
{
    SkipCharacter = FALSE;
    HDialog = hDialog;
    CtrlID = ctrlID;
}

LRESULT
CKeyForwarder::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CKeyForwarder::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_CHAR:
    {
        if (SkipCharacter)
        {
            SkipCharacter = FALSE;
            return 0;
        }
        break;
    }

    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
    {
        SkipCharacter = TRUE; // suppress the beep
        BOOL ret = (BOOL)SendMessage(HDialog, WM_USER_KEYDOWN, MAKELPARAM(CtrlID, 0), wParam);
        if (ret)
            return 0;
        SkipCharacter = FALSE;
        break;
    }

    case WM_SYSKEYUP:
    case WM_KEYUP:
    {
        SkipCharacter = FALSE; // reset just in case
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

BOOL CreateKeyForwarder(HWND hDialog, int ctrlID)
{
    HWND hWindow = GetDlgItem(hDialog, ctrlID);
    char className[31];
    className[0] = 0;
    if (GetClassName(hWindow, className, 30) == 0 || StrICmp(className, "edit") != 0)
    {
        // it might be a combo box; try to reach its internal edit control
        hWindow = GetWindow(hWindow, GW_CHILD);
        if (hWindow == NULL || GetClassName(hWindow, className, 30) == 0 || StrICmp(className, "edit") != 0)
        {
            TRACE_E("CreateKeyForwarder: edit window was not found ClassName is " << className);
            return FALSE;
        }
    }

    // feature 015: preserve the edit control's current Unicode state when
    // subclassing, so a Unicode dialog's combo edit is not flipped back to ANSI
    // (which turned non-ANSI names into '?' in the Rename/Copy/Move dialogs)
    CKeyForwarder* edit = new CKeyForwarder(hDialog, ctrlID, IsWindowUnicode(hWindow));
    if (edit != NULL)
    {
        edit->AttachToWindowKeepKind(hWindow);
        return TRUE;
    }
    return FALSE;
}

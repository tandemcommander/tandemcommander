// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

char LastExportPath[REGEDT_PATH_U8]; // UTF-8

// feature 486: the system folder (reg.exe) or the Windows folder (regedit.exe) with a trailing
// backslash; FALSE + '*err' when it cannot be read - the export is then refused, a bare program
// name is never searched for
static BOOL GetExportToolDir(BOOL wholeRegistry, WCHAR* dir, UINT size, DWORD* err)
{
    UINT len = wholeRegistry ? GetWindowsDirectoryW(dir, size) : GetSystemDirectoryW(dir, size);
    if (len == 0 || len >= size)
    {
        *err = len == 0 ? GetLastError() : ERROR_INSUFFICIENT_BUFFER;
        if (*err == ERROR_SUCCESS)
            *err = ERROR_PATH_NOT_FOUND;
        return FALSE;
    }
    return TRUE;
}

// feature 486: the size of the file 'name' (0 when it cannot be read)
static ULONGLONG ExportFileSize(const WCHAR* name)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    // plain path: the exact name SalCreateTempNextToW made
    if (!GetFileAttributesExW(name, GetFileExInfoStandard, &d))
        return 0;
    return ((ULONGLONG)d.nFileSizeHigh << 32) | d.nFileSizeLow;
}

// feature 486: runs the export of 'keyArg' (or of the whole registry) into the reserved file
// 'tmp' and waits for it; TRUE when the tool ended with 0 and wrote a non-empty file. Every
// failure is reported here; the caller deletes 'tmp'.
static BOOL RunExportTool(BOOL wholeRegistry, const WCHAR* keyArg, const WCHAR* tmp)
{
    const char* toolName = wholeRegistry ? "regedit.exe" : "reg.exe";
    WCHAR toolDir[MAX_PATH];
    DWORD err = 0;
    if (!GetExportToolDir(wholeRegistry, toolDir, MAX_PATH, &err))
        return ErrorL(err, IDS_PROCESS2, toolName);

    std::wstring cmd;
    if (!SalRegExportBuildCommand(toolDir, wholeRegistry, keyArg, tmp, cmd))
        return ErrorL(ERROR_FILENAME_EXCED_RANGE, IDS_PROCESS2, toolName); // too long: refused, never cut

    // regedit.exe asks for elevation (highestAvailable): for an administrator with UAC
    // CreateProcessW fails with 740; RunAsInvoker runs it with the user's own token - what the
    // user can read is exported (measured, specs/486-regedt-export-safe-replace/research.md R2)
    std::wstring env;
    if (wholeRegistry)
    {
        LPWCH cur = GetEnvironmentStringsW();
        BOOL ok = SalRegExportEnvWithVar(cur, L"__COMPAT_LAYER", L"RunAsInvoker", env);
        if (cur != NULL)
            FreeEnvironmentStringsW(cur);
        if (!ok)
            env.clear();
    }

    std::wstring line = cmd; // CreateProcessW may write into its command line: a copy of its own

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.lpTitle = NULL;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    DWORD flags = CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS;
    if (!env.empty())
        flags |= CREATE_UNICODE_ENVIRONMENT;
    // plain path: reg.exe / regedit.exe by its full path; the file is in its exact form
    if (!CreateProcessW(NULL, &line[0], NULL, NULL, FALSE, flags, env.empty() ? NULL : (LPVOID)env.data(),
                        NULL, &si, &pi))
    {
        return ErrorL(GetLastError(), IDS_PROCESS2, toolName);
    }

    SG->CreateSafeWaitWindow(LoadStrU8(IDS_EXPORTING), LoadStrU8(IDS_PLUGINNAME), 500, FALSE, SG->GetMainWindowHWND());

    // reg.exe gets /y and writes only into the file reserved for it, so it cannot stop at its
    // "overwrite?" prompt on the hidden console; regedit.exe overwrites silently (measured)
    WaitForSingleObject(pi.hProcess, INFINITE);

    SG->DestroySafeWaitWindow();

    DWORD exitCode = 1;
    if (!GetExitCodeProcess(pi.hProcess, &exitCode))
        exitCode = 1;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // regedit.exe ends with 0 also when it wrote nothing (a missing key, measured): the size decides too
    if (!SalRegExportSucceeded(exitCode, ExportFileSize(tmp)))
    {
        TRACE_E("ExportKey: " << toolName << " failed, exit code " << exitCode);
        return ErrorL(ERROR_SUCCESS, IDS_BADEXPORT); // the tool's own reason is not known: no system text
    }
    return TRUE;
}

// the full wide path of the UTF-8 'file' (forward slashes, a relative name, "." and ".." resolved) in its exact
// form (\\?\): GetFullPathNameW, used for it since feature 486, reads 'dir.\a.reg' as 'dir\a.reg', and the export
// went to that other folder (545). NULL when it cannot be converted or is relative with such a name. malloc'ed.
static WCHAR* ExportFullPathAlloc(const char* file)
{
    WCHAR* raw = SplU8ToWAlloc(file);
    if (raw == NULL)
        return NULL;
    WCHAR* full = NULL;
    size_t root = SalPathRootLenW(raw);
    if (root > 2) // a full path; "C:name" and "name" depend on the current folder
        full = SalExactPathWAlloc(raw);
    else if (!SalPathWin32AltersW(raw))
    {
        // plain path: a relative name Windows reads as another one was refused above
        DWORD need = GetFullPathNameW(raw, 0, NULL, NULL);
        WCHAR* abs = need != 0 ? (WCHAR*)malloc(need * sizeof(WCHAR)) : NULL;
        // plain path: a relative name Windows reads as another one was refused above
        DWORD got = abs != NULL ? GetFullPathNameW(raw, need, abs, NULL) : 0;
        if (got != 0 && got < need) // else failed, or the current folder changed meanwhile
            full = SalExactPathWAlloc(abs);
        free(abs);
    }
    free(raw);
    // a dot or a space typed behind a new name: the file gets the name Windows gives it, as before 545 - 'a.reg '
    // stands for the 'a.reg' that is there (486). Only a file with exactly that name is taken as it is typed
    if (full != NULL && GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES &&
        (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND))
    {
        SalNewNameLikeWindowsW(full);
        const WCHAR* name = wcsrchr(full, L'\\');
        if (name != NULL && SalComponentWin32AltersW(name + 1, full + wcslen(full)))
        {
            free(full); // a new file 'nul': no other program could open or delete it
            full = NULL;
        }
    }
    return full;
}

BOOL ExportKey(LPWSTR fullName)
{
    CALL_STACK_MESSAGE1("ExportKey()");
    // feature 474: the policy DisableRegistryTools refuses the export before its dialog
    if (RefuseIfRegistryToolsBlocked(GetParent()))
        return FALSE;
    char file[REGEDT_PATH_U8];
    strcpy(file, LastExportPath);
    SG->SalPathAddBackslash(file, _countof(file));
    while (1)
    {
        BOOL direct = FALSE;
        CExportDialog dlg(GetParent(), fullName, file, &direct);
        if (dlg.Execute() != IDOK)
            return FALSE;
        // feature 474: and again after it (the policy may have arrived meanwhile) - before the
        // export touches anything
        if (RefuseIfRegistryToolsBlocked(GetParent()))
            return FALSE;

        // separate the user part from the FS path
        if (!direct)
        {
            if (!RemoveFSNameFromPath(fullName))
            {
                Error(IDS_NOTREGEDTPATH);
                continue; // show the dialog again
            }
            if (!wcslen(fullName))
            {
                Error(IDS_BADPATH);
                continue; // show the dialog again
            }
        }

        if (wcscmp(fullName, L"\\") != 0)
        {
            RemoveTrailingSlashes(fullName);
            if (!wcslen(fullName))
            {
                Error(IDS_BADPATH);
                continue; // show the dialog again
            }
        }

        LPWSTR key;
        int root;
        if (!ParseFullPath(fullName, key, root))
        {
            Error(IDS_BADPATH);
            continue; // show the dialog again
        }

        // verify that the key exists
        if (root != -1)
        {
            HKEY hKey;
            int err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, KEY_READ, &hKey);
            if (err != ERROR_SUCCESS)
            {
                ErrorL(err, IDS_OPEN);
                continue; // show the dialog again
            }
            RegCloseKey(hKey);
        }

        // 'file' is a UTF-8 interface path (plugin interface 104): the export works on the W layer,
        // on the full path - the temporary file is made in the folder up to the last backslash, so a
        // typed "C:/a/x.reg" or a relative name must become "C:\a\x.reg" first (review 1 of 486)
        WCHAR* targetW = ExportFullPathAlloc(file);
        if (targetW == NULL)
        {
            ErrorL(ERROR_SUCCESS, IDS_BADPATH);
            continue; // show the dialog again
        }

        // the name the question shows, the export replaces and the panel refresh announces: the
        // full path (review 2 of 486: a trailing dot or space kept by a \\?\ check but dropped by
        // GetFullPathNameW made the question and the replace see different files); without the \\?\ prefix
        WCHAR* shownW = SalExactPathPlainWAlloc(targetW);
        char* targetU8 = shownW != NULL ? SplWToU8Alloc(shownW) : NULL;
        free(shownW);
        if (targetU8 == NULL)
        {
            free(targetW);
            ErrorL(ERROR_SUCCESS, IDS_BADPATH);
            continue; // show the dialog again
        }

        // an existing target is replaced only with the user's consent - and (feature 486) only
        // once the new export is complete: it is never deleted first
        // plain path: ExportFullPathAlloc gave the exact form
        DWORD attr = GetFileAttributesW(targetW);
        BOOL targetExisted = attr != INVALID_FILE_ATTRIBUTES;
        if (targetExisted)
        {
            if (attr & FILE_ATTRIBUTE_DIRECTORY)
            {
                free(targetU8);
                free(targetW);
                Error(IDS_FILENAMEISDIR);
                continue; // show the dialog again
            }
            if (SG->DialogQuestion(GetParent(), BUTTONS_YESNOCANCEL, targetU8, LoadStrU8(IDS_OVERWRITE), LoadStrU8(IDS_OVERWRITETITLE)) != DIALOG_YES)
            {
                free(targetU8);
                free(targetW);
                continue; // show the dialog again
            }
        }

        SG->CutDirectory(strcpy(LastExportPath, file));

        // a file symbolic link: the file it leads to is replaced and the temporary file lives in
        // that file's folder (its volume); the link stays a link (feature 399). A link that cannot
        // be resolved keeps its own name - the replace then fails safe (1464) and says so.
        WCHAR* replaceTarget = NULL;
        if (targetExisted)
        {
            // plain path: ExportFullPathAlloc gave the exact form
            HANDLE h = CreateFileW(targetW, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE)
            {
                // plain path: ExportFullPathAlloc gave the exact form
                WCHAR* linkTarget = SalReplaceTargetOfLinkW(targetW, h);
                replaceTarget = SalExactPathWAlloc(linkTarget); // 545: exactly that file (NULL stays NULL)
                free(linkTarget);
                CloseHandle(h);
            }
        }
        const WCHAR* target = replaceTarget != NULL ? replaceTarget : targetW;

        // the export goes into a new file next to the target, reserved (created new) so that the
        // tool may overwrite it - and nothing else
        WCHAR* tmp = NULL;
        HANDLE hTmp = INVALID_HANDLE_VALUE;
        DWORD err = 0;
        BOOL ret = FALSE;
        // plain path: ExportFullPathAlloc gave the exact form
        if (!SalCreateTempNextToW(target, L"tcr", &tmp, &hTmp, &err))
            ErrorL(err, IDS_BADEXPORT); // a missing or read-only folder: nothing touched
        else
        {
            CloseHandle(hTmp);
            const WCHAR* keyArg = *fullName == L'\\' ? fullName + 1 : fullName;
            BOOL keepTmp = FALSE; // the temporary file holds the only copy of the export
            if (RunExportTool(root == -1, keyArg, tmp))
            {
                // plain path: ExportFullPathAlloc gave the exact form
                switch (SalReplaceWithTempW(target, tmp, targetExisted, TRUE, &err))
                {
                case srrDone:
                    ret = TRUE;
                    break;

                case srrLeftAtTemp: // the target vanished and the export could not take its name
                {
                    keepTmp = TRUE;
                    ErrorL(err, IDS_EXPORTLEFTAT, tmp); // %ls: the wide insert (feature 129)
                    break;
                }

                default: // srrFailedKept, srrFailedBothGone: the target as it was (or gone by others)
                    ErrorL(err, IDS_REPLACEERROR);
                    break;
                }
            }
            if (!ret && !keepTmp && !DeleteFileW(tmp))
                TRACE_E("ExportKey: cannot delete the temporary file, error " << GetLastError());
            free(tmp);

            // announce the change on the path (our file was added or replaced, the temporary one gone)
            SG->CutDirectory(targetU8); // the full path: also for a name typed with '/' or relative
            SG->PostChangeOnPathNotification(targetU8, FALSE);
            if (replaceTarget != NULL) // a link: the file it leads to changed in its own folder
            {
                WCHAR* realW = SalExactPathPlainWAlloc(replaceTarget);
                char* realU8 = realW != NULL ? SplWToU8Alloc(realW) : NULL;
                free(realW);
                if (realU8 != NULL)
                {
                    SG->CutDirectory(realU8);
                    SG->PostChangeOnPathNotification(realU8, FALSE);
                    free(realU8);
                }
            }
        }
        free(replaceTarget);
        free(targetU8);
        free(targetW);
        return ret;
    }
}

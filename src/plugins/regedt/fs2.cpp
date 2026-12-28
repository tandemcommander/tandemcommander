// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

// ****************************************************************************
//
// CPluginFSInterface
//
//

CPluginFSInterface::CPluginFSInterface()
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::CPluginFSInterface()");
    FocusFirstNewItem = TRUE;

    PathError = FALSE;
    *NewPath = L'\0';
    NewPathValid = FALSE;

    WCHAR* keyName;
    // feature 443: a stored path whose key does not fit CurrentKeyName is refused (never cut)
    if (ParseFullPath(RecentFullPath, keyName, CurrentKeyRoot) && wcslen(keyName) < MAX_KEYNAME)
        wcscpy(CurrentKeyName, keyName);
    else
        CurrentKeyRoot = -1;

    FirstChangePath = TRUE;
    RegToolsToldAt = 0;
}

CPluginFSInterface::~CPluginFSInterface()
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::~CPluginFSInterface()");
    // stop monitoring for this FS instance
    ChangeMonitor.Cancel(this);
}

BOOL CPluginFSInterface::SetNewPath(WCHAR* newPath)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::SetNewPath()");
    if (wcslen(newPath) >= MAX_KEYNAME)
        return Error(IDS_LONGNAME);
    wcscpy(NewPath, newPath);
    NewPathValid = TRUE;
    return TRUE;
}

BOOL CPluginFSInterface::GetCurrentPathW(WCHAR* userPart, int size)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::GetCurrentPathW(, %d)", size);
    // !!! report an error if the buffer is too small
    if (CurrentKeyRoot == -1)
    {
        lstrcpynW(userPart, L"\\", size);
        return TRUE;
    }
    else
    {
        lstrcpynW(userPart, L"\\", size);
        lstrcpynW(userPart + 1, PredefinedHKeys[CurrentKeyRoot].KeyName, size - 1);
        return KeyPathAppend(userPart, CurrentKeyName, size) || Error(IDS_LONGNAME);
    }
}

BOOL CPluginFSInterface::GetCurrentPathEx(char* userPart, int userPartSize)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::GetCurrentPathEx(, %d)", userPartSize);
    WCHAR buf[MAX_FULL_KEYNAME]; // holds every path the panel can show

    // feature 528: a path that does not fit is reported by the result only, never by a box - the program
    // asks for the path in many places which are no action of the user
    return GetCurrentPathW(buf, MAX_FULL_KEYNAME) && WStrToU8(userPart, userPartSize, buf) != 0;
}

BOOL CPluginFSInterface::GetFullName(CFileData& file, int isDir, char* buf, int bufSize)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::GetFullName(, %d, , %d)", isDir,
                        bufSize);
    CPluginData* pluginData = (CPluginData*)file.PluginData;
    WCHAR buffer[MAX_FULL_KEYNAME];

    if (!GetCurrentPathW(buffer, MAX_FULL_KEYNAME))
        return FALSE;

    if (isDir == 2) // up-dir
    {
        if (!CutDirectory(buffer, NULL, 0) ||
            WStrToU8(buf, bufSize, buffer) <= 0)
            return Error(IDS_LONGNAME);
    }
    else
    {
        if (!KeyPathAppend(buffer, pluginData->Name != NULL && *pluginData->Name != 0 ? pluginData->Name : LoadStrW(IDS_DEFAULTVALUE), MAX_FULL_KEYNAME) ||
            WStrToU8(buf, bufSize, buffer) <= 0)
            return Error(IDS_LONGNAME);
    }
    return TRUE;
}

// type:
// 0 - end of path
// 1 - '.'
// 2 - '..'

WCHAR*
GetNextPathEscape(WCHAR* path, int& type)
{
    CALL_STACK_MESSAGE2("GetNextPathEscape(, %d)", type);
    WCHAR* ptr = wcsstr(path, L"\\.");
    if (ptr == NULL)
    {
        type = 0;
        return path + wcslen(path);
    }
    if (ptr[2] == L'\\' || ptr[2] == L'\0')
    {
        type = 1; // '.'
        return ptr;
    }
    else
    {
        if (ptr[2] == L'.' && (ptr[3] == L'\\' || ptr[3] == L'\0'))
        {
            type = 2; // '..'
            return ptr;
        }
        else
        {
            return GetNextPathEscape(ptr + 2, type);
        }
    }
}

BOOL CPluginFSInterface::GetFullFSPathW(WCHAR* path, int pathSize, BOOL& success)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::GetFullFSPathW(, %d, %d)", pathSize,
                        success);
    WCHAR row[REGEDT_USERPART_U8 + MAX_FULL_KEYNAME]; // the current path and the longest text given
    WCHAR translated[REGEDT_USERPART_U8 + MAX_FULL_KEYNAME];
    success = FALSE;
    if (*path == L'\\')
    {
        if (wcslen(path) >= _countof(row))
            return Error(IDS_LONGNAME), TRUE;
        wcscpy(row, path);
    }
    else
    {
        if (!GetCurrentPathW(row, MAX_FULL_KEYNAME))
            return TRUE;
        if (!KeyPathAppend(row, path, _countof(row)))
            return Error(IDS_LONGNAME), TRUE;
    }
    // remove ".." and "."
    int s = 0, d = 0;
    WCHAR* ptr;
    int len;
    int type = -1;
    while (type != 0)
    {
        ptr = GetNextPathEscape(row + s, type);
        len = (int)(ptr - (row + s));
        memcpy(translated + d, row + s, len * 2);
        d += len;
        s += len;
        switch (type)
        {
        case 1:
            s += 2;
            break;
        case 2:
        {
            translated[d] = L'\0';
            if (!CutDirectory(translated))
                return Error(IDS_BADPATH), TRUE;
            s += 3;
            d = (int)wcslen(translated);
        }
        }
    }
    translated[d++] = L'\0';
    if (d > pathSize)
        return Error(IDS_LONGNAME), TRUE;
    wcscpy(path, translated);
    success = TRUE;
    return TRUE;
}

BOOL CPluginFSInterface::GetFullFSPath(HWND parent, const char* fsName, char* path, int pathSize, BOOL& success)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::GetFullFSPath(, , , %d, %d)",
                        pathSize, success);
    PARENT(parent);

    if (path[0] == '?')
    {
        TRACE_E("CPluginFSInterface::GetFullFSPath called with path '?'");
        success = FALSE;
        return TRUE;
    }
    else
    {
        // feature 380: every failure sets 'success' to FALSE (the caller starts with TRUE and then
        // uses 'path' as the full path). WStrToU8 returns a DWORD, 0 on failure, and leaves the
        // buffer filled with the path cut at its end - the old test '>= 0' was always true, so a
        // full path over 'pathSize' bytes was handed back cut (possibly naming another key)
        WCHAR buffer[MAX_FULL_KEYNAME];
        if (U8ToWStr(buffer, MAX_FULL_KEYNAME, path) == 0)
        {
            SetLastError(ERROR_SUCCESS);   // Error() adds the text of the last error
            success = Error(IDS_LONGNAME); // FALSE
            return TRUE;
        }
        GetFullFSPathW(buffer, MAX_FULL_KEYNAME, success);
        if (!success)
            return TRUE;

        lstrcpyn(path, fsName, pathSize);
        StrNCat(path, ":", pathSize);
        int l = (int)strlen(path);
        if (l + 1 >= pathSize || WStrToU8(path + l, pathSize - l, buffer) == 0)
        {
            SetLastError(ERROR_SUCCESS);   // Error() adds the text of the last error (122 here)
            success = Error(IDS_LONGNAME); // FALSE: refused, never cut
            return TRUE;
        }
        success = TRUE;
        return TRUE;
    }
}

BOOL CPluginFSInterface::GetRootPathEx(char* userPart, int userPartSize)
{
    CALL_STACK_MESSAGE1("CPluginFSInterface::GetRootPathEx()");
    if (userPartSize < 2)
        return FALSE;
    strcpy(userPart, "\\");
    return TRUE;
}

BOOL CPluginFSInterface::IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::IsCurrentPath(%d, %d, %s)", currentFSNameIndex, fsNameIndex, userPart);
    WCHAR currentPath[MAX_FULL_KEYNAME];
    WCHAR buffer[MAX_FULL_KEYNAME];
    WCHAR* user;
    if (userPart[0] == '?' && *NewPath != L'\0')
    {
        user = (WCHAR*)NewPath;
    }
    else
    {
        if (U8ToWStr(buffer, MAX_FULL_KEYNAME, userPart) <= 0)
            return FALSE;
        user = buffer;
    }
    BOOL ret = GetCurrentPathW(currentPath, MAX_FULL_KEYNAME);
    return ret && CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, currentPath, -1, user, -1) == CSTR_EQUAL;
}

BOOL CPluginFSInterface::IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    CALL_STACK_MESSAGE4("CPluginFSInterface::IsOurPath(%d, %d, %s)", currentFSNameIndex, fsNameIndex, userPart);
    return TRUE;
}

BOOL ReportPathError(int err, int keyRoot, WCHAR* path)
{
    CALL_STACK_MESSAGE3("ReportPathError(%d, %d, )", err, keyRoot);
    if (err == ERROR_FILENAME_EXCED_RANGE) // feature 528: the key is deeper than the panel can show
    {
        SetLastError(ERROR_SUCCESS); // Error() adds the text of the last error
        return Error(IDS_LONGNAME);
    }
    WCHAR buffer[REGEDT_USERPART_U8 + 200];
    wcscpy(buffer, PredefinedHKeys[keyRoot].KeyName);
    KeyPathAppend(buffer, path, _countof(buffer));
    return ErrorL(err, IDS_OPENKEY, buffer);
}

// feature 565: Windows renews the handle the process has for a root (HKEY_CURRENT_USER) whenever the root is
// opened by an empty name, and that signals the wait of the change monitor on it: the panel showing the root read
// its listing again, which opened the root again - hundreds of times. So a root is read by its predefined handle.
static LONG OpenPanelKey(int root, const WCHAR* key, HKEY* hKey)
{
    if (*key != L'\0')
        return RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, KEY_READ, hKey);
    *hKey = PredefinedHKeys[root].HKey;
    return RegQueryInfoKeyW(*hKey, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL); // HKEY_DYN_DATA cannot be read
}

static void ClosePanelKey(const WCHAR* key, HKEY hKey)
{
    if (*key != L'\0')
        RegCloseKey(hKey);
}

BOOL CPluginFSInterface::ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                      const char* userPart, char* cutFileName, int cutFileNameSize,
                                      BOOL* pathWasCut, BOOL forceRefresh, int mode)
{
    CALL_STACK_MESSAGE8("CPluginFSInterface::ChangePathEx(%d, %s, %d, %s, , %d, , %d, %d)",
                        currentFSNameIndex, fsName, fsNameIndex, userPart, cutFileNameSize, forceRefresh, mode);
    BOOL firstChangePath = FirstChangePath;
    FirstChangePath = FALSE;

    FocusFirstNewItem = FALSE;
    if (pathWasCut != NULL)
        *pathWasCut = FALSE;
    if (cutFileName != NULL)
        *cutFileName = 0;

    // feature 474: with the policy DisableRegistryTools no path of the registry is accessible; a
    // refused path change in a panel makes the core retry the old path at once (fileswn2.cpp) -
    // that retry is refused without a second box
    if (RegistryToolsBlocked())
    {
        if (!SalRegToolsRetryOfTold(RegToolsToldAt, GetTickCount64()))
        {
            SetLastError(ERROR_SUCCESS); // Error() adds the text of the last error
            Error(IDS_REGTOOLSDISABLED);
            RegToolsToldAt = GetTickCount64(); // the box is closed now
        }
        return FALSE;
    }

    // build the full path
    // feature 528: the buffer holds every path the program can give (a declared user part is shorter in
    // UTF-16 units than in bytes); a key deeper than the panel can show is met in the loop below, where it
    // is handled as one that cannot be opened: shortened or refused by 'mode'
    WCHAR path[REGEDT_USERPART_U8 + MAX_FULL_KEYNAME];
    if (userPart[0] == '?' && NewPathValid)
    {
        NewPathValid = FALSE;
        wcscpy(path, NewPath);
    }
    else
    {
        if (U8ToWStr(path, _countof(path), userPart) == 0)
        {
            SetLastError(ERROR_SUCCESS);
            return Error(IDS_LONGNAME);
        }
    }
    BOOL sucess;
    GetFullFSPathW(path, _countof(path), sucess);
    if (!sucess)
        return FALSE;

    WCHAR* keyName;
    int keyRoot;
    HKEY openHKey;
    if (!ParseFullPath(path, keyName, keyRoot))
        return Error(IDS_BADPATH);

    WCHAR cutFileNameW[_countof(path)]; // any component of 'path' whole
    *cutFileNameW = L'\0';
    BOOL fileNameAlreadyCut = FALSE;
    BOOL errorReported = FALSE;
    LONG err = ERROR_SUCCESS;
    if (PathError) // listing failed, try enumerating the trimmed path
    {
        PathError = FALSE;
        if (!CutDirectory(keyName, cutFileNameW, _countof(cutFileNameW)))
        {
            keyRoot = -1; // fall back to the root
            if (pathWasCut != NULL)
                *pathWasCut = TRUE;
            fileNameAlreadyCut = TRUE;
            *cutFileNameW = L'\0'; // it can no longer be a file name
        }
        else
        {
            fileNameAlreadyCut = TRUE;
            if (pathWasCut != NULL)
                *pathWasCut = TRUE;
        }
    }
    while (1)
    {
        int prevErr = err; // for mode 3 remember the previous error (on the untrimmed path)
        // feature 443, 528: a key longer than CurrentKeyName is never entered, cut or copied past the end
        if (keyRoot != -1 && wcslen(keyName) >= MAX_KEYNAME)
            err = ERROR_FILENAME_EXCED_RANGE;
        else
            err = ERROR_SUCCESS;
        if (keyRoot == -1 ||
            err == ERROR_SUCCESS &&
                (err = OpenPanelKey(keyRoot, keyName, &openHKey)) == ERROR_SUCCESS)
        {
            // success, use the path as the current one
            if (keyRoot != -1)
            {
                if (cutFileName != NULL && *cutFileNameW != L'\0')
                {
                    if (RegQueryValueExW(openHKey, cutFileNameW, 0, NULL, NULL, NULL) != ERROR_SUCCESS)
                    {
                        if (mode == 3)
                        {
                            // report the error and abort
                            ClosePanelKey(keyName, openHKey);
                            KeyPathAppend(keyName, cutFileNameW, _countof(path) - (int)(keyName - path));
                            return ReportPathError(prevErr, keyRoot, keyName);
                        }
                        *cutFileNameW = L'\0';
                    }
                }
                ClosePanelKey(keyName, openHKey);
            }
            else
                *cutFileNameW = L'\0';
            wcscpy(CurrentKeyName, keyName);
            CurrentKeyRoot = keyRoot;
            if (cutFileName)
            {
                if (!WStrToU8(cutFileName, cutFileNameSize, cutFileNameW))
                {
                    *cutFileName = 0;
                }
            }

            GetCurrentPathW(RecentFullPath, MAX_FULL_KEYNAME);

            ChangeMonitor.Cancel(this);
            return TRUE;
        }
        else // failure, try to shorten the path
        {
            if (mode == 1 && err != ERROR_FILE_NOT_FOUND ||
                mode == 2)
            {
                // report the error and keep shortening
                if (!errorReported)
                {
                    if (!firstChangePath)
                        ReportPathError(err, keyRoot, keyName);
                    errorReported = TRUE;
                }
            }
            else
            {
                // report the error and stop
                if (mode == 3 && (fileNameAlreadyCut || *keyName == L'\0'))
                    return ReportPathError(err, keyRoot, keyName);
            }

            if (!CutDirectory(keyName, cutFileNameW, _countof(cutFileNameW))) // nothing left to shorten
            {
                keyRoot = -1; // fall back to the root
                if (pathWasCut != NULL)
                    *pathWasCut = TRUE;
                fileNameAlreadyCut = TRUE;
                *cutFileNameW = L'\0'; // it can no longer be a file name
            }
            else
            {
                if (pathWasCut != NULL)
                    *pathWasCut = TRUE;
                if (!fileNameAlreadyCut) // it can be a file name only during the first trimming
                {
                    fileNameAlreadyCut = TRUE;
                }
                else
                {
                    *cutFileNameW = L'\0'; // it can no longer be a file name
                }
            }
        }
    }

    return FALSE;
}

const char* Bin2ASCII = "0123456789abcdef";

void PrintHexValue(unsigned char* data, int size, char* buffer, int bufSize)
{
    CALL_STACK_MESSAGE3("PrintHexValue(, %d, , %d)", size, bufSize);
    int i;
    for (i = 0; i < min(size, (bufSize + 1) / 3); i++)
    {
        buffer[i * 3] = Bin2ASCII[data[i] >> 4];
        buffer[i * 3 + 1] = Bin2ASCII[data[i] & 0x0F];
        if (i + 1 < min(size, (bufSize + 1) / 3))
            buffer[i * 3 + 2] = ' ';
    }
    if (i != size)
    {
        // doesn't fit, append an ellipsis
        memcpy(buffer + bufSize - 3, "...", 3);
    }
}

BOOL CPluginFSInterface::ListCurrentPath(CSalamanderDirectoryAbstract* dir,
                                         CPluginDataInterfaceAbstract*& pluginData,
                                         int& iconsType, BOOL forceRefresh)
{
    CALL_STACK_MESSAGE2("CPluginFSInterface::ListCurrentPath(, , , %d)",
                        forceRefresh);
    CFileData file;
    FILETIME time;

    dir->Clear(NULL);
    // feature 474: the policy arrived while the registry is listed - silent failure, the core then
    // calls ChangePath for this path, which tells the user and reports no accessible path
    if (RegistryToolsBlocked())
        return FALSE;
    dir->SetValidData(VALID_DATA_DATE | VALID_DATA_TIME | VALID_DATA_SIZE);

    pluginData = new CPluginDataInterface();

    if (CurrentKeyRoot == -1)
    {
        int i = 0;
        while (PredefinedHKeys[i].HKey != NULL)
        {
            if (RegQueryInfoKeyW(PredefinedHKeys[i].HKey, NULL, NULL, NULL, NULL, NULL, NULL,
                                 NULL, NULL, NULL, NULL, &time) == ERROR_SUCCESS)
            {
                file.Name = DupStrA(PredefinedHKeys[i].KeyName);
                file.NameLen = strlen(file.Name);
                file.Size = CQuadWord(0, 0);
                FileTimeToLocalFileTime(&time, &file.LastWrite);
                file.PluginData = (DWORD_PTR) new CPluginData(DupStr(PredefinedHKeys[i].KeyName), 0);
                dir->AddDir(NULL, file, pluginData);
            }
            i++;
        }

        iconsType = pitFromPlugin;

        return TRUE;
    }

    PathError = TRUE;

    HKEY openHKey;
    LONG err;
    BOOL errorReported = FALSE;
    if ((err = OpenPanelKey(CurrentKeyRoot, CurrentKeyName, &openHKey)) == ERROR_SUCCESS)
    {
        DWORD subKeys;
        DWORD values;
        DWORD maxValueLen;
        if ((err = RegQueryInfoKeyW(openHKey, NULL, NULL, NULL, &subKeys, NULL, NULL,
                                    &values, NULL, &maxValueLen, NULL, &time)) == ERROR_SUCCESS)
        {
            // MS sometimes returns half the size (observed on MULTI_SZ in
            // key HKEY_LOCAL_MACHINE\SYSTEM\ControlSet002\Services\NetBT\Linkage
            maxValueLen *= 2;
            // add the parent directory entry
            file.Name = SG->DupStr("..");
            file.NameLen = strlen(file.Name);
            FileTimeToLocalFileTime(&time, &file.LastWrite);
            file.PluginData = (DWORD_PTR) new CPluginData(DupStr(L".."), 0);
            dir->AddDir(NULL, file, pluginData);

            // enumerate subkeys
            WCHAR name[MAX_KEYNAME];
            DWORD nameLen;
            DWORD i;
            for (i = 0; i < subKeys; i++)
            {
                nameLen = MAX_KEYNAME;
                if ((err = RegEnumKeyExW(openHKey, i, name, &nameLen, 0, NULL, NULL, &time)) == ERROR_SUCCESS ||
                    err == ERROR_MORE_DATA)
                {
                    file.Name = DupStrA(name);
                    file.NameLen = strlen(file.Name);
                    file.Size = CQuadWord(0, 0);
                    FileTimeToLocalFileTime(&time, &file.LastWrite);
                    file.PluginData = (DWORD_PTR) new CPluginData(DupStr(name), 0);
                    dir->AddDir(NULL, file, pluginData);
                }
                else
                {
                    if (!errorReported)
                    {
                        char buf1[1024];
                        char templ[600]; // UTF-8 like the Windows error text put into it (feature 127)
                        LoadStrU8(IDS_ENUMKEY, templ, _countof(templ));
                        SalPrintf(buf1, 1024, templ, SG->GetErrorText(err));
                        MSGBOXEX_PARAMS mbp;
                        memset(&mbp, 0, sizeof(mbp));
                        mbp.HParent = SG->GetMainWindowHWND();
                        mbp.Text = buf1;
                        mbp.Caption = LoadStrU8(IDS_REGEDTERR);
                        mbp.Flags = MSGBOXEX_YESNO | MSGBOXEX_ICONHAND;
                        mbp.CheckBoxText = NULL;
                        mbp.CheckBoxValue = NULL;
                        errorReported = TRUE;
                        if (SG->SalMessageBoxEx(&mbp) != IDYES)
                            break;
                    }
                }
            }

            // enumerate values only if enumerating subkeys succeeded
            if (i >= subKeys)
            {
                time.dwLowDateTime = 0;
                time.dwHighDateTime = 0;
                DWORD type;
                DWORD size;
                BOOL hasDefault = FALSE;
                LPBYTE data = (LPBYTE)malloc(maxValueLen);
                for (i = 0; i < values; i++)
                {
                    nameLen = MAX_KEYNAME;
                    size = maxValueLen;
                    if ((err = RegEnumValueW(openHKey, i, name, &nameLen, 0, &type, data, &size)) == ERROR_SUCCESS)
                    {
                        if (*name == 0)
                        {
                            hasDefault = TRUE;
                            file.Name = DupStrA(LoadStrW(IDS_DEFAULTVALUE)); // UTF-8 like every name given to the panel (feature 124)
                        }
                        else
                        {
                            file.Name = DupStrA(name);
                        }
                        file.NameLen = strlen(file.Name);
                        file.Size = CQuadWord(size, 0);
                        file.LastWrite = time;
                        CPluginData* pd = new CPluginData(DupStr(name), type);
                        file.PluginData = (DWORD_PTR)pd;
                        switch (type)
                        {
                        case REG_MULTI_SZ:
                        {
                            // the strings separated by spaces; the NULs at the end are the end - a
                            // list stored with one NUL showed a trailing space (feature 189)
                            size = 2 * SalMultiSzToLine((WCHAR*)data, size / 2);
                            // continue processing
                        }
                        case REG_EXPAND_SZ:
                        case REG_SZ:
                        {
                            // the preview of the text for the Data column and the information line:
                            // UTF-8 (the panel takes UTF-8; code-page bytes came out as replacement
                            // characters in the information line), at most MAX_DATASIZE bytes with
                            // the terminator; a longer text ends with "..." after a whole character
                            // (feature 124)
                            pd->Allocated = 1;
                            pd->DataSize = 0; // nothing to show until the preview is stored
                            int units = (int)min(size / 2, MAX_DATASIZE);
                            char preview[3 * MAX_DATASIZE + 4];
                            // encoding-check: allow lossy-lenient-at-intake - a preview of a registry value's data (shown in the panel), not a name (255)
                            int len = units > 0 ? WideCharToMultiByte(CP_UTF8, 0, (WCHAR*)data, units, preview, 3 * MAX_DATASIZE, NULL, NULL) : 0;
                            int textLen = 0;
                            while (textLen < len && preview[textLen] != 0)
                                textLen++;
                            BOOL cut = textLen == len && (DWORD)units < size / 2; // more text follows the units taken
                            if (textLen > MAX_DATASIZE - 1)
                                cut = TRUE;
                            if (cut)
                            {
                                int keep = min(textLen, MAX_DATASIZE - 4);
                                while (keep > 0 && (preview[keep] & 0xC0) == 0x80)
                                    keep--; // not inside a character
                                memcpy(preview + keep, "...", 3);
                                textLen = keep + 3;
                            }
                            preview[textLen] = 0;
                            if (textLen > 0)
                            {
                                pd->Data = (DWORD_PTR)malloc(textLen + 1);
                                if (pd->Data != 0)
                                {
                                    memcpy((char*)pd->Data, preview, textLen + 1);
                                    pd->DataSize = (unsigned char)(textLen + 1);
                                }
                            }
                            break;
                        }

                        // feature 192: a number is read only from a value that has its bytes - a
                        // shorter one was read past its data (malloc(maxValueLen)); shown only for
                        // the exact size anyway (fs4.cpp)
                        case REG_DWORD:
                            pd->Data = size >= 4 ? *(DWORD*)data : 0;
                            break;

                        case REG_DWORD_BIG_ENDIAN:
                            pd->Data = size >= 4 ? (DWORD)data[3] | (data[2] << 8) | (data[1] << 16) | (data[0] << 24) : 0;
                            break;

                        case REG_QWORD:
                            if (size >= 8)
                            {
                                pd->Allocated = 1;
                                pd->Data = (DWORD_PTR)malloc(8);
                                if (pd->Data != 0)
                                    memcpy((void*)pd->Data, data, 8);
                            }
                            break;

                        default:
                            if (size > 0)
                            {
                                pd->Allocated = 1;
                                pd->DataSize = (unsigned char)min(size * 3 - 1, MAX_DATASIZE);
                                pd->Data = (DWORD_PTR)malloc(pd->DataSize);
                                PrintHexValue(data, size, (char*)pd->Data, pd->DataSize);
                            }
                        }
                        dir->AddFile(NULL, file, pluginData);
                    }
                    else
                    {
                        if (!errorReported)
                        {
                            char buf1[1024];
                            char templ[600]; // UTF-8 like the Windows error text put into it (feature 127)
                            LoadStrU8(IDS_ENUMKEY, templ, _countof(templ));
                            SalPrintf(buf1, 1024, templ, SG->GetErrorText(err));
                            MSGBOXEX_PARAMS mbp;
                            memset(&mbp, 0, sizeof(mbp));
                            mbp.HParent = SG->GetMainWindowHWND();
                            mbp.Text = buf1;
                            mbp.Caption = LoadStrU8(IDS_REGEDTERR);
                            mbp.Flags = MSGBOXEX_YESNO | MSGBOXEX_ICONHAND;
                            mbp.CheckBoxText = NULL;
                            mbp.CheckBoxValue = NULL;
                            errorReported = TRUE;
                            if (SG->SalMessageBoxEx(&mbp) != IDYES)
                                break;
                        }
                    }
                }
                free(data);
                if (i >= values)
                {
                    if (!hasDefault)
                    {
                        file.Name = DupStrA(LoadStrW(IDS_DEFAULTVALUE)); // UTF-8 like every name given to the panel (feature 124)
                        file.NameLen = strlen(file.Name);
                        file.Size = CQuadWord(0, 0);
                        file.LastWrite = time;
                        file.PluginData = (DWORD_PTR) new CPluginData(NULL, REG_NONE);
                        dir->AddFile(NULL, file, pluginData);
                    }
                    PathError = FALSE; // success
                }
            }
        }
        ClosePanelKey(CurrentKeyName, openHKey);
    }

    if (PathError)
    {
        dir->Clear(pluginData);
        delete pluginData;
        return !errorReported && ErrorL(err, IDS_OPENKEY2, PredefinedHKeys[CurrentKeyRoot].KeyName, CurrentKeyName);
    }

    iconsType = pitFromPlugin;

    // register the new path with the change monitor
    ChangeMonitor.AddPath(CurrentKeyRoot, CurrentKeyName, this);

    return TRUE;
}

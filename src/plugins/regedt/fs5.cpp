// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

// ****************************************************************************
//
// CPluginFSInterface - third part
//
//

BOOL ConfirmOnFileOverwrite, ConfirmOnSystemHiddenFileOverwrite,
    ConfirmOnOverwrite, ConfirmOnCreateTargetPath;

BOOL SafeOpenKey(int root, LPWSTR key, DWORD sam, HKEY& hKey,
                 int errorTitle, LPBOOL skip, LPBOOL skipAll)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE4("SafeOpenKey(%d, , 0x%X, , %d, , )", root, sam, errorTitle); // Petr: call-stack too slow
    while (1)
    {
        int res = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, sam, &hKey);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_OPEN, errorTitle, root, key, skip, skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

BOOL SafeCreateKey(int root, LPWSTR key, LPWSTR className, DWORD sam, HKEY& hKey,
                   int errorTitle, BOOL& skip, BOOL& skipAll)
{
    CALL_STACK_MESSAGE6("SafeCreateKey(%d, , , 0x%X, , %d, %d, %d)", root, sam,
                        errorTitle, skip, skipAll);
    while (1)
    {
        int res = RegCreateKeyExW(PredefinedHKeys[root].HKey, key, 0, className, 0, sam, NULL, &hKey, NULL);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_CREATE, errorTitle, root, key, &skip, &skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

BOOL SafeQueryInfoKey(HKEY hKey, int root, LPWSTR key, LPWSTR className,
                      LPDWORD maxData, FILETIME* time,
                      int errorTitle, BOOL& skip, BOOL& skipAll)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE5("SafeQueryInfoKey(, %d, , , , , %d, %d, %d)", root,
    //                      errorTitle, skip, skipAll);  // Petr: call-stack too slow
    while (1)
    {
        DWORD classSize = MAX_PATH;
        if (className)
            *className = L'\0'; // terminate it proactively
        int res = RegQueryInfoKeyW(hKey, className, &classSize, NULL, NULL, NULL, NULL, NULL, NULL, maxData, NULL, time);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_ACCESS2, errorTitle, root, key, &skip, &skipAll))
                return FALSE;
        }
        else
        {
#ifdef _DEBUG
            if (classSize > 0)
            {
                char keyNameA[MAX_KEYNAME];
                WStrToStr(keyNameA, MAX_KEYNAME, key);
                char classNameA[MAX_PATH];
                if (className)
                    WStrToStr(classNameA, MAX_PATH, className);
                else
                    classNameA[0] = 0;
                TRACE_I("registry key " << keyNameA << " has the class name set to: " << classNameA);
            }
#endif // _DEBUG
            break;
        }
    }
    return TRUE;
}

BOOL SafeEnumValue(HKEY hKey, int root, LPWSTR key, DWORD& index,
                   LPWSTR name, DWORD& type, void* data, DWORD& size,
                   int errorTitle, BOOL& skip, BOOL& skipAll, BOOL& noMoreItems)
{
    //  CALL_STACK_MESSAGE9("SafeEnumValue(, %d, , 0x%X, , 0x%X, , 0x%X, %d, %d, %d, "
    //                      "%d)", root, index, type, size, errorTitle, skip,
    //                      skipAll, noMoreItems);  // Petr: call-stack too slow, simplified for performance + ignoring that it is slow (TRACE_E that generates it annoys me)
    SLOW_CALL_STACK_MESSAGE1("SafeEnumValue()");
    while (1)
    {
        DWORD nameSize = MAX_KEYNAME;
        int res = RegEnumValueW(hKey, index, name, &nameSize, NULL, &type, (LPBYTE)data, &size);
        if (res != ERROR_SUCCESS)
        {
            if (res == ERROR_NO_MORE_ITEMS)
            {
                noMoreItems = TRUE;
                skip = FALSE;
                return FALSE;
            }
            if (!RegOperationError(res, IDS_ACCESS2, errorTitle, root, key, &skip, &skipAll))
            {
                index++;
                noMoreItems = FALSE;
                return FALSE;
            }
        }
        else
            break;
    }
    index++;
    noMoreItems = FALSE;
    return TRUE;
}

BOOL TestValue(HKEY hKey, int root, LPWSTR key, LPWSTR name,
               int sourceRoot, LPWSTR sourceKey, LPWSTR sourceName,
               int errorTitle, LPBOOL skip, LPBOOL skipAllErrors,
               LPBOOL overwriteAll, LPBOOL skipAllOvewrites)
{
    //  CALL_STACK_MESSAGE4("TestValue(, %d, , , %d, , , %d, , , , )", root,
    //                      sourceRoot, errorTitle);  // Petr: call-stack too slow, simplified for performance + ignoring that it is slow (TRACE_E that generates it annoys me)
    SLOW_CALL_STACK_MESSAGE1("TestValue()");
    while (1)
    {
        DWORD type, size;
        int res = RegQueryValueExW(hKey, name, NULL, &type, NULL, &size);
        if (res != ERROR_SUCCESS)
        {
            if (res == ERROR_FILE_NOT_FOUND)
            {
                return TRUE;
            }
            if (!RegOperationError(res, IDS_ACCESS2, errorTitle, root, key, skip, skipAllErrors))
                return FALSE;
        }
        else
        {
            if (overwriteAll && *overwriteAll)
                return TRUE;

            if (skipAllOvewrites && *skipAllOvewrites)
            {
                *skip = TRUE;
                return FALSE;
            }

            // prompt to overwrite (paths shown through the UTF-8 interface, interface 104)
            char fullFSPath[3 * MAX_FULL_KEYNAME];
            char rootName[MAX_PREDEF_KEYNAME]; // predefined HKEY names are ASCII
            char path[3 * MAX_KEYNAME];
            char valueName[3 * MAX_KEYNAME];
            char sourceFullFSPath[3 * MAX_FULL_KEYNAME];
            char sourceRootName[MAX_PREDEF_KEYNAME];
            char sourcePath[3 * MAX_KEYNAME];
            char sourceValueName[3 * MAX_KEYNAME];

            WStrToU8(rootName, MAX_PREDEF_KEYNAME, PredefinedHKeys[root].KeyName);
            WStrToU8(path, sizeof(path), key);
            if (name && name[0] != L'\0')
                WStrToU8(valueName, sizeof(valueName), name);
            else
                LoadStrU8(IDS_DEFAULTVALUE, valueName, sizeof(valueName)); // UTF-8 like the rest of the path (feature 124)
            SalPrintf(fullFSPath, sizeof(fullFSPath), "%s\\%s\\%s", rootName, path, valueName);

            WStrToU8(sourceRootName, MAX_PREDEF_KEYNAME, PredefinedHKeys[sourceRoot].KeyName);
            WStrToU8(sourcePath, sizeof(sourcePath), sourceKey);
            if (sourceName && sourceName[0] != L'\0') // (the test used to look at the target's name)
                WStrToU8(sourceValueName, sizeof(sourceValueName), sourceName);
            else
                LoadStrU8(IDS_DEFAULTVALUE, sourceValueName, sizeof(sourceValueName));
            SalPrintf(sourceFullFSPath, sizeof(sourceFullFSPath), "%s\\%s\\%s", sourceRootName, sourcePath, sourceValueName);

            res = skip ? SG->DialogOverwrite(GetParent(), BUTTONS_YESALLSKIPCANCEL, fullFSPath, "", sourceFullFSPath, "") : SG->DialogOverwrite(GetParent(), BUTTONS_YESNOCANCEL, fullFSPath, "", sourceFullFSPath, "");
            switch (res)
            {
            case DIALOG_ALL:
                *overwriteAll = TRUE;
            case DIALOG_YES:
                return TRUE;
            case DIALOG_SKIPALL:
                *skipAllOvewrites = TRUE;
            case DIALOG_SKIP:
                *skip = TRUE;
                return FALSE;
            default:
                if (skip)
                    *skip = FALSE;
                return FALSE;
            }
        }
    }
    return TRUE;
}

BOOL SafeSetValue(HKEY hKey, int root, LPWSTR key,
                  LPWSTR name, DWORD type, void* data, DWORD size,
                  int errorTitle, LPBOOL skip, LPBOOL skipAll)
{
    //  CALL_STACK_MESSAGE5("SafeSetValue(, %d, , , 0x%X, , 0x%X, %d, , )", root,
    //                      type, size, errorTitle); // Petr: call-stack too slow, simplified for performance + ignoring that it is slow (TRACE_E that generates it annoys me)
    SLOW_CALL_STACK_MESSAGE1("SafeSetValue()");
    while (1)
    {
        int res = RegSetValueExW(hKey, name, 0, type, (LPBYTE)data, size);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_SETVAL2, errorTitle, root, key, skip, skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

BOOL SafeEnumKey(HKEY hKey, int root, LPWSTR key, DWORD& index,
                 LPWSTR name, FILETIME* time,
                 int errorTitle, BOOL& skip, BOOL& skipAll, BOOL& noMoreItems)
{
    //  CALL_STACK_MESSAGE7("SafeEnumKey(, %d, , 0x%X, , , %d, %d, %d, %d)", root,
    //                      index, errorTitle, skip, skipAll, noMoreItems); // Petr: call-stack too slow, simplified for performance + ignoring that it is slow (TRACE_E that generates it annoys me)
    SLOW_CALL_STACK_MESSAGE1("SafeEnumKey()");
    while (1)
    {
        DWORD nameSize = MAX_KEYNAME;
        int res = RegEnumKeyExW(hKey, index, name, &nameSize, NULL, NULL, NULL, time);
        if (res != ERROR_SUCCESS && res != ERROR_MORE_DATA)
        {
            if (res == ERROR_NO_MORE_ITEMS)
            {
                noMoreItems = TRUE;
                skip = FALSE;
                return FALSE;
            }
            if (!RegOperationError(res, IDS_ACCESS2, errorTitle, root, key, &skip, &skipAll))
            {
                index++;
                noMoreItems = FALSE;
                return FALSE;
            }
        }
        else
            break;
    }
    index++;
    noMoreItems = TRUE;
    return TRUE;
}

BOOL SafeDeleteKey(int root, LPWSTR key, int errorTitle, BOOL& skip, BOOL& skipAll)
{
    CALL_STACK_MESSAGE5("SafeDeleteKey(%d, , %d, %d, %d)", root, errorTitle,
                        skip, skipAll);
    while (1)
    {
        int res = RegDeleteKeyW(PredefinedHKeys[root].HKey, key);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_REMOVESOURCE, errorTitle, root, key, &skip, &skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

// feature 390: which halves of HKEY_CLASSES_ROOT (HKLM / HKCU Software\Classes\<key>) hold 'key'.
// Only the key's existence is asked: access denied means the key is there (a missing key answers
// "not found"; the registry has no traverse check), so a half whose key denies listing still holds
// it (review of 390; opening with no access right at all is refused by Windows - measured). Returns
// a Win32 error code; a half without the key is no error; a path that does not fit is refused
// (never cut)
static int GetHkcrHalves(LPCWSTR key, BOOL& machineHeld, BOOL& userHeld)
{
    machineHeld = FALSE;
    userHeld = FALSE;
    WCHAR path[MAX_KEYNAME + 32];
    if (!SalRegJoinClassesPath(path, _countof(path), key))
        return ERROR_FILENAME_EXCED_RANGE;
    HKEY halves[2] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}; // portable: system read (which halves of HKCR hold a key)
    for (int i = 0; i < 2; i++)
    {
        HKEY hKey;
        int err = RegOpenKeyExW(halves[i], path, 0, KEY_ENUMERATE_SUB_KEYS, &hKey);
        if (err == ERROR_FILE_NOT_FOUND)
            continue;
        if (err == ERROR_SUCCESS)
            RegCloseKey(hKey);
        else if (err != ERROR_ACCESS_DENIED)
            return err;
        (i == 0 ? machineHeld : userHeld) = TRUE;
    }
    return ERROR_SUCCESS;
}

static int PredefinedRootIndex(HKEY root)
{
    for (int i = 0; PredefinedHKeys[i].HKey != NULL; i++)
        if (PredefinedHKeys[i].HKey == root)
            return i;
    return -1;
}

// feature 406: the class name of an opened key (MAX_PATH units, as the copy reads it)
static int QueryKeyClass(HKEY hKey, LPWSTR className)
{
    DWORD size = MAX_PATH;
    className[0] = 0;
    return RegQueryInfoKeyW(hKey, className, &size, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
}

// feature 406: does the copy of an HKCR key held by both halves hold all of the machine's half
// 'path' (Software\Classes\<key>)? The merged view the copy read shows, for a value name both halves
// hold, only the user's value, and the user's class name: 'copied' is FALSE when a machine value has a
// user's value of the same name with another type or other bytes (SalRegValueSame), or the machine's
// class name is not empty and not exactly the user's. The halves are compared as they are now (a change
// of the user's half by another program since the copy is not seen). Returns a Win32 error code; every
// error fails closed (the box names the machine's key, also when the user's half could not be read)
static int HkcrMachineHalfCopied(LPCWSTR path, BOOL& copied)
{
    copied = FALSE;
    HKEY machine, user;
    int err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &machine);
    if (err != ERROR_SUCCESS)
        return err;
    err = RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_QUERY_VALUE, &user); // portable: system read (the user's half of an HKCR key)
    if (err != ERROR_SUCCESS)
    {
        RegCloseKey(machine);
        return err;
    }
    WCHAR machineClass[MAX_PATH], userClass[MAX_PATH];
    DWORD maxName = 0, maxData = 0;
    err = RegQueryInfoKeyW(machine, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &maxName, &maxData, NULL, NULL);
    if (err == ERROR_SUCCESS)
        err = QueryKeyClass(machine, machineClass);
    if (err == ERROR_SUCCESS)
        err = QueryKeyClass(user, userClass);
    // review of 406: the reported maximum may be half the real size (the copy doubles it - "Microsoft
    // sometimes returns half the size"), so the buffers start doubled and grow on ERROR_MORE_DATA (the
    // same value read again; a key that keeps growing ends with that error after a few rounds)
    DWORD nameCap = 2 * maxName + 2, dataCap = 2 * maxData + 2;
    LPWSTR name = NULL;
    BYTE *machineData = NULL, *userData = NULL;
    if (err == ERROR_SUCCESS)
    {
        name = (LPWSTR)malloc(nameCap * sizeof(WCHAR));
        machineData = (BYTE*)malloc(dataCap);
        userData = (BYTE*)malloc(dataCap);
        if (name == NULL || machineData == NULL || userData == NULL)
            err = ERROR_NOT_ENOUGH_MEMORY;
    }
    // review of 406: the class names compared exactly - one differing only in letter case is not the
    // class the copy took; an empty machine class holds nothing to lose
    BOOL same = err == ERROR_SUCCESS && (machineClass[0] == 0 || wcscmp(machineClass, userClass) == 0);
    int grown = 0;
    for (DWORD index = 0; err == ERROR_SUCCESS && same;)
    {
        DWORD nameSize = nameCap, machineSize = dataCap, machineType;
        err = RegEnumValueW(machine, index, name, &nameSize, NULL, &machineType, machineData, &machineSize);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err == ERROR_MORE_DATA && grown < 8 && dataCap < 0x10000000 && nameCap < 0x100000)
        {
            grown++;
            DWORD newNameCap = 2 * nameCap;
            DWORD newDataCap = max(2 * dataCap, machineSize + 2);
            LPWSTR newName = (LPWSTR)realloc(name, newNameCap * sizeof(WCHAR));
            if (newName != NULL)
                name = newName;
            BYTE* newMachine = (BYTE*)realloc(machineData, newDataCap);
            if (newMachine != NULL)
                machineData = newMachine;
            BYTE* newUser = (BYTE*)realloc(userData, newDataCap);
            if (newUser != NULL)
                userData = newUser;
            if (newName == NULL || newMachine == NULL || newUser == NULL)
                err = ERROR_NOT_ENOUGH_MEMORY;
            else
            {
                nameCap = newNameCap;
                dataCap = newDataCap;
                err = ERROR_SUCCESS;
            }
            continue; // the same value again
        }
        if (err != ERROR_SUCCESS)
            break;
        index++;
        DWORD userSize = dataCap, userType;
        int uerr = RegQueryValueExW(user, name, NULL, &userType, userData, &userSize);
        if (uerr == ERROR_FILE_NOT_FOUND)
            continue; // the merged view showed the machine's value: copied
        if (uerr == ERROR_MORE_DATA)
            same = FALSE; // the user's value is larger: another value
        else if (uerr != ERROR_SUCCESS)
            err = uerr;
        else
            same = SalRegValueSame(machineType, machineData, machineSize, userType, userData, userSize);
    }
    if (name != NULL)
        free(name);
    if (machineData != NULL)
        free(machineData);
    if (userData != NULL)
        free(userData);
    RegCloseKey(user);
    RegCloseKey(machine);
    copied = err == ERROR_SUCCESS && same;
    return err;
}

// feature 390: deletes the source key 'key' of HKEY_CLASSES_ROOT in the one half that held it before
// the copy, by its real path - never through the merged view, which reaches the user's half first
// (the copy just made when the target was the user's Classes key). Errors in the existing
// IDS_REMOVESOURCE box naming the real key (the HKCR name when the real one would not fit the box).
// Feature 406: 'checkCopied' (the machine's half of a key held by both halves) refuses the delete
// with ERROR_NOT_SUPPORTED while the machine's half holds what the copy did not take (Retry checks
// again; a read error is shown the same way - fails closed)
static BOOL SafeDeleteHkcrHalf(int hkcrRoot, LPWSTR key, CSalHkcrDeleteHalf half, int errorTitle,
                               BOOL& skip, BOOL& skipAll, BOOL checkCopied = FALSE)
{
    HKEY root = half == SAL_HKCR_DELETE_MACHINE ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER; // portable: the user's own registry edit (an HKCR key's half deleted on the user's request)
    int rootIndex = PredefinedRootIndex(root);
    WCHAR path[MAX_KEYNAME + 32];
    BOOL joined = SalRegJoinClassesPath(path, _countof(path), key);
    BOOL named = joined && rootIndex >= 0 && wcslen(path) < MAX_KEYNAME;
    while (1)
    {
        int res = joined && rootIndex >= 0 ? ERROR_SUCCESS : ERROR_FILENAME_EXCED_RANGE;
        if (res == ERROR_SUCCESS && checkCopied)
        {
            BOOL copied;
            res = HkcrMachineHalfCopied(path, copied);
            if (res == ERROR_SUCCESS && !copied)
                res = ERROR_NOT_SUPPORTED;
        }
        if (res == ERROR_SUCCESS)
            res = RegDeleteKeyW(root, path);
        if (res == ERROR_SUCCESS)
            return TRUE;
        if (!RegOperationError(res, IDS_REMOVESOURCE, errorTitle, named ? rootIndex : hkcrRoot,
                               named ? path : key, &skip, &skipAll))
            return FALSE;
    }
}

// feature 296: the key the user copies or moves (read, and deleted at the end of a Move) - the
// recursion appends to its own path buffer, so the path is a copy; its identities are read the
// first time a registry link stands in the target tree
struct CRegCopyTop
{
    int Root;
    LPWSTR Key; // malloc'd
    BOOL HaveIds;
    CSalRegKeyIds Ids;
    CRegWalkChain* Walk;    // feature 391: the source keys the copy is inside
    BOOL WalkStarted;       // the operation's own key entered into Walk
    CRegWalkChain* Writing; // review of 391: the target keys the copy is writing now (one per level)
};

// review of 391: the identity of the target key just created ('hKey') added to the chain of keys being
// written - best effort (unknown = not added, the check weaker, never a wrong refusal); kept out of
// the recursion's frame (its buffer is 2.5 KB)
static __declspec(noinline) BOOL AddWritingRegKeyId(CRegWalkChain& writing, HKEY hKey);

// "Can't copy (move) a key to itself." naming the full source key 'root'\'key' (feature 296's box, OK
// skips the key, Cancel stops); always FALSE, 'skip' tells the answers apart
static BOOL RefuseCopyIntoItself(int root, LPCWSTR key, BOOL move, int errorTitle, BOOL& skip)
{
    // the full name of the source key, whole (feature 129)
    char* message = NULL;
    size_t rootLen = wcslen(PredefinedHKeys[root].KeyName), keyLen = wcslen(key);
    LPWSTR fullName = (LPWSTR)malloc((rootLen + 1 + keyLen + 1) * sizeof(WCHAR));
    if (fullName != NULL)
    {
        memcpy(fullName, PredefinedHKeys[root].KeyName, rootLen * sizeof(WCHAR));
        fullName[rootLen] = L'\\';
        memcpy(fullName + rootLen + 1, key, (keyLen + 1) * sizeof(WCHAR));
        message = FormatWideU8(move ? IDS_CANTMOVETOITSELF2 : IDS_CANTCOPYTOITSELF2, fullName);
        free(fullName);
    }
    skip = message != NULL &&
           SG->SalMessageBox(GetParent(), message, LoadStrU8(errorTitle), MB_OKCANCEL) == IDOK; // OK skips the key
    if (message != NULL)
        free(message);
    else
        Error(IDS_LOWMEM);
    return FALSE;
}

static BOOL SafeCheckTargetLink(int targetRoot, LPWSTR target, int sourceRoot, LPWSTR source,
                                CRegCopyTop& top, BOOL& refuse, int errorTitle, BOOL& skip, BOOL& skipAll);
static int RegKeyIsLink(int root, LPCWSTR key, BOOL& isLink);

// review 2 of 406: feature 297's link test of a Move source opens the key through HKEY_CLASSES_ROOT,
// which for a key held by both halves reaches the user's half only; the machine's half, deleted later
// by its real path, would be followed if it is a link and the key it points at deleted - a key the user
// never selected. So the machine's half is tested too, before anything of the key is copied: a link is
// refused like 297's (the existing IDS_REMOVESOURCE box + ERROR_NOT_SUPPORTED naming it; Retry tests
// again, Skip keeps the key), another error is the open-error box (fails closed), a machine half gone
// meanwhile is no link (the delete reports it). FALSE = do not go on with this key. Kept out of the
// recursion's frame (the joined path)
static __declspec(noinline) BOOL SafeHkcrMachineHalfNoLink(int hkcrRoot, LPWSTR key, int errorTitle, BOOL& skip, BOOL& skipAll)
{
    int machineRoot = PredefinedRootIndex(HKEY_LOCAL_MACHINE);
    WCHAR path[MAX_KEYNAME + 32];
    BOOL joined = machineRoot >= 0 && SalRegJoinClassesPath(path, _countof(path), key);
    BOOL named = joined && wcslen(path) < MAX_KEYNAME;
    while (1)
    {
        BOOL isLink = FALSE;
        int err = joined ? RegKeyIsLink(machineRoot, path, isLink) : ERROR_FILENAME_EXCED_RANGE;
        if (err == ERROR_FILE_NOT_FOUND || (err == ERROR_SUCCESS && !isLink))
            return TRUE;
        int what = IDS_OPEN;
        if (err == ERROR_SUCCESS)
        {
            err = ERROR_NOT_SUPPORTED;
            what = IDS_REMOVESOURCE;
        }
        if (!RegOperationError(err, what, errorTitle, named ? machineRoot : hkcrRoot, named ? path : key, &skip, &skipAll))
            return FALSE; // Retry tests again
    }
}

static BOOL CopyOrMoveKeyRec(int sourceRoot, LPWSTR source, int targetRoot, LPWSTR target,
                             BOOL move, BOOL& skip,
                             BOOL& skipAllErrors, BOOL& skipAllLongNames,
                             BOOL& skipAllOverwrites, BOOL& overwriteAll,
                             BOOL& skipAllClassNames, LPWSTR nameBuffer,
                             TIndirectArray<WCHAR>& stack, CRegCopyTop& operation)
{
    //  CALL_STACK_MESSAGE10("CopyOrMoveKey(%d, , %d, , %d, %d, %d, %d, %d, %d, %d, , )",
    //                       sourceRoot, targetRoot, move, skip, skipAllErrors,
    //                       skipAllLongNames, skipAllOverwrites, overwriteAll,
    //                       skipAllClassNames); // Petr: call-stack too slow, simplified for performance
    CALL_STACK_MESSAGE1("CopyOrMoveKey()");
    // check for user cancellation
    if (TestForCancel())
        return skip = FALSE;

    HKEY sourceHKey, targetHKey;
    int errorTitle = move ? IDS_MOVEKEY : IDS_COPYKEY;

    // feature 297: a Move of a registry link (by name) would copy the key it points at and then
    // delete that key, leaving the link - a key the user never selected; such a key is refused before
    // anything of it is read or written (Skip keeps it, and so its parents, in the source)
    if (move)
    {
        while (1)
        {
            BOOL isLink;
            if (!SafeRegKeyIsLink(sourceRoot, source, isLink, errorTitle, skip, skipAllErrors))
                return FALSE;
            if (!isLink)
                break;
            if (!RegOperationError(ERROR_NOT_SUPPORTED, IDS_REMOVESOURCE, errorTitle, sourceRoot, source, &skip, &skipAllErrors))
                return FALSE; // Retry checks again
        }
    }

    // feature 390: a Move of an HKCR key - which halves hold it, read before this key is copied: the
    // copy may create the user's half of this very path (target HKCU\Software\Classes\), and the
    // delete through HKCR would then reach that copy instead of the source (a silent no-op)
    CSalHkcrDeleteHalf deleteHalf = SAL_HKCR_DELETE_VIEW;
    if (move && PredefinedHKeys[sourceRoot].HKey == HKEY_CLASSES_ROOT && *source != 0)
    {
        while (1)
        {
            BOOL machineHeld, userHeld;
            int err = GetHkcrHalves(source, machineHeld, userHeld);
            if (err == ERROR_SUCCESS)
            {
                deleteHalf = SalRegHkcrDeleteHalf(machineHeld, userHeld);
                break;
            }
            if (!RegOperationError(err, IDS_OPEN, errorTitle, sourceRoot, source, &skip, &skipAllErrors))
                return FALSE; // nothing of this key copied or deleted (fails closed); Retry reads again
        }
        if (deleteHalf == SAL_HKCR_DELETE_BOTH && !SafeHkcrMachineHalfNoLink(sourceRoot, source, errorTitle, skip, skipAllErrors))
            return FALSE; // review 2 of 406: the machine's half is a link - nothing of this key copied
    }

    // open the source key
    if (!SafeOpenKey(sourceRoot, source, KEY_READ, sourceHKey,
                     errorTitle, &skip, &skipAllErrors))
        return FALSE;

    // feature 391: the source key was opened by name, which follows a registry link - a link to the
    // copied key, to a key above it, or a cycle of links would copy the same tree again and again
    // (a chain ~28 keys deep until Windows stops following links); such a key is refused before
    // anything of it is written. The level is left on every return below
    CRegWalkLevel walkLevel(*operation.Walk);
    if (!operation.WalkStarted)
    {
        operation.WalkStarted = TRUE;
        if (!RegWalkEnterTop(*operation.Walk, sourceHKey, sourceRoot, source))
        {
            RegCloseKey(sourceHKey);
            skip = FALSE;
            return Error(IDS_LOWMEM);
        }
    }
    else
    {
        while (1)
        {
            BOOL leadsBack;
            int err = RegWalkEnter(*operation.Walk, sourceHKey, operation.Writing, leadsBack);
            if (err == ERROR_SUCCESS)
            {
                if (!leadsBack)
                    break;
                RegCloseKey(sourceHKey);
                return RefuseCopyIntoItself(sourceRoot, source, move, errorTitle, skip);
            }
            if (!RegOperationError(err, IDS_OPEN, errorTitle, sourceRoot, source, &skip, &skipAllErrors))
            {
                RegCloseKey(sourceHKey);
                return FALSE; // nothing of this key copied (fails closed); Retry reads the identity again
            }
        }
    }

    // load the class name and maximum data size
    DWORD maxData;
    WCHAR sourceClassName[MAX_PATH];
    if (!SafeQueryInfoKey(sourceHKey, sourceRoot, source, sourceClassName,
                          &maxData, NULL, errorTitle, skip, skipAllErrors))
    {
        RegCloseKey(sourceHKey);
        return FALSE;
    }

    // Microsoft sometimes returns half the size (observed on MULTI_SZ in
    // key HKEY_LOCAL_MACHINE\SYSTEM\ControlSet002\Services\NetBT\Linkage
    maxData *= 2;

    // feature 296: creating the target key by name follows a registry link standing there - into
    // the source when it points into it (a Move then deleted what was written there), and through a
    // dangling link it creates the link's target; such a key is refused before anything is written
    BOOL refuse;
    if (!SafeCheckTargetLink(targetRoot, target, sourceRoot, source, operation, refuse, errorTitle, skip, skipAllErrors))
    {
        RegCloseKey(sourceHKey);
        return FALSE;
    }
    if (refuse)
    {
        RegCloseKey(sourceHKey);
        return RefuseCopyIntoItself(sourceRoot, source, move, errorTitle, skip);
    }

    // create the target key
    if (!SafeCreateKey(targetRoot, target, sourceClassName, KEY_WRITE | KEY_READ, targetHKey,
                       errorTitle, skip, skipAllErrors))
    {
        RegCloseKey(sourceHKey);
        return FALSE;
    }

    // review of 391: a link in the source may lead to a key holding a key the copy is writing now (a
    // link to the target's parent): the walk would copy its own output again and again. Every source
    // key below this one is checked against the target keys being written (a link to any other key of
    // the target - a key already written, a key that was there - is followed as before)
    CRegWalkLevel writingLevel(*operation.Writing);
    if (!AddWritingRegKeyId(*operation.Writing, targetHKey))
    {
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        skip = FALSE;
        return Error(IDS_LOWMEM);
    }

    // verify that the new key has the same class name
    if (!skipAllClassNames)
    {
        // feature 287: the class name of the TARGET key (an existing key keeps its own; it was read
        // from the source key again, so the two always compared equal and the question never came)
        WCHAR targetClassName[MAX_PATH];
        if (!SafeQueryInfoKey(targetHKey, targetRoot, target, targetClassName, NULL, NULL, errorTitle, skip, skipAllErrors))
        {
            RegCloseKey(sourceHKey);
            RegCloseKey(targetHKey);
            return FALSE;
        }

        if (CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                           sourceClassName, -1,
                           targetClassName, -1) != CSTR_EQUAL)
        {
            // the key's name as UTF-8, whole (feature 129: "%ls" in a narrow printf gave nothing for
            // a name with a letter above U+00FF)
            char* fileName = FormatWideU8("%ls\\%ls", PredefinedHKeys[sourceRoot].KeyName, source);
            int answer = SG->DialogQuestion(GetParent(), BUTTONS_YESALLCANCEL, fileName != NULL ? fileName : "", LoadStrU8(IDS_COPYCLASSNAME), LoadStrU8(IDS_WARNING));
            if (fileName != NULL)
                free(fileName);
            switch (answer)
            {
            case DIALOG_ALL:
                skipAllClassNames = TRUE;
            case DIALOG_YES:
                break;

            default:
                skip = FALSE;
                RegCloseKey(sourceHKey);
                RegCloseKey(targetHKey);
                return FALSE;
            }
        }
    }

    // copy the key contents - values first
    void* data = malloc(maxData);
    if (!data)
    {
        skip = FALSE;
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return Error(IDS_LOWMEM);
    }

    DWORD index = 0;
    LPWSTR name = nameBuffer;
    DWORD type, size;
    BOOL noMore;
    BOOL someFileSkipped = FALSE;
    BOOL success;

    while (1)
    {
        success =
            SafeEnumValue(sourceHKey, sourceRoot, source, index,
                          name, type, data, size = maxData,
                          errorTitle, skip, skipAllErrors, noMore) &&
            TestValue(targetHKey, targetRoot, target, name,
                      sourceRoot, source, name,
                      errorTitle, &skip, &skipAllErrors,
                      &overwriteAll, &skipAllOverwrites) &&
            SafeSetValue(targetHKey, targetRoot, target, name,
                         type, data, size, errorTitle, &skip, &skipAllErrors);

        if (!success)
        {
            if (skip)
            {
                someFileSkipped = TRUE;
                skip = FALSE;
            }
            else
                break;
        }

        // check for user cancellation
        if (TestForCancel())
            break;
    }

    free(data);

    if (!noMore)
    {
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return skip = FALSE;
    }

    // copy the subkeys recursively as well

    // first enumerate all keys onto the stack
    int sourceLen = (int)wcslen(source), targetLen = (int)wcslen(target);
    LPWSTR sourceSubkey = source + sourceLen, targetSubkey = target + targetLen;
    *sourceSubkey++ = L'\\';
    *targetSubkey++ = L'\\';
    int maxSubkey = min(MAX_KEYNAME - sourceLen - 2, MAX_KEYNAME - targetLen - 2);
    index = 0;
    int top = stack.Count; // store a pointer to the top of the stack
    while (1)
    {
        if (SafeEnumKey(sourceHKey, sourceRoot, source, index, name, NULL,
                        errorTitle, skip, skipAllErrors, noMore))
        {
            int nameLen = (int)wcslen(name);
            if (nameLen > maxSubkey)
            {
                if (skipAllLongNames)
                {
                    someFileSkipped = TRUE;
                    continue;
                }

                char nameA[3 * MAX_KEYNAME]; // UTF-8 name shown in the error dialog
                WStrToU8(nameA, sizeof(nameA), name);

                int res = SG->DialogError(GetParent(), BUTTONS_SKIPCANCEL, nameA, LoadStrU8(IDS_LONGNAME), LoadStrU8(errorTitle));
                switch (res)
                {
                case DIALOG_SKIPALL:
                    skipAllLongNames = TRUE;
                case DIALOG_SKIP:
                    someFileSkipped = TRUE;
                    continue;

                default:
                    skip = FALSE;
                    RegCloseKey(sourceHKey);
                    RegCloseKey(targetHKey);
                    return FALSE; // DIALOG_CANCEL
                }
            }

            LPWSTR ptr = new WCHAR[nameLen + 1];
            if (!ptr || stack.Add(ptr) == ULONG_MAX)
            {
                if (ptr)
                    delete[] ptr;
                skip = FALSE;
                RegCloseKey(sourceHKey);
                RegCloseKey(targetHKey);
                return Error(IDS_LOWMEM);
            }
            wcscpy(ptr, name);
        }
        else
        {
            if (skip)
            {
                someFileSkipped = TRUE;
                skip = FALSE;
            }
            else
                break;
        }

        // check for user cancellation
        if (TestForCancel())
            break;
    }

    if (!noMore)
    {
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return skip = FALSE;
    }

    // copy the keys stored on the stack
    int i;
    for (i = stack.Count - 1; i >= top; i--)
    {
        wcscpy(sourceSubkey, stack[i]);
        wcscpy(targetSubkey, stack[i]);

        if (!CopyOrMoveKeyRec(sourceRoot, source, targetRoot, target, move,
                              skip, skipAllErrors, skipAllLongNames,
                              skipAllOverwrites, overwriteAll,
                              skipAllClassNames, nameBuffer, stack, operation))
        {
            if (skip)
                someFileSkipped = TRUE;
            else
            {
                RegCloseKey(sourceHKey);
                RegCloseKey(targetHKey);
                return FALSE;
            }
        }
        stack.Delete(i);
    }

    *--sourceSubkey = L'\0';
    *--targetSubkey = L'\0';

    RegCloseKey(sourceHKey);
    RegCloseKey(targetHKey);

    if (someFileSkipped)
    {
        skip = TRUE;
        return FALSE;
    }

    if (move)
    {
        // feature 406: held by both halves - a delete through HKCR removes only the user's half (the
        // machine's stayed after a "successful" Move): the machine's half first, only when the copy
        // holds all of it, then the user's; when the machine's fails nothing of the key is deleted
        if (deleteHalf == SAL_HKCR_DELETE_BOTH)
        {
            if (!SafeDeleteHkcrHalf(sourceRoot, source, SAL_HKCR_DELETE_MACHINE, errorTitle, skip, skipAllErrors, TRUE))
                return FALSE;
            return SafeDeleteHkcrHalf(sourceRoot, source, SAL_HKCR_DELETE_USER, errorTitle, skip, skipAllErrors);
        }
        if (deleteHalf != SAL_HKCR_DELETE_VIEW) // feature 390: the half that was copied, by its real path
            return SafeDeleteHkcrHalf(sourceRoot, source, deleteHalf, errorTitle, skip, skipAllErrors);
        return SafeDeleteKey(sourceRoot, source, errorTitle, skip, skipAllErrors);
    }

    return TRUE;
}

BOOL SafeQueryValue(HKEY hKey, int root, LPWSTR key, LPWSTR value,
                    DWORD& type, void* data, DWORD& size,
                    int errorTitle, LPBOOL skip, LPBOOL skipAll)
{
    CALL_STACK_MESSAGE5("SafeQueryValue(, %d, , , 0x%X, , 0x%X, %d, , )", root,
                        type, size, errorTitle);
    while (1)
    {
        int res = RegQueryValueExW(hKey, value, NULL, &type, (LPBYTE)data, &size);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_ACCESS2, errorTitle, root, key, skip, skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

BOOL SafeDeleteValue(HKEY hKey, int root, LPWSTR key, LPWSTR value,
                     int errorTitle, LPBOOL skip, LPBOOL skipAll)
{
    CALL_STACK_MESSAGE3("SafeDeleteValue(, %d, , , %d, , )", root, errorTitle);
    while (1)
    {
        int res = RegDeleteValueW(hKey, value);
        if (res != ERROR_SUCCESS)
        {
            if (!RegOperationError(res, IDS_REMOVESOURCE2, errorTitle, root, key, skip, skipAll))
                return FALSE;
        }
        else
            break;
    }
    return TRUE;
}

BOOL CopyOrMoveValue(int sourceRoot, LPWSTR sourcePath, LPWSTR sourceName,
                     int targetRoot, LPWSTR targetPath, LPWSTR targetName,
                     BOOL move, LPBOOL skip,
                     LPBOOL skipAllErrors, LPBOOL skipAllOverwrites, LPBOOL overwriteAll)
{
    CALL_STACK_MESSAGE4("CopyOrMoveValue(%d, , , %d, , , %d, , , , )",
                        sourceRoot, targetRoot, move);
    HKEY sourceHKey, targetHKey;
    int errorTitle = move ? IDS_MOVEVALUE : IDS_COPYVALUE;

    // open the source key
    if (!SafeOpenKey(sourceRoot, sourcePath, KEY_READ | (move ? KEY_WRITE : 0), sourceHKey,
                     errorTitle, skip, skipAllErrors))
        return FALSE;

    // open the target key
    if (!SafeOpenKey(targetRoot, targetPath, KEY_READ | KEY_WRITE, targetHKey,
                     errorTitle, skip, skipAllErrors))
    {
        RegCloseKey(sourceHKey);
        return FALSE;
    }

    // test whether overwriting is possible
    if (!TestValue(targetHKey, targetRoot, targetPath, targetName,
                   sourceRoot, sourcePath, sourceName,
                   errorTitle, skip, skipAllErrors, overwriteAll, skipAllOverwrites))
    {
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return FALSE;
    }

    // read the value size
    DWORD size = 0, type;
    if (!SafeQueryValue(sourceHKey, sourceRoot, sourcePath, sourceName, type, NULL, size,
                        errorTitle, skip, skipAllErrors))
    {
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return FALSE;
    }

    // read the value
    void* data = malloc(size);
    if (!data)
    {
        skip = FALSE;
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return Error(IDS_LOWMEM);
    }

    if (!SafeQueryValue(sourceHKey, sourceRoot, sourcePath, sourceName, type, data, size,
                        errorTitle, skip, skipAllErrors))
    {
        free(data);
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return FALSE;
    }

    // set the value
    if (!SafeSetValue(targetHKey, targetRoot, targetPath, targetName, type, data, size,
                      errorTitle, skip, skipAllErrors))
    {
        free(data);
        RegCloseKey(sourceHKey);
        RegCloseKey(targetHKey);
        return FALSE;
    }

    free(data);
    RegCloseKey(targetHKey);

    // for a move delete the value in the source key
    BOOL ret = move ? SafeDeleteValue(sourceHKey, sourceRoot, sourcePath, sourceName,
                                      errorTitle, skip, skipAllErrors)
                    : TRUE;

    RegCloseKey(sourceHKey);

    return ret;
}

BOOL CreateTargetPath(int root, LPWSTR key, int errorTitle)
{
    CALL_STACK_MESSAGE3("CreateTargetPath(%d, , %d)", root, errorTitle);
    WCHAR targetPath[MAX_FULL_KEYNAME]; // feature 528: 'key' is a part of a typed path of this size
    targetPath[0] = 0;
    int i = 0, j;
    while (key[i] != L'\0')
    {
        j = (int)wcscspn(key + i + 1, L"\\") + 1;
        memcpy(targetPath + i, key + i, j * 2);
        i += j;
        targetPath[i] = L'\0';

        int err;
        HKEY hKey;
        if ((err = RegCreateKeyExW(PredefinedHKeys[root].HKey, targetPath, 0, NULL, 0, KEY_READ, NULL, &hKey, NULL)) != ERROR_SUCCESS)
        {
            return !ErrorL(err, IDS_CREATE, PredefinedHKeys[root].KeyName, targetPath);
        }
        else
            RegCloseKey(hKey);
    }
    return TRUE;
}

int ExpandPluralFilesDirs(LPWSTR buffer, int bufferSize, int files, int dirs,
                          int panel, BOOL focused, BOOL copy)
{
    CALL_STACK_MESSAGE7("ExpandPluralFilesDirs(, %d, %d, %d, %d, %d, %d)",
                        bufferSize, files, dirs, panel, focused, copy);
    char formatA[200];
    WCHAR formatW[200];
    LPWSTR copyOrMove = LoadStrW(copy ? IDS_COPY : IDS_MOVE);

    if (files > 0 && dirs > 0)
    {
        CQuadWord parametersArray[] = {CQuadWord(files, 0), CQuadWord(dirs, 0)};
        SG->ExpandPluralString(formatA, 200, LoadStrU8(IDS_COPYORMOVE5), 2, parametersArray);
        StrToWStr(formatW, 200, formatA);
        return SalPrintfW(buffer, bufferSize, formatW, copyOrMove, files, dirs);
    }
    if (files == 1 || dirs == 1)
    {
        int index = 0;
        const CFileData* f;
        BOOL isDir;
        if (focused)
            f = SG->GetPanelFocusedItem(panel, &isDir);
        else
            f = SG->GetPanelSelectedItem(panel, &index, &isDir);
        CPluginData* pd = (CPluginData*)f->PluginData;

        return SalPrintfW(buffer, bufferSize, LoadStrW(files == 1 ? IDS_COPYORMOVE1 : IDS_COPYORMOVE2),
                          copyOrMove, pd->Name == NULL ? LoadStrW(IDS_DEFAULTVALUE) : pd->Name);
    }
    CQuadWord param = CQuadWord(files + dirs, 0);
    SG->ExpandPluralString(formatA, 200, LoadStrU8(files ? IDS_COPYORMOVE3 : IDS_COPYORMOVE4), 1, &param);
    StrToWStr(formatW, 200, formatA);
    return SalPrintfW(buffer, bufferSize, formatW, copyOrMove, files + dirs);
}

// feature 292: the identity of a registry key - the full internal name the registry reports for the
// opened key (\REGISTRY\USER\<SID>\...), the same for every root name and link of one key; see
// src/common/salregkeyid.h. Returns a Win32 error code.
// feature 391: the identity of the opened key 'hKey' into 'name' (SAL_REGKEYID_MAX units); see
// AddOpenedRegKeyId
static int GetOpenedRegKeyId(HKEY hKey, WCHAR* name)
{
    typedef LONG(NTAPI * FNtQueryKey)(HANDLE, int, PVOID, ULONG, PULONG);
    typedef ULONG(NTAPI * FRtlNtStatusToDosError)(LONG);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    FNtQueryKey queryKey = ntdll != NULL ? (FNtQueryKey)GetProcAddress(ntdll, "NtQueryKey") : NULL;
    if (queryKey == NULL)
        return ERROR_PROC_NOT_FOUND;
    // KEY_NAME_INFORMATION: ULONG NameLength (bytes), WCHAR Name[] (not terminated)
    ULONG buf[(sizeof(ULONG) + SAL_REGKEYID_MAX * sizeof(WCHAR)) / sizeof(ULONG) + 1];
    ULONG got = 0;
    LONG status = queryKey(hKey, 3 /* KeyNameInformation */, buf, sizeof(buf), &got);
    if (status < 0)
    {
        if (status == (LONG)0x80000005 /* STATUS_BUFFER_OVERFLOW */ || status == (LONG)0xC0000023 /* STATUS_BUFFER_TOO_SMALL */)
            return ERROR_FILENAME_EXCED_RANGE; // never a cut identity
        FRtlNtStatusToDosError toDos = (FRtlNtStatusToDosError)GetProcAddress(ntdll, "RtlNtStatusToDosError");
        int err = toDos != NULL ? (int)toDos(status) : ERROR_INVALID_FUNCTION;
        return err != ERROR_SUCCESS ? err : ERROR_INVALID_FUNCTION;
    }
    ULONG units = buf[0] / sizeof(WCHAR);
    if (units == 0)
        return ERROR_INVALID_DATA;
    if (units >= SAL_REGKEYID_MAX)
        return ERROR_FILENAME_EXCED_RANGE;
    memcpy(name, buf + 1, units * sizeof(WCHAR));
    name[units] = 0;
    return ERROR_SUCCESS;
}

static int AddOpenedRegKeyId(HKEY hKey, CSalRegKeyIds& ids)
{
    WCHAR name[SAL_REGKEYID_MAX];
    int err = GetOpenedRegKeyId(hKey, name);
    if (err != ERROR_SUCCESS)
        return err;
    return SalRegKeyIdsAdd(ids, name, NULL) ? ERROR_SUCCESS : ERROR_FILENAME_EXCED_RANGE;
}

// feature 297: is the key 'hLink' - 'root'\'key' opened as a link (REG_OPTION_OPEN_LINK) - a
// registry link (created with REG_OPTION_CREATE_LINK)? Told by what the key is, not by its values (a
// plain key may hold a value SymbolicLinkValue of type REG_LINK, and reading values needs a right a
// delete does not - review of 297): the key opened by name, links followed, is another key, or no
// key at all (a dangling link, a link without its value). Only KEY_ENUMERATE_SUB_KEYS is asked,
// which deleting or copying the key needs anyway. Returns a Win32 error code; 'isLink' is valid with
// ERROR_SUCCESS
static int OpenedRegKeyIsLink(HKEY hLink, int root, LPCWSTR key, BOOL& isLink)
{
    isLink = FALSE;
    HKEY hKey;
    int err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, KEY_ENUMERATE_SUB_KEYS, &hKey);
    if (err == ERROR_FILE_NOT_FOUND)
    {
        isLink = TRUE; // the name stands only as a link
        return ERROR_SUCCESS;
    }
    if (err != ERROR_SUCCESS)
        return err;
    struct CLinkIds
    {
        CSalRegKeyIds Link, Followed;
    };
    CLinkIds* ids = (CLinkIds*)malloc(sizeof(CLinkIds));
    if (ids == NULL)
        err = ERROR_NOT_ENOUGH_MEMORY;
    else
    {
        ids->Link.Count = 0;
        ids->Followed.Count = 0;
        err = AddOpenedRegKeyId(hLink, ids->Link);
        if (err == ERROR_SUCCESS)
            err = AddOpenedRegKeyId(hKey, ids->Followed);
        if (err == ERROR_SUCCESS)
            isLink = !SalRegKeyIdsAnySame(ids->Link, ids->Followed);
        free(ids);
    }
    RegCloseKey(hKey);
    return err;
}

// feature 297 (the test of 296): is 'root'\'key' a registry link? Only the last element is opened
// as a link. Returns a Win32 error code (ERROR_FILE_NOT_FOUND = no such key); 'isLink' is TRUE only
// with ERROR_SUCCESS
static int RegKeyIsLink(int root, LPCWSTR key, BOOL& isLink)
{
    isLink = FALSE;
    if (*key == 0)
        return ERROR_SUCCESS; // a root itself is no link (and its handle cannot be asked, 292)
    HKEY hLink;
    int err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, REG_OPTION_OPEN_LINK, KEY_ENUMERATE_SUB_KEYS, &hLink);
    if (err != ERROR_SUCCESS)
        return err;
    err = OpenedRegKeyIsLink(hLink, root, key, isLink);
    RegCloseKey(hLink);
    return err;
}

// feature 297: RegKeyIsLink with the existing open-error box (Retry / Skip / Skip All / Cancel); a
// key that does not exist is no link and no error here (the caller's own open reports it). FALSE =
// do not go on with this key ('skip' tells Skip from Cancel)
BOOL SafeRegKeyIsLink(int root, LPWSTR key, BOOL& isLink, int errorTitle, BOOL& skip, BOOL& skipAll)
{
    while (1)
    {
        int err = RegKeyIsLink(root, key, isLink);
        if (err == ERROR_SUCCESS || err == ERROR_FILE_NOT_FOUND)
            return TRUE;
        if (!RegOperationError(err, IDS_OPEN, errorTitle, root, key, &skip, &skipAll))
            return FALSE;
    }
}

// feature 297: removes the registry link 'root'\'key' itself - never the key it points at (deleting
// a link by name, RegDeleteKey, deletes its target and leaves the link). Opened as a link, checked
// again on that handle to be a link, deleted with NtDeleteKey; errors in the existing delete-error
// box (Retry repeats the whole sequence). FALSE = not removed ('skip' tells Skip from Cancel)
BOOL SafeDeleteRegLink(int root, LPWSTR key, int errorTitle, BOOL& skip, BOOL& skipAll)
{
    typedef LONG(NTAPI * FNtDeleteKey)(HANDLE);
    typedef ULONG(NTAPI * FRtlNtStatusToDosError)(LONG);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    FNtDeleteKey deleteKey = ntdll != NULL ? (FNtDeleteKey)GetProcAddress(ntdll, "NtDeleteKey") : NULL;
    FRtlNtStatusToDosError toDos = ntdll != NULL ? (FRtlNtStatusToDosError)GetProcAddress(ntdll, "RtlNtStatusToDosError") : NULL;
    while (1)
    {
        int err = ERROR_PROC_NOT_FOUND;
        if (deleteKey != NULL)
        {
            HKEY hKey;
            err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, REG_OPTION_OPEN_LINK, DELETE | KEY_ENUMERATE_SUB_KEYS, &hKey);
            if (err == ERROR_SUCCESS)
            {
                BOOL isLink;
                err = OpenedRegKeyIsLink(hKey, root, key, isLink);
                if (err == ERROR_SUCCESS && !isLink)
                    err = ERROR_NOT_SUPPORTED; // no longer a link: never delete it here
                if (err == ERROR_SUCCESS)
                {
                    LONG status = deleteKey(hKey);
                    if (status < 0)
                    {
                        err = toDos != NULL ? (int)toDos(status) : ERROR_INVALID_FUNCTION;
                        if (err == ERROR_SUCCESS)
                            err = ERROR_INVALID_FUNCTION;
                    }
                }
                RegCloseKey(hKey);
            }
        }
        if (err == ERROR_SUCCESS)
            return TRUE;
        if (!RegOperationError(err, IDS_DELETE, errorTitle, root, key, &skip, &skipAll))
            return FALSE;
    }
}

static int AddRegKeyIdOf(HKEY root, LPCWSTR key, CSalRegKeyIds& ids)
{
    HKEY hKey;
    int err = RegOpenKeyExW(root, key, 0, KEY_READ, &hKey);
    if (err != ERROR_SUCCESS)
        return err;
    err = AddOpenedRegKeyId(hKey, ids);
    RegCloseKey(hKey);
    return err;
}

// the identities of a root itself (a predefined handle cannot be asked, research R2); HKCR is
// a merged view: both halves (the user's classes and the machine's)
static int AddRegRootIds(HKEY root, CSalRegKeyIds& ids)
{
    if (root == HKEY_LOCAL_MACHINE)
        return SalRegKeyIdsAdd(ids, L"\\REGISTRY\\MACHINE", NULL) ? ERROR_SUCCESS : ERROR_FILENAME_EXCED_RANGE;
    if (root == HKEY_USERS)
        return SalRegKeyIdsAdd(ids, L"\\REGISTRY\\USER", NULL) ? ERROR_SUCCESS : ERROR_FILENAME_EXCED_RANGE;
    if (root == HKEY_CURRENT_USER) // portable: system read (key identity)
    {
        HKEY hKey;
        int err = RegOpenCurrentUser(KEY_READ, &hKey); // portable: system read (key identity)
        if (err != ERROR_SUCCESS)
            return err;
        err = AddOpenedRegKeyId(hKey, ids);
        RegCloseKey(hKey);
        return err;
    }
    if (root == HKEY_CURRENT_CONFIG)
        return AddRegKeyIdOf(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Hardware Profiles\\Current", ids);
    if (root == HKEY_CLASSES_ROOT)
    {
        int err = AddRegKeyIdOf(HKEY_LOCAL_MACHINE, L"Software\\Classes", ids);
        if (err == ERROR_SUCCESS)
            err = AddRegKeyIdOf(HKEY_CURRENT_USER, L"Software\\Classes", ids); // portable: system read (key identity)
        return err;
    }
    return ERROR_INVALID_HANDLE; // HKEY_DYN_DATA and unknown roots: no identity, fails closed
}

// the identity set of 'root'\'key'; 'mayNotExist' = a key that does not exist adds nothing and is
// no error (a target key); every other failure is returned and the caller does not go on. An
// opened key reports exactly the key it is (links followed). HKCR is a merged view: an opened HKCR
// key reports one half, but its subkeys and values are listed from both and a Move deletes through
// it (measured in the review of 292), so an HKCR path is each half that holds it - opened separately
static int GetRegKeyIds(int root, LPCWSTR key, CSalRegKeyIds& ids, BOOL mayNotExist)
{
    ids.Count = 0;
    HKEY rootHKey = PredefinedHKeys[root].HKey;
    if (*key == 0)
        return AddRegRootIds(rootHKey, ids);
    int err;
    if (rootHKey == HKEY_CLASSES_ROOT)
    {
        WCHAR path[MAX_KEYNAME + 32];
        if (_snwprintf_s(path, _TRUNCATE, L"Software\\Classes\\%s", key) < 0)
            return ERROR_FILENAME_EXCED_RANGE; // never a cut path
        err = ERROR_FILE_NOT_FOUND;
        HKEY halves[2] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}; // portable: system read (key identity)
        for (int i = 0; i < 2; i++)
        {
            int e = AddRegKeyIdOf(halves[i], path, ids);
            if (e == ERROR_SUCCESS)
                err = ERROR_SUCCESS;
            else if (e != ERROR_FILE_NOT_FOUND)
                return e;
        }
    }
    else
        err = AddRegKeyIdOf(rootHKey, key, ids);
    if (err == ERROR_FILE_NOT_FOUND && mayNotExist)
        return ERROR_SUCCESS;
    return err;
}

// GetRegKeyIds with the existing open-error box (Retry / Skip / Skip All / Cancel); FALSE = do not
// go on with this key ('skip' tells Skip from Cancel)
static BOOL SafeGetRegKeyIds(int root, LPWSTR key, CSalRegKeyIds& ids, BOOL mayNotExist,
                             int errorTitle, BOOL& skip, BOOL& skipAll)
{
    while (1)
    {
        int err = GetRegKeyIds(root, key, ids, mayNotExist);
        if (err == ERROR_SUCCESS)
            return TRUE;
        if (!RegOperationError(err, IDS_OPEN, errorTitle, root, key, &skip, &skipAll))
            return FALSE;
    }
}

BOOL CRegWalkChain::Push(const WCHAR* id)
{
    if (Count == Capacity)
    {
        int capacity = Capacity == 0 ? 16 : 2 * Capacity;
        WCHAR** ids = (WCHAR**)realloc(Ids, capacity * sizeof(WCHAR*));
        if (ids == NULL)
            return FALSE;
        Ids = ids;
        Capacity = capacity;
    }
    size_t len = wcslen(id);
    WCHAR* copy = (WCHAR*)malloc((len + 1) * sizeof(WCHAR));
    if (copy == NULL)
        return FALSE;
    memcpy(copy, id, (len + 1) * sizeof(WCHAR));
    Ids[Count++] = copy;
    return TRUE;
}

void CRegWalkChain::PopTo(int count)
{
    if (count < 0)
        count = 0;
    while (Count > count)
        free(Ids[--Count]);
}

BOOL RegWalkEnterTop(CRegWalkChain& chain, HKEY hKey, int root, LPCWSTR key)
{
    CSalRegKeyIds* ids = (CSalRegKeyIds*)malloc(sizeof(CSalRegKeyIds));
    if (ids == NULL)
        return FALSE;
    BOOL ret = TRUE;
    if (GetRegKeyIds(root, key, *ids, FALSE) == ERROR_SUCCESS) // a root's, both HKCR halves
    {
        for (int i = 0; ret && i < ids->Count; i++)
            ret = chain.Push(ids->Id[i]);
    }
    free(ids);
    if (ret && *key != 0) // a predefined root handle cannot be asked (292)
    {
        WCHAR name[SAL_REGKEYID_MAX];
        if (GetOpenedRegKeyId(hKey, name) == ERROR_SUCCESS)
            ret = chain.Push(name);
    }
    return ret;
}

static __declspec(noinline) BOOL AddWritingRegKeyId(CRegWalkChain& writing, HKEY hKey)
{
    WCHAR name[SAL_REGKEYID_MAX];
    if (GetOpenedRegKeyId(hKey, name) != ERROR_SUCCESS)
        return TRUE; // unknown: not added (never a wrong refusal)
    return writing.Push(name);
}

__declspec(noinline) int RegWalkEnter(CRegWalkChain& chain, HKEY hKey, const CRegWalkChain* writing, BOOL& leadsBack)
{
    leadsBack = FALSE;
    // review of 391: a few keys (the Perflib languages) open as a predefined pseudo-handle - no key
    // object, so no identity, and no subkey or link to lead anywhere: not checked, not added
    if (SalRegIsPseudoKeyHandle(hKey))
        return ERROR_SUCCESS;
    WCHAR name[SAL_REGKEYID_MAX];
    int err = GetOpenedRegKeyId(hKey, name);
    if (err != ERROR_SUCCESS)
        return err;
    if (chain.LeadsBack(name) || writing != NULL && writing->LeadsBack(name))
    {
        leadsBack = TRUE;
        return ERROR_SUCCESS;
    }
    return chain.Push(name) ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
}

// feature 294: does 'root'\'key' hold the subkey path 'below' (opened by name, as the copy opens the
// source's subkeys)? The path is joined at its full length (never cut). FALSE = do not go on with
// this key: Cancel or Skip in the existing open-error box ('skip' tells them apart), or low memory
static BOOL SafeRegKeyHoldsPath(int root, LPWSTR key, LPCWSTR below, BOOL& holds, int errorTitle,
                                BOOL& skip, BOOL& skipAll)
{
    holds = FALSE;
    size_t keyLen = wcslen(key), belowLen = wcslen(below);
    LPWSTR path = (LPWSTR)malloc((keyLen + 1 + belowLen + 1) * sizeof(WCHAR));
    if (path == NULL)
    {
        skip = FALSE;
        return Error(IDS_LOWMEM);
    }
    memcpy(path, key, keyLen * sizeof(WCHAR));
    path[keyLen] = L'\\';
    memcpy(path + keyLen + 1, below, (belowLen + 1) * sizeof(WCHAR));
    BOOL ret = TRUE;
    while (1)
    {
        HKEY hKey;
        int err = RegOpenKeyExW(PredefinedHKeys[root].HKey, path, 0, KEY_READ, &hKey);
        if (err == ERROR_SUCCESS)
        {
            RegCloseKey(hKey);
            holds = TRUE;
            break;
        }
        if (err == ERROR_FILE_NOT_FOUND)
            break;
        // the box names the opened path when it fits the editor's key names, else the source key
        // (the box's own buffer would shorten a longer one)
        if (!RegOperationError(err, IDS_OPEN, errorTitle, root, wcslen(path) < MAX_KEYNAME ? path : key, &skip, &skipAll))
        {
            ret = FALSE;
            break;
        }
    }
    free(path);
    return ret;
}

// feature 294 (shared by 296): would a copy of 'root'\'key' into a key of the identities 'targetIds'
// write into the source of the operation (identities 'sourceIds')? It writes target\P for each
// subkey path P of the copied key - into the source when the source lies strictly inside the target
// and the copied key holds the source's path below the target. 'into' = yes. FALSE = do not go on
// with this key: Cancel or Skip in the existing open-error box ('skip' tells them apart), or low memory
static BOOL SafeRegKeyIdsReachSource(int root, LPWSTR key, const CSalRegKeyIds& sourceIds,
                                     const CSalRegKeyIds& targetIds, BOOL& into, int errorTitle,
                                     BOOL& skip, BOOL& skipAll)
{
    into = FALSE;
    for (int i = 0; i < sourceIds.Count; i++)
        for (int j = 0; j < targetIds.Count; j++)
        {
            const WCHAR* below = SalRegKeyIdBelow(sourceIds.Id[i], targetIds.Id[j]);
            if (below == NULL)
                continue;
            if (!SafeRegKeyHoldsPath(root, key, below, into, errorTitle, skip, skipAll))
                return FALSE;
            if (into)
                return TRUE;
        }
    return TRUE;
}

// 'parent' joined with 'name' for every identity of 'parent', added to 'ids'
static BOOL AddRegKeyIdsJoined(CSalRegKeyIds& ids, const CSalRegKeyIds& parent, LPCWSTR name)
{
    for (int i = 0; i < parent.Count; i++)
        if (!SalRegKeyIdsAdd(ids, parent.Id[i], name))
            return FALSE;
    return TRUE;
}

// feature 296: is a registry link (a key created with REG_OPTION_CREATE_LINK) standing at
// 'targetRoot'\'target', and would the copy of 'sourceRoot'\'source' through it write into the
// operation's source? 'refuse' = yes: the link points at the source or into it, or at a key holding
// the source when the copied key holds the path back to it (294's rule); a link to anything else is
// followed as before, a key that is no link is not looked at further. A dangling link is refused
// with the open-error box (creating through it creates a key at its target, which cannot be shown to
// lie outside the source without creating it). FALSE = do not go on with this key: Cancel or Skip in
// the box ('skip' tells them apart), or low memory - every error fails closed
static BOOL SafeCheckTargetLink(int targetRoot, LPWSTR target, int sourceRoot, LPWSTR source,
                                CRegCopyTop& top, BOOL& refuse, int errorTitle, BOOL& skip, BOOL& skipAll)
{
    refuse = FALSE;
    while (1)
    {
        // only the last element is opened as a link; the elements above it were decided before
        BOOL isLink;
        int err = RegKeyIsLink(targetRoot, target, isLink);
        if (err == ERROR_FILE_NOT_FOUND)
            return TRUE; // no key there: a new key is created
        if (err == ERROR_SUCCESS && !isLink)
            return TRUE; // no link
        if (err == ERROR_SUCCESS)
        {
            // a link: the identities of the operation's source (once) and of the link's target
            if (!top.HaveIds)
            {
                if (!SafeGetRegKeyIds(top.Root, top.Key, top.Ids, FALSE, errorTitle, skip, skipAll))
                    return FALSE;
                top.HaveIds = TRUE;
            }
            CSalRegKeyIds* linkIds = (CSalRegKeyIds*)malloc(sizeof(CSalRegKeyIds));
            if (linkIds == NULL)
            {
                skip = FALSE;
                return Error(IDS_LOWMEM);
            }
            err = GetRegKeyIds(targetRoot, target, *linkIds, FALSE); // links followed
            if (err == ERROR_FILE_NOT_FOUND)
                err = ERROR_CANT_RESOLVE_FILENAME; // a dangling link
            BOOL ret = TRUE;
            if (err == ERROR_SUCCESS)
            {
                refuse = SalRegKeyIdsAnyWithin(*linkIds, top.Ids);
                if (!refuse)
                    ret = SafeRegKeyIdsReachSource(sourceRoot, source, top.Ids, *linkIds, refuse, errorTitle, skip, skipAll);
            }
            free(linkIds);
            if (err == ERROR_SUCCESS)
                return ret;
        }
        if (!RegOperationError(err, IDS_OPEN, errorTitle, targetRoot, target, &skip, &skipAll))
            return FALSE; // Retry checks again
    }
}

BOOL CopyOrMoveKey(int sourceRoot, LPWSTR source, int targetRoot, LPWSTR target,
                   BOOL move, BOOL& skip,
                   BOOL& skipAllErrors, BOOL& skipAllLongNames,
                   BOOL& skipAllOverwrites, BOOL& overwriteAll,
                   BOOL& skipAllClassNames, LPWSTR nameBuffer,
                   TIndirectArray<WCHAR>& stack)
{
    CALL_STACK_MESSAGE1("CopyOrMoveKey()");
    CRegCopyTop* top = (CRegCopyTop*)malloc(sizeof(CRegCopyTop));
    size_t len = wcslen(source);
    LPWSTR key = (LPWSTR)malloc((len + 1) * sizeof(WCHAR));
    if (top == NULL || key == NULL)
    {
        if (top != NULL)
            free(top);
        if (key != NULL)
            free(key);
        skip = FALSE;
        return Error(IDS_LOWMEM);
    }
    memcpy(key, source, (len + 1) * sizeof(WCHAR));
    top->Root = sourceRoot;
    top->Key = key;
    top->HaveIds = FALSE;
    top->Ids.Count = 0;
    CRegWalkChain walk; // feature 391
    top->Walk = &walk;
    top->WalkStarted = FALSE;
    CRegWalkChain writing; // review of 391
    top->Writing = &writing;
    BOOL ret = CopyOrMoveKeyRec(sourceRoot, source, targetRoot, target, move, skip, skipAllErrors,
                                skipAllLongNames, skipAllOverwrites, overwriteAll, skipAllClassNames,
                                nameBuffer, stack, *top);
    free(key);
    free(top);
    return ret;
}

BOOL CPluginFSInterface::CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                            int panel, int selectedFiles, int selectedDirs,
                                            char* targetPath, int targetPathSize, BOOL& operationMask,
                                            BOOL& cancelOrHandlePath, HWND dropTarget)
{
    CALL_STACK_MESSAGE9("CPluginFSInterface::CopyOrMoveFromFSEx(%d, %d, %s, , %d, %d, "
                        "%d, , %d, %d, )",
                        copy, mode, fsName, panel, selectedFiles,
                        selectedDirs, operationMask, cancelOrHandlePath);
    PARENT(parent);

    BOOL focused = (selectedFiles == 0 && selectedDirs == 0);
    int errorTitle = copy ? IDS_COPYKEY : IDS_MOVEKEY;
    int title = copy ? IDS_COPY : IDS_MOVERENAME;

    cancelOrHandlePath = TRUE;
    // feature 474: the policy DisableRegistryTools arrived while the registry is shown
    if (RefuseIfRegistryToolsBlocked(parent))
        return TRUE; // cancelled ('cancelOrHandlePath' TRUE)

    WCHAR targetPathW[MAX_FULL_KEYNAME];
    // target path specified via drag&drop (UTF-8, plugin interface 104)
    if (mode == 5 && U8ToWStr(targetPathW, MAX_FULL_KEYNAME, targetPath) <= 0)
        return TRUE;

    // just to be sure
    if (mode != 1 && mode != 5)
        return TRUE;

    if (CurrentKeyRoot == -1)
        return TRUE; //HKEY_XXX cannot be copied

    WCHAR enteredTargetPathW[MAX_FULL_KEYNAME];
    int targetPanel = (panel == PANEL_LEFT ? PANEL_RIGHT : PANEL_LEFT);

    // check whether the second panel shows the registry
    CPluginFSInterface* targetFS = (CPluginFSInterface*)SG->GetPanelPluginFS(targetPanel);
    if (mode != 5 && targetFS && targetFS->CurrentKeyRoot != -1)
    {
        if (*targetFS->CurrentKeyName)
            swprintf_s(enteredTargetPathW, L"%hs:\\%s\\%s\\", fsName, PredefinedHKeys[targetFS->CurrentKeyRoot].KeyName, targetFS->CurrentKeyName);
        else
            swprintf_s(enteredTargetPathW, L"%hs:\\%s\\", fsName, PredefinedHKeys[targetFS->CurrentKeyRoot].KeyName);

        SG->SetUserWorkedOnPanelPath(PANEL_TARGET); // default action = work with the path in the target panel
    }
    else
        *enteredTargetPathW = L'\0';

    BOOL firstRound = TRUE;
    while (1)
    {
        if (!firstRound && mode == 5)
            return TRUE; // error on the drag&drop path, abort
        firstRound = FALSE;

        // ask the user for the path
        BOOL direct = FALSE;
        WCHAR text[MAX_KEYNAME + 200];
        ExpandPluralFilesDirs(text, MAX_KEYNAME + 200, selectedFiles, selectedDirs, panel, focused, copy);
        CCopyOrMoveDialog dlg(parent, enteredTargetPathW, &direct, text, LoadStrW(title));
        if (mode != 5 && dlg.Execute() != IDOK)
            return TRUE;

        if (mode != 5)
            wcscpy(targetPathW, enteredTargetPathW);

        // separate the user part from the FS path
        if (!direct)
        {
            if (!RemoveFSNameFromPath(targetPathW))
            {
                Error(IDS_NOTREGEDTPATH);
                continue;
            }
            if (!wcslen(targetPathW))
            {
                Error(IDS_BADPATH);
                continue;
            }
        }

        // convert the relative path to an absolute one
        BOOL success; // FALSE in case of an error or user cancellation
        GetFullFSPathW(targetPathW, MAX_FULL_KEYNAME, success);
        if (!success)
            continue;

        WCHAR* key;
        int root;
        if (!ParseFullPath(targetPathW, key, root))
        {
            Error(IDS_BADPATH);
            continue;
        }

        if (root == -1)
        {
            Error(IDS_COPYTOTROOT);
            continue;
        }

        WCHAR targetName[MAX_FULL_KEYNAME]; // name of the target file (when exactly one file is selected)
        BOOL useTargetName = FALSE;
        int len = (int)wcslen(key), err;
        HKEY hKey;

        // determine what type of operation it is
        if (len > 0)
        {
            len--;
            if (key[len] != L'\\')
            {
                if ((err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, KEY_READ, &hKey)) != ERROR_SUCCESS)
                {
                    // if a path without a trailing slash does not exist, treat the last part of the path as
                    // the name of the target file (wildcards unsupported), makes sense only when just
                    // one file
                    if (err != ERROR_FILE_NOT_FOUND)
                    {
                        ErrorL(err, IDS_ACCESS, PredefinedHKeys[root].KeyName, key);
                        continue;
                    }
                    if (selectedFiles + selectedDirs > 1)
                    {
                        Error(IDS_SAMETARGET);
                        continue;
                    }
                    if (!CutDirectory(key, targetName, _countof(targetName)))
                    {
                        Error(IDS_LONGNAME);
                        continue;
                    }
                    useTargetName = TRUE;
                }
                else
                    RegCloseKey(hKey);
            }
            else
                key[len] = L'\0'; // remove the slash from the end of the path
        }

        // verify whether the target path exists
        if ((err = RegOpenKeyExW(PredefinedHKeys[root].HKey, key, 0, KEY_READ, &hKey)) != ERROR_SUCCESS)
        {
            if (err != ERROR_FILE_NOT_FOUND)
            {
                ErrorL(err, IDS_ACCESS, PredefinedHKeys[root].KeyName, key);
                continue;
            }

            // path does not exist, ask whether to create it
            // feature 129: the question names the target (it was an empty box for a name with a
            // letter above U+00FF); a question that cannot be composed is not asked and the key
            // is not created
            char* message = FormatWideU8(IDS_CREATETARGET, PredefinedHKeys[root].KeyName, key);
            if (message == NULL)
            {
                Error(IDS_LOWMEM);
                continue;
            }
            int answer = SG->SalMessageBox(GetParent(), message, LoadStrU8(title), MB_YESNO);
            free(message);
            if (answer != IDYES)
                continue;

            // create it
            if (!CreateTargetPath(root, key, errorTitle))
                continue;
        }
        else
            RegCloseKey(hKey);

        // retrieve the "Confirm on" values from the configuration
        SG->GetConfigParameter(SALCFG_CNFRMFILEOVER, &ConfirmOnFileOverwrite, 4, NULL);
        SG->GetConfigParameter(SALCFG_CNFRMSHFILEOVER, &ConfirmOnSystemHiddenFileOverwrite, 4, NULL);
        SG->GetConfigParameter(SALCFG_CNFRMCREATEPATH, &ConfirmOnCreateTargetPath, 4, NULL);
        //ConfirmOnOverwrite = ConfirmOnFileOverwrite || ConfirmOnSystemHiddenFileOverwrite;
        ConfirmOnOverwrite = TRUE;

        const CFileData* f = NULL; // pointer to the file/directory in the panel to process
        BOOL isDir = FALSE;        // TRUE when 'f' is a directory
        int index = 0;
        BOOL skipAllErrors = FALSE; // skip all errors
        BOOL skipAllOverwrites = FALSE;
        BOOL skipAllLongNames = FALSE;
        BOOL skipAllClassNames = FALSE;
        BOOL overwriteAll = !ConfirmOnOverwrite;
        char nextFocus[3 * MAX_FULL_KEYNAME]; // any 'targetName' whole
        nextFocus[0] = 0;
        BOOL sourceEqualsTarget = FALSE;

        // feature 292: the identities of the panel's key and of the target key (it exists now) -
        // one key under another root name (HKEY_USERS\<SID> for HKCU, HKCR, HKCC, a registry link)
        // is the same key; an identity that cannot be read stops the operation (fails closed)
        CSalRegKeyIds sourceFolderIds, targetFolderIds;
        if ((err = GetRegKeyIds(CurrentKeyRoot, CurrentKeyName, sourceFolderIds, FALSE)) != ERROR_SUCCESS)
        {
            ErrorL(err, IDS_ACCESS, PredefinedHKeys[CurrentKeyRoot].KeyName, CurrentKeyName);
            continue;
        }
        if ((err = GetRegKeyIds(root, key, targetFolderIds, FALSE)) != ERROR_SUCCESS)
        {
            ErrorL(err, IDS_ACCESS, PredefinedHKeys[root].KeyName, key);
            continue;
        }

        // ensure we are not copying the file onto itself
        BOOL sameFolder = root == CurrentKeyRoot &&
                          CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                         key, -1,
                                         CurrentKeyName, -1) == CSTR_EQUAL;
        BOOL valuesMaybeOntoThemselves = FALSE;
        if (!sameFolder && SalRegKeyIdsAnySame(sourceFolderIds, targetFolderIds))
        {
            // a folder of the merged HKCR view held by both halves (or the HKCR root) against one
            // of them: each key is decided by its own identities below, a value (whose half is not
            // known) is refused
            if (sourceFolderIds.Count > 1 || targetFolderIds.Count > 1)
                valuesMaybeOntoThemselves = TRUE;
            else
                sameFolder = TRUE;
        }
        if (sameFolder)
        {
            // fetch data about the first processed file
            int index2 = 0;
            if (focused)
                f = SG->GetPanelFocusedItem(panel, &isDir);
            else
                f = SG->GetPanelSelectedItem(panel, &index2, &isDir);
            CPluginData* pd = (CPluginData*)f->PluginData;

            if (!useTargetName ||
                pd->Name && CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                           pd->Name, -1,
                                           targetName, -1) == CSTR_EQUAL)
            {
                Error(copy ? IDS_CANTCOPYTOITSELF : IDS_CANTMOVETOITSELF);
                continue;
            }

            // this is a rename
            if (!copy)
            {
                // focus name returned as UTF-8; one that does not fit is not handed back cut
                // (it could name another item): no focus name (feature 380)
                if (WStrToU8(nextFocus, _countof(nextFocus), targetName) == 0)
                    nextFocus[0] = 0;
            }
            sourceEqualsTarget = TRUE;
        }

        int sourceRoot = CurrentKeyRoot;
        WCHAR sourceKey[MAX_KEYNAME];
        wcscpy(sourceKey, CurrentKeyName);
        int sourceLen = (int)wcslen(sourceKey), targetLen = (int)wcslen(key);
        LPWSTR sourceSubkey = sourceKey + sourceLen, targetSubkey = key + targetLen;
        int maxSubkey = min(MAX_KEYNAME - sourceLen - 2, MAX_KEYNAME - targetLen - 2);
        // stack for enumerated subkey names
        // (subkeys must all be enumerated at once
        // and then they can be deleted (during a move)
        TIndirectArray<WCHAR> stack(100, 100);

        GetAsyncKeyState(VK_ESCAPE); // init GetAsyncKeyState - see help
        SG->CreateSafeWaitWindow(LoadStrU8(copy ? IDS_COPYPROGRESS : IDS_MOVEPROGRESS),
                                 LoadStrU8(IDS_PLUGINNAME), 500, TRUE, SG->GetMainWindowHWND());

        while (1)
        {
            // fetch data about the processed file
            if (focused)
                f = SG->GetPanelFocusedItem(panel, &isDir);
            else
                f = SG->GetPanelSelectedItem(panel, &index, &isDir);

            // perform copy/move on the file/directory
            if (f != NULL)
            {
                CPluginData* pd = (CPluginData*)f->PluginData;
                BOOL skip = FALSE;
                if (isDir)
                {
                    int nameLen = (int)wcslen(pd->Name);
                    if (nameLen > maxSubkey)
                    {
                        if (skipAllLongNames)
                        {
                            skip = TRUE;
                        }
                        else
                        {
                            char nameA[3 * MAX_KEYNAME]; // UTF-8 name shown in the error dialog
                            WStrToU8(nameA, sizeof(nameA), pd->Name);

                            int res = SG->DialogError(GetParent(), BUTTONS_SKIPCANCEL, nameA, LoadStrU8(IDS_LONGNAME), LoadStrU8(errorTitle));
                            switch (res)
                            {
                            case DIALOG_SKIPALL:
                                skipAllLongNames = TRUE;
                            case DIALOG_SKIP:
                                skip = TRUE;
                                break;

                            default:
                                success = FALSE;
                                break;
                            }
                        }
                    }

                    if (success && !skip)
                    {
                        if (sourceSubkey > sourceKey)
                        {
                            sourceSubkey[0] = L'\\';
                            wcscpy(sourceSubkey + 1, pd->Name);
                        }
                        else
                            wcscpy(sourceSubkey, pd->Name);

                        if (targetSubkey > key)
                        {
                            targetSubkey[0] = L'\\';
                            wcscpy(targetSubkey + 1, useTargetName ? targetName : pd->Name);
                        }
                        else
                            wcscpy(targetSubkey, useTargetName ? targetName : pd->Name);

                        // also verify that sourceKey is not a prefix of targetKey
                        unsigned sourceLen2 = (int)wcslen(sourceKey);
                        BOOL into = root == sourceRoot &&
                                    sourceLen2 <= wcslen(key) &&
                                    CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                                   sourceKey, sourceLen2,
                                                   key, sourceLen2) == CSTR_EQUAL &&
                                    (key[sourceLen2] == L'\0' || key[sourceLen2] == L'\\');
                        if (!into)
                        {
                            // feature 292: ... nor by identity under another root name - the source
                            // is the opened key (a link is followed: what a Move deletes; under HKCR
                            // each half holding it), the target the opened target key, or, when it
                            // does not exist yet, the target folder joined with the new name
                            CSalRegKeyIds sourceIds, targetIds;
                            if (!SafeGetRegKeyIds(sourceRoot, sourceKey, sourceIds, FALSE, errorTitle, skip, skipAllErrors) ||
                                !SafeGetRegKeyIds(root, key, targetIds, TRUE, errorTitle, skip, skipAllErrors))
                            {
                                if (!skip)
                                    success = FALSE; // Cancel; Skip leaves the key alone
                            }
                            else if (targetIds.Count == 0 &&
                                     !AddRegKeyIdsJoined(targetIds, targetFolderIds, useTargetName ? targetName : pd->Name))
                            {
                                Error(IDS_LONGNAME); // never a cut identity
                                success = FALSE;
                            }
                            else
                            {
                                into = SalRegKeyIdsAnyWithin(targetIds, sourceIds);
                                // feature 294: a target key that holds the source (the key above
                                // its parent, ...) - the copy writes target\P for each subkey path
                                // P of the source, into the source itself when the source holds
                                // its own path below the target (Move then deleted it, data lost);
                                // refused like "into itself", before anything is written
                                if (!into &&
                                    !SafeRegKeyIdsReachSource(sourceRoot, sourceKey, sourceIds, targetIds, into, errorTitle, skip, skipAllErrors) &&
                                    !skip)
                                    success = FALSE; // Cancel or low memory; Skip leaves the key alone
                            }
                        }
                        if (success && !skip && into)
                        {
                            // feature 129: the message names the key (it was an empty box)
                            char* message = FormatWideU8(copy ? IDS_CANTCOPYTOITSELF2 : IDS_CANTMOVETOITSELF2, pd->Name);
                            if (message != NULL &&
                                SG->SalMessageBox(GetParent(), message, LoadStrU8(errorTitle), MB_OKCANCEL) == IDOK)
                                skip = TRUE;
                            else
                                success = FALSE;
                            if (message != NULL)
                                free(message);
                        }

                        if (!skip && success)
                        {
                            WCHAR nameBuffer[MAX_KEYNAME];
                            success = CopyOrMoveKey(sourceRoot, sourceKey, root, key, !copy,
                                                    skip, skipAllErrors, skipAllLongNames,
                                                    skipAllOverwrites, overwriteAll,
                                                    skipAllClassNames, nameBuffer, stack) ||
                                      skip;
                        }

                        if (sourceSubkey > sourceKey)
                            sourceSubkey[0] = L'\0';
                        if (targetSubkey > key)
                            targetSubkey[0] = L'\0';
                    }
                }
                else
                {
                    // do not process the default value if it is not set
                    if (pd->Name == NULL && pd->Type == REG_NONE)
                        ;
                    else if (valuesMaybeOntoThemselves)
                    {
                        Error(copy ? IDS_CANTCOPYTOITSELF : IDS_CANTMOVETOITSELF); // feature 292
                        success = FALSE;
                    }
                    else
                    {
                        success = CopyOrMoveValue(sourceRoot, sourceKey, pd->Name,
                                                  root, key, useTargetName ? targetName : pd->Name, !copy,
                                                  &skip, &skipAllErrors, &skipAllOverwrites, &overwriteAll) ||
                                  skip;
                    }
                }
            }

            // determine whether it makes sense to continue (if not cancelled and another selected item exists)
            if (!success || focused || f == NULL)
                break;
        }

        SG->DestroySafeWaitWindow();

        if (success)
        {
            // success; feature 528: a name longer than the buffer given is not used for the focus
            if ((int)strlen(nextFocus) < targetPathSize)
                strcpy(targetPath, nextFocus);
            else
                targetPath[0] = 0;
            cancelOrHandlePath = FALSE;
        }
        else
            cancelOrHandlePath = TRUE; // error/cancel

        break;
    }

    return TRUE;
}

BOOL CPluginFSInterface::OpenFindDialog(const char* fsName, int panel)
{
    CALL_STACK_MESSAGE3("CPluginFSInterface::OpenFindDialog(%s, %d)", fsName, panel);

    PARENT(SG->GetMainWindowHWND());
    // feature 474: the policy DisableRegistryTools arrived while the registry is shown
    if (RefuseIfRegistryToolsBlocked(NULL))
        return TRUE; // handled - the core's own Find must not open instead
    WCHAR path[MAX_FULL_KEYNAME];
    int len = StrToWStr(path, MAX_FULL_KEYNAME, fsName);
    path[len - 1] = L':';
    if (!GetCurrentPathW(path + len, MAX_FULL_KEYNAME - len)) // feature 494: the room left after "reg:"
    {
        wcscpy(path + len, L"\\");
    }
    CFindDialogThread* t = new CFindDialogThread(path);
    if (t)
    {
        if (!t->Create(ThreadQueue))
            delete t;
    }
    else
        Error(IDS_LOWMEM);
    return TRUE;
}

void CPluginFSInterface::OpenActiveFolder(const char* fsName, HWND parent)
{
    // regedit has no parameter to set which Registry path should be displayed
    // but we can set HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Applets\Regedit\LastKey
    // in the form (e.g.) "Computer\HKEY_CURRENT_USER\AppEvents\Schemes\Apps"
    // NOTE: the word "Computer" is localized as "Počítač" on Czech Win7, fortunately regedit.exe
    // does not require the word and the path may start directly at the HKEY_* root

    // store the current panel path into the LastKey value for RegEdit, as Unicode so a non-ASCII
    // key path reaches regedit.exe intact. Feature 443: only a path that was really read (the
    // MAX_PATH UTF-8 copy used to fail for a long key and leave its buffer uninitialised; the
    // full-key buffer holds every current key) and only through a key that was really created or
    // opened (the result used to be ignored) - regedit is started either way
    // feature 474: the policy DisableRegistryTools closes Windows' Registry Editor too - nothing is
    // written into its LastKey and it is not started
    if (RefuseIfRegistryToolsBlocked(parent))
        return;
    WCHAR pathW[MAX_FULL_KEYNAME];
    HKEY hKey;
    DWORD disp;
    if (GetCurrentPathW(pathW, MAX_FULL_KEYNAME) &&
        RegCreateKeyEx(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", 0, NULL, // portable: Windows setting changed on the user's request (Open Folder > Active Folder, PRIVACY.md)
                       REG_OPTION_NON_VOLATILE, KEY_CREATE_SUB_KEY | KEY_WRITE, NULL, &hKey, &disp) == ERROR_SUCCESS)
    {
        const WCHAR* path2W = pathW;
        if (*path2W == L'\\')
            path2W++;
        RegSetValueExW(hKey, L"LastKey", 0, REG_SZ, (const BYTE*)path2W, (DWORD)((wcslen(path2W) + 1) * sizeof(WCHAR)));
        RegCloseKey(hKey);
    }

    // launch regedit with optional elevation (Vista/7)
    // feature 521: the Windows folder and the start as UTF-16 (wide calls)
    WCHAR regEditPath[MAX_PATH + 16];
    UINT winLen = GetWindowsDirectoryW(regEditPath, MAX_PATH);
    if (winLen == 0 || winLen >= MAX_PATH)
        *regEditPath = 0;
    else if (regEditPath[winLen - 1] != L'\\')
        wcscat_s(regEditPath, L"\\");
    wcscat_s(regEditPath, L"regedit.exe");

    SHELLEXECUTEINFOW sei = {0};
    sei.cbSize = sizeof(SHELLEXECUTEINFOW);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.hwnd = SG->GetMainWindowHWND();
    sei.lpFile = regEditPath;
    sei.lpParameters = L"";
    sei.lpDirectory = L"";
    sei.nShow = SW_SHOWNORMAL;
    // plain path: regedit.exe in the Windows folder
    if (!ShellExecuteExW(&sei))
    {
        DWORD err = GetLastError();
        if (err != ERROR_CANCELLED)
            Error(IDS_PROCESS2, "regedit.exe");
    }
}

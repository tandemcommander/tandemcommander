// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include <shobjidl.h>
#include <shlwapi.h>
#undef PathIsPrefix // otherwise conflict with CSalamanderGeneral::PathIsPrefix

#include <new>
#include <vector>

#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "mapi.h"
#include "salmaildraft.h"
#include "salrandom.h"
#include "salsamefile.h"
#include "saldllpath.h"

// shlwapi.h has them only with a newer _WIN32_WINNT than the project's
#ifndef ASSOCF_IS_PROTOCOL
#define ASSOCF_IS_PROTOCOL 0x00001000
#endif
#define SAL_ASSOCSTR_APPID ((ASSOCSTR)21) // ASSOCSTR_APPID

// a failure of a Simple MAPI call, reported by its thread and shown by the main window
struct CMailFailure
{
    std::string App;
    ULONG Code;
};
static std::vector<CMailFailure> MailFailures;
static CCriticalSection MailFailuresCS;

//
// ****************************************************************************
// the default mail app and its Simple MAPI interface
//

// the value 'name' (NULL = the default one) of a text type, with its variables expanded; "" on error
static std::wstring RegTextW(HKEY root, const std::wstring& key, const WCHAR* name)
{
    DWORD size = 0;
    std::wstring text;
    if (RegGetValueW(root, key.c_str(), name, RRF_RT_REG_SZ, NULL, NULL, &size) != ERROR_SUCCESS || size < sizeof(WCHAR))
        return text;
    text.resize(size / sizeof(WCHAR) + 1);
    size = (DWORD)(text.size() * sizeof(WCHAR));
    if (RegGetValueW(root, key.c_str(), name, RRF_RT_REG_SZ, NULL, &text[0], &size) != ERROR_SUCCESS)
        return std::wstring();
    text.resize(wcslen(text.c_str()));
    return text;
}

static std::wstring AssocMailtoW(ASSOCSTR what)
{
    DWORD len = 0;
    std::wstring text;
    if (FAILED(AssocQueryStringW(ASSOCF_IS_PROTOCOL | ASSOCF_NOTRUNCATE, what, L"mailto", NULL, NULL, &len)) || len == 0)
        return text;
    text.resize(len + 1);
    len = (DWORD)text.size();
    if (FAILED(AssocQueryStringW(ASSOCF_IS_PROTOCOL | ASSOCF_NOTRUNCATE, what, L"mailto", NULL, &text[0], &len)))
        return std::wstring();
    text.resize(wcslen(text.c_str()));
    return text;
}

static BOOL HasFileNameW(const std::wstring& path, const WCHAR* name)
{
    return _wcsicmp(PathFindFileNameW(path.c_str()), name) == 0;
}

// the same program file? By the file, not by the text: a registered path may be a short one
static BOOL SameProgramW(const std::wstring& a, const std::wstring& b)
{
    if (a.empty() || b.empty())
        return FALSE;
    if (CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL)
        return TRUE;
    CSalFileIdentity ia, ib;
    return SalGetFileIdentityW(a.c_str(), FALSE, &ia) && SalGetFileIdentityW(b.c_str(), FALSE, &ib) &&
           SalFileIdMatch(ia, ib) == simEqual;
}

static BOOL FindMailApp(CSalMailApp* app)
{
    app->Exe = AssocMailtoW(ASSOCSTR_EXECUTABLE);
    app->AppId = AssocMailtoW(SAL_ASSOCSTR_APPID);
    if (HasFileNameW(app->Exe, L"OpenWith.exe")) // no app is chosen: Windows would ask for one
        return FALSE;
    if (app->Exe.empty() && app->AppId.empty())
        return FALSE;
    std::wstring name = AssocMailtoW(ASSOCSTR_FRIENDLYAPPNAME);
    if (name.empty())
        name = app->Exe.empty() ? app->AppId : std::wstring(PathFindFileNameW(app->Exe.c_str()));
    char* u8 = SalWToU8Alloc(name.c_str());
    if (u8 != NULL)
        app->Name = u8;
    free(u8);
    return TRUE;
}

// is the default mail app 'exe' a registered Simple MAPI client? 'dll' is its own DLL, or "" for a
// client that is reached only through the system's mapi32.dll (classic Outlook) and is the selected one
static BOOL FindMapiClient(const std::wstring& exe, std::wstring* dll)
{
    static const WCHAR clients[] = L"Software\\Clients\\Mail";
    if (exe.empty() || HasFileNameW(exe, L"rundll32.exe")) // a program many commands share tells nothing
        return FALSE;
    std::wstring selected = RegTextW(HKEY_CURRENT_USER, clients, NULL); // portable: system read
    if (selected.empty())
        selected = RegTextW(HKEY_LOCAL_MACHINE, clients, NULL);
    for (int r = 0; r < 2; r++)
    {
        HKEY root = r == 0 ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE; // portable: system read
        HKEY key;
        if (RegOpenKeyExW(root, clients, 0, KEY_READ, &key) != ERROR_SUCCESS)
            continue;
        BOOL found = FALSE;
        WCHAR name[256]; // the longest name of a registry key has 255 characters
        for (DWORD i = 0; !found; i++)
        {
            DWORD len = _countof(name);
            LONG res = RegEnumKeyExW(key, i, name, &len, NULL, NULL, NULL, NULL);
            if (res != ERROR_SUCCESS)
                break;
            std::wstring client = std::wstring(clients) + L"\\" + name;
            if (!SameProgramW(SalMailCommandExeW(RegTextW(root, client + L"\\Protocols\\mailto\\shell\\open\\command", NULL).c_str()), exe) &&
                !SameProgramW(SalMailCommandExeW(RegTextW(root, client + L"\\shell\\open\\command", NULL).c_str()), exe))
            {
                continue;
            }
            std::wstring path = RegTextW(root, client, L"DLLPath");
            if (path.empty())
                continue;
            if (HasFileNameW(path, L"mapi32.dll") || !RegTextW(root, client, L"DLLPathEx").empty())
            {
                if (CompareStringOrdinal(name, -1, selected.c_str(), -1, TRUE) != CSTR_EQUAL)
                    continue; // mapi32.dll would call another program
                dll->clear();
                found = TRUE;
            }
            else
            {
                SalDllPathNormalize(&path[0]);
                if (SalDllPathIsFull(path.c_str()))
                {
                    *dll = path;
                    found = TRUE;
                }
            }
        }
        RegCloseKey(key);
        if (found)
            return TRUE;
    }
    return FALSE;
}

//
// ****************************************************************************
// CSimpleMAPI
//

CSimpleMAPI::CSimpleMAPI()
    : FileNames(10, 50), TotalSize(0, 0)
{
    CALL_STACK_MESSAGE_NONE
    HLibrary = NULL;
    MAPISendMail = NULL;
    MAPISendMailW = NULL;
    HNotify = NULL;
};

CSimpleMAPI::~CSimpleMAPI()
{
    CALL_STACK_MESSAGE_NONE
    Release();
}

BOOL CSimpleMAPI::Init(HWND hParent)
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::Init()");
    HNotify = MainWindow != NULL ? MainWindow->HWindow : NULL;
    BOOL found = FALSE;
    try
    {
        found = FindMailApp(&App);
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (!found)
        SalMessageBox(hParent, LoadStrU8(IDS_EMAILFILES_NOAPP), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    return found;
}

void CSimpleMAPI::Release()
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::Release()");
    // free allocated strings
    int i;
    for (i = 0; i < FileNames.Count; i++)
        free(FileNames[i]);
    FileNames.DestroyMembers();
    // detach functions
    MAPISendMail = NULL;
    MAPISendMailW = NULL;
    // release the library
    if (HLibrary != NULL)
    {
        HANDLES(FreeLibrary(HLibrary));
        HLibrary = NULL;
    }
    TotalSize.Set(0, 0);
}

BOOL CSimpleMAPI::AddFile(const char* fileName, const CQuadWord* size)
{
    CALL_STACK_MESSAGE_NONE
    int len = (int)strlen(fileName);

    char* text = (char*)malloc(len + 1);
    if (text == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    FileNames.Add(text);
    if (!FileNames.IsGood())
    {
        free(text);
        FileNames.ResetState();
        return FALSE;
    }

    memcpy(text, fileName, len + 1);
    TotalSize += *size;

    return TRUE;
}

BOOL CSimpleMAPI::AllNamesFit(BOOL wide)
{
    for (int i = 0; i < FileNames.Count; i++)
    {
        WCHAR* path = SalU8ToWAlloc(FileNames[i]);
        BOOL fits = path != NULL && SalMailPathFitsMapi(path, wide, CP_ACP);
        free(path);
        if (!fits)
            return FALSE;
    }
    return TRUE;
}

BOOL CSimpleMAPI::LoadClient()
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::LoadClient()");
    std::wstring dll;
    if (HLibrary != NULL || !FindMapiClient(App.Exe, &dll))
        return FALSE;
    // the client's own DLL as mapi32.dll loads it, but whichever client is the selected one
    // (feature 560: by its full path, its imports from its own folder and System32, never from PATH)
    HLibrary = !dll.empty() ? HANDLES_Q(LoadLibraryExW(dll.c_str(), NULL, SAL_DLL_LOAD_OWN))
                            : HANDLES_Q(LoadLibraryExW(L"mapi32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (HLibrary == NULL) // e.g. a DLL of a 32-bit mail app
        return FALSE;
    MAPISendMailW = (PFNMAPISENDMAILW)GetProcAddress(HLibrary, "MAPISendMailW");
    MAPISendMail = (PFNMAPISENDMAIL)GetProcAddress(HLibrary, "MAPISendMail");
    // mapi32.dll always has the wide function, but for a client without it it puts a similar letter
    // in place of one the code page does not have: the name of another file
    BOOL wide = MAPISendMailW != NULL && !dll.empty();
    if (MAPISendMailW == NULL && MAPISendMail == NULL || !AllNamesFit(wide))
    {
        MAPISendMail = NULL;
        MAPISendMailW = NULL;
        HANDLES(FreeLibrary(HLibrary));
        HLibrary = NULL;
        return FALSE;
    }
    return TRUE;
}

// UTF-8 -> the text type of a Simple MAPI function
static std::wstring MapiText(const char* u8, WCHAR*)
{
    WCHAR* w = SalU8ToWAlloc(u8);
    if (w == NULL)
        throw std::bad_alloc();
    std::wstring s;
    try
    {
        s = w;
    }
    catch (...)
    {
        free(w);
        throw;
    }
    free(w);
    return s;
}

static std::string MapiText(const char* u8, char*)
{
    std::wstring w = MapiText(u8, (WCHAR*)NULL);
    std::string s;
    int len = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    if (len > 0)
    {
        s.resize(len);
        WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], len, NULL, NULL);
        s.resize(len - 1);
    }
    return s;
}

template <class CH, class FN>
static ULONG CallSendMail(FN fn, TDirectArray<char*>& files, const std::string& subjectU8)
{
    std::vector<std::basic_string<CH>> paths(files.Count);
    std::vector<std::basic_string<CH>> names(files.Count);
    std::vector<CMapiFileDescT<CH>> desc(files.Count);
    for (int i = 0; i < files.Count; i++)
    {
        paths[i] = MapiText(files[i], (CH*)NULL);
        names[i] = MapiText(SalMailFileName(files[i]), (CH*)NULL); // in a code page a letter may contain the byte of '\\'
        ZeroMemory(&desc[i], sizeof(desc[i]));
        desc[i].nPosition = (ULONG)-1; // position not specified
        desc[i].lpszPathName = &paths[i][0];
        desc[i].lpszFileName = &names[i][0]; // the name the user sees
    }
    std::basic_string<CH> subject = MapiText(subjectU8.c_str(), (CH*)NULL);
    std::basic_string<CH> body = MapiText(LoadStrU8(IDS_EMAILFILES_BODY), (CH*)NULL);
    CMapiMessageT<CH> message;
    ZeroMemory(&message, sizeof(message));
    message.lpszSubject = &subject[0];
    message.lpszNoteText = &body[0];
    message.nFileCount = files.Count;
    message.lpFiles = desc.data();
    return fn(0, 0 /* no parent: we are non-modal */, &message, MAPI_LOGON_UI | MAPI_DIALOG, 0);
}

static std::string MailSubject(TDirectArray<char*>& files)
{
    std::vector<const char*> names(files.Count);
    for (int i = 0; i < files.Count; i++)
        names[i] = SalMailFileName(files[i]);
    std::string head = LoadStrU8(IDS_EMAILFILES_SUBJECT);
    return SalMailSubject(head.c_str(), names.data(), files.Count);
}

BOOL CSimpleMAPI::SendMail()
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::SendMail()");
    if (HLibrary == NULL || FileNames.Count == 0)
    {
        TRACE_E("CSimpleMAPI::SendMail(): no library or no file");
        return FALSE;
    }
    ULONG ret = MAPI_E_INSUFFICIENT_MEMORY;
    try
    {
        std::string subject = MailSubject(FileNames);
        ret = MAPISendMailW != NULL ? CallSendMail<WCHAR>(MAPISendMailW, FileNames, subject)
                                    : CallSendMail<char>(MAPISendMail, FileNames, subject);
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
    }
    if (ret == SUCCESS_SUCCESS || ret == MAPI_USER_ABORT)
        return TRUE;
    // the main window tells the user: a box of this thread could be cut off by the end of the program
    TRACE_I("CSimpleMAPI::SendMail(): the mail app returned " << ret);
    try
    {
        CMailFailure failure = {App.Name, ret};
        CEnterCriticalSection enter(MailFailuresCS);
        MailFailures.push_back(failure);
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
    }
    if (HNotify != NULL)
        PostMessage(HNotify, WM_USER_MAILFAILED, 0, 0);
    return FALSE;
}

void ShowMailFailures(HWND hParent)
{
    CALL_STACK_MESSAGE1("ShowMailFailures()");
    std::vector<CMailFailure> list;
    {
        CEnterCriticalSection enter(MailFailuresCS);
        list.swap(MailFailures);
    }
    for (size_t i = 0; i < list.size(); i++)
    {
        CSalHeapString text;
        if (text.Printf(LoadStrU8(IDS_EMAILFILES_MAPIFAILED), list[i].App.c_str(), list[i].Code))
            SalMessageBox(hParent, text.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    }
}

//
// ****************************************************************************
// the message file
//

// "%TEMP%\TandemCommanderMail\"; "" on error
static std::wstring MailDraftFolderW()
{
    std::wstring dir(MAX_PATH + 2, 0); // GetTempPathW gives at most MAX_PATH + 1 units
    DWORD len = GetTempPathW((DWORD)dir.size(), &dir[0]);
    if (len == 0 || len >= dir.size())
        return std::wstring();
    dir.resize(len);
    return dir + L"TandemCommanderMail\\";
}

// a real folder, not a link: nothing is ever written or deleted through a link
static BOOL IsRealFolderW(const std::wstring& dirWithBackslash)
{
    std::wstring dir(dirWithBackslash, 0, dirWithBackslash.size() - 1);
    DWORD attr = GetFileAttributesW(dir.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0 && (attr & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
}

BOOL DeleteOldMailDrafts()
{
    CALL_STACK_MESSAGE1("DeleteOldMailDrafts()");
    BOOL left = FALSE;
    try
    {
        std::wstring dir = MailDraftFolderW();
        if (dir.empty() || !IsRealFolderW(dir))
            return FALSE;
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        WIN32_FIND_DATAW data;
        HANDLE find = HANDLES_Q(FindFirstFileW((dir + L"*.eml").c_str(), &data));
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                if ((data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0 ||
                    !SalMailIsDraftNameW(data.cFileName))
                {
                    continue; // not ours
                }
                if (!SalMailDraftIsOld(data.ftLastWriteTime, now) || !DeleteFileW((dir + data.cFileName).c_str()))
                    left = TRUE; // too new, or still open in the mail app
            } while (FindNextFileW(find, &data));
            HANDLES(FindClose(find));
        }
        if (!left)
            RemoveDirectoryW(dir.c_str()); // only when it is empty
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
    }
    return left;
}

static BOOL WriteAll(HANDLE file, const std::string& text, DWORD* err)
{
    DWORD written;
    if (!WriteFile(file, text.data(), (DWORD)text.size(), &written, NULL))
    {
        *err = GetLastError();
        return FALSE;
    }
    if (written != text.size())
    {
        *err = ERROR_DISK_FULL;
        return FALSE;
    }
    return TRUE;
}

BOOL CSimpleMAPI::WriteDraft(HANDLE file, const char* hex, DWORD* err, const char** failedFile)
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::WriteDraft()");
    std::vector<BYTE> buf(SAL_MAIL_LINE_BYTES * 4096); // whole lines of base64
    std::string out = SalMailHead(SalMailCleanU8(MailSubject(FileNames).c_str()), LoadStrU8(IDS_EMAILFILES_BODY), hex);
    if (!WriteAll(file, out, err))
        return FALSE;
    ULONGLONG total = 0;
    for (int i = 0; i < FileNames.Count; i++)
    {
        HANDLE in = SalCreateFile(FileNames[i], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                                  OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (in == INVALID_HANDLE_VALUE)
        {
            *err = GetLastError();
            *failedFile = FileNames[i];
            return FALSE;
        }
        BOOL ok = TRUE;
        try
        {
            ok = WriteAll(file, SalMailPartHead(SalMailCleanU8(SalMailFileName(FileNames[i])), hex), err);
            DWORD have = 0;
            while (ok)
            {
                if (UserWantsToCancelSafeWaitWindow())
                {
                    *err = ERROR_CANCELLED;
                    ok = FALSE;
                    break;
                }
                DWORD read = 0;
                if (!ReadFile(in, &buf[have], (DWORD)buf.size() - have, &read, NULL))
                {
                    *err = GetLastError();
                    *failedFile = FileNames[i];
                    ok = FALSE;
                    break;
                }
                have += read;
                total += read;
                if (total > SAL_MAIL_MAX_BYTES) // a file that grew, or a link to a larger one
                {
                    *err = ERROR_FILE_TOO_LARGE;
                    ok = FALSE;
                    break;
                }
                if (have == buf.size() || read == 0) // a read may give less than asked before the end
                {
                    out.clear();
                    SalMailBase64(buf.data(), have, TRUE, out);
                    ok = WriteAll(file, out, err);
                    have = 0;
                }
                if (read == 0)
                    break;
            }
        }
        catch (...)
        {
            HANDLES(CloseHandle(in));
            throw;
        }
        HANDLES(CloseHandle(in));
        if (!ok)
            return FALSE;
    }
    return WriteAll(file, SalMailEnd(hex), err);
}

// opens the message file in the app by the app's own registration for .eml - never by the default app
// of .eml, which may be another mail program. S_FALSE = the app does not open such files
static HRESULT OpenInMailApp(const CSalMailApp& app, const WCHAR* path)
{
    IEnumAssocHandlers* list = NULL;
    HRESULT hr = SHAssocEnumHandlers(L".eml", ASSOC_FILTER_NONE, &list);
    if (FAILED(hr))
        return hr;
    HRESULT res = S_FALSE;
    IAssocHandler* handler;
    while (res == S_FALSE && list->Next(1, &handler, NULL) == S_OK)
    {
        BOOL match = FALSE;
        if (handler->IsRecommended() == S_OK) // it registered .eml; the others open any file (editors, browsers)
        {
            IObjectWithAppUserModelID* withId = NULL;
            PWSTR id = NULL;
            if (SUCCEEDED(handler->QueryInterface(IID_PPV_ARGS(&withId))))
            {
                if (FAILED(withId->GetAppID(&id)))
                    id = NULL;
                withId->Release();
            }
            PWSTR name = NULL;
            if (FAILED(handler->GetName(&name)))
                name = NULL;
            match = SalMailSameApp(app.AppId.c_str(), id != NULL ? id : L"", name != NULL && SameProgramW(name, app.Exe));
            CoTaskMemFree(id);
            CoTaskMemFree(name);
        }
        if (match)
        {
            IShellItem* item = NULL;
            IDataObject* data = NULL;
            res = SHCreateItemFromParsingName(path, NULL, IID_PPV_ARGS(&item));
            if (SUCCEEDED(res))
                res = item->BindToHandler(NULL, BHID_DataObject, IID_PPV_ARGS(&data));
            if (SUCCEEDED(res))
                res = handler->Invoke(data);
            if (res == S_FALSE)
                res = S_OK;
            if (data != NULL)
                data->Release();
            if (item != NULL)
                item->Release();
        }
        handler->Release();
    }
    list->Release();
    return res;
}

BOOL CSimpleMAPI::OpenDraft(HWND hParent)
{
    CALL_STACK_MESSAGE1("CSimpleMAPI::OpenDraft()");
    CSalHeapString text;
    char limit[100];
    PrintDiskSize(limit, CQuadWord().SetUI64(SAL_MAIL_MAX_BYTES), 0, TRUE);
    if (TotalSize > CQuadWord().SetUI64(SAL_MAIL_MAX_BYTES))
    {
        if (text.Printf(LoadStrU8(IDS_EMAILFILES_TOOLARGE), limit))
            SalMessageBox(hParent, text.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    DWORD err = ERROR_SUCCESS;
    const char* failedFile = NULL;
    std::wstring path;
    std::wstring dir = MailDraftFolderW();
    HANDLE file = INVALID_HANDLE_VALUE;
    BYTE rnd[16];
    char hex[33] = "";
    if (dir.empty() || !SalGenRandom(rnd, sizeof(rnd)))
        err = ERROR_PATH_NOT_FOUND;
    else
    {
        SalMailHex(rnd, hex);
        path = dir + std::wstring(hex, hex + 32) + L".eml";
        for (int i = 0; i < 3 && file == INVALID_HANDLE_VALUE; i++) // another instance may just remove the empty folder
        {
            CreateDirectoryW(dir.c_str(), NULL);
            if (!IsRealFolderW(dir))
            {
                err = ERROR_PATH_NOT_FOUND;
                continue;
            }
            file = HANDLES_Q(CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                         FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, NULL));
            err = file == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        }
    }
    if (file != INVALID_HANDLE_VALUE)
    {
        // looks for old message files until none is left, also when this one cannot be deleted below
        SetTimer(HNotify, IDT_MAILDRAFTS, 10 * 60 * 1000, NULL);
        HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
        GetAsyncKeyState(VK_ESCAPE); // initialize GetAsyncKeyState - see help
        // the main window, not a panel: it is shown only while this window is the foreground one
        CreateSafeWaitWindow(LoadStrU8(IDS_EMAILFILES_PREPARING), NULL, 1000, TRUE, HNotify);
        BOOL ok = FALSE;
        try
        {
            ok = WriteDraft(file, hex, &err, &failedFile);
        }
        catch (const std::bad_alloc&)
        {
            err = ERROR_NOT_ENOUGH_MEMORY;
        }
        DestroySafeWaitWindow();
        SetCursor(oldCur);
        if (!HANDLES(CloseHandle(file)) && ok)
        {
            err = GetLastError();
            ok = FALSE;
        }
        if (ok)
            err = ERROR_SUCCESS;
        else
            DeleteFileW(path.c_str());
    }
    if (err == ERROR_CANCELLED)
    {
        MSG msg; // discard the buffered ESC
        while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
            ;
        return FALSE;
    }
    if (err != ERROR_SUCCESS)
    {
        BOOL ok;
        if (failedFile != NULL)
            ok = text.Printf(LoadStrU8(IDS_EMAILFILES_READERR), failedFile, GetErrorText(err));
        else if (err == ERROR_FILE_TOO_LARGE)
            ok = text.Printf(LoadStrU8(IDS_EMAILFILES_TOOLARGE), limit);
        else
        {
            char* dirU8 = SalWToU8Alloc(dir.c_str());
            ok = text.Printf(LoadStrU8(IDS_EMAILFILES_WRITEERR), dirU8 != NULL ? dirU8 : "", GetErrorText(err));
            free(dirU8);
        }
        if (ok)
            SalMessageBox(hParent, text.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
    HRESULT hr = OpenInMailApp(App, path.c_str());
    SetCursor(oldCur);
    if (hr == S_OK)
        return TRUE;
    DeleteFileW(path.c_str());
    BOOL ok;
    if (hr == S_FALSE)
        ok = text.Printf(LoadStrU8(IDS_EMAILFILES_NOFILES), App.Name.c_str());
    else
        ok = text.Printf(LoadStrU8(IDS_EMAILFILES_NOTOPENED), App.Name.c_str(),
                         GetErrorText(HRESULT_FACILITY(hr) == FACILITY_WIN32 ? HRESULT_CODE(hr) : hr));
    if (ok)
        SalMessageBox(hParent, text.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    return FALSE;
}

//
// ****************************************************************************
// the thread of the Simple MAPI call
//

unsigned SimpleMAPISendMailThreadBody(void* param)
{
    CALL_STACK_MESSAGE1("SimpleMAPISendMailThreadBody()");
    SetThreadNameInVCAndTrace("MapiSendMail");
    TRACE_I("Begin");
    // lower the thread priority to "normal" so the operation does not burden the machine too much
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

    CSimpleMAPI* mapi = (CSimpleMAPI*)param;
    BOOL ret = mapi->SendMail();
    delete mapi;

    TRACE_I("End");
    return ret ? 1 : 0;
}

unsigned SimpleMAPISendMailThreadEH(void* param)
{
    CALL_STACK_MESSAGE_NONE
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return SimpleMAPISendMailThreadBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread SimpleMAPISendMailThreadBody: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // harder exit (this call still performs some operations)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI SimpleMAPISendMailThread(void* param)
{
    CALL_STACK_MESSAGE_NONE
    CCallStack stack;
    return SimpleMAPISendMailThreadEH(param);
}

BOOL SimpleMAPISendMail(HWND hParent, CSimpleMAPI* mapi)
{
    CALL_STACK_MESSAGE1("SimpleMAPISendMail()");
    DeleteOldMailDrafts();
    HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
    BOOL ret = FALSE;
    try
    {
        if (mapi->LoadClient())
        {
            DWORD threadID;
            HANDLE thread = HANDLES(CreateThread(NULL, 0, SimpleMAPISendMailThread, mapi, 0, &threadID));
            if (thread != NULL)
            {
                mapi = NULL;          // the thread deletes it
                AddAuxThread(thread); // add the thread among existing viewers (killed on exit)
                ret = TRUE;
            }
            else
                TRACE_E("Unable to start SimpleMAPISendMailThread thread.");
        }
        else
        {
            SetCursor(hOldCur);
            ret = mapi->OpenDraft(hParent);
        }
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
    }
    delete mapi;
    SetCursor(hOldCur);
    return ret;
}

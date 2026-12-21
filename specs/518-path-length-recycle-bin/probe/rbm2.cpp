// Measurement 2: per-item veto codes of IFileOperation, the first-operation quirk, and the order of
// the shell's own questions against PreDeleteItem. Usage: rbm2.exe <root> skip|first|confirm [hexcode]
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <uiautomation.h>
#pragma comment(lib, "oleaut32.lib")

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

static std::wstring Root;
static DWORD T0;

static void Log(const wchar_t* fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    wprintf(L"[%5lu] ", GetTickCount() - T0);
    vwprintf(fmt, a);
    wprintf(L"\n");
    fflush(stdout);
    va_end(a);
}

static void MakeDirs(const std::wstring& path)
{
    std::wstring lp = L"\\\\?\\" + path;
    size_t pos = lp.find(L'\\', 7);
    while (pos != std::wstring::npos)
    {
        CreateDirectoryW(lp.substr(0, pos).c_str(), NULL);
        pos = lp.find(L'\\', pos + 1);
    }
    CreateDirectoryW(lp.c_str(), NULL);
}
static void MakeFile(const std::wstring& path)
{
    MakeDirs(path.substr(0, path.rfind(L'\\')));
    HANDLE h = CreateFileW((L"\\\\?\\" + path).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, "x", 1, &w, NULL);
    CloseHandle(h);
}
static bool Exists(const std::wstring& path) { return GetFileAttributesW((L"\\\\?\\" + path).c_str()) != INVALID_FILE_ATTRIBUTES; }
static __int64 BinCount()
{
    SHQUERYRBINFO q = {sizeof(q)};
    if (SHQueryRecycleBinW(Root.substr(0, 3).c_str(), &q) != S_OK)
        return -1;
    return q.i64NumItems;
}
static std::wstring Deep(const std::wstring& tag, int units)
{
    std::wstring dir = Root + L"\\" + tag;
    int n = 0;
    while ((int)dir.size() + 1 + 150 < units)
        dir += L"\\" + std::wstring(100, (wchar_t)(L'a' + (n++ % 26)));
    return dir + L"\\" + std::wstring(units - (int)dir.size() - 1, L'f');
}
static void RemoveTree(const std::wstring& path)
{
    std::wstring lp = L"\\\\?\\" + path;
    DWORD a = GetFileAttributesW(lp.c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return;
    if (a & FILE_ATTRIBUTE_DIRECTORY)
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((lp + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
                if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L".."))
                    RemoveTree(path + L"\\" + fd.cFileName);
            while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryW(lp.c_str());
    }
    else
        DeleteFileW(lp.c_str());
}

static std::wstring ItemName(IShellItem* it)
{
    std::wstring r = L"?";
    PWSTR s = NULL;
    if (it && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &s)))
    {
        r = s;
        CoTaskMemFree(s);
        if (r.size() > 40)
            r = L"..." + r.substr(r.size() - 40) + L" (" + std::to_wstring(r.size()) + L")";
    }
    return r;
}

class Sink : public IFileOperationProgressSink
{
public:
    LONG Ref = 1;
    int Tag = -1;
    HRESULT Veto = S_OK; // returned from PreDeleteItem for an item the shell would not recycle
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv)
    {
        if (riid == IID_IUnknown || riid == IID_IFileOperationProgressSink)
        {
            *ppv = (IFileOperationProgressSink*)this;
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&Ref); }
    STDMETHODIMP_(ULONG) Release() { return InterlockedDecrement(&Ref); }
    STDMETHODIMP StartOperations() { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT hr)
    {
        Log(L"FinishOperations 0x%X", hr);
        return S_OK;
    }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreDeleteItem(DWORD flags, IShellItem* it)
    {
        bool rec = (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) != 0;
        HRESULT r = rec ? S_OK : Veto;
        Log(L"Pre  sink=%d flags=0x%X recycle=%d %s -> 0x%X", Tag, flags, rec, ItemName(it).c_str(), r);
        return r;
    }
    STDMETHODIMP PostDeleteItem(DWORD flags, IShellItem* it, HRESULT hr, IShellItem* newItem)
    {
        Log(L"Post sink=%d flags=0x%X hr=0x%X newItem=%d %s", Tag, flags, hr, newItem != NULL, ItemName(it).c_str());
        return S_OK;
    }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) { return S_OK; }
    STDMETHODIMP ResetTimer() { return S_OK; }
    STDMETHODIMP PauseTimer() { return S_OK; }
    STDMETHODIMP ResumeTimer() { return S_OK; }
};

static void Ifo(const std::vector<std::wstring>& paths, DWORD flags, HRESULT veto)
{
    IFileOperation* op = NULL;
    CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
    op->SetOperationFlags(flags);
    Sink s;
    s.Veto = veto;
    DWORD cookie = 0;
    op->Advise(&s, &cookie);
    for (auto& p : paths)
    {
        IShellItem* it = NULL;
        HRESULT hr = SHCreateItemFromParsingName(p.c_str(), NULL, IID_PPV_ARGS(&it));
        if (FAILED(hr))
        {
            Log(L"parse failed 0x%X", hr);
            continue;
        }
        op->DeleteItem(it, NULL);
        it->Release();
    }
    __int64 b0 = BinCount();
    HRESULT r = op->PerformOperations();
    BOOL ab = FALSE;
    op->GetAnyOperationsAborted(&ab);
    Log(L"Perform=0x%X aborted=%d binDelta=%lld", r, ab, BinCount() - b0);
    op->Unadvise(cookie);
    op->Release();
}


// UI Automation: log the texts of a DirectUI window and invoke the button named Yes / Ano
static void UiaAnswer(HWND h, bool invoke)
{
    IUIAutomation* uia = NULL;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia))))
        return;
    IUIAutomationElement* root = NULL;
    if (SUCCEEDED(uia->ElementFromHandle(h, &root)) && root)
    {
        IUIAutomationCondition* all = NULL;
        uia->CreateTrueCondition(&all);
        IUIAutomationElementArray* arr = NULL;
        root->FindAll(TreeScope_Descendants, all, &arr);
        int n = 0;
        if (arr)
            arr->get_Length(&n);
        for (int i = 0; i < n; i++)
        {
            IUIAutomationElement* e = NULL;
            arr->GetElement(i, &e);
            BSTR name = NULL;
            CONTROLTYPEID ct = 0;
            e->get_CurrentName(&name);
            e->get_CurrentControlType(&ct);
            if (name && name[0])
                Log(L"uia:   type=%d name='%s'", ct, name);
            if (invoke && ct == UIA_ButtonControlTypeId && name && (wcscmp(name, L"Ano") == 0 || wcscmp(name, L"Yes") == 0))
            {
                IUIAutomationInvokePattern* ip = NULL;
                if (SUCCEEDED(e->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&ip))) && ip)
                {
                    Log(L"uia: invoking '%s'", name);
                    ip->Invoke();
                    ip->Release();
                }
            }
            if (name)
                SysFreeString(name);
            e->Release();
        }
        if (arr)
            arr->Release();
        all->Release();
        root->Release();
    }
    uia->Release();
}

static DWORD WINAPI Watcher(LPVOID)
{
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    std::vector<HWND> seen;
    for (int i = 0; i < 60; i++)
    {
        Sleep(500);
        struct Ctx
        {
            std::vector<HWND>* seen;
            int i;
        } ctx = {&seen, i};
        EnumWindows([](HWND h, LPARAM lp) -> BOOL {
            Ctx* c = (Ctx*)lp;
            DWORD pid;
            GetWindowThreadProcessId(h, &pid);
            if (pid != GetCurrentProcessId() || !IsWindowVisible(h))
                return TRUE;
            for (HWND s : *c->seen)
                if (s == h)
                {
                    if (c->i % 10 == 9) // after 5 s close it (= Cancel / No)
                    {
                        wchar_t wc[64];
                        GetClassNameW(h, wc, 64);
                        if (wcscmp(wc, L"OperationStatusWindow") == 0)
                        {
                            UiaAnswer(h, _wgetenv(L"WATCH_YES") != NULL);
                            if (_wgetenv(L"WATCH_YES") != NULL)
                                return TRUE;
                        }
                        HWND yes = GetDlgItem(h, 6);
                        if (_wgetenv(L"WATCH_YES") != NULL && yes != NULL)
                        {
                            Log(L"watcher: answering Yes in %p", h);
                            PostMessageW(yes, BM_CLICK, 0, 0);
                        }
                        else
                        {
                            Log(L"watcher: closing %p", h);
                            PostMessageW(h, WM_CLOSE, 0, 0);
                        }
                    }
                    return TRUE;
                }
            c->seen->push_back(h);
            wchar_t t[512], cls[128];
            GetWindowTextW(h, t, 512);
            GetClassNameW(h, cls, 128);
            Log(L"watcher: window %p class=%s title='%s'", h, cls, t);
            EnumChildWindows(h, [](HWND ch, LPARAM) -> BOOL {
                wchar_t t2[512], c2[128];
                GetWindowTextW(ch, t2, 512);
                GetClassNameW(ch, c2, 128);
                if (t2[0])
                    Log(L"watcher:    child class=%s id=%d text='%s'", c2, GetDlgCtrlID(ch), t2);
                return TRUE;
            }, 0);
            return TRUE;
        }, (LPARAM)&ctx);
    }
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3)
        return 2;
    T0 = GetTickCount();
    Root = argv[1];
    std::wstring mode = argv[2];
    HRESULT veto = argc > 3 ? (HRESULT)wcstoul(argv[3], NULL, 16) : HRESULT_FROM_WIN32(ERROR_CANCELLED);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    MakeDirs(Root);
    const DWORD quiet = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE;
    if (mode == L"first")
    {
        int len = argc > 3 ? _wtoi(argv[3]) : 270;
        for (int i = 0; i < 2; i++)
        {
            std::wstring f = Deep(L"q", len);
            MakeFile(f);
            Log(L"first-op quirk, attempt %d", i);
            Ifo({f}, quiet, S_OK);
            Log(L"exists=%d", Exists(f));
            RemoveTree(Root + L"\\q");
        }
    }
    else if (mode == L"confirmtree")
    {
        std::wstring w = Root + L"\\warm.txt";
        MakeFile(w);
        Ifo({w}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, S_OK);
        CreateThread(NULL, 0, Watcher, NULL, 0, NULL);
        std::wstring t = Root + L"\\t";
        std::wstring g = Deep(L"t\\deep", 320);
        MakeFile(g);
        MakeFile(t + L"\\short.txt");
        std::wstring s2 = Root + L"\\s2.txt";
        MakeFile(s2);
        Log(L"== [folder holding a 320-unit file, short file], shell confirmations on, no veto");
        Ifo({t, s2}, FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE, S_OK);
        Log(L"exists folder=%d deep=%d short=%d s2=%d", Exists(t), Exists(g), Exists(t + L"\\short.txt"), Exists(s2));
        RemoveTree(t);
        RemoveTree(s2);
        MakeFile(g);
        MakeFile(t + L"\\short.txt");
        MakeFile(s2);
        Log(L"== the same through SHFileOperationW (FOF_ALLOWUNDO only, as the panel calls it)");
        std::wstring lst = t + L'\0' + s2 + L'\0' + L'\0';
        SHFILEOPSTRUCTW fo = {};
        fo.wFunc = FO_DELETE;
        fo.pFrom = lst.c_str();
        fo.fFlags = FOF_ALLOWUNDO;
        int r = SHFileOperationW(&fo);
        Log(L"SHFileOperationW=0x%X aborted=%d exists folder=%d deep=%d s2=%d", r, fo.fAnyOperationsAborted, Exists(t), Exists(g), Exists(s2));
    }
    else if (mode == L"errui")
    {
        // FOF_NOCONFIRMATION without FOF_NOERRORUI: does the veto code bring a shell error box?
        std::wstring w = Root + L"\\warm.txt";
        MakeFile(w);
        Ifo({w}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, S_OK);
        CreateThread(NULL, 0, Watcher, NULL, 0, NULL);
        std::wstring g = Deep(L"e", 320);
        MakeFile(g);
        std::wstring s2 = Root + L"\\s2.txt";
        MakeFile(s2);
        Log(L"== [deep 320 file, short], NOCONFIRMATION without NOERRORUI, veto 0x%X", veto);
        Ifo({g, s2}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOFX_RECYCLEONDELETE, veto);
        Log(L"exists deep=%d s2=%d", Exists(g), Exists(s2));
        RemoveTree(Root + L"\\e");
        RemoveTree(s2);
        // a locked file: what does the shell do without NOERRORUI
        std::wstring lk = Root + L"\\locked.txt";
        MakeFile(lk);
        HANDLE hl = CreateFileW(lk.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        Log(L"== locked file, NOCONFIRMATION without NOERRORUI");
        Ifo({lk}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOFX_RECYCLEONDELETE, veto);
        Log(L"== locked file, NOCONFIRMATION with NOERRORUI");
        Ifo({lk}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, veto);
        CloseHandle(hl);
        Log(L"exists locked=%d", Exists(lk));
    }
    else if (mode == L"peritem")
    {
        std::wstring w = Root + L"\\warm.txt";
        MakeFile(w);
        Ifo({w}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, S_OK);
        std::wstring a = Root + L"\\a.txt", t = Root + L"\\t", c = Root + L"\\c.txt";
        MakeFile(a);
        MakeFile(Deep(L"t", 320));
        MakeFile(t + L"\\s.txt");
        MakeFile(c);
        IFileOperation* op = NULL;
        CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
        op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOFX_RECYCLEONDELETE);
        Sink global;
        global.Tag = 99;
        global.Veto = S_OK;
        DWORD cookie;
        op->Advise(&global, &cookie);
        Sink per[3];
        std::wstring items[3] = {a, t, c};
        for (int i = 0; i < 3; i++)
        {
            per[i].Tag = i;
            per[i].Veto = veto;
            IShellItem* it = NULL;
            SHCreateItemFromParsingName(items[i].c_str(), NULL, IID_PPV_ARGS(&it));
            op->DeleteItem(it, &per[i]);
            it->Release();
        }
        HRESULT r = op->PerformOperations();
        BOOL ab = FALSE;
        op->GetAnyOperationsAborted(&ab);
        Log(L"Perform=0x%X aborted=%d; exists a=%d t=%d c=%d", r, ab, Exists(a), Exists(t), Exists(c));
        op->Unadvise(cookie);
        op->Release();
    }
    else if (mode == L"prefix")
    {
        // fresh process: the \\?\ form of the path given to the shell, vetoing any permanent delete
        for (int a = 3; a < argc; a++)
        {
            int len = _wtoi(argv[a]);
            std::wstring f = Deep(L"x", len);
            MakeFile(f);
            Log(L"== prefixed file %d units", len);
            Ifo({L"\\\\?\\" + f}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, HRESULT_FROM_WIN32(ERROR_CANCELLED));
            Log(L"exists=%d", Exists(f));
            RemoveTree(Root + L"\\x");
            std::wstring t = Root + L"\\y";
            std::wstring g = Deep(L"y", len);
            MakeFile(g);
            MakeFile(t + L"\\short.txt");
            Log(L"== prefixed folder holding a file of %d units", len);
            Ifo({L"\\\\?\\" + t}, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE, HRESULT_FROM_WIN32(ERROR_CANCELLED));
            Log(L"exists folder=%d deep=%d", Exists(t), Exists(g));
            RemoveTree(t);
        }
    }
    else if (mode == L"parsebin")
    {
        // the largest length SHCreateItemFromParsingName accepts (binary search)
        int lo = 32700, hi = 32760; // lo parses, hi fails (measured)
        while (hi - lo > 1)
        {
            int mid = (lo + hi) / 2;
            std::wstring f = Deep(L"p", mid);
            MakeFile(f);
            IShellItem* it = NULL;
            HRESULT hr = SHCreateItemFromParsingName(f.c_str(), NULL, IID_PPV_ARGS(&it));
            Log(L"parse %d units (exists %d): 0x%X", (int)f.size(), Exists(f), hr);
            if (it)
                it->Release();
            if (SUCCEEDED(hr))
                lo = mid;
            else
                hi = mid;
            RemoveTree(Root + L"\\p");
        }
        Log(L"largest parsed: %d units", lo);
    }
    else if (mode == L"parse")
    {
        for (int len : {1000, 10000, 32000, 32700, 32760})
        {
            std::wstring f = Deep(L"p", len);
            MakeFile(f);
            IShellItem* it = NULL;
            HRESULT hr = SHCreateItemFromParsingName(f.c_str(), NULL, IID_PPV_ARGS(&it));
            Log(L"parse %d units: 0x%X exists=%d", (int)f.size(), hr, Exists(f));
            if (it)
                it->Release();
            if (SUCCEEDED(hr))
                Ifo({f}, FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI, S_OK); // permanent
            Log(L"after permanent delete exists=%d", Exists(f));
            RemoveTree(Root + L"\\p");
        }
    }
    else if (mode == L"skip")
    {
        std::wstring w = Root + L"\\warm.txt";
        MakeFile(w);
        Ifo({w}, quiet, S_OK);
        std::wstring a = Root + L"\\m\\a.txt", b = Deep(L"m\\b", 320), c = Root + L"\\m\\c.txt";
        MakeFile(a);
        MakeFile(b);
        MakeFile(c);
        Log(L"== three items [short, deep 320, short], veto 0x%X", veto);
        Ifo({a, Root + L"\\m\\b", c}, quiet, veto);
        Log(L"exists a=%d b=%d c=%d bfolder=%d", Exists(a), Exists(b), Exists(c), Exists(Root + L"\\m\\b"));
        RemoveTree(Root + L"\\m");
        std::wstring t1 = Root + L"\\t\\s1.txt", t2 = Deep(L"t\\deep", 320), t3 = Root + L"\\t\\sub\\s3.txt";
        MakeFile(t1);
        MakeFile(t2);
        MakeFile(t3);
        Log(L"== a folder [short file, deep 320 file, sub\\short], veto 0x%X", veto);
        Ifo({Root + L"\\t"}, quiet, veto);
        Log(L"exists t=%d s1=%d deep=%d s3=%d", Exists(Root + L"\\t"), Exists(t1), Exists(t2), Exists(t3));
        RemoveTree(Root + L"\\t");
    }
    else if (mode == L"confirm")
    {
        std::wstring w = Root + L"\\warm.txt";
        MakeFile(w);
        Ifo({w}, quiet, S_OK);
        CreateThread(NULL, 0, Watcher, NULL, 0, NULL);
        std::wstring b = Deep(L"c", 320);
        MakeFile(b);
        Log(L"== deep 320 file, shell confirmations on (FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE), veto 0x%X", veto);
        Ifo({b}, FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE, veto);
        Log(L"exists=%d", Exists(b));
        std::wstring b2 = Deep(L"c2", 320);
        MakeFile(b2);
        Log(L"== deep 320 file, + FOF_WANTNUKEWARNING, veto 0x%X", veto);
        Ifo({b2}, FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_WANTNUKEWARNING, veto);
        Log(L"exists=%d", Exists(b2));
        std::wstring b3 = Deep(L"c3", 320);
        MakeFile(b3);
        Log(L"== deep 320 file, shell confirmations on, no veto (what the shell asks)");
        Ifo({b3}, FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE, S_OK);
        Log(L"exists=%d", Exists(b3));
        SHELLFLAGSTATE sfs = {};
        SHGetSettings(&sfs, SSF_NOCONFIRMRECYCLE);
        Log(L"SSF_NOCONFIRMRECYCLE=%d", sfs.fNoConfirmRecycle);
    }
    RemoveTree(Root);
    CoUninitialize();
    return 0;
}

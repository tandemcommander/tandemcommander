#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <stdio.h>
#include <string>
#include <vector>
typedef std::wstring S;
static S X(const S& p) { return L"\\\\?\\" + p; }
static void MkF(const S& p, const char* t)
{
    HANDLE h = CreateFileW(X(p).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    if (h == INVALID_HANDLE_VALUE) { printf("mkfile err %lu %ls\n", GetLastError(), p.c_str()); return; }
    WriteFile(h, t, (DWORD)strlen(t), &w, NULL);
    CloseHandle(h);
}
static void MkD(const S& p) { if (!CreateDirectoryW(X(p).c_str(), NULL)) printf("mkdir err %lu %ls\n", GetLastError(), p.c_str()); }
static void Dump(const S& p, int ind)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((X(p) + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) { printf("%*s(no dir %ls)\n", ind, "", p.c_str()); return; }
    do
    {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        S f = p + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { printf("%*s[%ls]\n", ind, "", fd.cFileName); Dump(f, ind + 2); }
        else
        {
            char b[100] = ""; DWORD r = 0;
            HANDLE x = CreateFileW(X(f).c_str(), GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
            if (x != INVALID_HANDLE_VALUE) { ReadFile(x, b, 99, &r, NULL); b[r] = 0; CloseHandle(x); }
            printf("%*s'%ls' = %s\n", ind, "", fd.cFileName, b);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static void Del(const S& p)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((X(p) + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            S f = p + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) Del(f); else DeleteFileW(X(f).c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(X(p).c_str());
}
struct Sink : IFileOperationProgressSink
{
    LONG ref = 1;
    STDMETHODIMP QueryInterface(REFIID r, void** p) { if (r == IID_IUnknown || r == IID_IFileOperationProgressSink) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return ++ref; }
    STDMETHODIMP_(ULONG) Release() { return --ref; }
    STDMETHODIMP StartOperations() { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT) { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreDeleteItem(DWORD f, IShellItem* i) { PWSTR n = 0; if (i) i->GetDisplayName(SIGDN_FILESYSPATH, &n); printf("   pre 0x%x %ls\n", f, n ? n : L"?"); CoTaskMemFree(n);
        if (!(f & TSF_DELETE_RECYCLE_IF_POSSIBLE)) return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE); return S_OK; }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem* i, HRESULT hr, IShellItem* n2) { PWSTR n = 0; if (i) i->GetDisplayName(SIGDN_FILESYSPATH, &n); printf("   post 0x%08x %ls new=%d\n", hr, n ? n : L"?", n2 != NULL); CoTaskMemFree(n);
        if (n2) { PWSTR q = 0; n2->GetDisplayName(SIGDN_FILESYSPATH, &q); if (q) { printf("   recycled as %ls\n", q); CoTaskMemFree(q); } } return S_OK; }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) { return S_OK; }
    STDMETHODIMP ResetTimer() { return S_OK; }
    STDMETHODIMP PauseTimer() { return S_OK; }
    STDMETHODIMP ResumeTimer() { return S_OK; }
};
static void Parse(const S& p)
{
    PIDLIST_ABSOLUTE id = NULL;
    HRESULT hr = SHParseDisplayName(p.c_str(), NULL, &id, 0, NULL);
    PWSTR n = NULL;
    if (id) SHGetNameFromIDList(id, SIGDN_FILESYSPATH, &n);
    printf(" parse '%ls' -> 0x%08x '%ls'\n", p.c_str(), hr, n ? n : L"-");
    CoTaskMemFree(n); CoTaskMemFree(id);
}
static void Recycle(const S& p)
{
    IFileOperation* op = NULL;
    CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&op));
    op->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI);
    IShellItem* it = NULL;
    HRESULT hr = SHCreateItemFromParsingName(p.c_str(), NULL, IID_PPV_ARGS(&it));
    printf(" recycle '%ls' parse 0x%08x\n", p.c_str(), hr);
    if (it) { Sink s; op->DeleteItem(it, &s); hr = op->PerformOperations(); BOOL ab = 0; op->GetAnyOperationsAborted(&ab); printf("  perform 0x%08x aborted %d\n", hr, ab); it->Release(); op->Release(); }
}
static void Pump(int ms) { DWORD t = GetTickCount(); while (GetTickCount() - t < (DWORD)ms) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(20); } }
static void Drop(const S& src, const S& tgt, DWORD eff)
{
    IDataObject* d = NULL;
    HRESULT hr = SHCreateDataObject(NULL, 0, NULL, NULL, IID_PPV_ARGS(&d));
    size_t sz = sizeof(DROPFILES) + (src.size() + 2) * 2;
    HGLOBAL g = GlobalAlloc(GHND, sz);
    DROPFILES* df = (DROPFILES*)GlobalLock(g); df->pFiles = sizeof(DROPFILES); df->fWide = TRUE; memcpy(df + 1, src.c_str(), src.size() * 2); GlobalUnlock(g);
    FORMATETC fe = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; STGMEDIUM sm = {TYMED_HGLOBAL}; sm.hGlobal = g;
    HRESULT h2 = d->SetData(&fe, &sm, TRUE);
    IShellItem* t = NULL; SHCreateItemFromParsingName(tgt.c_str(), NULL, IID_PPV_ARGS(&t));
    IDropTarget* dt = NULL; HRESULT h3 = t->BindToHandler(NULL, BHID_SFUIObject, IID_PPV_ARGS(&dt));
    POINTL pt = {0, 0}; DWORD e = eff;
    HRESULT a = dt->DragEnter(d, MK_LBUTTON, pt, &e); printf(" drop '%ls' eff %lu: create 0x%x set 0x%x bind 0x%x enter 0x%x eff=%lu\n", src.c_str(), eff, hr, h2, h3, a, e);
    e = eff; dt->DragOver(MK_LBUTTON, pt, &e); e = eff; a = dt->Drop(d, eff == DROPEFFECT_MOVE ? MK_SHIFT : MK_CONTROL, pt, &e);
    printf("  drop 0x%x eff=%lu\n", a, e);
    Pump(5000);
}
int wmain(int c, wchar_t** v)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    OleInitialize(NULL);
    S r = S(v[1]) + L"\\tc542m\\fx";
    Del(r); MkD(r);
    S a = r + L"\\a"; MkD(a);
    MkF(a + L"\\twin.", "DOT"); MkF(a + L"\\twin", "PLAIN"); MkF(a + L"\\gap ", "SPACE"); MkF(a + L"\\gap", "NOSPACE"); MkF(a + L"\\lone.", "LONE"); MkF(a + L"\\con", "CON");
    MkD(a + L"\\dir."); MkF(a + L"\\dir.\\in.txt", "INDOT"); MkD(a + L"\\dir"); MkF(a + L"\\dir\\in.txt", "INPLAIN");
    S mode = v[2];
    if (mode == L"parse")
    {
        const wchar_t* n[] = {L"twin.", L"gap ", L"lone.", L"con", L"dir.", L"dir.\\in.txt"};
        for (auto x : n) { Parse(a + L"\\" + x); Parse(X(a + L"\\" + x)); }
        WIN32_FIND_DATAW fd; const wchar_t* q[] = {L"twin.", L"gap ", L"lone.", L"con"};
        for (auto x : q) { HANDLE h = FindFirstFileW(X(a + L"\\" + x).c_str(), &fd); printf(" find '%ls' -> '%ls' err %lu\n", x, h == INVALID_HANDLE_VALUE ? L"-" : fd.cFileName, GetLastError()); FindClose(h); }
    }
    if (mode == L"drop")
    {
        S t = r + L"\\t"; MkD(t);
        Drop(X(a + L"\\twin."), t, DROPEFFECT_COPY); Drop(X(a + L"\\gap "), t, DROPEFFECT_MOVE); Drop(X(a + L"\\lone."), t, DROPEFFECT_COPY); Drop(X(a + L"\\dir."), t, DROPEFFECT_MOVE);
        Drop(X(a + L"\\dir\\in.txt"), t, DROPEFFECT_COPY);
        Dump(r, 1);
    }
    if (mode == L"dropplain")
    {
        S t = r + L"\\t"; MkD(t);
        Drop(a + L"\\twin.", t, DROPEFFECT_COPY); Drop(a + L"\\gap ", t, DROPEFFECT_MOVE);
        Dump(r, 1);
    }
    if (mode == L"bin")
    {
        S b1 = r + L"\\both"; MkD(b1); MkF(b1 + L"\\twin.", "DOT"); MkF(b1 + L"\\twin", "PLAIN");
        S b2 = r + L"\\lone"; MkD(b2); MkF(b2 + L"\\a.txt", "A"); MkF(b2 + L"\\dot.", "DOT"); MkF(b2 + L"\\z.txt", "Z");
        S b3 = r + L"\\dev"; MkD(b3); MkF(b3 + L"\\a.txt", "A"); MkF(b3 + L"\\CON", "CON");
        S b4 = r + L"\\dird"; MkD(b4); MkD(b4 + L"\\d."); MkF(b4 + L"\\d.\\x", "DOT"); MkD(b4 + L"\\d"); MkF(b4 + L"\\d\\x", "PLAIN"); 
        S b5 = r + L"\\plain"; MkD(b5); MkF(b5 + L"\\x", "X");
        Recycle(b1); Recycle(b2); Recycle(b3); Recycle(b4); Recycle(b5);
        Dump(r, 1);
    }
    return 0;
}

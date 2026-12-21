// review 518: does an out-of-process IFileOperation (dllhost surrogate) recycle deeper paths?
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <stdio.h>
#include <string>

struct Sink : IFileOperationProgressSink
{
    LONG ref = 1;
    bool veto;
    Sink(bool v) : veto(v) {}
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
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&ref); }
    STDMETHODIMP_(ULONG) Release() { return InterlockedDecrement(&ref); }
    STDMETHODIMP StartOperations() { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT) { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreDeleteItem(DWORD flags, IShellItem*)
    {
        printf("  PreDeleteItem flags=0x%x\n", flags);
        if (veto && !(flags & TSF_DELETE_RECYCLE_IF_POSSIBLE))
        {
            printf("  -> veto\n");
            return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
        return S_OK;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*)
    {
        printf("  PostDeleteItem hr=0x%08x\n", hr);
        return S_OK;
    }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) { return S_OK; }
    STDMETHODIMP ResetTimer() { return S_OK; }
    STDMETHODIMP PauseTimer() { return S_OK; }
    STDMETHODIMP ResumeTimer() { return S_OK; }
};

static int g_seg = 50;
static std::wstring MakeFixture(const std::wstring& base, int units)
{
    std::wstring p = base;
    CreateDirectoryW(p.c_str(), NULL);
    while ((int)p.size() + 1 + g_seg + 10 < units)
    {
        p += L"\\" + std::wstring(g_seg, L'd');
        CreateDirectoryW(p.c_str(), NULL);
    }
    int nameLen = units - (int)p.size() - 1;
    std::wstring f = p + L"\\" + std::wstring(nameLen, L'f');
    HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        printf("create failed %lu\n", GetLastError());
    else
    {
        DWORD w;
        WriteFile(h, "x", 1, &w, NULL);
        CloseHandle(h);
    }
    return f;
}

int wmain(int argc, wchar_t** argv)
{
    // argv[1] = inproc|local, argv[2] = units, argv[3] = base folder, argv[4] = veto 0/1
    bool local = wcscmp(argv[1], L"local") == 0;
    int units = _wtoi(argv[2]);
    bool veto = argc > 4 && _wtoi(argv[4]) != 0;
    if (argc > 5)
        g_seg = _wtoi(argv[5]);
    std::wstring f = MakeFixture(argv[3], units);
    int comps = 0;
    for (wchar_t c : f)
        if (c == L'\\')
            comps++;
    wchar_t sp[40000];
    DWORD sl = GetShortPathNameW(f.c_str(), sp, 40000);
    printf("%s units=%d comps=%d short=%lu len=%zu exists=%d\n", local ? "LOCAL" : "INPROC", units, comps, sl, f.size(),
           GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IFileOperation* op = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, NULL, local ? CLSCTX_LOCAL_SERVER : CLSCTX_ALL, IID_PPV_ARGS(&op));
    printf("CoCreateInstance hr=0x%08x\n", hr);
    if (FAILED(hr))
        return 1;
    hr = op->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_SILENT);
    printf("SetOperationFlags hr=0x%08x\n", hr);
    IShellItem* item = NULL;
    hr = SHCreateItemFromParsingName(f.c_str(), NULL, IID_PPV_ARGS(&item));
    printf("parse hr=0x%08x\n", hr);
    Sink sink(veto);
    hr = op->DeleteItem(item, &sink);
    printf("DeleteItem hr=0x%08x\n", hr);
    hr = op->PerformOperations();
    BOOL ab = FALSE;
    op->GetAnyOperationsAborted(&ab);
    printf("Perform hr=0x%08x aborted=%d exists after=%d\n", hr, ab, GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES);
    item->Release();
    op->Release();
    CoUninitialize();
    return 0;
}

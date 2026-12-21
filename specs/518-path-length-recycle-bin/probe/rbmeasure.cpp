// Measurement: what SHFileOperationW and IFileOperation do when deleting to the Recycle Bin
// items whose full path has N UTF-16 units (feature: one path-length rule and the Recycle Bin limit).
// Usage: rbmeasure.exe <fixture root (short, under %TEMP%)>
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

static std::wstring Root;

static bool MakeDirs(const std::wstring& path)
{
    std::wstring lp = L"\\\\?\\" + path;
    size_t pos = lp.find(L'\\', 7);
    while (pos != std::wstring::npos)
    {
        CreateDirectoryW(lp.substr(0, pos).c_str(), NULL);
        pos = lp.find(L'\\', pos + 1);
    }
    return CreateDirectoryW(lp.c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static bool MakeFile(const std::wstring& path)
{
    HANDLE h = CreateFileW((L"\\\\?\\" + path).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD w;
    WriteFile(h, "x", 1, &w, NULL);
    CloseHandle(h);
    return true;
}

static bool Exists(const std::wstring& path)
{
    return GetFileAttributesW((L"\\\\?\\" + path).c_str()) != INVALID_FILE_ATTRIBUTES;
}

static __int64 BinCount()
{
    SHQUERYRBINFO q = {sizeof(q)};
    std::wstring drive = Root.substr(0, 3);
    if (SHQueryRecycleBinW(drive.c_str(), &q) != S_OK)
        return -1;
    return q.i64NumItems;
}

// a file whose full path has exactly 'units' UTF-16 units, below Root\<tag>
static std::wstring FileOfLength(const std::wstring& tag, int units)
{
    std::wstring dir = Root + L"\\" + tag;
    // fill with folders of 100 units while more than 150 remain for the name
    int n = 0;
    while ((int)dir.size() + 1 + 150 < units)
    {
        int seg = 100;
        if ((int)dir.size() + 1 + seg + 1 + 20 > units)
            seg = units - (int)dir.size() - 1 - 1 - 20;
        if (seg < 1)
            break;
        dir += L"\\" + std::wstring(seg, (wchar_t)(L'a' + (n++ % 26)));
    }
    int nameLen = units - (int)dir.size() - 1;
    std::wstring name(nameLen, L'f');
    return dir + L"\\" + name;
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
            {
                if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L".."))
                    RemoveTree(path + L"\\" + fd.cFileName);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryW(lp.c_str());
    }
    else
        DeleteFileW(lp.c_str());
}

static int CountItems(const std::wstring& path)
{
    std::wstring lp = L"\\\\?\\" + path;
    DWORD a = GetFileAttributesW(lp.c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return 0;
    int c = 1;
    if (a & FILE_ATTRIBUTE_DIRECTORY)
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((lp + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L".."))
                    c += CountItems(path + L"\\" + fd.cFileName);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    return c;
}

static void ShDelete(const std::wstring& path, int* ret, BOOL* aborted)
{
    std::vector<wchar_t> list(path.begin(), path.end());
    list.push_back(0);
    list.push_back(0);
    SHFILEOPSTRUCTW fo = {};
    fo.wFunc = FO_DELETE;
    fo.pFrom = list.data();
    fo.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    *ret = SHFileOperationW(&fo);
    *aborted = fo.fAnyOperationsAborted;
}

class Sink : public IFileOperationProgressSink
{
public:
    LONG Ref = 1;
    bool VetoNuke = false;
    std::wstring Log;
    int Pre = 0, PreNoRecycle = 0, PostFail = 0, PostOk = 0;
    HRESULT LastPost = S_OK;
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
    STDMETHODIMP FinishOperations(HRESULT) { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreDeleteItem(DWORD flags, IShellItem*)
    {
        Pre++;
        if (!(flags & TSF_DELETE_RECYCLE_IF_POSSIBLE))
        {
            PreNoRecycle++;
            if (VetoNuke)
                return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        return S_OK;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*)
    {
        LastPost = hr;
        if (FAILED(hr))
            PostFail++;
        else
            PostOk++;
        return S_OK;
    }
    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) { return S_OK; }
    STDMETHODIMP ResetTimer() { return S_OK; }
    STDMETHODIMP PauseTimer() { return S_OK; }
    STDMETHODIMP ResumeTimer() { return S_OK; }
};

static void IfoDelete(const std::wstring& path, bool vetoNuke, HRESULT* parse, HRESULT* perform, BOOL* aborted, Sink* sink)
{
    *parse = *perform = E_FAIL;
    *aborted = FALSE;
    IShellItem* item = NULL;
    *parse = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&item));
    if (FAILED(*parse))
        return;
    IFileOperation* op = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op))))
    {
        op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE);
        sink->VetoNuke = vetoNuke;
        op->DeleteItem(item, sink);
        *perform = op->PerformOperations();
        op->GetAnyOperationsAborted(aborted);
        op->Release();
    }
    item->Release();
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2)
        return 2;
    Root = argv[1];
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    MakeDirs(Root);
    std::vector<int> lengths = {250, 258, 259, 260, 261, 270, 300, 400, 600, 1000, 2000, 5000};
    bool fine = argc > 2 && wcscmp(argv[2], L"fine") == 0;
    if (fine)
    {
        lengths.clear();
        for (int x = 270; x <= 300; x++)
            lengths.push_back(x);
    }
    bool list = argc > 2 && iswdigit(argv[2][0]);
    if (list)
    {
        lengths.clear();
        for (int a = 2; a < argc; a++)
            lengths.push_back(_wtoi(argv[a]));
        fine = true; // no trees
    }
    wprintf(L"method;units;ret/parse;aborted/perform;existsAfter;binDelta;pre;preNoRecycle;postOk;postFail;lastPost\n");
    for (int L : lengths)
    {
        // SHFileOperationW, a file of L units
        {
            std::wstring f = FileOfLength(L"s", L);
            size_t sl = f.rfind(L'\\');
            MakeDirs(f.substr(0, sl));
            MakeFile(f);
            __int64 b0 = BinCount();
            int ret;
            BOOL ab;
            ShDelete(f, &ret, &ab);
            __int64 b1 = BinCount();
            wprintf(L"SH-file;%d;0x%X;%d;%d;%lld\n", (int)f.size(), ret, ab, Exists(f), b1 - b0);
            RemoveTree(Root + L"\\s");
        }
        // IFileOperation, a file of L units, no veto
        for (int veto = 0; veto < 2; veto++)
        {
            std::wstring f = FileOfLength(L"i", L);
            size_t sl = f.rfind(L'\\');
            MakeDirs(f.substr(0, sl));
            MakeFile(f);
            __int64 b0 = BinCount();
            HRESULT p, r;
            BOOL ab;
            Sink s;
            IfoDelete(f, veto != 0, &p, &r, &ab, &s);
            __int64 b1 = BinCount();
            wprintf(L"IFO-file%s;%d;0x%X;0x%X/%d;%d;%lld;%d;%d;%d;%d;0x%X\n", veto ? L"-veto" : L"", (int)f.size(), p, r, ab,
                    Exists(f), b1 - b0, s.Pre, s.PreNoRecycle, s.PostOk, s.PostFail, s.LastPost);
            RemoveTree(Root + L"\\i");
        }
    }
    // a short folder that holds deep files: does the shell recycle the folder whole?
    if (!fine)
    for (int deep : {300, 1000, 3000})
    {
        for (int m = 0; m < 3; m++)
        {
            std::wstring top = Root + L"\\t";
            std::wstring f1 = FileOfLength(L"t", 120);
            std::wstring f2 = FileOfLength(L"t", deep);
            MakeDirs(f1.substr(0, f1.rfind(L'\\')));
            MakeFile(f1);
            MakeDirs(f2.substr(0, f2.rfind(L'\\')));
            MakeFile(f2);
            int before = CountItems(top);
            __int64 b0 = BinCount();
            if (m == 0)
            {
                int ret;
                BOOL ab;
                ShDelete(top, &ret, &ab);
                __int64 b1 = BinCount();
                wprintf(L"SH-tree;%d;0x%X;%d;items %d->%d;%lld\n", deep, ret, ab, before, CountItems(top), b1 - b0);
            }
            else
            {
                HRESULT p, r;
                BOOL ab;
                Sink s;
                IfoDelete(top, m == 2, &p, &r, &ab, &s);
                __int64 b1 = BinCount();
                wprintf(L"IFO-tree%s;%d;0x%X;0x%X/%d;items %d->%d;%lld;%d;%d;%d;%d;0x%X\n", m == 2 ? L"-veto" : L"", deep, p, r, ab,
                        before, CountItems(top), b1 - b0, s.Pre, s.PreNoRecycle, s.PostOk, s.PostFail, s.LastPost);
            }
            RemoveTree(top);
        }
    }
    RemoveTree(Root);
    CoUninitialize();
    return 0;
}

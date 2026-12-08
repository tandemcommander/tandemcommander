// R6 harness: the masked edit of CGcForm (EDIT, ES_PASSWORD, comctl32 v6) - (a) can another process
// read it (medium and low integrity), (b) what copies of the typed password stay in the process's
// memory after CGcForm::Store's steps and DestroyWindow (the dialog closed).
// The window is never shown. The password is typed with WM_CHAR from a masked array.
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const unsigned char M = 0x37;
static char gMasked[64];
static size_t gN = 0;

static int Count(bool wide, std::vector<void*>* where)
{
    int hits = 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    unsigned char* a = (unsigned char*)si.lpMinimumApplicationAddress;
    size_t unit = wide ? 2 : 1, plen = gN * unit;
    while (a < (unsigned char*)si.lpMaximumApplicationAddress)
    {
        MEMORY_BASIC_INFORMATION mb;
        if (VirtualQuery(a, &mb, sizeof(mb)) != sizeof(mb))
            break;
        bool readable = mb.State == MEM_COMMIT && mb.Type == MEM_PRIVATE && !(mb.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                        (mb.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY));
        if (readable && mb.RegionSize >= plen)
        {
            unsigned char* p = (unsigned char*)mb.BaseAddress;
            for (size_t i = 0; i + plen <= mb.RegionSize; i++)
            {
                size_t k = 0;
                while (k < gN && p[i + k * unit] == (unsigned char)(gMasked[k] ^ M) && (!wide || p[i + k * unit + 1] == 0))
                    k++;
                if (k == gN)
                {
                    hits++;
                    if (where)
                        where->push_back(p + i);
                }
            }
        }
        a = (unsigned char*)mb.BaseAddress + mb.RegionSize;
    }
    return hits;
}

static std::string GcU8(const std::wstring& w) // gitclient.cpp:179 (WideCharToMultiByte for WToWtf8)
{
    if (w.empty())
        return std::string();
    std::vector<char> buf(w.size() * 3 + 4);
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, buf.data(), (int)buf.size(), NULL, NULL);
    if (n <= 0)
        return std::string();
    return std::string(buf.data());
}
static void GcWipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}
static void GcWipe(std::wstring& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size() * 2);
    s.clear();
}

static void Pump(HANDLE h)
{
    for (;;)
    {
        DWORD w = MsgWaitForMultipleObjects(1, &h, FALSE, 20000, QS_ALLINPUT);
        if (w != WAIT_OBJECT_0 + 1)
            return;
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
    }
}

static DWORD RunChild(const std::wstring& exe, HWND edit, const char* mode)
{
    wchar_t cmd[1024];
    swprintf(cmd, 1024, L"\"%s\" reader %p %S", exe.c_str(), (void*)edit, mode);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe.c_str(), cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        printf("  cannot start %S: %lu\n", exe.c_str(), GetLastError());
        return 99;
    }
    Pump(pi.hProcess);
    DWORD code = 99;
    WaitForSingleObject(pi.hProcess, 20000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code;
}

static int Reader(HWND edit, const char* mode)
{
    // integrity level of this process
    HANDLE tok;
    DWORD rid = 0;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok))
    {
        BYTE b[256];
        DWORD len;
        if (GetTokenInformation(tok, TokenIntegrityLevel, b, sizeof(b), &len))
        {
            PSID sid = ((TOKEN_MANDATORY_LABEL*)b)->Label.Sid;
            rid = *GetSidSubAuthority(sid, *GetSidSubAuthorityCount(sid) - 1);
        }
        CloseHandle(tok);
    }
    wchar_t buf[256] = L"";
    DWORD_PTR res = 0;
    LRESULT ok = SendMessageTimeoutW(edit, WM_GETTEXT, 256, (LPARAM)buf, SMTO_ABORTIFHUNG, 5000, &res);
    DWORD e1 = GetLastError();
    printf("  reader (IL 0x%lX): WM_GETTEXT ok=%d err=%lu returned %d chars, text %s\n", rid, (int)ok, ok ? 0 : e1, (int)res,
           buf[0] ? "NON-EMPTY" : "empty");
    DWORD_PTR pc = 0;
    ok = SendMessageTimeoutW(edit, EM_GETPASSWORDCHAR, 0, 0, SMTO_ABORTIFHUNG, 5000, &pc);
    printf("  reader: EM_GETPASSWORDCHAR ok=%d -> 0x%llX\n", (int)ok, (unsigned long long)pc);
    if (strcmp(mode, "unmask") == 0)
    {
        ok = SendMessageTimeoutW(edit, EM_SETPASSWORDCHAR, 0, 0, SMTO_ABORTIFHUNG, 5000, &res);
        printf("  reader: EM_SETPASSWORDCHAR(0) ok=%d err=%lu\n", (int)ok, ok ? 0 : GetLastError());
        buf[0] = 0;
        ok = SendMessageTimeoutW(edit, WM_GETTEXT, 256, (LPARAM)buf, SMTO_ABORTIFHUNG, 5000, &res);
        printf("  reader: WM_GETTEXT after unmask ok=%d returned %d chars, text %s\n", (int)ok, (int)res, buf[0] ? "NON-EMPTY" : "empty");
    }
    SecureZeroMemory(buf, sizeof(buf));
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc >= 4 && wcscmp(argv[1], L"reader") == 0)
    {
        HWND h = (HWND)(ULONG_PTR)wcstoull(argv[2], nullptr, 16);
        char mode[32];
        WideCharToMultiByte(CP_ACP, 0, argv[3], -1, mode, 32, NULL, NULL);
        return Reader(h, mode);
    }
    {
        char pw[] = "Qx7-PassWord-For-R6-Probe"; // 25 chars
        gN = strlen(pw);
        for (size_t i = 0; i < gN; i++)
            gMasked[i] = (char)(pw[i] ^ M);
        SecureZeroMemory(pw, sizeof(pw));
    }
    INITCOMMONCONTROLSEX ic = {sizeof(ic), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&ic);
    printf("before any window: utf16=%d utf8=%d\n", Count(true, nullptr), Count(false, nullptr));
    HWND top = CreateWindowExW(0, L"STATIC", L"R6", WS_OVERLAPPED, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, 0, 0, 80, 20, top, (HMENU)1,
                                NULL, NULL);
    SendMessageW(edit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0); // (CGcForm)
    for (size_t i = 0; i < gN; i++)
        SendMessageW(edit, WM_CHAR, (WPARAM)(unsigned char)(gMasked[i] ^ M), 1);
    printf("typed into the edit: utf16=%d utf8=%d (the edit's own buffer is live)\n", Count(true, nullptr), Count(false, nullptr));

    // CGcForm::Store for a Secret field, then the form's wipe
    {
        int len = GetWindowTextLengthW(edit);
        std::wstring v(len, L'\0');
        GetWindowTextW(edit, &v[0], len + 1);
        std::string secretU8 = GcU8(v);
        GcWipe(v);
        printf("after Store (SecretU8 live): utf16=%d utf8=%d\n", Count(true, nullptr), Count(false, nullptr));
        GcWipe(secretU8);
    }
    printf("after the form's wipe (edit still open): utf16=%d utf8=%d\n", Count(true, nullptr), Count(false, nullptr));

    // other processes
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    std::wstring low = std::wstring(self);
    low = low.substr(0, low.find_last_of(L'\\') + 1) + L"edit_low.exe";
    printf("medium-integrity reader:\n");
    RunChild(self, edit, "read");
    printf("low-integrity reader:\n");
    RunChild(low, edit, "unmask");
    printf("medium-integrity reader, unmask:\n");
    RunChild(self, edit, "unmask");
    LONG_PTR st = GetWindowLongPtrW(edit, GWL_STYLE);
    printf("edit style ES_PASSWORD now: %d\n", (st & ES_PASSWORD) ? 1 : 0);

    DestroyWindow(top);
    std::vector<void*> where;
    int w16 = Count(true, &where), w8 = Count(false, nullptr);
    printf("after DestroyWindow (the dialog closed): utf16=%d utf8=%d\n", w16, w8);
    for (void* p : where)
        printf("   utf16 copy at %p\n", p);
    return 0;
}

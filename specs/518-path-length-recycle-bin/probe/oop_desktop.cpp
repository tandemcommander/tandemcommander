// run 518: on which desktop does the out-of-process FileOperation surrogate (dllhost) start?
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000000
// No UI: reads the startup desktop of the server process from its PEB.
#include <windows.h>
#include <winternl.h>
#include <shobjidl.h>
#include <stdio.h>
#include <tlhelp32.h>

typedef NTSTATUS(NTAPI* PNtQIP)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG, PULONG);

static void PrintDesktopOf(DWORD pid, const char* label)
{
    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (h == NULL)
    {
        printf("%s pid=%lu OpenProcess failed %lu\n", label, pid, GetLastError());
        return;
    }
    PNtQIP q = (PNtQIP)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    PROCESS_BASIC_INFORMATION pbi = {};
    ULONG got = 0;
    NTSTATUS st = q(h, ProcessBasicInformation, &pbi, sizeof(pbi), &got);
    if (st != 0)
    {
        printf("%s NtQIP 0x%08lx\n", label, st);
        CloseHandle(h);
        return;
    }
    PVOID params = NULL;
    SIZE_T rd = 0;
    ReadProcessMemory(h, (BYTE*)pbi.PebBaseAddress + 0x20, &params, sizeof(params), &rd);
    UNICODE_STRING us = {};
    ReadProcessMemory(h, (BYTE*)params + 0xC0, &us, sizeof(us), &rd);
    WCHAR buf[512] = {};
    if (us.Length > 0 && us.Length < sizeof(buf) - 2)
        ReadProcessMemory(h, us.Buffer, buf, us.Length, &rd);
    UNICODE_STRING img = {};
    ReadProcessMemory(h, (BYTE*)params + 0x60, &img, sizeof(img), &rd);
    WCHAR ibuf[512] = {};
    if (img.Length > 0 && img.Length < sizeof(ibuf) - 2)
        ReadProcessMemory(h, img.Buffer, ibuf, img.Length, &rd);
    DWORD sess = 0;
    ProcessIdToSessionId(pid, &sess);
    printf("%s pid=%lu session=%lu image=%ls desktop=\"%ls\"\n", label, pid, sess, ibuf, buf);
    CloseHandle(h);
}


static bool ReadCmdLine(DWORD pid, WCHAR* out, size_t cch)
{
    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (h == NULL)
        return false;
    PNtQIP q = (PNtQIP)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    PROCESS_BASIC_INFORMATION pbi = {};
    ULONG got = 0;
    bool ok = false;
    if (q(h, ProcessBasicInformation, &pbi, sizeof(pbi), &got) == 0)
    {
        PVOID params = NULL;
        SIZE_T rd = 0;
        ReadProcessMemory(h, (BYTE*)pbi.PebBaseAddress + 0x20, &params, sizeof(params), &rd);
        UNICODE_STRING us = {};
        ReadProcessMemory(h, (BYTE*)params + 0x70, &us, sizeof(us), &rd);
        if (us.Length > 0 && us.Length < (cch - 1) * 2)
        {
            ok = ReadProcessMemory(h, us.Buffer, out, us.Length, &rd) != 0;
            out[us.Length / 2] = 0;
        }
    }
    CloseHandle(h);
    return ok;
}

static DWORD FindSurrogate()
{
    DWORD found = 0;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e = {sizeof(e)};
    for (BOOL b = Process32FirstW(s, &e); b; b = Process32NextW(s, &e))
    {
        if (_wcsicmp(e.szExeFile, L"dllhost.exe") != 0)
            continue;
        WCHAR cl[1024] = {};
        if (ReadCmdLine(e.th32ProcessID, cl, 1024) && wcsstr(_wcsupr(cl), L"3AD05575-8857-4850-9277-11B85BDB8E09") != NULL)
        {
            printf("surrogate candidate pid=%lu cmd=%ls\n", e.th32ProcessID, cl);
            found = e.th32ProcessID;
        }
    }
    CloseHandle(s);
    return found;
}

static BOOL CALLBACK CountWnd(HWND w, LPARAM lp)
{
    DWORD* a = (DWORD*)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == a[0])
    {
        a[1]++;
        if (IsWindowVisible(w))
            a[2]++;
    }
    return TRUE;
}

static void CountWindowsOn(const wchar_t* desk, DWORD pid)
{
    HDESK d = OpenDesktopW(desk, 0, FALSE, DESKTOP_READOBJECTS | DESKTOP_ENUMERATE);
    if (d == NULL)
    {
        printf("  OpenDesktop %ls failed %lu\n", desk, GetLastError());
        return;
    }
    DWORD a[3] = {pid, 0, 0};
    EnumDesktopWindows(d, CountWnd, (LPARAM)a);
    printf("  windows of pid %lu on %ls: %lu (visible %lu)\n", pid, desk, a[1], a[2]);
    CloseDesktop(d);
}

int main()
{
    WCHAR me[256] = {};
    DWORD n = 0;
    GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, me, sizeof(me), &n);
    printf("this process desktop=%ls\n", me);
    PrintDesktopOf(GetCurrentProcessId(), "self");
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    printf("pre-existing: pid=%lu\n", FindSurrogate());
    IFileOperation* op = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&op));
    printf("CoCreateInstance LOCAL_SERVER hr=0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        printf("before op: "); DWORD pid = FindSurrogate();
        printf("found pid=%lu\n", pid);
        if (pid != 0)
        {
            PrintDesktopOf(pid, "server");
            CountWindowsOn(me, pid);
            CountWindowsOn(L"Default", pid);
        }
        op->Release();
    }
    CoUninitialize();
    return 0;
}

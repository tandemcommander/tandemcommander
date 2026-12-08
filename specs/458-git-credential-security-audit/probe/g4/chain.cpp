// 458 G4 (T014): an SSH_ASKPASS that writes its ancestor chain (pid, image, creation time) to the
// file named in CHAINLOG and answers nothing - measures whether MSYS ssh (Git for Windows'
// usr\bin\ssh.exe) starts the askpass from a fork of itself.
// build: cl /nologo /EHsc chain.cpp
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <string>

typedef NTSTATUS(NTAPI* FQuery)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG, PULONG);

int main()
{
    char path[MAX_PATH];
    if (!GetEnvironmentVariableA("CHAINLOG", path, MAX_PATH))
        return 1;
    FILE* f = fopen(path, "a");
    if (f == NULL)
        return 1;
    FQuery q = (FQuery)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    DWORD pid = GetCurrentProcessId();
    for (int depth = 0; depth < 8 && pid != 0; depth++)
    {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (h == NULL)
        {
            fprintf(f, "  %d pid=%lu (cannot open: %lu)\n", depth, pid, GetLastError());
            break;
        }
        wchar_t img[MAX_PATH];
        DWORD n = MAX_PATH;
        if (!QueryFullProcessImageNameW(h, 0, img, &n))
            img[0] = 0;
        FILETIME c, e, k, u;
        GetProcessTimes(h, &c, &e, &k, &u);
        PROCESS_BASIC_INFORMATION pbi;
        ULONG len = 0;
        DWORD parent = 0;
        if (q != NULL && q(h, ProcessBasicInformation, &pbi, sizeof(pbi), &len) == 0)
            parent = (DWORD)(ULONG_PTR)pbi.Reserved3; // InheritedFromUniqueProcessId
        fprintf(f, "  %d pid=%lu created=%llu image=%ls\n", depth, pid,
                ((unsigned long long)c.dwHighDateTime << 32) | c.dwLowDateTime, img);
        CloseHandle(h);
        pid = parent;
    }
    fprintf(f, "--\n");
    fclose(f);
    return 1;
}

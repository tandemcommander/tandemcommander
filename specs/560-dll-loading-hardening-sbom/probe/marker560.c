#include <windows.h>
#ifdef FWD
#include FWD
#endif
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p)
{
    if (r == DLL_PROCESS_ATTACH)
    {
        static WCHAR log[MAX_PATH], self[1024], line[1200]; DWORD w;
        if (GetEnvironmentVariableW(L"TC560_LOG", log, MAX_PATH) == 0) return TRUE;
        GetModuleFileNameW(h, self, 1024);
        int n = wsprintfW(line, L"%u %s\r\n", GetCurrentProcessId(), self);
        HANDLE f = CreateFileW(log, FILE_APPEND_DATA, 7, NULL, OPEN_ALWAYS, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, line, n * 2, &w, NULL); CloseHandle(f); }
    }
    return TRUE;
}

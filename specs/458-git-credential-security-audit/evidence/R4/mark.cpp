// marker program: appends its command line and current directory to R4\marker.log, prints nothing
#include <windows.h>
#include <cstdio>
#include <string>
int wmain(int argc, wchar_t** argv)
{
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    wchar_t* s = wcsrchr(exe, L'\\');
    if (s)
        *s = 0;
    wchar_t log[MAX_PATH + 32];
    // R4\x\mark.exe or R4\mark.exe: the log is always R4\marker.log (env MARKLOG overrides)
    if (GetEnvironmentVariableW(L"MARKLOG", log, MAX_PATH) == 0)
        swprintf_s(log, L"%s\\marker.log", exe);
    FILE* f = nullptr;
    if (_wfopen_s(&f, log, L"a, ccs=UTF-8") == 0 && f)
    {
        wchar_t cwd[MAX_PATH];
        GetCurrentDirectoryW(MAX_PATH, cwd);
        fwprintf(f, L"RAN %s | cwd=%s |", GetCommandLineW(), cwd);
        wchar_t flag[8];
        if (GetEnvironmentVariableW(L"MARKSTDIN", flag, 8) > 0)
        {
            char buf[4096];
            DWORD n = 0, tot = 0;
            HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
            std::string s;
            while (tot < 4000 && ReadFile(in, buf, sizeof(buf), &n, NULL) && n > 0)
            {
                s.append(buf, n);
                tot += n;
            }
            for (auto& c : s)
                if (c == '\n')
                    c = ';';
            fwprintf(f, L" stdin=%S", s.c_str());
        }
        fwprintf(f, L"\n");
        fclose(f);
    }
    return 1;
}

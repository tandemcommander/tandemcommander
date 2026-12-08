// 458 G6 (R6-1, R6-2): what copies of a password the Debug gitclient.spl's own code leaves in freed
// heap blocks. Calls the test exports GcTest458Secrets (gcform.cpp: control | conv | form) and
// GcTest458Run with flag 128 (gcprocess.cpp: a credential run whose stdout holds the secret named by
// GC458_SECRET, hex of its bytes XOR 0x5A).
// usage: sec.exe <gitclient.spl> secrets <op>
//        sec.exe <gitclient.spl> run <git.exe> <repo dir> <args separated by '|'>
// build: cl /nologo /EHsc /std:c++latest sec.cpp
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FSecrets)(const wchar_t*, char*, int);
typedef int (*FRun)(const wchar_t*, const wchar_t*, int, int, const wchar_t*, const wchar_t*, char*, int);

int wmain(int argc, wchar_t** argv)
{
    if (argc < 4)
    {
        fprintf(stderr, "usage: sec.exe <spl> secrets <op> | sec.exe <spl> run <git.exe> <dir> <a|b|c>\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    if (m == NULL)
    {
        fprintf(stderr, "cannot load %ls (error %lu)\n", argv[1], GetLastError());
        return 2;
    }
    std::vector<char> rep(1 << 20);
    int e = 0;
    if (wcscmp(argv[2], L"secrets") == 0)
    {
        FSecrets f = (FSecrets)GetProcAddress(m, "GcTest458Secrets");
        if (f == NULL)
        {
            fprintf(stderr, "no seam GcTest458Secrets - a Debug build is needed\n");
            return 2;
        }
        e = f(argv[3], rep.data(), (int)rep.size());
    }
    else if (wcscmp(argv[2], L"run") == 0 && argc >= 6)
    {
        FRun f = (FRun)GetProcAddress(m, "GcTest458Run");
        if (f == NULL)
        {
            fprintf(stderr, "no seam GcTest458Run - a Debug build is needed\n");
            return 2;
        }
        std::wstring args = argv[5];
        for (wchar_t& c : args)
            if (c == L'|')
                c = L'\n';
        e = f(argv[3], argv[4], 0 /* gccRead */, 128, args.c_str(), L"", rep.data(), (int)rep.size());
    }
    fwrite(rep.data(), 1, strlen(rep.data()), stdout);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), (UINT)e);
    return e;
}

// 458 review round 4: calls a Debug gitclient.spl's (op, arg) test export - GcTest458Chan (gccred.cpp:
// failstart, start, ownssh, ownsshretry, sleep) or GcTest458Trust (gcgit.cpp: trustscan) - for each
// <op> <arg> pair in turn, in one process, and prints each report on its own line.
// usage: r4.exe <gitclient.spl> <export> <op> <arg> [<op> <arg> ...]   ("-" = an empty arg)
// build: cl /nologo /EHsc /std:c++latest r4.cpp
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>

// (the plug-in imports Common Controls 6 functions by ordinal)
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FOp)(const wchar_t*, const wchar_t*, char*, int);

int wmain(int argc, wchar_t** argv)
{
    if (argc < 5 || (argc - 3) % 2 != 0)
    {
        fprintf(stderr, "usage: r4.exe <spl> <export> <op> <arg> [<op> <arg> ...]\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    char name[128];
    WideCharToMultiByte(CP_ACP, 0, argv[2], -1, name, sizeof(name), NULL, NULL);
    FOp f = m != NULL ? (FOp)GetProcAddress(m, name) : NULL;
    if (f == NULL)
    {
        fprintf(stderr, "no export %s in %ls (error %lu) - a Debug build is needed\n", name, argv[1], GetLastError());
        return 2;
    }
    std::vector<char> rep(1 << 16);
    for (int i = 3; i + 1 < argc; i += 2)
    {
        const wchar_t* arg = wcscmp(argv[i + 1], L"-") == 0 ? L"" : argv[i + 1];
        DWORD t0 = GetTickCount();
        rep[0] = 0;
        f(argv[i], arg, rep.data(), (int)rep.size());
        printf("%ls: %s (call-ms=%lu)\n", argv[i], rep.data(), GetTickCount() - t0);
        fflush(stdout);
    }
    TerminateProcess(GetCurrentProcess(), 0); // (the plug-in's threads are not stopped)
    return 0;
}

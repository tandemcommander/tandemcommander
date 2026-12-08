// 458 review round 1 (V1-4): a caller's busy state when the worker thread of GcAsync cannot be made.
// Loads a Debug gitclient.spl and calls its test export GcTest458Async (gcframe.cpp, Debug only) with the
// fault off (control) and on; review round 2: the same for a caller without a busy state (GcAsyncSay, 2 = fault).
// usage: async.exe <gitclient.spl>
// build: cl /nologo /EHsc /std:c++latest async.cpp
#include <windows.h>
#include <stdio.h>
#include <vector>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FAsync)(int, char*, int);

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: async.exe <gitclient.spl>\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    FAsync f = m != NULL ? (FAsync)GetProcAddress(m, "GcTest458Async") : NULL;
    if (f == NULL)
    {
        fprintf(stderr, "no seam in %ls (error %lu) - a Debug build is needed\n", argv[1], GetLastError());
        return 2;
    }
    std::vector<char> rep(4096);
    for (int fail = 0; fail < 4; fail++) // (2 / 3: review round 2, a caller without a busy state)
    {
        f(fail, rep.data(), (int)rep.size());
        printf("RESULT %s\n", rep.data());
    }
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

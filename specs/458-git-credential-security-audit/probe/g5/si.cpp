// 458 G5: runs one of the Sign In dialog's Git calls through the Debug gitclient.spl's test seam
// GcTest458SignIn (gcsignin.cpp) - the dialog's own functions, without its window.
// usage: si.exe <gitclient.spl> <git.exe> <lang .slg|-> <repo dir|-> <op> [arg]
//   op: remotes | fill <url> | approve <url> | reject <url> | gcm <global|local>[,apply] |
//       storage <helper value> | readconfig
// build: cl /nologo /EHsc /std:c++latest si.cpp
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FSignIn)(const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, char*, int);

int wmain(int argc, wchar_t** argv)
{
    if (argc < 6)
    {
        fprintf(stderr, "usage: si.exe <spl> <git.exe> <lang|-> <repo|-> <op> [arg]\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    FSignIn f = m != NULL ? (FSignIn)GetProcAddress(m, "GcTest458SignIn") : NULL;
    if (f == NULL)
    {
        fprintf(stderr, "no seam in %ls (error %lu) - a Debug build is needed\n", argv[1], GetLastError());
        return 2;
    }
    std::vector<char> rep(1 << 20);
    int e = f(argv[5], argv[2], wcscmp(argv[3], L"-") == 0 ? L"" : argv[3], wcscmp(argv[4], L"-") == 0 ? L"" : argv[4],
              argc > 6 ? argv[6] : L"", rep.data(), (int)rep.size());
    fwrite(rep.data(), 1, strlen(rep.data()), stdout);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), (UINT)e);
    return e;
}

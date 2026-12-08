// 458 G4 (T019): runs one Git command through the Debug gitclient.spl's test seam GcTest458Run - the
// plug-in's own GcRun (sign-in session, ssh handling, arguments, environment), no Tandem Commander.
// usage: seam.exe <gitclient.spl> <git.exe> <dir|-> <class 0|1|2> <flags> <neutralize-file|-> -- <git args...>
//   flags: 1 background, 2 untrusted, 4 a Git window that cancels every question, 8 the process
//   cannot be put in its job, 16 no job can be made (Debug fault seams, R8-4)
// build: cl /nologo /EHsc /std:c++latest seam.cpp
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>

// (the plug-in imports Common Controls 6 functions by ordinal)
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FRun)(const wchar_t*, const wchar_t*, int, int, const wchar_t*, const wchar_t*, char*, int);

static std::wstring ReadAllW(const wchar_t* path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    std::string b;
    char buf[4096];
    DWORD n;
    while (ReadFile(h, buf, sizeof(buf), &n, NULL) && n > 0)
        b.append(buf, n);
    CloseHandle(h);
    std::wstring w(b.size(), L'\0');
    int k = MultiByteToWideChar(CP_UTF8, 0, b.data(), (int)b.size(), &w[0], (int)w.size());
    w.resize(k > 0 ? k : 0);
    std::wstring r;
    for (wchar_t c : w)
        if (c != L'\r')
            r += c;
    return r;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 8 || wcscmp(argv[7], L"--") != 0)
    {
        fprintf(stderr, "usage: seam.exe <spl> <git.exe> <dir|-> <class> <flags> <neutralize-file|-> -- <args>\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    FRun run = m != NULL ? (FRun)GetProcAddress(m, "GcTest458Run") : NULL;
    if (run == NULL)
    {
        fprintf(stderr, "no seam in %ls (error %lu) - a Debug build is needed\n", argv[1], GetLastError());
        return 2;
    }
    std::wstring args;
    for (int i = 8; i < argc; i++)
        args += std::wstring(argv[i]) + L"\n";
    std::wstring neut = wcscmp(argv[6], L"-") == 0 ? std::wstring() : ReadAllW(argv[6]);
    std::vector<char> rep(1 << 20);
    int e = run(argv[2], wcscmp(argv[3], L"-") == 0 ? L"" : argv[3], _wtoi(argv[4]), _wtoi(argv[5]), args.c_str(), neut.c_str(),
                rep.data(), (int)rep.size());
    fwrite(rep.data(), 1, strlen(rep.data()), stdout);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), (UINT)e); // (the plug-in's server thread is not stopped)
    return e;
}

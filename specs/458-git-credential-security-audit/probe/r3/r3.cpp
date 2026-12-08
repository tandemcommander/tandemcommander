// 458 review round 3: the test exports of a Debug gitclient.spl for the round's findings.
// usage:
//   r3.exe <gitclient.spl> jobclass               (A: the class of each step's run, GcTest458JobClass)
//   r3.exe <gitclient.spl> detect <wait ms>       (D: one detection as Detect Again runs it, GcTest458Detect)
//   r3.exe <gitclient.spl> ownssh <git.exe>       (G: Git's own ssh for that Git program, GcTest458Chan "ownssh")
//   r3.exe <gitclient.spl> leak                   (E: the debug heap's blocks left by loading and unloading
//                                                  the plug-in - its static objects)
// build: cl /nologo /EHsc /MDd /std:c++latest r3.cpp   (/MDd: the plug-in's debug heap is this program's)
#include <windows.h>
#include <crtdbg.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FReport)(char*, int);
typedef int (*FDetect)(int, char*, int);
typedef int (*FChan)(const wchar_t*, const wchar_t*, char*, int);

static void Out(const char* s)
{
    printf("%s", s);
    size_t n = strlen(s);
    if (n == 0 || s[n - 1] != '\n')
        printf("\n");
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: r3.exe <gitclient.spl> jobclass | detect <ms> | ownssh <git.exe> | leak\n");
        return 2;
    }
    std::wstring op = argv[2];
    std::vector<char> rep(64 * 1024);
    int ret = 0;
    if (op == L"leak")
    {
        _CrtMemState s0, s1, d;
        _CrtMemCheckpoint(&s0);
        HMODULE m = LoadLibraryW(argv[1]);
        if (m == NULL)
        {
            fprintf(stderr, "cannot load %ls (error %lu)\n", argv[1], GetLastError());
            return 2;
        }
        FreeLibrary(m);
        _CrtMemCheckpoint(&s1);
        int diff = _CrtMemDifference(&d, &s0, &s1);
        printf("RESULT leak: blocks-left normal=%zu client=%zu bytes=%zu (%s)\n", d.lCounts[_NORMAL_BLOCK], d.lCounts[_CLIENT_BLOCK],
               d.lSizes[_NORMAL_BLOCK] + d.lSizes[_CLIENT_BLOCK], diff ? "the Debug program's exit reports 'Detected memory leaks!'" : "none");
        fflush(stdout);
        return 0;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    if (m == NULL)
    {
        fprintf(stderr, "cannot load %ls (error %lu)\n", argv[1], GetLastError());
        return 2;
    }
    if (op == L"jobclass")
    {
        FReport f = (FReport)GetProcAddress(m, "GcTest458JobClass");
        if (f == NULL)
            return fprintf(stderr, "no GcTest458JobClass - a Debug build of round 3 is needed\n"), 2;
        f(rep.data(), (int)rep.size());
        std::string s = rep.data();
        size_t a = 0;
        while (a < s.size())
        {
            size_t e = s.find('\n', a);
            if (e == std::string::npos)
                e = s.size();
            printf("RESULT jobclass %s\n", s.substr(a, e - a).c_str());
            a = e + 1;
        }
    }
    else if (op == L"detect" && argc >= 4)
    {
        FDetect f = (FDetect)GetProcAddress(m, "GcTest458Detect");
        if (f == NULL)
            return fprintf(stderr, "no GcTest458Detect - a Debug build of round 3 is needed\n"), 2;
        ret = f(_wtoi(argv[3]), rep.data(), (int)rep.size());
        printf("RESULT %s", rep.data());
    }
    else if (op == L"ownssh" && argc >= 4)
    {
        FChan f = (FChan)GetProcAddress(m, "GcTest458Chan");
        if (f == NULL)
            return fprintf(stderr, "no GcTest458Chan - a Debug build is needed\n"), 2;
        f(L"ownssh", argv[3], rep.data(), (int)rep.size());
        printf("RESULT %s\n", rep.data());
    }
    else
        return fprintf(stderr, "unknown op\n"), 2;
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), ret); // (a hung detection's thread is not waited for)
    return ret;
}

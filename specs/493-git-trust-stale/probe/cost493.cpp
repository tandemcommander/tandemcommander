// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// cost493.cpp - loads a Debug gitclient.spl stand-alone and calls its test export GcTest493Stamp
// (gcgit.cpp): the cost of the trust stamp check of feature 493.
// Usage: cost493.exe <gitclient.spl> <repository folder> <git.exe>
// Build: cl /nologo /EHsc /std:c++latest cost493.cpp (outside the repository)

#include <windows.h>
#include <stdio.h>
#include <string>

// (the plug-in imports Common Controls 6 functions by ordinal: without this the load fails with 182)
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int(__cdecl* FStamp)(const wchar_t* arg, char* report, int reportSize);

int wmain(int argc, wchar_t** argv)
{
    if (argc < 4)
    {
        fwprintf(stderr, L"usage: cost493 <gitclient.spl> <repository> <git.exe> [<command line run after the scan>]\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    FStamp f = m != NULL ? (FStamp)GetProcAddress(m, "GcTest493Stamp") : NULL;
    if (f == NULL)
    {
        fwprintf(stderr, L"cannot load %s (%lu)\n", argv[1], GetLastError());
        return 3;
    }
    std::wstring arg = std::wstring(argv[2]) + L"|" + argv[3];
    if (argc >= 5)
        arg += std::wstring(L"|") + argv[4]; // (review 3: a change made after the scan)
    char rep[2048] = {0};
    f(arg.c_str(), rep, sizeof(rep));
    printf("%s\n", rep);
    return 0;
}

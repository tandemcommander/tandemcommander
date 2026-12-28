// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// cmd561_compare.cpp - feature 561, review 3: random archiver commands for cmd.exe are converted by
// src/common/salarcdosvar.h, and the old command (with short names) and the new one (with long names) are
// run by the real cmd.exe; the program they start must get the same arguments and the exit code must stay.
// Commands that did not work before are not counted.
//
//   cmd561_compare.exe <an own empty folder without spaces> <cases> [seed]
//
// Build: cl /std:c++latest /EHsc /Zi /fsanitize=address cmd561_compare.cpp (from this folder; the program
// started is a copy of this one). The folder is the caller's to remove.

#include <windows.h>
#include <stdio.h>
#include <atomic>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "../../../src/common/salarcdosvar.h"

using S = std::string;
static S Root;

static S Put(S s, const S& a, const S& b)
{
    for (size_t at = 0; (at = s.find(a, at)) != S::npos; at += b.size())
        s.replace(at, a.size(), b);
    return s;
}

static S Expand(S s, const S& name)
{
    for (S v : {"$(ArchiveDOSFullName)", "$(ArchiveFullName)"})
        s = Put(s, v, "C:\\Arc\\" + name);
    for (S v : {"$(ArchiveDOSFileName)", "$(ArchiveFileName)"})
        s = Put(s, v, name);
    for (S v : {"$(ListDOSFullName)", "$(ListFullName)"})
        s = Put(s, v, "C:\\T\\" + name);
    for (S v : {"$(TargetDOSPath)", "$(TargetPath)"})
        s = Put(s, v, "C:\\Out\\" + name);
    for (S v : {"$(SevenZipExecutable)", "$(Rar32bitExecutable)"})
        s = Put(s, v, "\"" + Root + "\\w\\c d\\pr.exe\"");
    s = Put(Put(s, "$(ArchivePath)un.cmd", Root + "\\w\\un2.cmd"), "$[E]", Root + "\\w"); // the script lies beside the archive
    return Put(s, "$(ArchivePath)", "C:\\Arc\\");
}

// what the command printed; it inherits only its own handles
static S Run(S line, DWORD& code)
{
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE r, w;
    CreatePipe(&r, &w, &sa, 0);
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileA("NUL", GENERIC_READ, 3, &sa, OPEN_EXISTING, 0, NULL);
    STARTUPINFOEXA si = {};
    PROCESS_INFORMATION pi = {};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    std::vector<char> list(size);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)list.data();
    InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size);
    HANDLE handles[] = {w, nul};
    UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), NULL, NULL);
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nul;
    si.StartupInfo.hStdOutput = si.StartupInfo.hStdError = w;
    BOOL ok = CreateProcessA(NULL, &line[0], NULL, NULL, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, NULL,
                             (Root + "\\w").c_str(), &si.StartupInfo, &pi);
    CloseHandle(w);
    CloseHandle(nul);
    S out;
    code = 9999;
    if (ok)
    {
        char buf[4096];
        DWORD n;
        while (ReadFile(r, buf, sizeof(buf), &n, NULL) && n > 0)
            out.append(buf, n);
        if (WaitForSingleObject(pi.hProcess, 20000) != WAIT_OBJECT_0)
            TerminateProcess(pi.hProcess, 99);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    CloseHandle(r);
    return out;
}

static void Store(const S& file, const S& text)
{
    FILE* f = NULL;
    if (fopen_s(&f, file.c_str(), "wb") == 0)
    {
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
    }
}

int main(int argc, char** argv)
{
    S self = argv[0];
    if (self.size() >= 2 && self.find("compare") == S::npos) // the copy: prints what it got
    {
        printf("P");
        for (int i = 1; i < argc; i++)
            printf("<%s>", argv[i]);
        printf("\n");
        return 0;
    }
    if (argc < 3)
        return 2;
    Root = argv[1];
    const S W = Root + "\\w";
    CreateDirectoryA(W.c_str(), NULL);
    CreateDirectoryA((W + "\\c d").c_str(), NULL);
    char exe[MAX_PATH];
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    CopyFileA(exe, (W + "\\pr.exe").c_str(), FALSE);
    CopyFileA(exe, (W + "\\c d\\pr.exe").c_str(), FALSE);
    Store(W + "\\c d\\un.cmd", "@\"%~dp0..\\pr.exe\" BAT %1 %2 %3 %4\r\n");
    Store(W + "\\un2.cmd", "@\"%~dp0pr.exe\" BAT %1 %2 %3 %4\r\n");

    std::mt19937 rnd(argc > 3 ? atoi(argv[3]) : 1);
    auto pick = [&](std::vector<S> v)
    { return v[rnd() % v.size()]; };
    auto withArgs = [&](S t)
    {
        for (int n = 1 + rnd() % 3; n > 0; n--)
            t += pick({" $(ArchiveDOSFullName)", " $(ArchiveDOSFullName)", " $(TargetDOSPath)", " @$(ListDOSFullName)", " -o$(TargetDOSPath)",
                       " \"$(ArchiveDOSFullName)\"", " $(ArchivePath)$(ArchiveDOSFileName)", " -x", " \"a b\"", " C:\\d\\$(ArchiveDOSFileName)",
                       " $(TargetDOSPath)\\"});
        return t;
    };
    std::set<std::pair<S, S>> made;
    while ((int)made.size() < atoi(argv[2]))
    {
        S t = withArgs(pick({"pr.exe", "pr.exe", "\"pr.exe\"", "pr", W + "\\pr.exe", "\"" + W + "\\pr.exe\"", "\"" + W + "\\c d\\un.cmd\"",
                             "\"" + W + "\\c d\\un.cmd\"", "\"" + W + "\\c d\\un\"", "un2.cmd", "call \"" + W + "\\c d\\un.cmd\"", "\"c d\\un.cmd\"",
                             "$(SevenZipExecutable)", "\"$(SevenZipExecutable)\"", "$(Rar32bitExecutable)", "\"$(Rar32bitExecutable)\"",
                             "$[E]\\pr.exe", "\"$[E]\\pr.exe\"", "\"$[E]\\c d\\pr\"", "$(ArchivePath)un.cmd"}));
        switch (rnd() % 8)
        {
        case 0:
            t = "cd /d \"" + W + "\" && " + t;
            break;
        case 1:
            t = "set X=1&" + t;
            break;
        case 2:
            t += " && " + withArgs("pr.exe");
            break;
        case 3:
            t += " & exit 5";
            break;
        }
        int marks = rnd() % 5;
        if (marks >= 2)
            t = "\"" + t + "\"";
        if (marks == 4 || rnd() % 5 == 0)
            t += pick({" ", " 2>nul", " 2>&1", " & exit", " && pr.exe z", " && " + withArgs("pr.exe")});
        S program = pick({"cmd.exe", "cmd.exe", "cmd", "\"C:\\Windows\\System32\\cmd.exe\"", "C:\\Windows\\System32\\cmd.exe"});
        S sw = pick({"/c", "/c", "/c", "/C", "/d /c", "/s /c", "/d /s /c", "/v:on /c"});
        S args = sw + (rnd() % 12 != 0 ? " " : "") + t;
        int where = rnd() % 4; // where the program's field ends
        if (where == 0)
        {
            program += " " + sw;
            args = t;
        }
        else if (where == 1)
        {
            std::vector<size_t> spaces;
            for (size_t i = 0; i + 1 < args.size(); i++)
                if (args[i] == ' ')
                    spaces.push_back(i);
            size_t cut = spaces[rnd() % spaces.size()];
            program += " " + args.substr(0, cut);
            args = args.substr(cut + 1);
        }
        if ((program + args).find("DOS") != S::npos)
            made.insert({program, args});
    }

    std::vector<std::pair<S, S>> cases(made.begin(), made.end());
    std::atomic<int> next = 0, worked = 0, wrong = 0, wrongPlain = 0;
    std::mutex print;
    std::vector<std::thread> threads;
    for (int k = 0; k < 10; k++)
        threads.emplace_back([&]
                             {
            for (int i; (i = next++) < (int)cases.size();)
            {
                const auto& [p, a] = cases[i];
                std::vector<char> np(p.size() + 3), na(a.size() + 3); // as the program allocates them
                ESalArcDosVar res = SalConvertArchiverDosCommand(p.c_str(), a.c_str(), false, np.data(), np.size(), na.data(), na.size());
                DWORD c0 = 0, c1 = 0, c2 = 0;
                S before = Run(Expand(p + " " + a, "AB~1"), c0);
                if (before.find("P<") == S::npos || before.find("<&&>") != S::npos || c0 != 0 && c0 != 5)
                    continue; // did not work before; "&&" handed to the program: a mark behind a backslash
                worked++;
                S now = S(np.data()) + " " + na.data();
                S after = Run(Expand(now, "A b c"), c1), plain = Run(Expand(now, "Abc"), c2);
                bool okPlain = c0 == c2 && Put(before, "AB~1", "Abc") == plain;
                if (res == sadvConverted && okPlain && c0 == c1 && Put(before, "AB~1", "A b c") == after)
                    continue;
                wrong++;
                wrongPlain += !okPlain;
                std::lock_guard lock(print);
                printf("[%s|%s]\n ->[%s|%s]\n before %lu %s after %lu %s", Put(p, W, "W").c_str(), Put(a, W, "W").c_str(), Put(np.data(), W, "W").c_str(),
                       Put(na.data(), W, "W").c_str(), c0, Put(before, W, "W").c_str(), c1, Put(after, W, "W").c_str());
            } });
    for (auto& t : threads)
        t.join();
    printf("cases %zu, worked before %d, wrong after %d (with names without spaces %d)\n", cases.size(), (int)worked, (int)wrong, (int)wrongPlain);
    return 0;
}

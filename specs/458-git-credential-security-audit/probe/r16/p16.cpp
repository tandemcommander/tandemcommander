// 458 review round 16: the costs of the final rule through the three sinks and the window (fed by the plug-in's
// reader, CSalGitLineBuffer) - a 1 MiB line, 100,000 lines before one echo, many echoes, CR-ended progress lines.
// Build: cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <repo>\src\common p16.cpp
#include <windows.h>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#include "salgitcred.h"
#include "salgitprogress.h"

static std::string Rep(const std::string& unit, size_t bytes)
{
    std::string s;
    while (s.size() < bytes)
        s += unit;
    return s;
}

static std::string Window(const std::string& err)
{
    CSalGitOutputBuffer b;
    b.AddCommand("> git fetch origin");
    CSalGitLineBuffer lb(64 * 1024);
    lb.Feed(err.data(), err.size(), [&](const std::string& l, bool cr)
            { b.Add(l, cr, true, true); });
    if (!lb.Rest().empty())
        b.Add(lb.Rest(), false, true, true);
    return b.Text();
}

int main()
{
    const size_t MiB = 1024 * 1024;
    struct
    {
        const char* Name;
        std::string Text;
    } inputs[] = {
        {"1 MiB line + 1 MiB $0 + marker", std::string(MiB, 'a') + "\n" + std::string(MiB, 'b') + ": line 1: x: command not found\n"},
        {"100k plain lines + one echo", Rep("plain line\n", 100000 * 11) + "x: line 2: x: command not found\n"},
        {"1 MiB of 'p' + empty-$0 echo", Rep("p\n: line 1: x: command not found\n", MiB)},
        {"1 MiB of 2 lines + 'bash:' echo", Rep("export T=S\nbash: line 2: x: command not found\n", MiB)},
        {"1 MiB of script echoes after a line", Rep("lint\n/r/check.sh: line 2: x: command not found\n", MiB)},
        {"1 MiB of CR progress + an echo", Rep("Receiving objects:  50% (1/2)\r", MiB) + "x: line 2: y: oops\n"},
        {"1 MiB of CR-in-line echoes", Rep("q\r: line 1: q\r: command not found\n", MiB)},
        {"100k markers in a row", Rep("k: line 1: k: oops\n", 100000 * 19)},
    };
    for (auto& in : inputs)
    {
        DWORD t0 = GetTickCount();
        std::string r = SalGitRedact(in.Text);
        DWORD t1 = GetTickCount();
        std::string l = SalGitLogExcerpt(in.Text, 64 * 1024);
        DWORD t2 = GetTickCount();
        std::string m = SalGitRunMessage(in.Text, "", false);
        DWORD t3 = GetTickCount();
        std::string w = Window(in.Text);
        DWORD t4 = GetTickCount();
        printf("cost %-38s %8zu B: redact %4lu ms, log %4lu ms, message %4lu ms, window %4lu ms\n", in.Name, in.Text.size(), t1 - t0,
               t2 - t1, t3 - t2, t4 - t3);
    }
    return 0;
}

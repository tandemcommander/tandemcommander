// 458 review round 17 (MUST 1): a cut text of Git's stderr / stdout through the sinks with the cut flag the plug-in
// passes (CGcResult::ErrCut / OutCut -> SalGitRunMessage, SalGitLogExcerpt), and SalGitLogExcerpt's own cut.
// Usage: h17 cut <file> [secret]  - every cut 7 bytes apart over +-4 KiB around 1 MiB (GcRun's errAll), as stderr
//                                   and as stdout (the message's source when stderr is empty)
//        h17 sweep                - a generated fixture (h17 builds it: 400 files of a failing two-line filter)
//        h17 cost                 - a 64 MiB cut text, 100k lines, 1 MiB lines, many markers
// Build: cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <repo>\src\common h17.cpp
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "salgitcred.h"
#include "salgitprogress.h"

static std::string ReadAll(const char* p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static int Has(const std::string& s, const std::string& sec) { return s.find(sec) != std::string::npos ? 1 : 0; }

// the cuts GcRun can make of 'all' around 1 MiB: leaks of the message (stderr / stdout source) and the log
static void Sweep(const std::string& name, const std::string& all, const std::string& sec)
{
    const size_t M = 1024 * 1024;
    int n = 0, msgErr = 0, msgOut = 0, logErr = 0, logOut = 0;
    for (size_t c = M - 4096; c < M + 4096 && c < all.size(); c += 7, n++)
    {
        std::string t = all.substr(0, c);
        msgErr += Has(SalGitRunMessage(t, "", false, true, false), sec);
        msgOut += Has(SalGitRunMessage("", t, false, false, true), sec);
        logErr += Has(SalGitLogExcerpt(t, 64 * 1024, true), sec);
        logOut += Has(SalGitLogExcerpt(t, 16 * 1024, true), sec);
    }
    printf("%s (%zu bytes): cuts %d, leaking message(stderr)=%d message(stdout)=%d log(stderr)=%d log(stdout)=%d\n", name.c_str(),
           all.size(), n, msgErr, msgOut, logErr, logOut);
    // SalGitLogExcerpt's own cut of the whole stream (limit + 1 MiB)
    printf("%s whole: log=%d message(cut)=%d\n", name.c_str(), Has(SalGitLogExcerpt(all, 64 * 1024), sec),
           Has(SalGitRunMessage(all.substr(0, (std::min)(all.size(), M)), "", false, all.size() > M), sec));
}

static std::string Fixture()
{
    std::string tok = "export TOKEN=S3CRET" + std::string(1500, 'J'), cmd = tok + "\nnosuch17 x", all;
    for (int i = 0; i < 400; i++)
        all += cmd + ": line 2: nosuch17: command not found\nerror: external filter '" + cmd + "' failed 127\nerror: external filter '" + cmd +
               "' failed\n";
    return all;
}

int main(int argc, char** argv)
{
    std::string a1 = argc > 1 ? argv[1] : "";
    if (a1 == "cut" && argc > 2)
    {
        Sweep(argv[2], ReadAll(argv[2]), argc > 3 ? argv[3] : "S3CRET");
        return 0;
    }
    if (a1 == "sweep")
    {
        Sweep("fixture", Fixture(), "S3CRET");
        return 0;
    }
    if (a1 == "cost")
    {
        auto t = [](const char* what, const std::string& text)
        {
            DWORD s = GetTickCount();
            std::string m = SalGitRunMessage(text.substr(0, (std::min)(text.size(), (size_t)1024 * 1024)), "", false, true);
            DWORD a = GetTickCount();
            std::string l = SalGitLogExcerpt(text, 64 * 1024, true);
            DWORD b = GetTickCount();
            std::string r = SalGitRedact(text, true);
            DWORD c = GetTickCount();
            printf("%-40s %9zu bytes: message %lu ms, log %lu ms, redact(all) %lu ms\n", what, text.size(), a - s, b - a, c - b);
        };
        std::string big;
        while (big.size() < 64u * 1024 * 1024)
            big += "export T=S3CRET\nnosuch17 x: line 2: nosuch17: command not found\nplain line of output\n";
        t("64 MiB of echoes, cut", big);
        std::string lines;
        for (int i = 0; i < 100000; i++)
            lines += "plain line " + std::to_string(i) + "\n";
        t("100k plain lines, cut", lines);
        t("a 1 MiB line, cut", std::string(1024 * 1024, 'x'));
        std::string markers;
        for (int i = 0; i < 100000; i++)
            markers += "x: line 1: y: command not found\n";
        t("100k markers, cut", markers);
        return 0;
    }
    printf("usage: h17 cut <file> [secret] | sweep | cost\n");
    return 1;
}

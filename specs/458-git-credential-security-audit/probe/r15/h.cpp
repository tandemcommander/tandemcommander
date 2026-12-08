// reviewer round 13: leaks / over-hiding / cost of the round-13 echo rules
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "salgitcred.h"
#include "salgitprogress.h"

static const char* SEC = "S3CRET";
static int Has(const std::string& s) { return s.find(SEC) != std::string::npos ? 1 : 0; }

static std::string Window(const std::string& err, const char* stdoutBetween = nullptr)
{
    CSalGitOutputBuffer b;
    b.AddCommand("> git fetch origin");
    CSalGitLineBuffer lb(64 * 1024);
    std::vector<std::pair<std::string, bool>> pieces;
    lb.Feed(err.data(), err.size(), [&](const std::string& l, bool cr) { pieces.push_back({l, cr}); });
    if (!lb.Rest().empty())
        pieces.push_back({lb.Rest(), false});
    for (auto& p : pieces)
    {
        if (stdoutBetween)
            b.Add(stdoutBetween, false, false);
        b.Add(p.first, p.second, true, true);
    }
    return b.Text();
}

static void Show(const char* name, const std::string& err, bool full = true)
{
    std::string red = SalGitRedact(err), log = SalGitLogExcerpt(err, 64 * 1024), msg = SalGitRunMessage(err, "", false),
                win = Window(err);
    printf("=== %s: leak redact=%d log=%d msg=%d win=%d\n", name, Has(red), Has(log), Has(msg), Has(win));
    if (full)
    {
        printf("--- in:\n%s\n--- log:\n%s\n--- window:\n%s\n", err.c_str(), log.c_str(), win.c_str());
    }
}

static std::string ReadFile_(const char* p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static double Ms(LARGE_INTEGER a, LARGE_INTEGER b)
{
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}

static void Cost(const char* name, const std::string& err)
{
    LARGE_INTEGER t0, t1, t2, t3, t4;
    QueryPerformanceCounter(&t0);
    std::string r = SalGitRedact(err);
    QueryPerformanceCounter(&t1);
    std::string l = SalGitLogExcerpt(err, 64 * 1024);
    QueryPerformanceCounter(&t2);
    std::string m = SalGitRunMessage(err, "", false);
    QueryPerformanceCounter(&t3);
    std::string w = Window(err, "stdout line");
    QueryPerformanceCounter(&t4);
    printf("cost %-40s %8zu bytes: redact %.0f ms, log %.0f ms, msg %.0f ms, window %.0f ms\n", name, err.size(), Ms(t0, t1), Ms(t1, t2),
           Ms(t2, t3), Ms(t3, t4));
}

int main(int argc, char** argv)
{
    if (argc > 2 && std::string(argv[1]) == "file")
    {
        for (int i = 2; i < argc; i++)
            Show(argv[i], ReadFile_(argv[i]));
        return 0;
    }
    // L: a phrase-like text on an earlier line of the configured command
    Show("L1 Executing: on line 2", "export TOK=S3CRET\necho Executing: deploy\nnosuch --x: line 3: nosuch: command not found\n");
    Show("L2 textconv command ' on line 2", "export TOK=S3CRET\necho 'textconv command '\nnosuch --x: line 3: nosuch: command not found\n");
    Show("L3 cannot spawn on line 2", "export TOK=S3CRET\necho cannot spawn it\nnosuch --x: line 3: nosuch: command not found\n");
    Show("L4 crlf", "export TOK=S3CRET\r\nnosuch: line 2: nosuch: command not found\n");
    // O: over-hiding
    {
        std::string t;
        for (int i = 0; i < 5; i++)
            t += "src/f" + std::to_string(i) + ".c:3: lint warning\n";
        Show("O1 error: failed to run command 'npm test' (no end)", "error: failed to run command 'npm test'\n" + t + "1 problem\n");
        Show("O2 pre-commit '--' $0", t + "--: line 1: shellcheck: command not found\n");
        Show("O3 -c marker after lint", t + "lint: -c: line 1: syntax error near unexpected token `)'\n");
        Show("O4 Must line 40", t + "Updating 1111111..2222222\nfatal: x\n" + "make all: line 40: make: oops\n");
    }
    Show("O5 git errors",
         "error: pathspec 'x' did not match any file(s) known to git\nfatal: 'origin' does not appear to be a git repository\nfatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand the repository exists.\nerror: failed to push some refs to 'https://h/x.git'\nhint: Updates were rejected\n");
    if (argc > 1 && std::string(argv[1]) == "cost")
    {
        std::string a;
        while (a.size() < 1024 * 1024)
            a += "x: line 1000000000: x: oops\n";
        Cost("Must 1e9 lines repeated", a);
        std::string b(1024 * 1024 - 64, 'y');
        b = "error: failed to run command '" + b + "\n";
        for (int i = 0; i < 100000; i++)
            b += "z\n";
        Cost("pending Certain + 100k lines", b);
        std::string c;
        for (int i = 0; i < 16; i++)
            c += std::string(64 * 1024 - 100, 'q') + "\n" + "w: -c: line 1: syntax error\n";
        Cost("16 x 64KiB + -c markers", c);
        std::string d;
        while (d.size() < 1024 * 1024)
            d += "error: " + std::string(60000, 'e') + "\nv" + std::to_string(d.size()) + ": line 2: a: b\n";
        Cost("64K git lines + echo with new zero", d);
        std::string e;
        while (e.size() < 1024 * 1024)
            e += "'a' \"b\" \\c ";
        e += ": line 2: a: oops\n";
        Cost("1 MiB of quotes before a marker", e);
        std::string f;
        for (int i = 0; i < 100000; i++)
            f += "k: line 1: k: oops\n" + std::string("plain\n");
        Cost("100k same zero with plain lines", f);
        std::string g;
        while (g.size() < 1024 * 1024)
            g += "q: -c: line 2: x\n";
        Cost("q: -c: line 2 repeated", g);
    }
    return 0;
}

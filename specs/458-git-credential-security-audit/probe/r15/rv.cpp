// reviewer round 15: over-hiding of ordinary output and cost of the round-14 rules
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include "salgitcred.h"
#include "salgitprogress.h"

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
static int Stars(const std::string& s)
{
    int n = 0;
    for (size_t p = s.find("***"); p != std::string::npos; p = s.find("***", p + 3))
        n++;
    return n;
}
static void Over(const char* name, const std::string& err)
{
    std::string red = SalGitRedact(err), win = Window(err);
    printf("=== %s: stars redact=%d win=%d\n%s---\n", name, Stars(red), Stars(win), red.c_str());
}
static double Ms(LARGE_INTEGER a, LARGE_INTEGER b)
{
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}
static void Cost(const char* name, const std::string& err)
{
    LARGE_INTEGER t0, t1, t2, t3;
    QueryPerformanceCounter(&t0);
    std::string r = SalGitRedact(err);
    QueryPerformanceCounter(&t1);
    std::string m = SalGitRunMessage(err, "", false);
    QueryPerformanceCounter(&t2);
    std::string w = Window(err, "stdout line");
    QueryPerformanceCounter(&t3);
    printf("cost %-44s %8zu bytes: redact %.0f ms, msg %.0f ms, window %.0f ms\n", name, err.size(), Ms(t0, t1), Ms(t1, t2), Ms(t2, t3));
}

int main(int argc, char** argv)
{
    Over("hook bash check.sh (no folder)", "src/a.c:3: warning: unused\nsrc/b.c:9: warning: x\ncheck.sh: line 3: clang-tidy: command not found\n");
    Over("hook make lint", "eslint src\nsrc/a.js\n  3:10  error  'x' is not defined  no-undef\nmake: *** [Makefile:3: lint] Error 1\n");
    Over("npm error", "npm ERR! code ELIFECYCLE\nnpm ERR! errno 1\nnpm ERR! x@1.0.0 lint: `eslint .`\nnpm ERR! Exit status 1\nhusky - pre-commit hook exited with code 1 (error)\n");
    Over("pre-commit fw", "Trim Trailing Whitespace.................................................Failed\n- hook id: trailing-whitespace\n- exit code: 1\n- files were modified by this hook\n\nFixing src/a.c\n\n");
    Over("lfs", "Downloading big.bin (12 MB)\nError downloading object: big.bin (abc123): Smudge error: Error downloading big.bin: batch response: Authentication required\n\nErrors logged to 'C:/Users/John Doe/repo (1)/.git/lfs/logs/20261208T1.log'.\nUse `git lfs logs last` to view the log.\nerror: external filter 'git-lfs filter-process' failed\nfatal: big.bin: smudge filter lfs failed\n");
    Over("ssh path spaces", "Warning: Identity file C:/Users/John Doe/.ssh/id (old) not accessible: No such file or directory.\nssh: connect to host 127.0.0.1 port 9: Connection refused\nfatal: Could not read from remote repository.\n");
    Over("hook repeats a line pair", "lint: a\nlint: b\nrun.sh: line 4: x: command not found\nlint: a\nlint: b\nrun.sh: line 4: x: command not found\n");
    Over("tests with own bash errors", "ok 1 - a\nnot ok 2 - b\n# failed\nt.sh: line 12: [: too many arguments\n");
    Over("rebase exec", "Executing: make test\nsrc/x.c:3: error: boom\nwarning: execution failed: make test\nYou can fix the problem, and then run\n\n  git rebase --continue\n");
    if (argc > 1)
    {
        // rule 2 scans back up to N-1+64 lines with no candidate: 1e9 line numbers on many echoes, each after many lines
        std::string a;
        for (int k = 0; k < 2000; k++)
        {
            for (int i = 0; i < 50; i++)
                a += "plain line " + std::to_string(i) + "\n";
            a += "zz" + std::to_string(k) + " q: line 1000000000: nosuchword: command not found\n";
        }
        Cost("rule2 2000 echoes x 50 lines", a);
        // pair rule: alternating same $0 echoes with big mids
        std::string b;
        for (int k = 0; k < 2000; k++)
        {
            for (int i = 0; i < 50; i++)
                b += "export L" + std::to_string(i) + "=x\n";
            b += "f q: line 51: f: command not found\n";
        }
        Cost("pair 2000 x 50", b);
        // pair: same $0, mids of increasing size so before differs at the end
        std::string c;
        for (int k = 0; k < 400; k++)
        {
            for (int i = 0; i < k; i++)
                c += "l\n";
            c += "f q: line 2: f: command not found\n";
        }
        Cost("pair growing mids (80k lines)", c);
        // one long line of words before many echoes
        std::string d;
        std::string longw;
        for (int i = 0; i < 4000; i++)
            longw += "nosuchword ";
        for (int k = 0; k < 200; k++)
            d += longw + "\n" + "q" + std::to_string(k) + " r: line 3: nosuchword: command not found\n";
        Cost("200 x 44KiB word lines", d);
        // 100k lines then many echoes adjacent: pair with C=0 each
        std::string e;
        for (int i = 0; i < 100000; i++)
            e += "export A" + std::to_string(i) + "=1\n";
        for (int i = 0; i < 20000; i++)
            e += "f q: line 100001: f: command not found\n";
        Cost("100k lines + 20k adjacent same echoes", e);
    }
    return 0;
}

// reviewer round 17: the four sinks over Git 2.51.1's stderr; "cap" = the plug-in's first 1 MiB (gcprocess.cpp errAll)
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "salgitcred.h"
#include "salgitprogress.h"

static std::string SEC = "S3CRET";
static int Has(const std::string& s) { return s.find(SEC) != std::string::npos ? 1 : 0; }

static std::string Window(const std::string& err)
{
    CSalGitOutputBuffer b;
    b.AddCommand("> git fetch origin");
    CSalGitLineBuffer lb(64 * 1024);
    std::vector<std::pair<std::string, bool>> pieces;
    lb.Feed(err.data(), err.size(), [&](const std::string& l, bool cr) { pieces.push_back({l, cr}); });
    if (!lb.Rest().empty())
        pieces.push_back({lb.Rest(), false});
    for (auto& p : pieces)
        b.Add(p.first, p.second, true, true);
    return b.Text();
}

static std::string ReadFile_(const char* p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void Show(const std::string& name, const std::string& err, bool full)
{
    std::string red = SalGitRedact(err), log = SalGitLogExcerpt(err, 64 * 1024), msg = SalGitRunMessage(err, "", false),
                win = Window(err);
    printf("=== %s (%zu bytes): leak redact=%d log=%d msg=%d win=%d\n", name.c_str(), err.size(), Has(red), Has(log), Has(msg), Has(win));
    if (full)
        printf("--- log:\n%s\n--- msg:\n%s\n--- window:\n%s\n", log.c_str(), msg.c_str(), win.c_str());
    else
    {
        size_t p = msg.find(SEC);
        if (p != std::string::npos)
            printf("--- msg around the leak (msg %zu bytes, at %zu): ...%s...\n", msg.size(), p,
                   msg.substr(p > 200 ? p - 200 : 0, 300).c_str());
        p = log.find(SEC);
        if (p != std::string::npos)
            printf("--- log around the leak (log %zu bytes, at %zu): ...%s...\n", log.size(), p,
                   log.substr(p > 200 ? p - 200 : 0, 300).c_str());
    }
}

int main(int argc, char** argv)
{
    if (argc > 2 && std::string(argv[1]) == "file")
    {
        for (int i = 2; i < argc; i++)
            Show(argv[i], ReadFile_(argv[i]), true);
        return 0;
    }
    if (argc > 2 && std::string(argv[1]) == "cap")
    {
        // what GcRun keeps: the first 1 MiB of stderr (errAll), at every cut a few bytes apart
        std::string all = ReadFile_(argv[2]);
        printf("whole stream %zu bytes\n", all.size());
        Show("whole", all, false);
        std::string cut = all.substr(0, (std::min)(all.size(), (size_t)1024 * 1024));
        Show("first 1 MiB", cut, false);
        int leaks = 0, n = 0;
        for (size_t c = 1024 * 1024 - 4096; c < 1024 * 1024 + 4096 && c < all.size(); c += 7, n++)
        {
            std::string t = all.substr(0, c);
            if (argc > 3) t += "\n: line 1: \n"; // the proposed fix's stand-in: a cut stream ends as if an echo followed
            std::string msg = SalGitRunMessage(t, "", false), log = SalGitLogExcerpt(t, 64 * 1024);
            leaks += Has(msg) || Has(log);
        }
        printf("cuts tried %d, leaking %d\n", n, leaks);
        return 0;
    }
    // hand rows
    Show("H1 own-form line in $0 (remote:)", "remote: SSHPASS=S3CRET\nnosuch17 -e: line 1: remote:: command not found\n", true);
    Show("H2 progress-form line in $0", "username=bob\nPin: 31415926\nnosuch17; }; f: line 5: nosuch17: command not found\n", false);
    return 0;
}

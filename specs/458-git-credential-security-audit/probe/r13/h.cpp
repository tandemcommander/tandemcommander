// reviewer round 12: each file's text through the command log, the run's message and the progress window
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "salgitcred.h"
#include "salgitprogress.h"

static std::string Window(const std::string& err)
{
    CSalGitOutputBuffer b;
    size_t p = 0;
    while (p < err.size())
    {
        size_t e = err.find_first_of("\r\n", p);
        if (e == std::string::npos)
            e = err.size();
        bool cr = e < err.size() && err[e] == '\r' && !(e + 1 < err.size() && err[e + 1] == '\n');
        b.Add(err.substr(p, e - p), cr, true, true);
        p = e + (e + 1 < err.size() && err[e] == '\r' && err[e + 1] == '\n' ? 2 : 1);
    }
    return b.Text();
}

int main(int argc, char** argv)
{
    const char* secret = getenv("SECRET") ? getenv("SECRET") : "SEKRET77";
    int total = 0;
    for (int i = 1; i < argc; i++)
    {
        std::ifstream f(argv[i], std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        std::string err = ss.str();
        std::string log = SalGitLogExcerpt(err, 64 * 1024), msg = SalGitRunMessage(err, "", false), win = Window(err);
        bool a = log.find(secret) != std::string::npos, b = msg.find(secret) != std::string::npos,
             c = win.find(secret) != std::string::npos;
        total += a + b + c;
        printf("=== %s leaks: log=%d message=%d window=%d\n", argv[i], a, b, c);
        if (getenv("SHOW"))
            printf("--log:\n%s\n--message:\n%s\n--window:\n%s\n", log.c_str(), msg.c_str(), win.c_str());
    }
    printf("total-leaks=%d\n", total);
}

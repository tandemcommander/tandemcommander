// reviewer round 12: adversarial repository content (one 1 MiB line, 100k lines) through the three sinks
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <chrono>
#include "salgitcred.h"
#include "salgitprogress.h"

template <class F> static double Ms(F f)
{
    auto t = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

static std::string Rep(const std::string& u, size_t n)
{
    std::string s;
    while (s.size() < n)
        s += u;
    return s;
}

static void Run(const char* name, const std::string& t)
{
    double a = Ms([&] { SalGitLogExcerpt(t, 16 * 1024); });
    double b = Ms([&] { SalGitRunMessage(t, "", false); });
    double c = Ms(
        [&]
        {
            CSalGitOutputBuffer w;
            size_t p = 0;
            while (p < t.size())
            {
                size_t e = t.find('\n', p);
                if (e == std::string::npos)
                    e = t.size();
                w.Add(t.substr(p, e - p), false, true, true);
                p = e + 1;
            }
        });
    printf("%-34s %8zu B  log %8.0f ms  message %8.0f ms  window %8.0f ms\n", name, t.size(), a, b, c);
}

int main()
{
    const size_t M = 1 << 20;
    // one line of 1 MiB
    Run("find(subject) a..a: line 1: a..ab", Rep("a", M) + ": line 1: " + std::string(255, 'a') + "b: x\n");
    Run("phrase starts x many", Rep("external filter 'credential helper 'subprocess '", M) + "\n");
    Run("ends many odd quotes", "error: external filter '" + Rep("' failed '", M) + "\n");
    Run("cannot spawn + ': '", "error: cannot spawn " + Rep("a: ", M) + "\n");
    Run("cannot spawn + quotes", "error: cannot spawn " + Rep("': ", M) + "\n");
    Run("unable to start ' x many", Rep("unable to start '", M) + "\n");
    Run("failed to run command ' many", Rep("failed to run command 'x", M) + "\n");
    Run(": line : line", Rep(": line ", M) + "\n");
    Run(": 1: (dash) many", "x" + Rep(": 1: ", M) + "\n");
    Run(": 1: not found many", "x" + Rep(": 1: a: ", M) + "\n");
    Run("marker + many ': ' parts", "x: line 1: " + Rep("a: ", M) + "\n");
    Run("marker + syntax parts", "x: line 1: " + Rep("syntax error near unexpected token : ", M) + "\n");
    Run("url :// many", Rep("a://", M) + "\n");
    Run("url letters ://@", Rep("abc", M) + "://u:p@" + Rep("x", 1000) + "\n");
    Run("url :// @ many", Rep("https://a@", M) + "\n");
    Run("password= line", "password=" + Rep("x", M) + "\n");
    Run("remote: progress tail", "remote: Counting objects: 1" + Rep(", 1", M) + "\n");
    Run("progress % (", Rep("a: 1% (", M) + "\n");
    Run("diffstat |", " " + Rep(" | ", M) + "\n");
    // 100,000 lines
    Run("100k: cmd lines + marker each 2", Rep("echo a {\nnosuch: line 2: x: command not found\n", 100000 * 20));
    Run("100k: continuation lines + marker", Rep("a |\n", 100000 * 2) + "b: line 1: c: command not found\n");
    Run("100k: pending phrase lines", "error: external filter 'a\n" + Rep("x\n", 200000));
    Run("100k: phrase starts each line", Rep("error: external filter 'a\n", 2600000));
    Run("100k: markers", Rep("a(: line 3: b: command not found\n", 3300000));
    Run("100k: script errors", Rep("/a/b c: line 3: d: command not found\n", 3700000));
    Run("100k: ssh config", Rep("/c/U/J D/.ssh/config: line 2: Bad configuration option: x\n", 6000000));
}

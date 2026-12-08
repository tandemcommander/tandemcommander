// reviewer round 11: over-redaction and cost of SalGitRedact's command-echo rules
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <chrono>
#include "salgitcred.h"
#include "salgitprogress.h"

static void Show(const char* name, const std::string& err)
{
    printf("=== %s\n--- log:\n%s\n--- message:\n%s\n", name, SalGitLogExcerpt(err, 64 * 1024).c_str(),
           SalGitRunMessage(err, "", false).c_str());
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
    printf("--- window:\n%s\n", b.Text().c_str());
}

template <class F> static double Ms(F f)
{
    auto t = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

int main()
{
    Show("A ssh bad config, home with a space (measured, Git 2.51.1 ssh)",
         "/c/Users/John Doe/.ssh/config: line 2: Bad configuration option: usekeychain\r\n"
         "/c/Users/John Doe/.ssh/config: terminating, 1 bad configuration options\r\n"
         "fatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand the repository exists.\n");
    Show("B ssh bad config, home without a space (control)",
         "/c/Users/JohnDoe/.ssh/config: line 2: Bad configuration option: usekeychain\r\n"
         "/c/Users/JohnDoe/.ssh/config: terminating, 1 bad configuration options\r\n"
         "fatal: Could not read from remote repository.\n");
    Show("C Windows OpenSSH (core.sshCommand=C:/Windows/System32/OpenSSH/ssh.exe), backslash path",
         "C:\\\\Users\\\\pavel/.ssh/config: line 2: Bad configuration option: usekeychain\r\n"
         "C:\\\\Users\\\\pavel/.ssh/config: terminating, 1 bad configuration options\r\n"
         "fatal: Could not read from remote repository.\n");
    Show("D hook calling a script in a folder with a space",
         "Running lint-staged...\n"
         "src/app.js: 3 problems (3 errors, 0 warnings)\n"
         "  12:5  error  'x' is not defined  no-undef\n"
         "/c/Users/John Doe/repo/scripts/check.sh: line 5: eslint: command not found\n");
    Show("E server hook error",
         "remote: Checking commit policy\n"
         "remote: /srv/git/hooks/pre-receive: line 3: jq: command not found\n"
         "To ssh://h/x.git\n ! [remote rejected] main -> main (pre-receive hook declined)\n"
         "error: failed to push some refs to 'ssh://h/x.git'\n");
    Show("F hook not runnable", "error: cannot spawn .git/hooks/pre-commit: No such file or directory\n");
    Show("G submodule update failed", "fatal: Execution of 'git checkout -q 1234abcd' failed in submodule path 'sub'\n");
    Show("H unable to start 'show' (no ' filter end)",
         "error: unable to start 'show' for object 'abc123'\n"
         "fatal: could not write rewritten commit\nhint: Resolve all conflicts manually\n");
    Show("I external filter signaled", "error: external filter 'lfs' signaled that 'big/file.bin' is now available although it has not been delayed earlier\nfatal: more text\n");
    Show("J controls",
         "git@github.com: Permission denied (publickey).\r\nfatal: Could not read from remote repository.\n"
         "ssh: connect to host 127.0.0.1 port 1: Connection refused\r\n"
         "fatal: Authentication failed for 'https://github.com/x/y.git/'\n"
         "CONFLICT (content): Merge conflict in src/a.c\nAutomatic merge failed; fix conflicts and then commit the result.\n");
    Show("K pre-commit hook, Windows path with backslashes (core.hooksPath=C:\\hooks)",
         "lint ok\nC:\\hooks/pre-commit: line 3: npx: command not found\n");
    Show("L hook runs a python script that prints 'Executing: '",
         "Executing: pytest -q tests/\n1 failed, 3 passed\n");
    Show("M dash-like line of a tool in a hook",
         "checking...\nsrc/gen.sh: 12: Permission denied\n");

    // cost
    std::string many;
    for (int i = 0; i < 100000; i++)
        many += "/c/Users/John Doe/repo/s.sh: line " + std::to_string(i) + ": tool: command not found\n";
    std::string plain;
    for (int i = 0; i < 100000; i++)
        plain += "warning: in the working copy of 'f" + std::to_string(i) + ".txt', LF will be replaced by CRLF\n";
    std::string one;
    while (one.size() < 64 * 1024)
        one += "a: 1: b ";
    std::string one2;
    while (one2.size() < 64 * 1024)
        one2 += "x: 1: ";
    std::string blank;
    for (int i = 0; i < 100000; i++)
        blank += "\n";
    blank += "a b: line 1: x: command not found\n";
    printf("cost: 100k echo lines (%zu B): message %.0f ms, log %.0f ms\n", many.size(), Ms([&] { SalGitRunMessage(many, "", false); }),
           Ms([&] { SalGitLogExcerpt(many, 64 * 1024); }));
    printf("cost: 100k plain lines (%zu B): message %.0f ms\n", plain.size(), Ms([&] { SalGitRunMessage(plain, "", false); }));
    printf("cost: one 64 KiB line 'a: 1: b ': message %.0f ms\n", Ms([&] { SalGitRunMessage(one, "", false); }));
    printf("cost: one 64 KiB line 'x: 1: ': message %.0f ms\n", Ms([&] { SalGitRunMessage(one2, "", false); }));
    printf("cost: 100k empty lines + echo: message %.0f ms\n", Ms([&] { SalGitRunMessage(blank, "", false); }));
    printf("cost: progress window 100k echo lines: %.0f ms\n", Ms([&] {
               CSalGitOutputBuffer b;
               size_t p = 0;
               while (p < many.size())
               {
                   size_t e = many.find('\n', p);
                   b.Add(many.substr(p, e - p), false, true);
                   p = e + 1;
               }
           }));
    return 0;
}

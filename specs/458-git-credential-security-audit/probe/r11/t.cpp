// review 11 harness: what the command log keeps of Git's error output (e.Err = SalGitLogExcerpt(r.Err))
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"

static int leaks = 0;
static void Err(const char* name, const std::string& err, const char* secret)
{
    std::string kept = SalGitLogExcerpt(err, 64 * 1024);
    bool leak = kept.find(secret) != std::string::npos;
    leaks += leak;
    printf("%-34s %s\n", name, leak ? "LEAK" : "ok");
    if (leak)
        printf("    %s\n", kept.c_str());
}

int main()
{
    // Git 2.51.1, a credential.helper "!f() { ...password=SECRETX; ; f" with a syntax error (measured)
    Err("helper-syntax-password=",
        "f() { echo username=bob; echo password=SECRETX; ; f get: -c: line 1: syntax error near unexpected token `;'\n"
        "f() { echo username=bob; echo password=SECRETX; ; f get: -c: line 1: `f() { echo username=bob; echo password=SECRETX; ; f get'\n"
        "fatal: could not read Username for 'https://h.example': terminal prompts disabled\n",
        "SECRETX");
    Err("helper-syntax-curl-u",
        "f() { curl -u bob:SECRETY https://x; }; f; ) get: -c: line 1: syntax error near unexpected token `)'\n"
        "f() { curl -u bob:SECRETY https://x; }; f; ) get: -c: line 1: `f() { curl -u bob:SECRETY https://x; }; f; ) get'\n",
        "SECRETY");
    // core.sshCommand with a syntax error (fetch over ssh)
    Err("sshcommand-syntax-sshpass",
        "sshpass -p SECRETZ ssh ( -o x: -c: line 1: syntax error near unexpected token `('\n", "SECRETZ");
    auto A = [](const char* name, std::vector<std::string> a, const char* secret)
    {
        std::string t;
        for (auto& x : SalGitRedactConfigArgs(a))
            t += x + " ";
        t = SalGitRedact(t);
        bool leak = t.find(secret) != std::string::npos;
        leaks += leak;
        printf("%-34s %s  %s\n", name, leak ? "LEAK" : "ok", t.c_str());
    };
    A("config-default", {"config", "--default", "!f() { echo password=SECRETD; }; f", "--get", "credential.helper"}, "SECRETD");
    A("config-value-eq", {"config", "unset", "--value=sshpass -p SECRETV ssh", "core.sshCommand"}, "SECRETV");
    A("config-value-sep", {"config", "set", "--value", "sshpass -p SECRETV ssh", "core.sshCommand", "ssh"}, "SECRETV");
    A("config-comment", {"config", "set", "--comment", "token SECRETC", "user.name", "x"}, "SECRETC");
    A("clone-cluster", {"clone", "-qc", "http.extraHeader=Authorization: Bearer SECRETQ", "https://h/x"}, "SECRETQ");
    printf("leaks=%d\n", leaks);
    return 0;
}

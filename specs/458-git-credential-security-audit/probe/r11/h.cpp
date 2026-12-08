// 458 review round 11: what the command log, the message of a failed run and the progress window keep of
// Git's error output when a configured command fails (S1), config's --default / --value / --comment (N1),
// the config log of a command with Git's options before "config" (N2) and short option clusters (4).
// Part 1 reads measured.log - Git 2.51.1's stderr, measured by measure.sh / measure2.sh ("=== <name>" and
// "E| <line>"; "<CR>" stands for a carriage return): every block whose secret "SEKnn" appears is checked
// through SalGitLogExcerpt, SalGitRunMessage and CSalGitOutputBuffer; the "control-*" blocks must come back
// unchanged. Part 2: command lines; part 3: GcConfigLogOut (/DBEFORE = HEAD's copy with its guard).
// Build: cl /nologo /EHsc /std:c++latest /utf-8 /I <repo>\src\common h.cpp ; run: h.exe <measured.log>
// [-v]; output "fails=<n>" (/DBEFORE /I <HEAD's src\common> first: HEAD's headers)
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"
#include "salgitprogress.h"

static int fails = 0;
static bool Verbose = false; // (h.exe <measured.log> -v: what the log and the message keep of each block)

static bool Has(const std::string& s, const std::string& x)
{
    return s.find(x) != std::string::npos;
}

#ifdef BEFORE
// HEAD's GcConfigLogOut (gcprocess.cpp), arguments already UTF-8
static std::string ConfigLogOut(const std::vector<std::string>& args, const std::string& out)
{
    if (args.empty() || args[0] != "config" || out.empty())
        return out;
    return SalGitConfigLogOutput(args, out);
}
#else
static std::string ConfigLogOut(const std::vector<std::string>& args, const std::string& out)
{
    if (args.empty() || out.empty())
        return out;
    return SalGitConfigLogOutput(args, out);
}
#endif

static void Block(const std::string& name, const std::string& err)
{
    if (err.empty())
        return;
    std::string log = SalGitLogExcerpt(err, 64 * 1024);
    std::string msg = SalGitRunMessage(err, "", false);
    CSalGitOutputBuffer buf;
    for (size_t p = 0; p < err.size();)
    {
        size_t e = err.find_first_of("\r\n", p);
        size_t stop = e == std::string::npos ? err.size() : e;
        buf.Add(err.substr(p, stop - p), e != std::string::npos && err[e] == '\r', true);
        p = e == std::string::npos ? err.size() : e + 1;
    }
    std::string win = buf.Text();
    if (name.compare(0, 8, "control-") == 0)
    {
        // an ordinary Git error stays as Git wrote it
        bool same = log == SalGitDropInternalLines(err);
        fails += !same;
        printf("%-44s %s\n", name.c_str(), same ? "readable" : "CHANGED");
        if (!same)
            printf("    log: %s\n    msg: %s\n", log.c_str(), msg.c_str());
        return;
    }
    size_t k = name.find("SEK");
    if (k == std::string::npos)
        k = err.find("SEK");
    if (k == std::string::npos)
        return;
    const std::string& src = name.find("SEK") != std::string::npos ? name : err;
    std::string secret = src.substr(src.find("SEK"), 5);
    if (!Has(err, secret))
    {
        printf("%-44s (no echo in Git's output)\n", name.substr(0, 44).c_str());
        return;
    }
    bool own = Has(err, "cat: /nonexistent/" + secret); // (the helper's own output: a limit)
    bool l1 = Has(log, secret), l2 = Has(msg, secret), l3 = Has(win, secret);
    if (!own)
        fails += l1 + l2 + l3;
    printf("%-44s log=%s message=%s window=%s%s\n", name.substr(0, 44).c_str(), l1 ? "LEAK" : "ok", l2 ? "LEAK" : "ok",
           l3 ? "LEAK" : "ok", own ? "  (limit: the program's own output)" : "");
    if (l1 || l2 || l3 || Verbose)
        printf("    log: %s\n", log.c_str());
    if (Verbose)
        printf("    message: %s\n", msg.c_str());
}

static void Args(const char* name, std::vector<std::string> a, const char* secret, const char* expect = nullptr)
{
    std::string t;
    for (auto& x : SalGitRedactConfigArgs(a))
        t += (t.empty() ? "" : " ") + x;
    t = SalGitRedact(t);
    bool bad = secret != nullptr ? Has(t, secret) : (expect != nullptr && t != expect);
    fails += bad;
    printf("args %-40s %s  %s\n", name, bad ? (secret != nullptr ? "LEAK" : "CHANGED") : "ok", t.c_str());
}

static void Log(const char* name, std::vector<std::string> a, const std::string& out, const char* secret)
{
    std::string kept = SalGitLogExcerpt(ConfigLogOut(a, out), 16 * 1024);
    bool leak = Has(kept, secret);
    fails += leak;
    printf("configlog %-35s %s  %s\n", name, leak ? "LEAK" : "ok", kept.c_str());
}

int main(int argc, char** argv)
{
    printf("-- part 1: Git 2.51.1's stderr when a configured command fails (measured.log)\n");
    Verbose = argc > 2 && strcmp(argv[2], "-v") == 0;
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (f == nullptr)
    {
        printf("usage: h.exe <measured.log>\n");
        return 2;
    }
    std::string all;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0)
        all.append(b, n);
    fclose(f);
    std::string name, err;
    int blocks = 0;
    for (size_t p = 0; p <= all.size();)
    {
        size_t e = all.find('\n', p);
        std::string line = all.substr(p, (e == std::string::npos ? all.size() : e) - p);
        p = e == std::string::npos ? all.size() + 1 : e + 1;
        if (line.compare(0, 4, "=== ") == 0 || p > all.size())
        {
            if (!name.empty())
                Block(name, err), blocks++;
            name = line.size() > 4 ? line.substr(4) : "";
            err.clear();
            // (a block's name may go on over lines: a configured value with a line break)
            continue;
        }
        if (line.compare(0, 3, "E| ") == 0)
        {
            std::string t = line.substr(3);
            for (size_t c; (c = t.find("<CR>")) != std::string::npos;)
                t.replace(c, 4, "\r");
            err += t + "\n";
        }
        else if (line.compare(0, 3, "O| ") != 0 && line.compare(0, 2, "E|") != 0)
            name += " " + line; // (the rest of a name with a line break)
    }
    printf("blocks=%d\n", blocks);

    printf("-- part 2: command lines (N1 config --default / --value / --comment, 4 short option clusters)\n");
    Args("config --default", {"config", "--default", "!f() { echo password=SECRETD; }; f", "--get", "credential.helper"}, "SECRETD");
    Args("config --default=", {"config", "--get", "--default=sshpass -p SECRETD2 ssh", "core.sshCommand"}, "SECRETD2");
    Args("config --default under a secret key", {"config", "--get", "--default", "ghp_SECRETD3abcdefghijklmnopqrstuvwxyz0123", "github.token"},
         "SECRETD3");
    Args("config --default secret form", {"config", "--get", "--default", "x --password SECRETD4", "user.name"}, "SECRETD4");
    Args("config unset --value=", {"config", "unset", "--value=sshpass -p SECRETV ssh", "core.sshCommand"}, "SECRETV");
    Args("config set --value", {"config", "set", "--value", "sshpass -p SECRETV2 ssh", "core.sshCommand", "ssh"}, "SECRETV2");
    Args("config --replace-all --fixed-value", {"config", "--replace-all", "--fixed-value", "alias.x", "!new", "!old SECRETV3"},
         "SECRETV3");
    Args("config --unset --value", {"config", "--unset", "--value", "!f SECRETV4", "alias.x"}, "SECRETV4");
    Args("config set --comment", {"config", "set", "--comment", "token SECRETC", "user.name", "x"}, "SECRETC");
    Args("config set --comment=", {"config", "set", "--comment=token SECRETC2", "user.name", "x"}, "SECRETC2");
    Args("config --default control", {"config", "--get", "--default", "main", "init.defaultBranch"}, nullptr,
         "config --get --default main init.defaultBranch");
    Args("config --value control", {"config", "set", "--value=^bob$", "user.name", "Alice"}, nullptr,
         "config set --value=^bob$ user.name Alice");
    Args("config --type control", {"config", "--type", "bool", "--get", "core.bare"}, nullptr, "config --type bool --get core.bare");
    Args("clone -qc", {"clone", "-qc", "http.extraHeader=Authorization: Bearer SECRETQ", "https://h/x"}, "SECRETQ");
    Args("clone -qcK=V", {"clone", "-qchttp.extraHeader=Authorization: Bearer SECRETQ2", "https://h/x"}, "SECRETQ2");
    Args("clone -nlqc", {"clone", "-nlqc", "core.sshCommand=plink -pw SECRETQ3", "u", "d"}, "SECRETQ3");
    Args("clone -qu", {"clone", "-qu", "docker login -p SECRETQ4", "u"}, "SECRETQ4");
    Args("clone -qu<cmd>", {"clone", "-qudocker login -p SECRETQ5", "u"}, "SECRETQ5");
    Args("rebase -ix", {"rebase", "-ix", "docker login -p SECRETQ6", "main"}, "SECRETQ6");
    Args("rebase -ix<cmd>", {"rebase", "-ixdocker login -p SECRETQ7", "main"}, "SECRETQ7");
    Args("difftool -yx", {"difftool", "-yx", "docker login -p SECRETQ8"}, "SECRETQ8");
    Args("clone -bc control (c = the branch)", {"clone", "-bc", "https://h/x", "d"}, nullptr, "clone -bc https://h/x d");
    Args("clone -qb control", {"clone", "-qb", "main", "https://h/x"}, nullptr, "clone -qb main https://h/x");
    Args("clone -qo control", {"clone", "-qo", "up", "https://h/x"}, nullptr, "clone -qo up https://h/x");
    Args("clone -c control", {"clone", "-c", "user.name=Alice", "https://h/x"}, nullptr, "clone -c user.name=Alice https://h/x");
    Args("rebase -Sx control (S takes the rest)", {"rebase", "-Sx", "main"}, nullptr, "rebase -Sx main");
    Args("rebase -Xours control", {"rebase", "-Xours", "main"}, nullptr, "rebase -Xours main");
    Args("switch -qc control", {"switch", "-qc", "topic"}, nullptr, "switch -qc topic");

    printf("-- part 3: GcConfigLogOut with Git's options before config (N2)\n");
    Log("-c x=y config --get openai.key", {"-c", "x.y=z", "config", "--get", "openai.key"}, "SECRETG1\n", "SECRETG1");
    Log("-C d config --list", {"-C", "d", "config", "--list"}, "alias.x=!f SECRETG2\n", "SECRETG2");
    Log("-c x=y config get alias.x", {"-c", "x.y=z", "config", "get", "alias.x"}, "!docker login -p SECRETG3\n", "SECRETG3");
    Log("--git-dir d config -z --list", {"--git-dir", "d", "config", "-z", "--list"}, std::string("core.sshcommand\nplink -pw SECRETG4") + std::string(1, '\0'),
        "SECRETG4");
    printf("fails=%d\n", fails);
    return 0;
}

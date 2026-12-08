// 458 review round 9 (R8-S1): the reviewer's harness of review round 8 (scratch h8/h.cpp, the 25 rows of a
// command under alias.* through the command log's path, -z and line listings) - unchanged - plus the command
// line part: what the log shows of "-c <key>=<value>" and "config <key> <value>" (GcCommandText = SalGitRedact
// of the quoted arguments; /DBEFORE = HEAD's text, which had no SalGitRedactConfigArgs).
// Build: cl /nologo /EHsc /std:c++latest /utf-8 /I <repo>\src\common h.cpp ; output "fails=<n>"
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"

static std::string LoggedLine(const std::vector<std::string>& args)
{
#ifdef BEFORE
    const std::vector<std::string>& shown = args;
#else
    std::vector<std::string> shown = SalGitRedactConfigArgs(args);
#endif
    std::wstring s = L"git";
    for (auto& a : shown)
    {
        int n = MultiByteToWideChar(CP_UTF8, 0, a.c_str(), (int)a.size(), NULL, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, a.c_str(), (int)a.size(), w.data(), n);
        s += L" " + SalGitQuoteArg(w);
    }
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0, NULL, NULL);
    std::string u(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), u.data(), n, NULL, NULL);
    return SalGitRedact(u);
}

struct Row
{
    const char* Key;
    const char* Value;
    const char* Secret;
};

int main()
{
    Row rows[] = {
        {"alias.a", "!curl -H 'X-Password: SEKRET01' https://h", "SEKRET01"},
        {"alias.b", "!curl -H 'X-Secret: SEKRET02' https://h", "SEKRET02"},
        {"alias.c", "!export AWS_SECRET_ACCESS_KEY=SEKRET03; aws s3 ls", "SEKRET03"},
        {"alias.d", "!OPENAI_API_KEY=SEKRET04 tool", "SEKRET04"},
        {"alias.e", "!docker login -u bob -p SEKRET05 reg.example", "SEKRET05"},
        {"alias.f", "!curl 'https://api.example/x?api_key=SEKRET06'", "SEKRET06"},
        {"alias.g", "!curl 'https://api.example/x?key=SEKRET07'", "SEKRET07"},
        {"alias.h", "!git push https://bob:SEKRET08@example.com/r.git", "SEKRET08"},
        {"alias.i", "!export GH_PAT=SEKRET09", "SEKRET09"},
        {"alias.j", "!smbclient //h/s -U bob%SEKRET10", "SEKRET10"},
        {"alias.k", "!curl -u :SEKRET11 https://h", "SEKRET11"},
        {"alias.l", "!openssl enc -d -k SEKRET12", "SEKRET12"},
        {"alias.m", "!curl -H \"X-Gitlab-Token:SEKRET13\" https://h", "SEKRET13"},
        {"alias.n", "!curl -H 'Proxy-Authorization: Basic SEKRET14' h", "SEKRET14"},
        {"alias.o", "!git clone https://oauth2:SEKRET15@gitlab.com/x.git", "SEKRET15"},
        {"alias.p", "!wget --header='X-API-KEY:SEKRET16' h", "SEKRET16"},
        {"alias.q", "!psql postgresql://bob:SEKRET17@db/x", "SEKRET17"},
        {"alias.r", "!curl -H 'Authorization:Basic SEKRET18'", "SEKRET18"},
        {"alias.s", "!az login -u bob -p SEKRET19", "SEKRET19"},
        {"alias.t", "!echo SEKRET20 | docker login --password-stdin", "SEKRET20"},
        {"alias.u", "!git -c http.extraHeader='Authorization: Basic SEKRET21' fetch", "SEKRET21"},
        {"alias.v", "!set PASSWORD=SEKRET22", "SEKRET22"},
        {"alias.w", "!tool --key SEKRET23", "SEKRET23"},
        {"alias.x", "!tool --credentials bob:SEKRET24", "SEKRET24"},
        {"alias.y", "!tool --pat SEKRET25", "SEKRET25"},
    };
    std::string z(1, '\0');
    int fails = 0;
    for (auto& r : rows)
    {
        std::string a = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(r.Key) + "\n" + r.Value + z, true), 16 * 1024);
        std::string b = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(r.Key) + "=" + r.Value + "\n", false), 16 * 1024);
        bool la = a.find(r.Secret) != std::string::npos, lb = b.find(r.Secret) != std::string::npos;
        if (la || lb)
        {
            fails++;
            printf("LEAK %s z=%d line=%d : %s\n", r.Key, la, lb, r.Value);
        }
    }
    // the command line part (review round 9): a command key's value on a logged command line
    struct
    {
        std::vector<std::string> Args;
        const char* Secret;
    } lines[] = {
        {{"-c", "alias.x=!docker login -u bob -p SEKRET30", "x"}, "SEKRET30"},
        {{"-c", "core.sshCommand=ssh -o ProxyCommand='nc -X 5 -x bob:SEKRET31@p %h %p'", "fetch"}, "SEKRET31"},
        {{"-c", "core.sshCommand=plink -pw SEKRET32", "fetch"}, "SEKRET32"},
        {{"config", "alias.y", "!tool --pat SEKRET33"}, "SEKRET33"},
        {{"config", "set", "core.sshCommand", "ssh -i SEKRET34"}, "SEKRET34"},
        {{"config", "--file", "f", "--replace-all", "credential.helper", "!f() { echo password=SEKRET35; }; f"}, "SEKRET35"},
    };
    for (auto& l : lines)
    {
        std::string t = LoggedLine(l.Args);
        if (t.find(l.Secret) != std::string::npos)
        {
            fails++;
            printf("LEAK command line: %s\n", t.c_str());
        }
    }
    // controls: readable command lines stay as they are
    std::vector<std::string> keep[] = {{"-c", "submodule.recurse=false", "rebase", "--abort"},
                                       {"config", "--global", "user.name", "Alice"},
                                       {"config", "--get-all", "--end-of-options", "remote.origin.fetch"}};
    for (auto& k : keep)
    {
        std::string t = LoggedLine(k), want = "git";
        for (auto& a : k)
            want += " " + a;
        if (t != want)
        {
            fails++;
            printf("CHANGED control: %s\n", t.c_str());
        }
    }
    printf("fails=%d\n", fails);
    return 0;
}

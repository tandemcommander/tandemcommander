#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"

static void Z(const char* key, const char* value, const char* secret)
{
    std::string z(1, '\0');
    std::string a = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(key) + "\n" + value + z, true), 16 * 1024);
    std::string b = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(key) + "=" + value + "\n", false), 16 * 1024);
    printf("%-34s z=%s line=%s\n", key, a.find(secret) != std::string::npos ? "LEAK" : "ok", b.find(secret) != std::string::npos ? "LEAK" : "ok");
}

static void A(std::vector<std::string> args, const char* secret)
{
    auto r = SalGitRedactConfigArgs(args);
    std::string s;
    for (auto& x : r)
        s += x + " ";
    printf("args %-60s %s\n", s.c_str(), s.find(secret) != std::string::npos ? "LEAK" : "ok");
}

int main()
{
    // command-holding keys not on the list
    Z("submodule.lib.update", "!docker login -u bob -p SEK01 reg", "SEK01");
    Z("imap.tunnel", "openssl s_client -connect h:993 -pass pass:SEK02", "SEK02");
    Z("instaweb.httpd", "docker login -u bob -p SEK03", "SEK03");
    Z("sendemail.smtpServer", "/usr/bin/msmtp -u bob -p SEK04", "SEK04");
    Z("sendemail.smtpServerOption", "--passwordeval=echo SEK05", "SEK05");
    Z("man.viewer", "x", "zzz");
    Z("core.hooksPath", "x", "zzz");
    // secret-named keys
    Z("openai.key", "SEK06", "SEK06");
    Z("ai.apiKey", "SEK07", "SEK07");
    Z("foo.auth", "SEK08", "SEK08");
    Z("foo.credentials", "SEK09", "SEK09");
    Z("gitlab.example.com.token", "SEK10", "SEK10");
    // multi-line in line form: a continuation that looks like a key
    {
        std::string out = "alias.x=!f() {\nfoo.bar -u bob -p SEK11\n}; f\nuser.name=Alice\n";
        std::string r = SalGitRedactConfigOutput(out, false);
        printf("multiline-keylike: %s | %s\n", r.find("SEK11") != std::string::npos ? "LEAK" : "ok", r.c_str());
        std::string out2 = "alias.x=!f() {\n  docker login -p SEK12\n}; f\nuser.name=Alice\n";
        r = SalGitRedactConfigOutput(out2, false);
        printf("multiline-plain: %s\n", r.find("SEK12") != std::string::npos ? "LEAK" : "ok");
        // --show-origin -z
        std::string z(1, '\0');
        std::string o3 = "local" + z + "file:.git/config" + z + "alias.x\n!docker login -p SEK13" + z;
        r = SalGitRedactConfigOutput(o3, true);
        printf("show-origin-z: %s\n", r.find("SEK13") != std::string::npos ? "LEAK" : "ok");
        // line form --show-origin with a tab in the origin path? (the key after the LAST tab)
        std::string o4 = "local\tfile:.git/config\talias.x=!docker login -p SEK14\n";
        r = SalGitRedactConfigOutput(o4, false);
        printf("show-origin-line: %s\n", r.find("SEK14") != std::string::npos ? "LEAK" : "ok");
        // a value with a TAB before '=' in line form: key after last tab
        std::string o5 = "alias.x=!f\tdocker login -p SEK15\n";
        r = SalGitRedactConfigOutput(o5, false);
        printf("tab-in-value-line: %s | %s\n", r.find("SEK15") != std::string::npos ? "LEAK" : "ok", r.c_str());
        // --get-regexp line form "key value" with a tab in the value
        std::string o6 = "alias.x !f\tdocker login -p SEK16\n";
        r = SalGitRedactConfigOutput(o6, false);
        printf("tab-in-value-getregexp: %s | %s\n", r.find("SEK16") != std::string::npos ? "LEAK" : "ok", r.c_str());
    }
    // command line forms
    A({"config", "list"}, "zzz");
    A({"config", "--global", "alias.x", "!docker login -p SEK20"}, "SEK20");
    A({"config", "--type", "bool", "alias.x", "!docker login -p SEK21"}, "SEK21");
    A({"config", "--type=bool", "alias.x", "!docker login -p SEK22"}, "SEK22");
    A({"--no-pager", "-c", "alias.x=!docker login -p SEK23", "config", "user.name", "x"}, "SEK23");
    A({"clone", "--config", "core.sshCommand=plink -l bob -i SEK24", "u"}, "SEK24");
    A({"clone", "-c", "alias.x=!docker login -p SEK25", "u"}, "SEK25");
    A({"--config-env", "core.sshCommand=ENVVAR", "fetch"}, "zzz");
    A({"-cimap.pass=SEK26", "fetch"}, "SEK26");
    A({"config", "-f", "x", "alias.x", "!docker -p SEK27"}, "SEK27");
    A({"config", "--file=x", "alias.x", "!docker -p SEK28"}, "SEK28");
    A({"config", "--add", "--", "alias.x", "!docker -p SEK29"}, "SEK29");
    A({"submodule", "foreach", "docker login -p SEK30"}, "SEK30");
    return 0;
}

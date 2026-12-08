// 458 review round 10: what the command log keeps of configuration values, listings and command lines.
// Part 1 is the reviewer's harness of review round 9 (scratch rv/m.cpp) unchanged in substance; part 2 adds a
// row for every key whose value Git runs (Git 2.51.1's key list and documentation, fix-log Round 10), the
// secret-name variants and their readable controls, the line form's continuation (N2), the command line forms
// (N3) and the config read forms (N4: what GcConfigLogOut keeps - /DBEFORE = HEAD's GcConfigLogOut copied
// below, else SalGitConfigLogOutput).
// Build: cl /nologo /EHsc /std:c++latest /utf-8 /I <repo>\src\common h.cpp ; output "fails=<n>"
// (/DBEFORE /I <HEAD's src\common> first: HEAD's headers)
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"

static int fails = 0;

static bool Has(const std::string& s, const char* x)
{
    return s.find(x) != std::string::npos;
}

static void Z(const char* key, const char* value, const char* secret)
{
    std::string z(1, '\0');
    std::string a = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(key) + "\n" + value + z, true), 16 * 1024);
    std::string b = SalGitLogExcerpt(SalGitRedactConfigOutput(std::string(key) + "=" + value + "\n", false), 16 * 1024);
    bool la = Has(a, secret), lb = Has(b, secret);
    fails += la + lb;
    printf("%-38s z=%s line=%s\n", key, la ? "LEAK" : "ok", lb ? "LEAK" : "ok");
}

// a readable control: the value stays in both listings
static void Keep(const char* key, const char* value)
{
    std::string z(1, '\0');
    std::string a = SalGitRedactConfigOutput(std::string(key) + "\n" + value + z, true);
    std::string b = SalGitRedactConfigOutput(std::string(key) + "=" + value + "\n", false);
    bool ok = Has(a, value) && Has(b, value);
    fails += !ok;
    printf("%-38s control %s\n", key, ok ? "readable" : "HIDDEN");
}

static void A(std::vector<std::string> args, const char* secret)
{
    auto r = SalGitRedactConfigArgs(args);
    std::string s;
    for (auto& x : r)
        s += x + " ";
    bool leak = Has(s, secret);
    fails += leak;
    printf("args %-62s %s\n", s.c_str(), leak ? "LEAK" : "ok");
}

static void AKeep(std::vector<std::string> args)
{
    bool ok = SalGitRedactConfigArgs(args) == args;
    fails += !ok;
    std::string s;
    for (auto& x : args)
        s += x + " ";
    printf("args %-62s control %s\n", s.c_str(), ok ? "unchanged" : "CHANGED");
}

static void L(const char* name, const std::string& out, char sep, const char* secret, const char* keep)
{
#ifdef BEFORE
    std::string r = SalGitRedactConfigOutput(out, false);
    (void)sep;
#else
    std::string r = SalGitRedactConfigOutput(out, false, sep);
#endif
    bool leak = Has(r, secret), lost = keep != nullptr && !Has(r, keep);
    fails += leak + lost;
    printf("%-30s %s%s\n", name, leak ? "LEAK" : "ok", lost ? " CONTROL-HIDDEN" : "");
}

#ifdef BEFORE
// HEAD's GcConfigLogOut (gcprocess.cpp at 2bfdbdf5), on UTF-8 arguments
static std::string LogOut(const std::vector<std::string>& args, const std::string& out)
{
    if (args.empty() || args[0] != "config" || out.empty())
        return out;
    bool z = false, list = false, secretKey = false;
    std::string key;
    for (size_t i = 1; i < args.size(); i++)
    {
        const std::string& a = args[i];
        if (a == "-z" || a == "--null")
            z = true;
        else if (a == "--list" || a == "-l" || a == "--get-regexp" || a == "--get-urlmatch")
            list = true;
        else if (a == "--file" || a == "-f" || a == "--blob" || a == "--type" || a == "--default" || a == "--comment")
            i++;
        else if (!a.empty() && a[0] != '-')
        {
            if (key.empty())
                key = a;
            if (SalGitConfigKeyMayHoldSecret(a))
                secretKey = true;
        }
    }
    if (list)
        return SalGitRedactConfigOutput(out, z);
    if (secretKey)
        return "***";
    std::string r;
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find_first_of(std::string("\n\0", 2), p);
        size_t stop = e == std::string::npos ? out.size() : e;
        r += SalGitRedactConfigValue(key, std::string_view(out).substr(p, stop - p));
        if (e == std::string::npos)
            break;
        r += out[e];
        p = e + 1;
    }
    return r;
}
#else
static std::string LogOut(const std::vector<std::string>& args, const std::string& out)
{
    return SalGitConfigLogOutput(args, out);
}
#endif

static void C(std::vector<std::string> args, const std::string& out, const char* secret, const char* keep)
{
    std::string r = SalGitLogExcerpt(LogOut(args, out), 16 * 1024);
    bool leak = Has(r, secret), lost = keep != nullptr && !Has(r, keep);
    fails += leak + lost;
    std::string s;
    for (auto& x : args)
        s += x + " ";
    printf("log of git %-44s %s%s\n", s.c_str(), leak ? "LEAK" : "ok", lost ? " CONTROL-HIDDEN" : "");
}

int main()
{
    std::string z(1, '\0');
    printf("-- part 1: the reviewer's rows (rv/m.cpp)\n");
    Z("submodule.lib.update", "!docker login -u bob -p SEK01 reg", "SEK01");
    Z("imap.tunnel", "openssl s_client -connect h:993 -pass pass:SEK02", "SEK02");
    Z("instaweb.httpd", "docker login -u bob -p SEK03", "SEK03");
    Z("sendemail.smtpServer", "/usr/bin/msmtp -u bob -p SEK04", "SEK04");
    Z("sendemail.smtpServerOption", "--passwordeval=echo SEK05", "SEK05");
    Z("openai.key", "SEK06", "SEK06");
    Z("ai.apiKey", "SEK07", "SEK07");
    Z("foo.auth", "SEK08", "SEK08");
    Z("foo.credentials", "SEK09", "SEK09");
    Z("gitlab.example.com.token", "SEK10", "SEK10");
    L("multiline-keylike", "alias.x=!f() {\nfoo.bar -u bob -p SEK11\n}; f\nuser.name=Alice\n", 0, "SEK11", "user.name=Alice");
    L("multiline-plain", "alias.x=!f() {\n  docker login -p SEK12\n}; f\nuser.name=Alice\n", 0, "SEK12", "user.name=Alice");
    {
        std::string o3 = "local" + z + "file:.git/config" + z + "alias.x\n!docker login -p SEK13" + z;
        std::string r = SalGitRedactConfigOutput(o3, true);
        fails += Has(r, "SEK13");
        printf("show-origin-z: %s\n", Has(r, "SEK13") ? "LEAK" : "ok");
    }
    L("show-origin-line", "local\tfile:.git/config\talias.x=!docker login -p SEK14\n", 0, "SEK14", nullptr);
    L("tab-in-value-line", "alias.x=!f\tdocker login -p SEK15\n", 0, "SEK15", nullptr);
    L("tab-in-value-getregexp", "alias.x !f\tdocker login -p SEK16\n", 0, "SEK16", nullptr);
    AKeep({"config", "list"});
    A({"config", "--global", "alias.x", "!docker login -p SEK20"}, "SEK20");
    A({"config", "--type", "bool", "alias.x", "!docker login -p SEK21"}, "SEK21");
    A({"config", "--type=bool", "alias.x", "!docker login -p SEK22"}, "SEK22");
    A({"--no-pager", "-c", "alias.x=!docker login -p SEK23", "config", "user.name", "x"}, "SEK23");
    A({"clone", "--config", "core.sshCommand=plink -l bob -i SEK24", "u"}, "SEK24");
    A({"clone", "-c", "alias.x=!docker login -p SEK25", "u"}, "SEK25");
    AKeep({"--config-env", "core.sshCommand=ENVVAR", "fetch"});
    A({"-cimap.pass=SEK26", "fetch"}, "SEK26");
    A({"config", "-f", "x", "alias.x", "!docker -p SEK27"}, "SEK27");
    A({"config", "--file=x", "alias.x", "!docker -p SEK28"}, "SEK28");
    A({"config", "--add", "--", "alias.x", "!docker -p SEK29"}, "SEK29");
    A({"submodule", "foreach", "docker login -p SEK30"}, "SEK30");

    printf("-- part 2a: every key whose value Git runs (fix-log Round 10), the value 'tool -x SEKC'\n");
    const char* commandKeys[] = {
        "alias.x", "browser.ff.cmd", "browser.ff.path", "core.alternateRefsCommand", "core.askPass", "core.editor",
        "core.fsmonitor", "core.gitProxy", "core.pager", "core.sshCommand", "credential.helper", "credential.https://h.helper",
        "diff.external", "diff.pdf.command", "diff.pdf.textconv", "difftool.bc.cmd", "difftool.bc.path", "filter.lfs.clean",
        "filter.lfs.smudge", "filter.lfs.process", "gc.recentObjectsHook", "gpg.program", "gpg.ssh.program", "gpg.x509.program",
        "gpg.openpgp.program", "gpg.ssh.defaultKeyCommand", "guitool.x.cmd", "hook.lint.command", "imap.tunnel", "instaweb.httpd",
        "interactive.diffFilter", "man.w3m.cmd", "man.w3m.path", "merge.ours.driver", "mergetool.bc.cmd", "mergetool.bc.path",
        "pager.log", "remote.origin.receivepack", "remote.origin.uploadpack", "remote.origin.vcs", "sendemail.sendmailCmd",
        "sendemail.toCmd", "sendemail.ccCmd", "sendemail.headerCmd", "sendemail.smtpServer", "sendemail.smtpServerOption",
        "sendemail.work.smtpServer", "sendemail.work.toCmd", "sequence.editor", "submodule.lib.update", "tar.tgz.command",
        "trailer.sign.command", "trailer.sign.cmd", "uploadpack.packObjectsHook", "svn.authorsProg",
        "svn-remote.svn.authorsProg", "lfs.customtransfer.x.path", "lfs.customtransfer.x.args", "lfs.extension.x.clean",
        "lfs.extension.x.smudge"};
    for (const char* k : commandKeys)
        Z(k, "tool -x SEKC", "SEKC");
    printf("-- part 2b: secret names (any case, '-' / '_' forms)\n");
    const char* secretKeys[] = {"openai.key", "foo.KEY", "foo.accessKey", "foo.access-key", "foo.secretKey", "foo.apiKey",
                                "foo.api-key", "foo.privateKey", "foo.private-key", "foo.clientSecret", "foo.client-secret",
                                "foo.auth", "foo.basicAuth", "foo.oauth", "foo.credentials", "foo.credential",
                                "foo.password", "foo.pass", "foo.pwd", "foo.passphrase", "foo.cookie", "foo.cookies",
                                "foo.session", "foo.sessionId", "foo.session-id", "foo.token", "foo.accessToken",
                                "foo.authorization", "foo.bearer", "user.signingKey", "sendemail.smtpPass", "sendemail.smtpAuth"};
    for (const char* k : secretKeys)
        Z(k, "SEKS", "SEKS");
    printf("-- part 2c: readable controls\n");
    const char* plain[][2] = {{"user.name", "Alice Example"}, {"user.email", "alice@example.com"}, {"core.autocrlf", "true"}, {"remote.origin.url", "https://h/x.git"}, {"branch.main.merge", "refs/heads/main"}, {"init.defaultBranch", "main"}, {"http.sslVerify", "true"}, {"include.path", "a.inc"}, {"includeIf.gitdir:~/w/.path", "w.inc"}, {"core.hooksPath", ".githooks"}, {"merge.tool", "bc"}, {"diff.tool", "bc"}, {"man.viewer", "w3m"}, {"web.browser", "firefox"}, {"color.pager", "true"}, {"http.cookieFile", "c.txt"}, {"http.minSessions", "1"}, {"gpg.format", "ssh"}, {"ssh.variant", "plink"}, {"core.fsmonitorHookVersion", "2"}, {"sendemail.smtpServerPort", "587"}, {"sendemail.smtpUser", "alice"}};
    for (auto& p : plain)
        Keep(p[0], p[1]);

    printf("-- part 2d: the line form (N2)\n");
    L("keylike-after-brace", "alias.x=!f() {\nfoo.bar -u bob -p SEKL1\n}; f\nuser.name=Alice\n", '=', "SEKL1", "user.name=Alice");
    L("keylike-after-quote", "alias.x=!sh -c 'echo\nfoo.bar=-p SEKL2'\nuser.name=Alice\n", '=', "SEKL2", "user.name=Alice");
    L("keylike-after-backslash", "alias.x=!tool \\\nfoo.bar -p SEKL3\nuser.name=Alice\n", '=', "SEKL3", "user.name=Alice");
    L("keylike-no-equals", "alias.x=!echo a\nfoo.bar -u bob -p SEKL4\nuser.name=Alice\n", '=', "SEKL4", "user.name=Alice");
    L("keylike-unknown-sep", "alias.x=!echo a\nfoo.bar -u bob -p SEKL5\nuser.name=Alice\n", 0, "SEKL5", "user.name=Alice");
    L("getregexp-brace", "alias.x !f() {\nfoo.bar -p SEKL6\n}; f\nuser.name Alice\n", ' ', "SEKL6", "user.name Alice");
    L("subsection-space-list", "diff.my drv.textconv=cmd -p SEKL7\nuser.name=Alice\n", '=', "SEKL7", "user.name=Alice");
    L("subsection-space-getregexp", "diff.my drv.textconv cmd -p SEKL8\nuser.name Alice\n", ' ', "SEKL8", "user.name Alice");
    L("subsection-eq-list", "filter.a=b.process=cmd -p SEKL9\nuser.name=Alice\n", '=', "SEKL9", "user.name=Alice");

    printf("-- part 2e: command lines (N3)\n");
    A({"clone", "--config=alias.x=!docker login -p SEKA1", "u"}, "SEKA1");
    A({"clone", "-calias.x=!docker login -p SEKA2", "u"}, "SEKA2");
    A({"clone", "--progress", "-c", "core.sshCommand=ssh -i SEKA3", "--", "u", "d"}, "SEKA3");
    A({"-c", "http.extraHeader=Authorization: Bearer SEKA4", "clone", "u"}, "SEKA4");
    A({"clone", "--upload-pack", "sudo -p SEKA5 git-upload-pack", "u"}, "SEKA5");
    A({"clone", "--upload-pack=tool SEKA6", "u"}, "SEKA6");
    A({"clone", "-u", "tool SEKA7", "u"}, "SEKA7");
    A({"fetch", "--upload-pack=tool SEKA8", "origin"}, "SEKA8");
    A({"push", "--receive-pack=tool SEKA9", "origin"}, "SEKA9");
    A({"push", "--exec", "tool SEKB1", "origin"}, "SEKB1");
    A({"rebase", "-x", "make SEKB2", "main"}, "SEKB2");
    A({"rebase", "--exec=make SEKB3", "main"}, "SEKB3");
    A({"rebase", "-xmake SEKB4", "main"}, "SEKB4");
    A({"submodule", "--quiet", "foreach", "--recursive", "docker", "login", "-p", "SEKB5"}, "SEKB5");
    A({"bisect", "run", "sh", "-c", "curl -u bob:SEKB6 h"}, "SEKB6");
    A({"difftool", "--extcmd=tool SEKB7"}, "SEKB7");
    A({"filter-branch", "--tree-filter", "rm SEKB8", "HEAD"}, "SEKB8");
    A({"archive", "--remote=r", "--exec=tool SEKB9", "HEAD"}, "SEKB9");
    AKeep({"clone", "--progress", "--", "https://h/x.git", "C:/w/x"});
    AKeep({"switch", "-c", "alias.x=y"});
    AKeep({"log", "--format=%H", "-c", "core.editor=x"});
    AKeep({"fetch", "-u", "origin"});
    AKeep({"submodule", "update", "--init", "--recursive"});
    AKeep({"--config-env=core.sshCommand=GIT_SSH_X", "fetch"});

    printf("-- part 2f: config read forms (N4, what GcConfigLogOut keeps)\n");
    std::string list = "user.name=Alice\nalias.x=!docker login -p SEKC1\n";
    C({"config", "list"}, list, "SEKC1", "user.name=Alice");
    C({"config", "--list"}, list, "SEKC1", "user.name=Alice");
    C({"config", "list", "--show-origin"}, "file:.git/config\tuser.name=Alice\nfile:.git/config\talias.x=!docker login -p SEKC2\n",
      "SEKC2", "user.name=Alice");
    C({"config", "list", "-z"}, "user.name\nAlice" + z + "alias.x\n!docker login -p SEKC3" + z, "SEKC3", "Alice");
    C({"config", "get", "--regexp", "^alias\\."}, "!docker login -p SEKC4\n", "SEKC4", nullptr);
    C({"config", "get", "--all", "--regexp", "^foo\\."}, "plain\n!docker login -p SEKC5\n", "SEKC5", nullptr);
    C({"config", "get", "--regexp", "--show-names", "^alias\\."}, "alias.x !docker login -p SEKC6\nalias.y log\n", "SEKC6",
      nullptr);
    C({"config", "get", "--show-names", "alias.x"}, "alias.x !docker login -p SEKC7\n", "SEKC7", nullptr);
    C({"config", "get", "alias.x"}, "!docker login -p SEKC8\n", "SEKC8", nullptr);
    C({"config", "get", "--all", "openai.key"}, "SEKC9\n", "SEKC9", nullptr);
    C({"config", "get", "--url=https://h/x", "http"}, "http.extraheader Authorization: Basic SEKD1\nhttp.sslverify true\n", "SEKD1",
      "http.sslverify true");
    C({"config", "--get-urlmatch", "foo", "https://h/x"}, "foo.key SEKD2\nfoo.name bob\n", "SEKD2", "foo.name bob");
    C({"config", "--get-urlmatch", "foo.key", "https://h/x"}, "SEKD3\n", "SEKD3", nullptr);
    C({"config", "--get-regexp", "^alias\\."}, "alias.x !docker login -p SEKD4\n", "SEKD4", nullptr);
    C({"config", "get", "user.name"}, "Alice\n", "zzz", "Alice");
    C({"config", "--get", "user.name"}, "Alice\n", "zzz", "Alice");
    C({"config", "list", "--name-only"}, "user.name\nalias.x\n", "zzz", "alias.x");
    C({"config", "--type=bool", "--get", "mergetool.keepTemporaries"}, "false\n", "zzz", "false");

    printf("fails=%d\n", fails);
    return 0;
}

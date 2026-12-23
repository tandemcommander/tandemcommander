// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git458_tests.inc - feature 458 (Git Client sign-in and password storage after an independent
// security audit): saltests of the pure rules in salgitcred.h the audit's findings changed or
// added. The rows quote Git 2.51.1's measured request and prompt shapes
// (specs/458-git-credential-security-audit/evidence/R3/harness.cpp, R4/h4.cpp, R5/prompts.cpp).
// Included by saltests.cpp after git457_tests.inc.

#include "salgitcred.h"

static CSalGitCredFields Git458Req(const char* text)
{
    CSalGitCredFields f;
    SalGitCredParseFields(text, &f);
    return f;
}

static CSalGitCredFields Git458Fields(const char* protocol, const char* host, const char* path, const char* user)
{
    CSalGitCredFields f;
    f.Protocol = protocol, f.Host = host, f.Path = path, f.User = user;
    return f;
}

// R3-1: an address's port is kept as written (Git sends "host=h:443"); the scheme's default port
// equals no port only where addresses are compared
static void TestGitPort458()
{
    CHECK(SalGitCredHostOf(SalGitParseCredUrl("https://h:443/x")) == "h:443");
    CHECK(SalGitCredHostOf(SalGitParseCredUrl("http://127.0.0.1:80/x.git")) == "127.0.0.1:80");
    CHECK(SalGitCredHostOf(SalGitParseCredUrl("https://h/x")) == "h");
    // R3 A1 / A2: the remote's own host is allowed for Git's request
    {
        std::vector<std::string> allowed = {SalGitCredAllowedOf("http://127.0.0.1:80/x.git")};
        CSalGitCredFields g = Git458Req("protocol=http\nhost=127.0.0.1:80\nwwwauth[]=Basic realm=\"r3\"\n\n");
        CHECK(SalGitCredHostAllowed(allowed, g.Protocol, g.Host));
        std::vector<std::string> allowed2 = {SalGitCredAllowedOf("https://example.com:443/x.git")};
        CSalGitCredFields g2 = Git458Req("protocol=https\nhost=example.com:443\n\n");
        CHECK(SalGitCredHostAllowed(allowed2, g2.Protocol, g2.Host));
        // the default port equals no port both ways; another port never
        CHECK(SalGitCredHostAllowed(allowed2, "https", "example.com"));
        CHECK(SalGitCredHostAllowed({SalGitCredAllowedOf("https://example.com/x")}, "https", "example.com:443"));
        CHECK(!SalGitCredHostAllowed(allowed2, "https", "example.com:8443"));
        CHECK(!SalGitCredHostAllowed({SalGitCredAllowedOf("http://h:443/x")}, "http", "h"));
        CHECK(!SalGitCredHostAllowed({SalGitCredAllowedOf("https://h/x")}, "http", "h:443"));
    }
    // R3 A3: a password entered in Sign-In for https://example.com:443/x is found by Git's get
    {
        CSalGitCredUrl u = SalGitParseCredUrl("https://example.com:443/x.git");
        CSalGitCredRecord r;
        r.Protocol = u.Scheme, r.Host = SalGitCredHostOf(u), r.User = "alice", r.Secret = "s";
        std::vector<CSalGitCredRecord> recs = {r};
        CHECK(SalGitCredFind(recs, "https", "example.com:443", "", "alice") == 0);
        // an entry stored without the port (before 458) still answers the address with the default port
        recs[0].Host = "example.com";
        CHECK(SalGitCredFind(recs, "https", "example.com:443", "", "alice") == 0);
        CHECK(SalGitCredFind(recs, "https", "Example.COM", "", "alice") == 0);
        CHECK(SalGitCredFind(recs, "https", "example.com:8443", "", "alice") < 0);
        CHECK(SalGitCredFind(recs, "http", "example.com:443", "", "alice") < 0);
    }
    // Git's urlmatch drops the scheme's default port on both sides
    CHECK(SalGitCredUrlMatch("https://h/", "https://h:443/x"));
    CHECK(SalGitCredUrlMatch("https://h:443/", "https://h/x"));
    CHECK(!SalGitCredUrlMatch("https://h:8443/", "https://h/x"));
    CHECK(!SalGitCredUrlMatch("http://h:443/", "http://h/x"));
}

// R3-2 / R3-6 / R4-2 / R4-10: user, host and path are percent-decoded once, as Git's
// credential_from_url does; a decoded control character makes it no URL
static void TestGitDecode458()
{
    CSalGitCredUrl u = SalGitParseCredUrl("https://User%40Corp.com@example.com/Org/x.git");
    CHECK(u.Ok && u.User == "User@Corp.com" && u.Host == "example.com" && u.Path == "Org/x.git");
    // R3 C2: the entry Sign-In stores for that remote (user from the URL) is found by Git's get
    {
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = SalGitCredHostOf(u), r.User = u.User, r.Secret = "s";
        std::vector<CSalGitCredRecord> recs = {r};
        CSalGitCredFields g = Git458Req("protocol=https\nhost=example.com\nusername=User@Corp.com\n\n");
        CHECK(SalGitCredFind(recs, g.Protocol, g.Host, g.Path, g.User) == 0);
    }
    // a decoded control character or DEL: no URL (a line break would split a request)
    CHECK(!SalGitParseCredUrl("https://a%0Ab@h/x").Ok);
    CHECK(!SalGitParseCredUrl("https://h/x%0Ay").Ok && !SalGitParseCredUrl("https://h%00/x").Ok);
    CHECK(!SalGitParseCredUrl("https://h/x%7F").Ok && !SalGitParseCredUrl("https://h/x%0d").Ok);
    CHECK(!SalGitParseCredUrl("https://a%09b@h/x").Ok);
    // R3-6: the host (R3 G1, G2)
    u = SalGitParseCredUrl("https://git%68ub.com/a%20b/");
    CHECK(u.Ok && u.Host == "github.com" && u.Path == "a b");
    CHECK(SalGitCredHostAllowed({SalGitCredAllowedOf("https://git%68ub.com/x")}, "https", "github.com"));
    CHECK(SalGitCredHostAllowed({SalGitCredAllowedOf("https://[fe80::1%25eth0]:8443/x")}, "https", "[fe80::1%eth0]:8443"));
    // R4-10: decoded before the slashes are trimmed (Git: leading ones before, trailing ones after)
    CHECK(SalGitParseCredUrl("https://h/org/repo%2F").Path == "org/repo");
    CHECK(SalGitParseCredUrl("https://h//a/b//").Path == "a/b");
    CHECK(SalGitParseCredUrl("https://h/").Path.empty() && SalGitParseCredUrl("https://h").Path.empty());
    // once: "%2541" is "%41", never "A"; a '%' without two hex digits stays as it is
    CHECK(SalGitParseCredUrl("https://h/a%2541").Path == "a%41");
    CHECK(SalGitParseCredUrl("https://h/a%zz%4").Path == "a%zz%4");
    CHECK(SalGitParseCredUrl("https://h/%E2%82%AC").Path == "\xE2\x82\xAC");
    // the failure's address keeps its meaning when it is read again (the path's '%' encoded)
    CSalGitAuthFailure a = SalGitAuthFailure("fatal: Authentication failed for 'https://h/a%2541/'\n");
    CHECK(a.Kind == gafRefused && a.Host == "h" && a.Url == "https://h/a%2541");
    CHECK(SalGitParseCredUrl(a.Url).Path == "a%41");
    // R4-2: the question's matching is untouched - Git's encoded and raw texts both still name the request
    {
        std::vector<CSalGitCredFields> c = {Git458Fields("https", "example.com", "", "User@Corp.com")};
        CHECK(SalGitPromptMatch("https://User%40Corp.com@example.com", c) == 0);
        CHECK(SalGitPromptMatch("https://User@Corp.com@example.com", c) == 0);
        CSalGitPrompt p = SalGitParsePrompt("Password for 'https://User%40Corp.com@example.com': ");
        CHECK(p.Kind == gapPassword && p.Quoted == "https://User%40Corp.com@example.com" && p.User == "User@Corp.com");
        std::vector<CSalGitCredFields> z = {Git458Fields("https", "[fe80::1%eth0]:8443", "", "")};
        CHECK(SalGitPromptMatch("https://[fe80::1%25eth0]:8443", z) == 0);
    }
}

// R3-3: Git's question keeps the host's case; the request is lower-cased - scheme and host compare
// without case, the user and the path exactly (R3 E1 / E2 / E3)
static void TestGitPromptCase458()
{
    CSalGitCredFields g = Git458Req("capability[]=authtype\nprotocol=http\nhost=LOCALHOST:18631\nwwwauth[]=Basic realm=\"r3\"\n\n");
    std::vector<CSalGitCredFields> c = {g};
    CHECK(SalGitPromptMatch("http://LOCALHOST:18631", c) == 0);
    CSalGitCredFields t = g;
    t.User = "testuser";
    std::vector<CSalGitCredFields> c2 = {t};
    CHECK(SalGitPromptMatch("http://testuser@LOCALHOST:18631", c2) == 0);
    std::vector<CSalGitCredFields> c3 = {Git458Req("protocol=http\nhost=localhost:18631\n\n")};
    CHECK(SalGitPromptMatch("http://localhost:18631", c3) == 0);
    CHECK(SalGitPromptNames("HTTPS://GitHub.COM/org/x.git", "https", "github.com", "org/x.git", ""));
    CHECK(!SalGitPromptNames("https://Bob@github.com", "https", "github.com", "", "bob"));
    CHECK(!SalGitPromptNames("https://github.com/Org/x.git", "https", "github.com", "org/x.git", ""));
    CHECK(!SalGitPromptNames("https://github.com.evil", "https", "github.com", "", ""));
    CHECK(SalGitPromptNames("https://a%40b.com@GITHUB.com/org", "https", "github.com", "org", "a@b.com"));
}

// R3-9: a store of the refused entry's own password in the foreground (it just worked) clears the
// refused mark - in Git's-setup mode too; the background never does (R3 R1 / R2 / R3)
static void TestGitRefusedHeal458()
{
    CHECK(SalGitCredDecide(gcoStore, false, false, true, true, true, false, true, false) == gcaReplace);
    CHECK(SalGitCredDecide(gcoStore, true, false, true, true, true, false, true, false) == gcaReplace);
    CHECK(SalGitCredDecide(gcoStore, false, true, true, true, true, false, true, false) == gcaNone);
    CHECK(SalGitCredDecide(gcoStore, true, true, true, true, true, false, true, false) == gcaNone);
    CHECK(SalGitCredDecide(gcoStore, false, false, true, true, false, false, true, false) == gcaNone);
    CHECK(SalGitCredDecide(gcoStore, false, false, true, false, true, false, true, false) == gcaTouch);
    CHECK(SalGitCredDecide(gcoStore, false, false, true, true, true, false, false, false) == gcaNone); // another host
    CHECK(SalGitCredDecide(gcoStore, false, false, true, true, true, false, true, true) == gcaNone);   // plain http
}

// R4-5: Git matches a pattern without a scheme by its host (match_partial_url: protocol, host, path
// and user compared as they are, when the pattern names them), and a user-scoped pattern by the user
static void TestGitPartialMatch458()
{
    CHECK(SalGitCredUrlMatch("example.com", "https://example.com/x"));
    CHECK(SalGitCredUrlMatch("example.com", "http://example.com/org/repo.git"));
    CHECK(SalGitCredUrlMatch("example.com", "https://alice@example.com/x"));
    CHECK(!SalGitCredUrlMatch("example.com", "https://other.example/x"));
    CHECK(!SalGitCredUrlMatch("example.com", "https://example.com:8443/x"));
    CHECK(SalGitCredUrlMatch("example.com:8443", "https://example.com:8443/x"));
    CHECK(!SalGitCredUrlMatch("example.com", "https://git.example.com/x"));
    CHECK(SalGitCredUrlMatch("alice@example.com", "https://alice@example.com/x"));
    CHECK(!SalGitCredUrlMatch("alice@example.com", "https://bob@example.com/x"));
    CHECK(!SalGitCredUrlMatch("alice@example.com", "https://example.com/x"));
    CHECK(SalGitCredUrlMatch("example.com/org", "https://example.com/org"));
    CHECK(!SalGitCredUrlMatch("example.com/org", "https://example.com/org/repo.git")); // (the whole path)
    CHECK(!SalGitCredUrlMatch("", "https://example.com/x"));
    // user-scoped full patterns; an encoded user in either
    CHECK(SalGitCredUrlMatch("https://alice@example.com", "https://alice@example.com/org/repo.git"));
    CHECK(!SalGitCredUrlMatch("https://alice@example.com", "https://example.com/org/repo.git"));
    CHECK(SalGitCredUrlMatch("https://john%40corp@example.com", "https://john%40corp@example.com/x"));
    // the helpers Git asks (R4 test2.ps1 cases partial-host and user-scoped)
    std::vector<CSalGitScopedConfig> recs(2);
    recs[0].Scope = "global", recs[0].Key = "credential.helper", recs[0].Value = "GENERIC";
    recs[1].Scope = "global", recs[1].Key = "credential.example.com.helper", recs[1].Value = "PARTIAL-HOST";
    std::vector<CSalGitCredHelper> h = SalGitCredHelpersFor(recs, "https://example.com/org/repo.git");
    CHECK(h.size() == 2 && h[1].Value == "PARTIAL-HOST" && h[1].Url == "example.com");
    recs[1].Key = "credential.https://alice@example.com.helper", recs[1].Value = "ALICE-ONLY";
    CHECK(SalGitCredHelpersFor(recs, "https://alice@example.com/org/repo.git").size() == 2);
    CHECK(SalGitCredHelpersFor(recs, "https://example.com/org/repo.git").size() == 1);
}

// R3-2: an address built from decoded parts reads back to the same parts
static void TestGitUrlOf458()
{
    std::string s = SalGitCredUrlOf("https", "b@example.com:8443", "a%41 b/c?d#e", "john@corp:x/y");
    CSalGitCredUrl u = SalGitParseCredUrl(s);
    CHECK(u.Ok && u.Host == "b@example.com" && u.Port == "8443" && u.Path == "a%41 b/c?d#e" && u.User == "john@corp:x/y");
    u = SalGitParseCredUrl(SalGitCredUrlOf("https", "[fe80::1%eth0]:8443", ""));
    CHECK(u.Ok && u.Host == "[fe80::1%eth0]" && u.Port == "8443" && u.Path.empty() && u.User.empty());
    CHECK(SalGitCredUrlOf("https", "github.com", "org/x.git") == "https://github.com/org/x.git");
    CHECK(SalGitCredUrlOf("https", "github.com", "", "bob") == "https://bob@github.com");
    CHECK(SalGitCredHostKey("https", "H:443") == "h" && SalGitCredHostKey("http", "h:443") == "h:443");
    CHECK(SalGitCredHostKey("http", "[::1]:80") == "[::1]" && SalGitCredHostKey("https", "[::1]:443") == "[::1]");
    CHECK(SalGitCredHostKey("https", ":443") == ":443" && SalGitCredHostKey("https", "a:b:443") == "a:b:443");
    CHECK(SalGitCredHostEqual("https", "Example.com", "example.com:443") && !SalGitCredHostEqual("https", "h", "h:80"));
}

// R4-6: useHttpPath as Git applies it - every matching entry in Git's reading order, the last wins,
// a scheme-less pattern by its host (R4 test2.ps1 cases usehttppath-order and usehttppath-partial)
static void TestGitUseHttpPath458()
{
    auto rec = [](const char* key, const char* value, bool noValue = false)
    {
        CSalGitScopedConfig e;
        e.Scope = "global", e.Key = key, e.Value = value, e.NoValue = noValue;
        return e;
    };
    const char* url = "https://example.com/org/repo.git";
    // [credential "https://example.com"] useHttpPath = true, then [credential] useHttpPath = false
    std::vector<CSalGitScopedConfig> a = {rec("credential.https://example.com.usehttppath", "true"), rec("credential.usehttppath", "false")};
    CHECK(!SalGitCredUseHttpPath(a, url));
    std::vector<CSalGitScopedConfig> b = {rec("credential.usehttppath", "false"), rec("credential.https://example.com.usehttppath", "true")};
    CHECK(SalGitCredUseHttpPath(b, url));
    std::vector<CSalGitScopedConfig> c = {rec("credential.example.com.usehttppath", "true")};
    CHECK(SalGitCredUseHttpPath(c, url) && !SalGitCredUseHttpPath(c, "https://other.example/x"));
    CHECK(!SalGitCredUseHttpPath({rec("credential.https://other.example.usehttppath", "true")}, url));
    CHECK(!SalGitCredUseHttpPath({}, url));
    CHECK(SalGitCredUseHttpPath({rec("credential.useHttpPath", "", true)}, url));
    CHECK(!SalGitCredUseHttpPath({rec("credential.useHttpPath", "")}, url));
    CHECK(SalGitCredUseHttpPath({rec("Credential.https://Example.com/org.UseHttpPath", "yes")}, url));
    CHECK(!SalGitCredUseHttpPath({rec("credential.https://example.com/other.usehttppath", "on")}, url));
    CHECK(SalGitCredUseHttpPath({rec("credential.usehttppath", "true"), rec("credential.usehttppath", "maybe")}, url)); // (refused value: no change)
    CHECK(SalGitConfigBool("ON", false) == 1 && SalGitConfigBool("1", false) == 1 && SalGitConfigBool("0", false) == 0);
    CHECK(SalGitConfigBool("off", false) == 0 && SalGitConfigBool("-2", false) == 1 && SalGitConfigBool("1k", false) == 1);
    CHECK(SalGitConfigBool("0k", false) == 0 && SalGitConfigBool("tru", false) == -1 && SalGitConfigBool("+", false) == -1);
    // the -z reading tells a key without '=' from an empty value
    static const char zt[] = "global\0file:x\0credential.usehttppath\0global\0file:x\0credential.helper\n\0";
    std::vector<CSalGitScopedConfig> z = SalGitParseScopedConfigZ(std::string(zt, sizeof(zt) - 1));
    CHECK(z.size() == 2 && z[0].NoValue && !z[1].NoValue && z[1].Value.empty());
}

// R5-5: SSH hosts as ssh names them ("[host]:port" for a port other than 22)
static void TestGitSshHost458()
{
    CHECK(SalGitSshHostOf("ssh://git@Git.Example:2222/x.git") == "[git.example]:2222");
    CHECK(SalGitSshHostOf("ssh://git@Git.Example/x.git") == "git.example");
    CHECK(SalGitSshHostOf("ssh://git@h:22/x") == "h" && SalGitSshHostOf("git+ssh://h:2222/x") == "[h]:2222");
    CHECK(SalGitSshHostOf("git@Git.Example:x.git") == "git.example");
    CHECK(SalGitSshHostOf("[git.example:2222]:x.git") == "[git.example]:2222");
    CHECK(SalGitSshHostOf("git@[git.example:2222]:x.git") == "[git.example]:2222");
    CHECK(SalGitSshHostOf("ssh://[::1]:2222/x") == "[::1]:2222" && SalGitSshHostOf("ssh://[::1]/x") == "::1");
    CHECK(SalGitSshHostOf("C:/x") == "" && SalGitSshHostOf("/srv/x") == "" && SalGitSshHostOf("./a:b") == "");
    CHECK(SalGitSshHostOf("https://h/x") == "" && SalGitSshHostOf("h") == "" && SalGitSshHostOf("ssh://h\n/x") == "");
    std::vector<std::string> hosts = {SalGitSshHostOf("ssh://git@Git.Example:2222/x.git")};
    // the prompt's host (R5 prompts.cpp: "The authenticity of host '[git.example]:2222 ([10.0.0.1]:2222)'")
    CSalGitPrompt p = SalGitParsePrompt("The authenticity of host '[git.example]:2222 ([10.0.0.1]:2222)' can't be established.\n"
                                        "Are you sure you want to continue connecting (yes/no/[fingerprint])? ");
    CHECK(p.Kind == gapSshHostKey && SalGitSshHostIn(hosts, p.Host, true));
    CHECK(SalGitSshHostIn(hosts, "[GIT.example]:2222", true));
    CHECK(!SalGitSshHostIn(hosts, "git.example", true)); // (port 22: another server)
    CHECK(SalGitSshHostIn(hosts, "git.example", false)); // (a password question names no port)
    CHECK(!SalGitSshHostIn(hosts, "[git.example]:2223", true));
    CHECK(!SalGitSshHostIn(hosts, "other.example", false) && !SalGitSshHostIn(hosts, "", false));
    CHECK(SalGitSshHostIn({"git.example"}, "[git.example]:22", true) && SalGitSshHostIn({"git.example"}, "Git.Example", true));
    p = SalGitParsePrompt("git@git.example's password: ");
    CHECK(p.Kind == gapSshPassword && SalGitSshHostIn(hosts, p.Host, false));
    CHECK(SalGitSshHostNorm("[h]:22") == "h" && SalGitSshHostNorm("[h]:x") == "[h]:x" && SalGitSshHostNorm("H") == "h");
}

// R5-1 / R8-3 and decisions Q5: which runs may reach a remote, and what a refusal does
static void TestGitRefuseRule458()
{
    CHECK(SalGitRunMayReachRemote(grcWrite, false)); // checkout / reset / merge: LFS smudge, lazy fetch
    CHECK(SalGitRunMayReachRemote(grcNetwork, false));
    CHECK(!SalGitRunMayReachRemote(grcRead, false));
    CHECK(!SalGitRunMayReachRemote(grcWrite, true) && !SalGitRunMayReachRemote(grcNetwork, true));
    CSalGitPromptKind all[] = {gapOther, gapUsername, gapPassword, gapSshPassphrase, gapSshPassword, gapSshHostKey};
    for (CSalGitPromptKind k : all)
    {
        bool https = k == gapUsername || k == gapPassword;
        CHECK(SalGitRefuseAction(grcNetwork, false, k) == grfEndJob);
        CHECK(SalGitRefuseAction(grcNetwork, true, k) == grfEndJob);
        CHECK(SalGitRefuseAction(grcRead, true, k) == grfAnswerNo); // (a read never reaches a remote)
        CHECK(SalGitRefuseAction(grcWrite, false, k) == (https ? grfAnswerNo : grfEndSsh));
        CHECK(SalGitRefuseAction(grcWrite, true, k) == (https ? grfAnswerNo : grfEndSsh)); // (never a write step's job)
        CHECK(SalGitRefuseAction(grcRead, false, k) == grfAnswerNo);
    }
}

// R2-2: the portable store's name per account and computer; R2-7: the shared size limit
static void TestGitStoreName458()
{
    unsigned char d[32];
    for (int i = 0; i < 32; i++)
        d[i] = (unsigned char)(i + 1);
    const char* sid = "S-1-5-21-1004336348-1177238915-682003330-1001";
    CHECK(SalGitPortableStoreName(sid, d, 32) == std::string("credentials-") + sid + "-0102030405060708.dat");
    CHECK(SalGitPortableStoreName(sid, nullptr, 0) == std::string("credentials-") + sid + ".dat");
    CHECK(SalGitPortableStoreName(sid, d, 4) == std::string("credentials-") + sid + ".dat");
    CHECK(SalGitPortableStoreName("", d, 32).empty() && SalGitPortableStoreName("S-1-5\\..\\x", d, 32).empty());
    CHECK(SalGitPortableStoreName("S-1-S", d, 32).empty() && SalGitPortableStoreName("X-1-5", d, 32).empty());
    CHECK(SalGitPortableStoreHashInput("4c4c4544-0031", sid) == std::string("4c4c4544-0031") + sid);
    CHECK(SalGitPortableStoreHashInput("", sid).empty() && SalGitPortableStoreHashInput("g", "").empty());
    CHECK(SalGitCredStoreSizeOk(16ULL * 1024 * 1024) && !SalGitCredStoreSizeOk(16ULL * 1024 * 1024 + 1));
}

// R6-3: an erased entry leaves no secret in the vector's storage (short secrets live inside the
// string objects; erase() would leave the moved-from last slot's bytes)
static size_t Git458Count(const std::vector<CSalGitCredRecord>& v, const char* what)
{
    const char* b = (const char*)v.data();
    size_t n = v.capacity() * sizeof(CSalGitCredRecord), w = strlen(what), c = 0;
    for (size_t i = 0; i + w <= n; i++)
        if (memcmp(b + i, what, w) == 0)
            c++;
    return c;
}

static void TestGitEraseWiped458()
{
    std::vector<CSalGitCredRecord> recs;
    recs.reserve(4);
    const char* sec[] = {"Asecret-458a", "Bsecret-458b", "Csecret-458c"};
    for (const char* s : sec)
    {
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = "h", r.User = "u", r.Secret = s;
        r.Extra.push_back("x=1");
        recs.push_back(r);
    }
    CHECK(Git458Count(recs, "ecret-458a") >= 1 && Git458Count(recs, "ecret-458c") >= 1);
    SalGitCredEraseWiped(recs, 0);
    CHECK(recs.size() == 2 && recs[0].Secret == sec[1] && recs[1].Secret == sec[2] && recs[1].Extra.size() == 1);
    CHECK(Git458Count(recs, "ecret-458a") == 0);
    // each later secret is left once (its slot), never also in the vacated last slot
    CHECK(Git458Count(recs, "ecret-458c") == 1 && Git458Count(recs, "ecret-458b") == 1);
    SalGitCredEraseWiped(recs, 1);
    CHECK(recs.size() == 1 && recs[0].Secret == sec[1]);
    SalGitCredEraseWiped(recs, 5); // (out of range: nothing)
    CHECK(recs.size() == 1);
}

// R2-6 (G3): the Passwords page's edits are applied in place - Created, LastUsed, Extra lines and
// the refused mark stay unless a new secret is typed; R6-4: a lookup key holds no secret
static CSalGitCredRecord Git458Rec(const char* host, const char* path, const char* user, const char* secret, unsigned long long created,
                                   bool refused)
{
    CSalGitCredRecord r;
    r.Protocol = "https", r.Host = host, r.Path = path, r.User = user, r.Secret = secret;
    r.Created = created, r.LastUsed = created + 1, r.Refused = refused;
    r.Extra.push_back("token2=later-" + std::string(user));
    return r;
}

static CSalGitCredEdit Git458Edit(const CSalGitCredRecord& r)
{
    CSalGitCredEdit e;
    e.Original = true;
    e.Protocol = e.OProtocol = r.Protocol, e.Host = e.OHost = r.Host, e.Path = e.OPath = r.Path, e.User = e.OUser = r.User;
    return e;
}

static void TestGitApplyEdits458()
{
    // a changed user name: the entry keeps its secret, Created, last use, Extra line and refused mark
    {
        std::vector<CSalGitCredRecord> recs = {Git458Rec("h.example", "", "bob", "s1", 100, true)};
        std::vector<CSalGitCredEdit> ed = {Git458Edit(recs[0])};
        ed[0].User = "robert";
        CHECK(SalGitCredApplyEdits(recs, ed, 999));
        CHECK(recs.size() == 1 && recs[0].User == "robert" && recs[0].Secret == "s1");
        CHECK(recs[0].Created == 100 && recs[0].LastUsed == 101 && recs[0].Refused);
        CHECK(recs[0].Extra.size() == 1 && recs[0].Extra[0] == "token2=later-bob");
    }
    // a new secret clears the refused mark and keeps Created / Extra; a path entry keeps its path
    {
        std::vector<CSalGitCredRecord> recs = {Git458Rec("h.example", "org/a.git", "bob", "old", 100, true)};
        std::vector<CSalGitCredEdit> ed = {Git458Edit(recs[0])};
        ed[0].NewSecret = true, ed[0].Secret = "new";
        CHECK(SalGitCredApplyEdits(recs, ed, 999));
        CHECK(recs.size() == 1 && recs[0].Secret == "new" && !recs[0].Refused && recs[0].Path == "org/a.git");
        CHECK(recs[0].Created == 100 && recs[0].Extra.size() == 1);
    }
    // nothing edited: nothing changes
    {
        std::vector<CSalGitCredRecord> recs = {Git458Rec("h.example", "", "bob", "s1", 100, true)};
        std::vector<CSalGitCredEdit> ed = {Git458Edit(recs[0])};
        ed[0].Host = "h.example:443"; // (the default port: the same server, R3-1)
        CHECK(!SalGitCredApplyEdits(recs, ed, 999));
        CHECK(recs[0].Host == "h.example" && recs[0].Refused);
    }
    // two entries swap their user names: both secrets stay with their entries
    {
        std::vector<CSalGitCredRecord> recs = {Git458Rec("h.example", "", "a", "sa", 1, false), Git458Rec("h.example", "", "b", "sb", 2, false)};
        std::vector<CSalGitCredEdit> ed = {Git458Edit(recs[0]), Git458Edit(recs[1])};
        ed[0].User = "b", ed[1].User = "a";
        CHECK(SalGitCredApplyEdits(recs, ed, 999));
        int a = SalGitCredFind(recs, "https", "h.example", "", "a"), b = SalGitCredFind(recs, "https", "h.example", "", "b");
        CHECK(recs.size() == 2 && a >= 0 && b >= 0 && recs[(size_t)a].Secret == "sb" && recs[(size_t)b].Secret == "sa");
        CHECK(recs[(size_t)a].Created == 2 && recs[(size_t)b].Created == 1);
    }
    // an entry moved onto another one's key replaces it; a deleted one goes; a new one is added
    {
        std::vector<CSalGitCredRecord> recs = {Git458Rec("h.example", "", "a", "sa", 1, false), Git458Rec("h.example", "", "b", "sb", 2, false),
                                               Git458Rec("x.example", "", "c", "sc", 3, false)};
        std::vector<CSalGitCredEdit> ed = {Git458Edit(recs[0]), Git458Edit(recs[2])};
        ed[0].User = "b";
        ed[1].Deleted = true;
        CSalGitCredEdit n;
        n.Protocol = "https", n.Host = "n.example", n.User = "d", n.NewSecret = true, n.Secret = "sd";
        ed.push_back(n);
        CHECK(SalGitCredApplyEdits(recs, ed, 999));
        CHECK(recs.size() == 2);
        int b = SalGitCredFind(recs, "https", "h.example", "", "b"), d = SalGitCredFind(recs, "https", "n.example", "", "d");
        CHECK(b >= 0 && recs[(size_t)b].Secret == "sa" && recs[(size_t)b].Created == 1);
        CHECK(d >= 0 && recs[(size_t)d].Secret == "sd" && recs[(size_t)d].Created == 999);
        CHECK(SalGitCredFind(recs, "https", "x.example", "", "c") < 0);
    }
    // an entry another copy removed meanwhile: a typed secret is not lost; without one nothing comes back
    {
        std::vector<CSalGitCredRecord> recs;
        CSalGitCredRecord gone = Git458Rec("h.example", "", "a", "sa", 1, false);
        std::vector<CSalGitCredEdit> ed = {Git458Edit(gone), Git458Edit(gone)};
        ed[0].NewSecret = true, ed[0].Secret = "typed";
        ed[1].User = "z";
        CHECK(SalGitCredApplyEdits(recs, ed, 999));
        CHECK(recs.size() == 1 && recs[0].User == "a" && recs[0].Secret == "typed");
    }
    // R6-4: a key names the entry and holds nothing else
    {
        CSalGitCredRecord r = Git458Rec("h.example", "p", "u", "secret", 5, true);
        CSalGitCredRecord k = SalGitCredKeyOf(r);
        CHECK(k.Protocol == "https" && k.Host == "h.example" && k.Path == "p" && k.User == "u");
        CHECK(k.Secret.empty() && k.Extra.empty() && k.Created == 0 && !k.Refused);
    }
}

// G4 leftover B (R4-5): Git's urlmatch keeps an escape of a reserved character ("%2F") as it is - a
// pattern path "a%2Fb" is not the credential path "a/b"; other escapes are their character
static void TestGitUrlMatchEscapes458()
{
    CHECK(!SalGitCredUrlMatch("https://h/a%2Fb", "https://h/a/b"));
    CHECK(!SalGitCredUrlMatch("https://h/a%2fb", "https://h/a/b/c"));
    CHECK(SalGitCredUrlMatch("https://h/a/b", "https://h/a/b"));
    CHECK(SalGitCredUrlMatch("https://h/a", "https://h/a/b"));
    CHECK(!SalGitCredUrlMatch("https://h/a%3Ab", "https://h/a:b"));
    CHECK(SalGitCredUrlMatch("https://h/%61%62", "https://h/ab")); // (unreserved: decoded)
    CHECK(SalGitCredUrlMatch("https://h/a%20b", "https://h/a%20b"));
    // a decoded '%' never reads as an escape: Git's path "a%2Fb" (address "a%252Fb")
    CHECK(SalGitCredUrlMatch("https://h/a%252Fb", "https://h/a%252Fb"));
    CHECK(!SalGitCredUrlMatch("https://h/a%2Fb", "https://h/a%252Fb"));
    // a partial pattern compares the decoded path (Git's match_partial_url decodes it)
    CHECK(SalGitCredUrlMatch("h/a%2Fb", "https://h/a/b"));
}

// G4 T014: an https question refused without the user keeps Git's own message (answer "no" only)
static void TestGitRefuseFor458()
{
    CSalGitPromptKind all[] = {gapOther, gapUsername, gapPassword, gapSshPassphrase, gapSshPassword, gapSshHostKey};
    CSalGitRunClass classes[] = {grcRead, grcNetwork, grcWrite};
    for (CSalGitRunClass c : classes)
        for (CSalGitPromptKind k : all)
            for (int bg = 0; bg < 2; bg++)
            {
                bool https = k == gapUsername || k == gapPassword;
                CHECK(SalGitRefuseActionFor(c, bg != 0, k, true) == SalGitRefuseAction(c, bg != 0, k));
                CHECK(SalGitRefuseActionFor(c, bg != 0, k, false) == (https ? grfAnswerNo : SalGitRefuseAction(c, bg != 0, k)));
            }
    CHECK(SalGitRefuseActionFor(grcNetwork, true, gapUsername, false) == grfAnswerNo);  // (the background band's note)
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapPassword, true) == grfEndJob);    // (Cancel stops the fetch)
    CHECK(SalGitRefuseActionFor(grcNetwork, true, gapSshPassword, false) == grfEndJob); // (R5-2)
    CHECK(SalGitRefuseActionFor(grcWrite, false, gapSshPassword, false) == grfEndSsh);  // (R8-2)
}

// G4 T014 (R8-2, decisions Q5): the ssh processes a refused SSH question of a write run ends
static CSalGitAncestor Git458Anc(unsigned long pid, const char* image, unsigned long long created, bool opened = true, bool inJob = true)
{
    CSalGitAncestor a;
    a.Pid = pid, a.Image = image, a.Created = created, a.Opened = opened, a.InJob = inJob;
    return a;
}

static void TestGitSshAncestors458()
{
    // MSYS ssh: askpass <- ssh (the fork) <- ssh <- git (the run's top-level Git: 100)
    std::vector<CSalGitAncestor> c = {Git458Anc(30, "ssh.exe", 900), Git458Anc(20, "SSH.EXE", 800), Git458Anc(100, "git.exe", 500)};
    CHECK(SalGitSshAncestorsToEnd(c, 1000, 100) == 2);
    // Windows OpenSSH: askpass <- ssh <- git-lfs <- git
    std::vector<CSalGitAncestor> c2 = {Git458Anc(31, "ssh.exe", 900), Git458Anc(40, "git-lfs.exe", 800), Git458Anc(100, "git.exe", 500)};
    CHECK(SalGitSshAncestorsToEnd(c2, 1000, 100) == 1);
    // ssh-keygen (a signing key's passphrase) or a shell: no ssh - answer "no" only
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(32, "ssh-keygen.exe", 900), Git458Anc(100, "git.exe", 500)}, 1000, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({}, 1000, 100) == 0);
    // never the run's top-level Git (its pid), whatever its file name
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(100, "ssh.exe", 900)}, 1000, 100) == 0);
    // a parent id reused by a newer process, a process outside the job, one not opened: stop there
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 1001)}, 1000, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900), Git458Anc(20, "ssh.exe", 950)}, 1000, 100) == 1);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900, true, false)}, 1000, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900, false, true)}, 1000, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 0)}, 1000, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900)}, 0, 100) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(0, "ssh.exe", 900)}, 1000, 100) == 0);
    // an equal creation time is not newer (the clock's resolution)
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 1000), Git458Anc(20, "ssh.exe", 1000)}, 1000, 100) == 2);
    // "sshd.exe", "ssh.exe.bak" are not ssh
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "sshd.exe", 900)}, 1000, 100) == 0);
}

// G4 T013 / T017 (R8-3, R8-5): the user's ssh command and askpass from one config call
static CSalGitScopedConfig Git458Cfg(const char* scope, const char* key, const char* value, bool noValue = false)
{
    CSalGitScopedConfig e;
    e.Scope = scope, e.Key = key, e.Value = value, e.NoValue = noValue;
    return e;
}

static void TestGitUserPrograms458()
{
    CSalGitUserPrograms p = SalGitUserPrograms({}, false);
    CHECK(!p.SshCommand && !p.AskPass);
    p = SalGitUserPrograms({Git458Cfg("local", "core.sshcommand", "ssh -i k")}, false);
    CHECK(p.SshCommand && !p.AskPass);
    p = SalGitUserPrograms({Git458Cfg("global", "core.askpass", "x.exe")}, false);
    CHECK(!p.SshCommand && p.AskPass);
    // the last value counts: an untrusted repository's emptied value ("-c core.sshCommand=")
    p = SalGitUserPrograms({Git458Cfg("global", "core.sshcommand", "plink"), Git458Cfg("command", "core.sshCommand", "")}, false);
    CHECK(!p.SshCommand);
    p = SalGitUserPrograms({Git458Cfg("global", "core.askpass", "", true)}, false);
    CHECK(!p.AskPass);
    // a clone: the user's and the system's only; includeIf there is a choice of both
    p = SalGitUserPrograms({Git458Cfg("local", "core.sshcommand", "x"), Git458Cfg("local", "core.askpass", "y")}, true);
    CHECK(!p.SshCommand && !p.AskPass);
    p = SalGitUserPrograms({Git458Cfg("system", "core.askpass", "y")}, true);
    CHECK(!p.SshCommand && p.AskPass);
    p = SalGitUserPrograms({Git458Cfg("global", "includeif.gitdir:~/work/.path", "w.inc")}, true);
    CHECK(p.SshCommand && p.AskPass);
    p = SalGitUserPrograms({Git458Cfg("global", "includeif.gitdir:~/work/.path", "w.inc")}, false);
    CHECK(!p.SshCommand && !p.AskPass); // (in a repository Git judged the condition itself)
}

// G4 leftover A (R5-5): an ssh_config alias resolved by "ssh -G"
static void TestGitSshAlias458()
{
    CHECK(SalGitSshConfigHost("user alice\nhostname 127.0.0.1\nport 2222\n") == "[127.0.0.1]:2222");
    CHECK(SalGitSshConfigHost("hostname Git.Example\r\nport 22\r\n") == "git.example");
    CHECK(SalGitSshConfigHost("port 2222\n").empty());
    CHECK(SalGitSshConfigHost("hostname h\nport 22x\n") == "h");
    CHECK(SalGitSshConfigHost("hostname a b\n").empty());
    CHECK(SalGitSshHostIn({SalGitSshConfigHost("hostname 127.0.0.1\nport 2222\n")}, "[127.0.0.1]:2222", true));
    CHECK(SalGitSshAliasOk("myalias") && SalGitSshAliasOk("git.example.com") && SalGitSshAliasOk("a_b-c"));
    CHECK(!SalGitSshAliasOk("-oProxyCommand=x") && !SalGitSshAliasOk("") && !SalGitSshAliasOk("a b"));
    CHECK(!SalGitSshAliasOk("[h]:2222") && !SalGitSshAliasOk("h;x") && !SalGitSshAliasOk(std::string(256, 'a')));
}

// G2 T032 (R5-4), amended by review round 1 (V1-5, decisions Q5 amended): a question whose askpass client
// went away is refused by Q5's rule as nobody's Cancel (OpenSSH reads an askpass that died as an empty
// answer and sends an empty password); a notice (gapOther: a FIDO key's "confirm user presence") ends
// nothing - every class, kind, background
static void TestGitClientGone458()
{
    CSalGitPromptKind all[] = {gapOther, gapUsername, gapPassword, gapSshPassphrase, gapSshPassword, gapSshHostKey};
    CSalGitRunClass classes[] = {grcRead, grcNetwork, grcWrite};
    for (CSalGitRunClass c : classes)
        for (CSalGitPromptKind k : all)
            for (int bg = 0; bg < 2; bg++)
                for (int byUser = 0; byUser < 2; byUser++)
                {
                    CSalGitRefuseAction a = SalGitRefuseActionFor(c, bg != 0, k, byUser != 0, true);
                    if (k == gapOther)
                        CHECK(a == grfAnswerNo);
                    else
                        CHECK(a == SalGitRefuseActionFor(c, bg != 0, k, false));
                    // (the default stays G4's rule)
                    CHECK(SalGitRefuseActionFor(c, bg != 0, k, byUser != 0) == SalGitRefuseActionFor(c, bg != 0, k, byUser != 0, false));
                }
    // an SSH question whose askpass died: the network / background run's job ends, a write run's asking ssh
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapSshPassword, false, true) == grfEndJob);
    CHECK(SalGitRefuseActionFor(grcNetwork, true, gapSshPassphrase, false, true) == grfEndJob);
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapSshHostKey, true, true) == grfEndJob);
    CHECK(SalGitRefuseActionFor(grcWrite, false, gapSshPassword, true, true) == grfEndSsh);
    CHECK(SalGitRefuseActionFor(grcWrite, false, gapSshPassphrase, false, true) == grfEndSsh);
    // Git's own user name / password question: "no" only (Git never sends an empty password; nobody's Cancel)
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapPassword, true, true) == grfAnswerNo);
    CHECK(SalGitRefuseActionFor(grcWrite, false, gapUsername, false, true) == grfAnswerNo);
    CHECK(SalGitRefuseActionFor(grcRead, false, gapSshPassword, false, true) == grfAnswerNo);
    // a FIDO notice of a run whose ssh ended it (the key touched): nothing is ended
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapOther, false, true) == grfAnswerNo);
    CHECK(SalGitRefuseActionFor(grcWrite, false, gapOther, false, true) == grfAnswerNo);
    CHECK(SalGitRefuseActionFor(grcNetwork, true, gapOther, true, true) == grfAnswerNo);
    CHECK(SalGitRefuseActionFor(grcNetwork, false, gapOther, false, false) == grfEndJob);
}

// review round 1 (N4): a pattern without a scheme is Git's partial credential (match_partial_url ->
// credential_match): its host is compared byte for byte with the request's host as written - measured
// with Git 2.51.1 (credential.Example.com.helper does not serve host=example.com, nor the reverse); a
// pattern that is a URL is normalized (url_normalize lowercases the host) and matches either case
static void TestGitPartialCase458R1()
{
    CHECK(SalGitCredUrlMatch("example.com", "https://example.com/x"));
    CHECK(!SalGitCredUrlMatch("Example.com", "https://example.com/x"));
    CHECK(!SalGitCredUrlMatch("example.com", "https://Example.com/x"));
    CHECK(SalGitCredUrlMatch("Example.com", "https://Example.com/x"));
    CHECK(SalGitCredUrlMatch("EXAMPLE.COM", "https://EXAMPLE.COM/x"));
    CHECK(!SalGitCredUrlMatch("alice@example.com", "https://alice@Example.com/x"));
    CHECK(SalGitCredUrlMatch("alice@Example.com:8443", "https://alice@Example.com:8443/x"));
    CHECK(!SalGitCredUrlMatch("Example.com:8443", "https://example.com:8443/x"));
    // (a URL pattern: either case)
    CHECK(SalGitCredUrlMatch("https://Example.com", "https://example.com/x"));
    CHECK(SalGitCredUrlMatch("https://example.com", "https://Example.com/x"));
    // the helpers Git asks for a remote written https://Example.com: a partial pattern of the same spelling
    std::vector<CSalGitScopedConfig> recs = {Git458Cfg("global", "credential.Example.com.helper", "store"),
                                             Git458Cfg("global", "credential.example.com.helper", "cache")};
    std::vector<CSalGitCredHelper> h = SalGitCredHelpersFor(recs, "https://Example.com/x");
    CHECK(h.size() == 1 && h[0].Value == "store");
    h = SalGitCredHelpersFor(recs, "https://example.com/x");
    CHECK(h.size() == 1 && h[0].Value == "cache");
    // the address's host as written is kept when asked for (the Sign In dialog's request to Git)
    CHECK(SalGitParseCredUrl("https://Example.COM:8443/x", true).Host == "Example.COM");
    CHECK(SalGitParseCredUrl("https://[FE80::1]/x", true).Host == "[FE80::1]");
    CHECK(SalGitParseCredUrl("https://Example.COM/x").Host == "example.com");
}

// G2 leftover L1: the https server Git LFS uses for an SSH address (git-lfs EndpointFromSshUrl)
static void TestGitLfsSsh458()
{
    CHECK(SalGitLfsSshAllowed("git@github.com:org/repo.git") == "https://github.com");
    CHECK(SalGitLfsSshAllowed("ssh://alice@Git.Example.test:2222/team/repo.git") == "https://git.example.test");
    CHECK(SalGitLfsSshAllowed("ssh://git.example.test/x") == "https://git.example.test");
    CHECK(SalGitLfsSshAllowed("git+ssh://h.example/x") == "https://h.example");
    CHECK(SalGitLfsSshAllowed("alice@[h.example:2222]:x.git") == "https://h.example");
    CHECK(SalGitLfsSshAllowed("ssh://[::1]:2222/x") == SalGitCredAllowedOf("https://[::1]/"));
    CHECK(!SalGitLfsSshAllowed("ssh://[::1]:2222/x").empty());
    // no SSH address: nothing
    CHECK(SalGitLfsSshAllowed("https://github.com/org/repo.git").empty());
    CHECK(SalGitLfsSshAllowed("C:/repos/x").empty());
    CHECK(SalGitLfsSshAllowed("/srv/git/x").empty());
    CHECK(SalGitLfsSshAllowed("ssh://h.example/a%0Ab").empty());
    CHECK(SalGitLfsSshAllowed("").empty());
    // the allowed set then names the SSH remote's host for an https question of Git LFS
    CHECK(SalGitCredHostAllowed({SalGitLfsSshAllowed("git@github.com:org/repo.git")}, "https", "github.com"));
    CHECK(!SalGitCredHostAllowed({SalGitLfsSshAllowed("git@github.com:org/repo.git")}, "https", "evil.example"));
}

// review round 1 (N6): what the command log keeps of "git config --list / --get-regexp"
static void TestGitConfigLog458R1()
{
    CHECK(SalGitConfigKeyMayHoldSecret("credential.helper"));
    CHECK(SalGitConfigKeyMayHoldSecret("Credential.https://example.com.Helper"));
    CHECK(SalGitConfigKeyMayHoldSecret("credential.username"));
    CHECK(SalGitConfigKeyMayHoldSecret("http.extraheader"));
    CHECK(SalGitConfigKeyMayHoldSecret("http.https://example.com/.extraHeader"));
    CHECK(SalGitConfigKeyMayHoldSecret("sendemail.smtppass"));
    CHECK(SalGitConfigKeyMayHoldSecret("lfs.accesstoken"));
    CHECK(!SalGitConfigKeyMayHoldSecret("pull.rebase"));
    CHECK(!SalGitConfigKeyMayHoldSecret("remote.origin.url"));
    CHECK(!SalGitConfigKeyMayHoldSecret("http.proxy"));
    CHECK(!SalGitConfigKeyMayHoldSecret("branch.main.merge"));
    std::string z = std::string("core.bare\nfalse") + '\0' + "credential.helper\n!f() { echo password=S3CRET; }; f" + '\0' +
                    "http.extraheader\nAuthorization: Bearer T0KEN" + '\0' + "remote.origin.url\nhttps://h/x.git" + '\0' +
                    "credential.usehttppath" + '\0';
    std::string want = std::string("core.bare\nfalse") + '\0' + "credential.helper\n***" + '\0' + "http.extraheader\n***" + '\0' +
                       "remote.origin.url\nhttps://h/x.git" + '\0' + "credential.usehttppath" + '\0';
    CHECK(SalGitRedactConfigOutput(z, true) == want);
    // --show-origin -z: the origin entry stays
    std::string o = std::string("file:.git/config") + '\0' + "credential.helper\nstore --file=x" + '\0';
    CHECK(SalGitRedactConfigOutput(o, true) == std::string("file:.git/config") + '\0' + "credential.helper\n***" + '\0');
    // --list and --get-regexp without -z
    CHECK(SalGitRedactConfigOutput("core.bare=false\ncredential.helper=!f() { echo password=S3CRET; }; f\npull.rebase=true\n", false) ==
          "core.bare=false\ncredential.helper=***\npull.rebase=true\n");
    // (review round 10: the "key value" form named - after a hidden value an entry with an unknown separator needs '=')
    CHECK(SalGitRedactConfigOutput("credential.helper !f() { echo password=S3CRET; }; f\r\nremote.origin.url https://h/x\r\n", false, ' ') ==
          "credential.helper ***\r\nremote.origin.url https://h/x\r\n");
    CHECK(SalGitRedactConfigOutput("credential.helper !f() { echo password=S3CRET; }; f\r\nremote.origin.url https://h/x\r\n", false) ==
          "credential.helper ***\r\n***\r\n");
    CHECK(SalGitRedactConfigOutput("", true).empty() && SalGitRedactConfigOutput("x", false) == "x");
    CHECK(SalGitRedact(SalGitRedactConfigOutput(z, true)).find("S3CRET") == std::string::npos);
    CHECK(SalGitRedact(z).find("S3CRET") != std::string::npos); // (SalGitRedact alone keeps it: the 455 log)
}

// review round 2: V2-1 a token in a url.<base>.insteadOf key (Git prints the key "url.https://tok@h/.insteadof":
// the scheme read back over the '.' was "url.https", not http(s) - a bare user-info stayed) and the secret
// key names; V2-4 the command log and a failed run's message redact before they cut; V2-5 the failure's
// address keeps the host as Git wrote it (a partial credential pattern compares it as written)
static void TestGit458R2()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    // V2-1
    std::string z = std::string("url.https://ghp_SECRET1@github.com/.insteadof\nhttps://github.com/") + '\0' +
                    "url.https://SECRET14@h/.pushinsteadof\nhttps://h/" + '\0' + "url.https://x-token:SECRET3@h/.insteadof\nhttps://h/" + '\0' +
                    "url.http://SECRET4@h:8080/.insteadOf\nhttp://h:8080/" + '\0' + "url.git+https://SECRET5@h/.insteadof\nx" + '\0' +
                    "http.https://SECRET6@h/.sslverify\nfalse" + '\0';
    std::string zr = SalGitRedact(SalGitRedactConfigOutput(z, true));
    CHECK(none(zr, "SECRET1") && none(zr, "SECRET14") && none(zr, "SECRET3") && none(zr, "SECRET4") && none(zr, "SECRET5") && none(zr, "SECRET6"));
    CHECK(zr.find("url.https://***@github.com/.insteadof\nhttps://github.com/") != std::string::npos);
    CHECK(zr.find("url.http://***@h:8080/.insteadOf\nhttp://h:8080/") != std::string::npos);
    CHECK(SalGitRedact("url.https://ghp_SECRET2@github.com/.insteadof=https://github.com/\n") ==
          "url.https://***@github.com/.insteadof=https://github.com/\n");
    CHECK(SalGitRedact("url.https://SECRET14@h/.pushinsteadof https://h/") == "url.https://***@h/.pushinsteadof https://h/");
    // (the rules of other addresses unchanged: an SSH user stays, an SSH password goes, a plain https token goes)
    CHECK(SalGitRedact("url.ssh://git@h/.insteadof\nx") == "url.ssh://git@h/.insteadof\nx");
    CHECK(SalGitRedact("url.ssh://git:pw@h/.insteadof") == "url.ssh://git:***@h/.insteadof");
    CHECK(SalGitRedact("fatal: https://tok@h/x") == "fatal: https://***@h/x");
    CHECK(SalGitRedact("see https://h/x and a.b.https://h/y") == "see https://h/x and a.b.https://h/y");
    // secret key names: the last part, any case
    CHECK(SalGitConfigKeyMayHoldSecret("foo.apikey"));
    CHECK(SalGitConfigKeyMayHoldSecret("foo.apiKey"));
    CHECK(SalGitConfigKeyMayHoldSecret("foo.api-key"));
    CHECK(SalGitConfigKeyMayHoldSecret("azure.pat"));
    CHECK(SalGitConfigKeyMayHoldSecret("Azure.PAT"));
    CHECK(SalGitConfigKeyMayHoldSecret("x.https://h.example/.pat"));
    CHECK(SalGitConfigKeyMayHoldSecret("y.privatekey"));
    CHECK(SalGitConfigKeyMayHoldSecret("y.private-key"));
    CHECK(!SalGitConfigKeyMayHoldSecret("diff.patience"));
    CHECK(!SalGitConfigKeyMayHoldSecret("foo.path"));
    CHECK(!SalGitConfigKeyMayHoldSecret("core.compat"));
    CHECK(!SalGitConfigKeyMayHoldSecret("pat.name"));
    // (review round 10, N1: a last part ending in "key" is hidden - a signing key's id too, harmless)
    CHECK(SalGitConfigKeyMayHoldSecret("user.signingkey"));
    std::string k = std::string("foo.apikey\nSECRET10") + '\0' + "azure.pat\nSECRET12" + '\0' + "core.bare\nfalse" + '\0';
    CHECK(SalGitRedactConfigOutput(k, true) == std::string("foo.apikey\n***") + '\0' + "azure.pat\n***" + '\0' + "core.bare\nfalse" + '\0');

    // V2-4: a token address that a cut splits
    std::string pre(100, 'x');
    std::string t = pre + "\nfatal: unable to access 'https://ghp_SECRETTOKEN@github.com/a/b.git/'\n";
    size_t cut = pre.size() + 1 + strlen("fatal: unable to access 'https://ghp_SEC");
    std::string ex = SalGitLogExcerpt(t, cut);
    CHECK(none(ex, "ghp_") && none(ex, "SEC") && ex.size() <= cut);
    CHECK(ex.compare(0, pre.size() + 1, pre + "\n") == 0);
    CHECK(SalGitLogExcerpt(t, cut - 3).find("ghp") == std::string::npos);
    std::string s = "ssh: ssh://u:SSHSECRETPW@h/x\n";
    CHECK(none(SalGitLogExcerpt(s, strlen("ssh: ssh://u:SSHSEC")), "SSHSEC"));
    std::string pw = "a\npassword=PWSECRET\nb\n";
    CHECK(none(SalGitLogExcerpt(pw, strlen("a\npassword=PWS")), "PWS"));
    // (no cut: the whole text, redacted; a cut never splits a character)
    CHECK(SalGitLogExcerpt(t, 1 << 20) == SalGitRedact(t));
    CHECK(SalGitLogExcerpt("ab\xC3\xA9z", 3) == "ab");
    CHECK(SalGitLogExcerpt("ab\xC3\xA9z", 4) == "ab\xC3\xA9");
    CHECK(SalGitLogExcerpt("", 10).empty() && SalGitLogExcerpt("abc", 0).empty());
    // the message of a failed run: capped at 64 KiB (SalGitErrorMessage) after the redaction
    std::string big = std::string(65536 - 20, 'e') + "\nfatal: https://ghp_SECRETTOKEN@github.com/x\n";
    std::string m = SalGitRunMessage(big, std::string(), false);
    CHECK(none(m, "ghp_") && m.size() <= 65536);
    CHECK(none(SalGitRunMessage(std::string(), big, false), "ghp_"));
    CHECK(SalGitRunMessage("fatal: https://tok@h/x\n", std::string(), false) == "fatal: https://***@h/x");

    // V2-5: the address of a failure keeps the host as Git wrote it; the host to show is case-blind
    CSalGitAuthFailure f = SalGitAuthFailure("remote: Invalid username or password.\nfatal: Authentication failed for 'https://Example.com/a/b.git/'\n");
    CHECK(f.Kind == gafRefused && f.Url == "https://Example.com/a/b.git" && f.Host == "example.com");
    f = SalGitAuthFailure("fatal: could not read Username for 'https://Git.Example.COM:8443': terminal prompts disabled\n");
    CHECK(f.Kind == gafMissing && f.Url == "https://Git.Example.COM:8443" && f.Host == "git.example.com:8443");
    std::vector<CSalGitScopedConfig> recs = {Git458Cfg("global", "credential.Example.com.helper", "store")};
    std::vector<CSalGitCredHelper> h =
        SalGitCredHelpersFor(recs, SalGitAuthFailure("fatal: Authentication failed for 'https://Example.com/a/b.git/'").Url);
    CHECK(h.size() == 1 && h[0].Value == "store");
}

// review round 4: V3-2 what the command log keeps of a proxy written without a scheme, an sshpass command,
// a token header under any key, "pwd" and auth-key names; V3-3 the temporary files of Git's mergetool and
// the outcome of a cancelled run (a stopped merge tool is not "nothing was changed"); note a: the -z parse
static void TestGit458R4()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    std::string z(1, '\0');
    // V3-2: the reviewer's listing (redact.cpp), as the command log keeps it
    std::string listing = "http.proxy\nalice:SECRET1@proxy.corp:8080" + z + "https.proxy\nalice:SECRET2@proxy.corp:8080" + z +
                          "remote.origin.proxy\nbob:SECRET3@proxy:3128" + z + "http.proxy\nhttp://alice:SECRET4@proxy.corp:8080" + z +
                          "http.proxy\nsocks5://alice:SECRET5@proxy.corp:1080" + z + "core.sshcommand\nsshpass -p SECRET6 ssh" + z +
                          "alias.ci\n!curl -H 'PRIVATE-TOKEN: SECRET7' https://h/api" + z + "deepl.authkey\nSECRET8" + z +
                          "sendemail.smtppass\nSECRET9" + z + "foo.pwd\nSECRET10" + z +
                          "http.https://h.example/.proxy\ncarol:SECRET11@proxy.h:3128" + z +
                          "alias.api\n!curl -H 'authorization: token SECRET12' https://h/api" + z + "core.sshCommand\nSSHPASS -pSECRET13 ssh" + z +
                          "x.auth-key\nSECRET15" + z;
    std::string kept = SalGitLogExcerpt(SalGitRedactConfigOutput(listing, true), 16 * 1024);
    const char* secrets[] = {"SECRET1@", "SECRET2", "SECRET3", "SECRET4", "SECRET5", "SECRET6", "SECRET7", "SECRET8",
                             "SECRET9", "SECRET10", "SECRET11", "SECRET12", "SECRET13", "SECRET15"};
    for (const char* s : secrets)
        CHECK(none(kept, s));
    // (the proxy's host stays visible; the user-info goes)
    CHECK(kept.find("http.proxy\n***@proxy.corp:8080") != std::string::npos);
    CHECK(kept.find("remote.origin.proxy\n***@proxy:3128") != std::string::npos);
    CHECK(kept.find("http.https://h.example/.proxy\n***@proxy.h:3128") != std::string::npos);
    CHECK(kept.find("core.sshcommand\n***") != std::string::npos);
    // controls: a proxy without user-info, a plain ssh command, an alias without a header, a key named "cwd"
    CHECK(SalGitRedactConfigValue("http.proxy", "proxy.corp:8080") == "proxy.corp:8080");
    CHECK(SalGitRedactConfigValue("http.proxy", "") == "");
    // (review round 9, R8-S1: the whole value of a key that holds a command is hidden - an ssh command, an alias)
    CHECK(SalGitRedactConfigValue("core.sshCommand", "ssh -i ~/.ssh/id_work") == "***");
    CHECK(SalGitRedactConfigValue("alias.lg", "log --oneline --graph") == "***");
    CHECK(SalGitRedactConfigValue("remote.origin.url", "git@h:org/repo.git") == "git@h:org/repo.git");
    CHECK(SalGitRedactConfigValue("core.gitproxy", "user@proxy-command") == "***"); // (round 9: a command)
    CHECK(SalGitRedactConfigValue("foo.gitproxy", "user@proxy-command") == "user@proxy-command");
    CHECK(SalGitRedactConfigValue("http.proxy", "proxy.corp/path@x") == "proxy.corp/path@x");
    CHECK(!SalGitConfigKeyMayHoldSecret("http.proxy"));
    CHECK(SalGitConfigKeyMayHoldSecret("foo.pwd") && SalGitConfigKeyMayHoldSecret("db.adminPwd"));
    CHECK(SalGitConfigKeyMayHoldSecret("deepl.authKey") && SalGitConfigKeyMayHoldSecret("x.auth-key"));
    CHECK(SalGitConfigValueMayHoldSecret("Authorization: Bearer x") && SalGitConfigValueMayHoldSecret("x PRIVATE-TOKEN: y"));
    CHECK(!SalGitConfigValueMayHoldSecret("authorization") && !SalGitConfigValueMayHoldSecret(""));
    // the line form keeps its CR and the separator
    CHECK(SalGitRedactConfigOutput("http.proxy=alice:S@p:1\r\ncore.bare=false\r\n", false) == "http.proxy=***@p:1\r\ncore.bare=false\r\n");
    CHECK(SalGitRedactConfigOutput("alias.x !sshpass -p S ssh h\n", false) == "alias.x ***\n");

    // V3-3: Git's mergetool names (git-mergetool: <stem>_<KIND>_$$<ext>)
    std::string kind;
    CHECK(SalGitMergeToolTemp("f.txt", "f_BASE_30645.txt", &kind) && kind == "BASE");
    CHECK(SalGitMergeToolTemp("f.txt", "f_LOCAL_1.txt", &kind) && kind == "LOCAL");
    CHECK(SalGitMergeToolTemp("f.txt", "f_REMOTE_30645.txt", &kind) && kind == "REMOTE");
    CHECK(SalGitMergeToolTemp("f.txt", "f_BACKUP_30645.txt", &kind) && kind == "BACKUP");
    CHECK(SalGitMergeToolTemp("Makefile", "Makefile_BASE_77"));
    CHECK(SalGitMergeToolTemp("a.b.c", "a.b_LOCAL_9.c"));
    CHECK(SalGitMergeToolTemp(".gitignore", "_BASE_12.gitignore"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_BASE_.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_BASE_12a.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_base_12.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_LOCAL_LCONFL_12.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "g_BASE_12.txt"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_BASE_12.md"));
    CHECK(!SalGitMergeToolTemp("f.txt", "f_BASE_12.txt.orig"));
    CHECK(!SalGitMergeToolTemp("Makefile", "Makefile_BASE_77.txt"));
    CHECK(!SalGitMergeToolTemp("d/f.txt", "f_BASE_1.txt"));
    // the outcome: a stopped merge tool (refs unchanged, known) is no longer "nothing was changed"
    CHECK(SalGitCancelOutcome(false, true, true, false, false) == sgcoToolStopped);
    CHECK(SalGitCancelOutcome(false, false, true, false, false) == sgcoNoChange);
    CHECK(SalGitCancelOutcome(true, false, true, true, true) == sgcoPushMaybe);
    CHECK(SalGitCancelOutcome(false, false, true, true, true) == sgcoPartial);
    CHECK(SalGitCancelOutcome(false, false, true, false, true) == sgcoRestored);
    CHECK(SalGitCancelOutcome(false, false, false, true, true) == sgcoRestored);
    CHECK(SalGitCancelOutcome(false, false, false, false, false) == sgcoNone);

    // note a: the -z parse made in place - the same entries as before
    std::vector<CSalGitConfigEntry> e = SalGitParseConfigZ("a.b\nc" + z + "d.e" + z + z + "f.g\n" + z + "h.i\nj\nk");
    CHECK(e.size() == 4);
    CHECK(e.size() == 4 && e[0].Key == "a.b" && e[0].Value == "c" && e[0].HasValue);
    CHECK(e.size() == 4 && e[1].Key == "d.e" && e[1].Value.empty() && !e[1].HasValue);
    CHECK(e.size() == 4 && e[2].Key == "f.g" && e[2].Value.empty() && e[2].HasValue);
    CHECK(e.size() == 4 && e[3].Key == "h.i" && e[3].Value == "j\nk" && e[3].HasValue);
    CHECK(SalGitParseConfigZ("").empty() && SalGitParseConfigZ(z + z).empty());
}

// review round 5 (review round 4's findings)
static void TestGit458R5()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto log = [](const std::string& listing, bool z)
    { return SalGitLogExcerpt(SalGitRedactConfigOutput(listing, z), 16 * 1024); };
    std::string z(1, '\0');
    // V4-1: the reviewer's rows (review4/h.cpp)
    CHECK(none(log("alias.p\n!git -c credential.helper='!f() { echo password=HUNTER2; }; f' push" + z, true), "HUNTER2"));
    CHECK(none(log("core.sshcommand\nplink -pw HUNTER3" + z, true), "HUNTER3"));
    CHECK(none(log("alias.x=!curl -u alice:PASS6 https://h\n", false), "PASS6"));
    CHECK(none(log("http.proxy\nalice:pa/ss@proxy:8080" + z, true), "pa/ss"));
    CHECK(log("http.proxy\nalice:pa/ss@proxy:8080" + z, true).find("http.proxy\n***@proxy:8080") != std::string::npos);
    // the other forms of the marks
    CHECK(SalGitConfigValueMayHoldSecret("-pw X"));
    CHECK(SalGitConfigValueMayHoldSecret("plink.exe -batch -pw 'X' git@h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl --user alice:X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl --user=alice:X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -ualice:X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -u 'alice:X' https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!wget --password X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!f() { echo PASSWORD=X; }; f"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --pass=X"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool passwd=X"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --token=X"));
    // controls: options that only look like them
    CHECK(!SalGitConfigValueMayHoldSecret("status -uno"));
    CHECK(!SalGitConfigValueMayHoldSecret("push -u origin main"));
    CHECK(!SalGitConfigValueMayHoldSecret("!curl --username alice https://h"));
    CHECK(!SalGitConfigValueMayHoldSecret("!curl -u alice https://h"));
    CHECK(!SalGitConfigValueMayHoldSecret("!curl -u alice: https://h"));
    CHECK(!SalGitConfigValueMayHoldSecret("log --pretty=format:%h"));
    CHECK(!SalGitConfigValueMayHoldSecret("ssh -o ProxyJump=user@host:22"));
    CHECK(!SalGitConfigValueMayHoldSecret("x-pw y"));
    // (review round 8: "-pwd" is hidden now - a "-p" with a value glued to it, mysql's "-p<password>")
    CHECK(SalGitConfigValueMayHoldSecret("-pwd"));
    CHECK(!SalGitConfigValueMayHoldSecret("diff --word-diff"));
    CHECK(SalGitRedactConfigValue("http.proxy", "proxy.corp/path@x") == "proxy.corp/path@x");
    CHECK(SalGitRedactConfigValue("http.proxy", "proxy.corp:8080") == "proxy.corp:8080");

    // V4-4: the askpass that could not reach its channel ends the asking ssh for ssh's password, passphrase
    // and keyboard-interactive questions - never for a notice / confirmation, a host key, Git's own prompts
    CHECK(SalGitAskpassEndsSshUnreached(SalGitParsePrompt("alice@127.0.0.1's password: ").Kind, false));
    CHECK(SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Enter passphrase for key '/c/k/id_ed25519': ").Kind, false));
    CHECK(SalGitAskpassEndsSshUnreached(SalGitParsePrompt("(alice@127.0.0.1) Password: ").Kind, false));
    CHECK(SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Verification code: ").Kind, false));
    CHECK(!SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Confirm user presence for key ED25519-SK SHA256:x").Kind, true));
    CHECK(!SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Allow use of key /c/k/id?").Kind, true));
    CHECK(!SalGitAskpassEndsSshUnreached(SalGitParsePrompt("alice@h's password: ").Kind, true));
    CHECK(!SalGitAskpassEndsSshUnreached(
        SalGitParsePrompt("The authenticity of host 'h (1.2.3.4)' can't be established.\nAre you sure you want to continue connecting (yes/no/[fingerprint])? ")
            .Kind,
        false));
    CHECK(!SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Username for 'https://h.example': ").Kind, false));
    CHECK(!SalGitAskpassEndsSshUnreached(SalGitParsePrompt("Password for 'https://alice@h.example': ").Kind, false));
    // the chain rule of the askpass: no run's Git known (0), each in a job, ssh only, outermost first
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900), Git458Anc(20, "ssh.exe", 800), Git458Anc(10, "git.exe", 500)}, 1000, 0) == 2);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(10, "git.exe", 500)}, 1000, 0) == 0);
    CHECK(SalGitSshAncestorsToEnd({Git458Anc(30, "ssh.exe", 900, true, false)}, 1000, 0) == 0);

    // round 4's leftover: a trust finding wipes its value when it goes (copies included); the struct stays an
    // aggregate (brace lists build it)
    std::vector<CSalGitTrustFinding> f = {{"credential.helper", "!f() { echo password=X; }; f", ""}};
    std::vector<CSalGitTrustFinding> g = f;
    CHECK(g.size() == 1 && g[0].Value == f[0].Value && g[0].Key == "credential.helper");
}

// review round 6: the sign-in question's wording names the server only when the question names one
static void TestGit458R6()
{
    auto wordOf = [](const char* prompt, const std::string& host, const std::string& user, bool remote = true, bool refused = false,
                     bool plain = false)
    {
        CSalGitPrompt p = SalGitParsePrompt(prompt);
        return SalGitQuestionWording(p.Kind, host, user, p.KeyFile, remote, refused, plain);
    };
    // the probe's rows G2-R5-4 / R4-V3-1: a FIDO notice and a keyboard-interactive question name no server -
    // "Sign In" / "The server asks:" (was "Sign In to The server" / "The server The server asks:")
    CSalGitQuestionWording w = wordOf("Confirm user presence for key ED25519-SK SHA256:probe", "", "");
    CHECK(w.Title == sgqtSignIn && w.Lead == sgqlAsks && !w.NotRemote);
    w = wordOf("(alice@127.0.0.1) Password: ", "", "");
    CHECK(w.Title == sgqtSignIn && w.Lead == sgqlAsks);
    // ... and with a host (a caller that knows it): "Sign In to <host>" / "The server <host> asks:"
    w = SalGitQuestionWording(gapOther, "git.example", "", "", true, false, false);
    CHECK(w.Title == sgqtSignInTo && w.Lead == sgqlAsksHost && !w.NotRemote);
    w = SalGitQuestionWording(gapOther, "evil.example", "", "", false, false, false);
    CHECK(w.NotRemote);
    // SSH password: user and host named - the sentence; one of them missing - ssh's own text
    w = wordOf("alice@127.0.0.1's password: ", "127.0.0.1", "alice");
    CHECK(w.Title == sgqtSignInTo && w.Lead == sgqlSshPassword);
    w = wordOf("@127.0.0.1's password: ", "127.0.0.1", "");
    CHECK(w.Title == sgqtSignInTo && w.Lead == sgqlAsksHost);
    w = wordOf("alice@'s password: ", "", "alice");
    CHECK(w.Title == sgqtSignIn && w.Lead == sgqlAsks && !w.NotRemote);
    w = wordOf("alice@h's password: ", "h", "alice", false);
    CHECK(w.NotRemote);
    // passphrase: its own title; the key file named - the sentence, none - ssh's own text (never "The server")
    w = wordOf("Enter passphrase for key '/c/k/id_ed25519': ", "", "");
    CHECK(w.Title == sgqtPassphrase && w.Lead == sgqlPassphrase && !w.NotRemote);
    w = SalGitQuestionWording(gapSshPassphrase, "h", "", "", false, false, false);
    CHECK(w.Title == sgqtPassphrase && w.Lead == sgqlTextOnly && !w.NotRemote);
    // host key: its own title and ssh's text (it names the host); the warning only with a host
    const char* hk = "The authenticity of host 'h (1.2.3.4)' can't be established.\nAre you sure you want to continue connecting (yes/no/[fingerprint])? ";
    w = wordOf(hk, "h", "", false);
    CHECK(w.Title == sgqtHostKey && w.Lead == sgqlTextOnly && w.NotRemote);
    w = wordOf(hk, "", "", false);
    CHECK(w.Title == sgqtHostKey && w.Lead == sgqlTextOnly && !w.NotRemote);
    // https user name / password with a host: the sentences, the warnings
    w = wordOf("Username for 'https://h.example': ", "h.example", "", false, true, true);
    CHECK(w.Title == sgqtSignInTo && w.Lead == sgqlUserName && w.NotRemote && !w.RefusedUser && w.RefusedHost && w.PlainHttp);
    w = wordOf("Password for 'https://alice@h.example': ", "h.example", "alice", true, true);
    CHECK(w.Title == sgqtSignInTo && w.Lead == sgqlPassword && w.RefusedUser && !w.RefusedHost && !w.PlainHttp);
    w = wordOf("Password for 'https://h.example': ", "h.example", "");
    CHECK(w.Lead == sgqlPasswordNoUser && !w.RefusedUser && !w.RefusedHost);
    // ... and without one (not reached: Git's text is matched to a request with a host) - no sentence of a host
    w = SalGitQuestionWording(gapUsername, "", "", "", false, true, true);
    CHECK(w.Title == sgqtSignIn && w.Lead == sgqlAsks && !w.NotRemote && !w.RefusedHost && !w.PlainHttp);
    w = SalGitQuestionWording(gapPassword, "", "alice", "", false, true, false);
    CHECK(w.Title == sgqtSignIn && w.Lead == sgqlAsks && w.RefusedUser && !w.NotRemote);
    CHECK(SalGitParsePrompt("Username for 'https://': ").Kind == gapOther);
    CHECK(SalGitParsePrompt("Password for 'cert:///c/certs/me.p12': ").Kind == gapOther);
    // the invariant: no kind puts an empty host into a sentence that names it
    for (CSalGitPromptKind k : {gapOther, gapUsername, gapPassword, gapSshPassphrase, gapSshPassword, gapSshHostKey})
        for (int u = 0; u < 2; u++)
            for (int f = 0; f < 2; f++)
            {
                w = SalGitQuestionWording(k, "", u ? "alice" : "", f ? "/c/k/id" : "", false, true, true);
                CHECK(w.Title != sgqtSignInTo);
                CHECK(w.Lead != sgqlAsksHost && w.Lead != sgqlUserName && w.Lead != sgqlPassword && w.Lead != sgqlPasswordNoUser &&
                      w.Lead != sgqlSshPassword);
                CHECK(!w.NotRemote && !w.RefusedHost && !w.PlainHttp);
            }
}

// review round 8 (review round 7's findings)
static void TestGit458R8()
{
    // SHOULD 1: an inherited SSH_ASKPASS_PROMPT is never passed to a run (ssh sets its own) - except the merge
    // tool's, which gets no askpass of the Git Client; the other variables are decided by GcEnvironment itself
    CHECK(SalGitEnvSshHintDropped("SSH_ASKPASS_PROMPT", false));
    CHECK(SalGitEnvSshHintDropped("ssh_askpass_prompt", false));
    CHECK(!SalGitEnvSshHintDropped("SSH_ASKPASS_PROMPT", true));
    CHECK(!SalGitEnvSshHintDropped("SSH_ASKPASS", false));
    CHECK(!SalGitEnvSshHintDropped("SSH_ASKPASS_REQUIRE", false));
    CHECK(!SalGitEnvSshHintDropped("DISPLAY", false));
    CHECK(!SalGitEnvSshHintDropped("SSH_ASKPASS_PROMPTX", false));
    CHECK(!SalGitEnvSshHintDropped("", false));

    // SHOULD 2: the reviewer's rows (review7 h.cpp) through the log's path, both listing forms
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto log = [](const std::string& listing, bool z)
    { return SalGitLogExcerpt(SalGitRedactConfigOutput(listing, z), 16 * 1024); };
    std::string z(1, '\0');
    struct
    {
        const char* Key;
        const char* Value;
        const char* Secret;
    } rows[] = {
        {"alias.a", "!curl -H 'X-Api-Key: SEKRET1' https://h", "SEKRET1"},
        {"alias.b", "!curl --oauth2-bearer SEKRET2 https://h", "SEKRET2"},
        {"alias.c", "!curl -H 'Cookie: session=SEKRET3' https://h", "SEKRET3"},
        {"alias.d", "!mysql -pSEKRET4 db", "SEKRET4"},
        {"alias.n", "!curl --proxy-user alice:SEKRET21 https://h", "SEKRET21"},
        {"alias.p", "!glab auth login --token SEKRET23", "SEKRET23"},
        {"alias.q", "!npm config set //registry/:_authToken SEKRET24", "SEKRET24"},
    };
    for (auto& r : rows)
    {
        CHECK(none(log(std::string(r.Key) + "\n" + r.Value + z, true), r.Secret));
        CHECK(none(log(std::string(r.Key) + "=" + r.Value + "\n", false), r.Secret));
    }
    // the other forms of the new marks
    CHECK(SalGitConfigValueMayHoldSecret("!curl --access-token X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --api-key=X"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --api-key 'X'"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --auth-token X"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --client-secret X"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool --pass X"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -H \"Api-Key: X\" https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -H 'ApiKey: X' https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -H 'Private-Token: X' https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -H 'X-Auth-Token: X' https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -H 'Authorization:Bearer X' https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!tool Bearer X"));
    CHECK(SalGitConfigValueMayHoldSecret("!npm config set //r/:_auth X"));
    CHECK(SalGitConfigValueMayHoldSecret("!npm config set _auth=X"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl -Ualice:X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!curl --proxy-user=alice:X https://h"));
    CHECK(SalGitConfigValueMayHoldSecret("!mysql -u root '-pX' db"));
    // ... and what is hidden on the safe side: a port glued to ssh's -p, a word glued to -p, an option that
    // names a token followed by another option
    CHECK(SalGitConfigValueMayHoldSecret("ssh -p2222"));
    CHECK(SalGitConfigValueMayHoldSecret("-pwd"));
    CHECK(SalGitConfigValueMayHoldSecret("!gh auth status --show-token --hostname h"));
    // controls: ordinary values stay readable
    // (review round 9, R8-S1: an editor line and an alias are hidden whole, by the key; the value rule alone
    // keeps them readable)
    CHECK(SalGitRedactConfigValue("core.editor", "code --wait") == "***");
    CHECK(SalGitRedactConfigValue("alias.lg", "log --graph -p") == "***");
    CHECK(!SalGitConfigValueMayHoldSecret("code --wait") && !SalGitConfigValueMayHoldSecret("log --graph -p"));
    CHECK(!SalGitConfigValueMayHoldSecret("log -p --stat"));
    CHECK(!SalGitConfigValueMayHoldSecret("ssh -p 22 -i ~/.ssh/id"));
    CHECK(!SalGitConfigValueMayHoldSecret("!mysql -P3306 db"));
    CHECK(!SalGitConfigValueMayHoldSecret("log --pretty=format:%h --patch"));
    CHECK(!SalGitConfigValueMayHoldSecret("!git commit --amend --author=\"$GIT_AUTHOR_NAME <x@y>\""));
    CHECK(!SalGitConfigValueMayHoldSecret("!gh auth status --show-token"));
    CHECK(!SalGitConfigValueMayHoldSecret("!curl --proxy-users alice:x"));
    CHECK(!SalGitConfigValueMayHoldSecret("!curl --proxy-user alice https://h"));
    CHECK(!SalGitConfigValueMayHoldSecret("diff --word-diff"));
    CHECK(!SalGitConfigValueMayHoldSecret("less -R"));
    CHECK(!SalGitConfigValueMayHoldSecret("!echo cookies tokens bearer"));

    // N2: only the Git Client's refusal as it writes it is a refusal; any other reply that is not an answer
    // is no usable answer (the askpass ends the asking ssh for SalGitAskpassEndsSshUnreached's kinds)
    CHECK(SalGitAskpassReplyRefused("ok=0\n"));
    CHECK(!SalGitAskpassReplyRefused(""));
    CHECK(!SalGitAskpassReplyRefused("ok=2\n"));
    CHECK(!SalGitAskpassReplyRefused("ok=\n"));
    CHECK(!SalGitAskpassReplyRefused("ok=0"));
    CHECK(!SalGitAskpassReplyRefused("garbage\n"));
    CHECK(!SalGitAskpassReplyRefused("ok=0\nx=1\n"));
    CHECK(!SalGitAskpassReplyRefused("ok=1\nanswer=x\n"));
}

// review round 9 (R8-S1): the whole value of a configuration key that holds a command or a program line is
// hidden in the command log by the key's name (SalGitConfigKeyHoldsCommand) - in a listing, a --get and a
// logged command line ("-c <key>=<value>", "config <key> <value>"); the value rule stays for other keys
static void TestGit458R9()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto log = [](const std::string& listing, bool z)
    { return SalGitLogExcerpt(SalGitRedactConfigOutput(listing, z), 16 * 1024); };
    std::string z(1, '\0');
    // the reviewer's 15 forms (h8/h.cpp) under an alias and core.sshCommand, both listing forms
    const char* forms[] = {"!docker login -u bob -p SEKRET", "!az login -u bob -p SEKRET", "!curl -H 'X-Password: SEKRET' https://h",
                           "!curl -H 'X-Secret: SEKRET' https://h", "!export AWS_SECRET_ACCESS_KEY=SEKRET; aws s3 ls",
                           "!OPENAI_API_KEY=SEKRET tool", "!export GH_PAT=SEKRET", "!curl 'https://api.example/x?api_key=SEKRET'",
                           "!curl 'https://api.example/x?key=SEKRET'", "!tool --key SEKRET", "!tool --pat SEKRET",
                           "!tool --credentials bob:SEKRET", "!smbclient //h/s -U bob%SEKRET", "!curl -u :SEKRET https://h",
                           "!openssl enc -d -k SEKRET"};
    for (const char* f : forms)
    {
        for (const char* key : {"alias.x", "core.sshCommand", "core.sshcommand"})
        {
            CHECK(log(std::string(key) + "\n" + f + z, true) == std::string(key) + "\n***" + z);
            CHECK(log(std::string(key) + "=" + f + "\n", false) == std::string(key) + "=***\n");
            CHECK(log(std::string(key) + " " + f + "\n", false) == std::string(key) + " ***\n");
            CHECK(SalGitRedactConfigValue(key, f) == "***");
        }
    }
    // every key of the list: its whole value, whatever the value
    const char* commandKeys[] = {"alias.lg", "Alias.CI", "core.sshCommand", "core.askPass", "core.editor", "sequence.editor",
                                 "core.pager", "pager.log", "core.gitProxy", "core.fsmonitor", "difftool.bc.cmd",
                                 "mergetool.kdiff3.cmd", "browser.ff.cmd", "guitool.x.cmd", "trailer.sign.command",
                                 "hook.lint.command", "credential.helper", "credential.https://h.helper",
                                 "filter.lfs.clean", "filter.lfs.smudge", "filter.lfs.process", "lfs.extension.x.clean",
                                 "lfs.customtransfer.x.args", "gpg.program", "gpg.ssh.program", "gpg.x509.program",
                                 "gpg.ssh.defaultKeyCommand", "remote.origin.receivepack", "remote.origin.uploadpack",
                                 "remote.origin.vcs", "diff.pdf.textconv", "diff.pdf.command", "diff.external",
                                 "merge.ours.driver", "sendemail.toCmd", "sendemail.sendmailCmd", "core.alternateRefsCommand",
                                 "uploadpack.packObjectsHook", "interactive.diffFilter", "http.extraHeader"};
    for (const char* k : commandKeys)
    {
        CHECK(SalGitConfigKeyMayHoldSecret(k));
        CHECK(SalGitRedactConfigValue(k, "plain words") == "***");
        CHECK(log(std::string(k) + "\nplain words" + z, true) == std::string(k) + "\n***" + z);
    }
    CHECK(SalGitConfigKeyHoldsCommand("alias.x") && SalGitConfigKeyHoldsCommand("CORE.SSHCOMMAND"));
    CHECK(!SalGitConfigKeyHoldsCommand("alias") && !SalGitConfigKeyHoldsCommand(""));
    // controls: ordinary keys stay readable (a name, a bool, an address without user-info, a path, a tool's name)
    const char* plainKeys[] = {"user.name", "core.autocrlf", "remote.origin.url", "branch.main.merge", "init.defaultBranch",
                               "include.path", "includeIf.gitdir:~/w/.path", "url.https://h/.insteadOf", "merge.tool",
                               "mergetool.bc.trustExitCode", "color.pager", "filter.lfs.required", "core.hooksPath", "diff.tool",
                               "remote.origin.fetch", "pull.rebase", "core.fsmonitorHookVersion", "gpg.format"};
    for (const char* k : plainKeys)
    {
        CHECK(!SalGitConfigKeyHoldsCommand(k));
        CHECK(!SalGitConfigKeyMayHoldSecret(k));
        CHECK(SalGitRedactConfigValue(k, "plain words") == "plain words");
    }
    std::string plain = "user.name\nAlice" + z + "core.autocrlf\ntrue" + z + "remote.origin.url\nhttps://h/x.git" + z +
                        "branch.main.merge\nrefs/heads/main" + z + "init.defaultbranch\nmain" + z;
    CHECK(log(plain, true) == plain);
    CHECK(log("user.name=Alice\ncore.autocrlf=true\nremote.origin.url=https://h/x.git\nbranch.main.merge=refs/heads/main\n"
              "init.defaultbranch=main\nalias.x=!docker login -p S\n",
              false) == "user.name=Alice\ncore.autocrlf=true\nremote.origin.url=https://h/x.git\nbranch.main.merge=refs/heads/main\n"
                        "init.defaultbranch=main\nalias.x=***\n");
    // the line form: a hidden value that goes on over more lines is hidden on each of them, up to the next key
    CHECK(log("alias.x=!f() {\ndocker login -u bob -p SEKRET; }; f\nuser.name=a\n", false) == "alias.x=***\n***\nuser.name=a\n");
    // (review round 10: the "key value" form named - after a hidden value an entry with an unknown separator needs '=')
    CHECK(SalGitLogExcerpt(SalGitRedactConfigOutput("alias.x !f() {\r\ntool --pat SEKRET\r\n}; f\r\ncore.bare false\r\n", false, ' '),
                           16 * 1024) == "alias.x ***\r\n***\r\n***\r\ncore.bare false\r\n");
    // (review round 10: the value's '{' closed - an unclosed one hides the rest of the listing)
    CHECK(log("alias.x=!f() {\n\nx SEKRET; }\nremote.origin.url=https://h/x\n", false) == "alias.x=***\n\n***\nremote.origin.url=https://h/x\n");
    CHECK(log("global\tfile:C:/u/.gitconfig\talias.x=S1\nglobal\tfile:C:/u/.gitconfig\tuser.name=a\n", false) ==
          "global\tfile:C:/u/.gitconfig\talias.x=***\nglobal\tfile:C:/u/.gitconfig\tuser.name=a\n");
    // (a line after a readable value stays as it is)
    CHECK(log("user.name=a\nsecond line\ncore.bare=false\n", false) == "user.name=a\nsecond line\ncore.bare=false\n");
    // (the second line of defence for other keys: an address's user-info, a secret value)
    CHECK(none(log("remote.origin.url\nhttps://bob:SEKRET@h/x.git" + z, true), "SEKRET"));
    CHECK(none(log("foo.bar\n!curl -H 'Authorization: Bearer SEKRET'" + z, true), "SEKRET"));

    // a logged command line: "-c <key>=<value>" before the command and "config <key> <value>"
    using V = std::vector<std::string>;
    CHECK(SalGitRedactConfigArgs(V{"-c", "alias.x=!docker login -u bob -p SEKRET", "x"}) == V({"-c", "alias.x=***", "x"}));
    CHECK(SalGitRedactConfigArgs(V{"-c", "core.sshCommand=sshpass -p SEKRET ssh", "fetch"}) ==
          V({"-c", "core.sshCommand=***", "fetch"}));
    CHECK(SalGitRedactConfigArgs(V{"--no-pager", "-C", "d", "-c", "a=b", "-c", "core.editor=vim -c x", "commit"}) ==
          V({"--no-pager", "-C", "d", "-c", "a=b", "-c", "core.editor=***", "commit"}));
    CHECK(SalGitRedactConfigArgs(V{"-c", "http.extraHeader=Authorization: Bearer SEKRET", "fetch"}) ==
          V({"-c", "http.extraHeader=***", "fetch"}));
    CHECK(SalGitRedactConfigArgs(V{"-c", "foo.bar=--token SEKRET", "fetch"}) == V({"-c", "foo.bar=***", "fetch"}));
    CHECK(SalGitRedactConfigArgs(V{"config", "alias.x", "!tool --pat SEKRET"}) == V({"config", "alias.x", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"config", "set", "core.sshCommand", "ssh -i k"}) == V({"config", "set", "core.sshCommand", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"config", "--global", "--add", "alias.y", "x"}) == V({"config", "--global", "--add", "alias.y", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"config", "--file", "f", "--replace-all", "credential.helper", "manager"}) ==
          V({"config", "--file", "f", "--replace-all", "credential.helper", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"-c", "x=y", "config", "--end-of-options", "alias.z", "S"}) ==
          V({"-c", "x=y", "config", "--end-of-options", "alias.z", "***"}));
    // controls: readable arguments stay as they are
    V keep[] = {{"-c", "submodule.recurse=false", "rebase", "--abort"},
                {"-c", "credential.helper=", "fetch"},
                {"-c", "core.autocrlf=true", "status"},
                {"config", "--global", "user.name", "Alice Example"},
                {"config", "--global", "--add", "safe.directory", "C:/w/repo"},
                {"config", "--get-all", "--end-of-options", "remote.origin.fetch"},
                {"config", "--type=bool", "--get", "mergetool.keepTemporaries"},
                {"config", "-z", "--get-regexp", "^core\\.(sshcommand|askpass)$"},
                {"switch", "-c", "alias.x=y"},
                {"log", "--format=%H", "-c", "core.editor=x"},
                {}};
    for (const V& v : keep)
        CHECK(SalGitRedactConfigArgs(v) == v);
}

// 458 review round 10: the keys whose value Git runs (the whole list of Git 2.51.1's key list and
// documentation, fix-log Round 10), the secret names' variants (N1), the line form's continuation of a hidden
// value (N2), the command line forms (N3), the config read forms of Git 2.46 (N4)
static void TestGit458R10()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    std::string z(1, '\0');
    auto bothHidden = [&](const char* key, const char* value)
    {
        CHECK(SalGitRedactConfigOutput(std::string(key) + "\n" + value + z, true) == std::string(key) + "\n***" + z);
        CHECK(SalGitRedactConfigOutput(std::string(key) + "=" + value + "\n", false) == std::string(key) + "=***\n");
        CHECK(SalGitRedactConfigOutput(std::string(key) + "=" + value + "\n", false, '=') == std::string(key) + "=***\n");
        CHECK(SalGitRedactConfigOutput(std::string(key) + " " + value + "\n", false, ' ') == std::string(key) + " ***\n");
        CHECK(SalGitRedactConfigValue(key, value) == "***");
    };
    // 1: every key whose value Git runs - one row each (fix-log Round 10 maps each to its rule)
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
    {
        CHECK(SalGitConfigKeyMayHoldSecret(k));
        bothHidden(k, "tool -x SEKC");
    }
    for (const char* k : {"submodule.lib.update", "imap.tunnel", "instaweb.httpd", "sendemail.smtpServer", "sendemail.smtpServerOption",
                          "browser.ff.path", "difftool.bc.path", "mergetool.bc.path", "man.w3m.path", "lfs.customtransfer.x.path",
                          "svn.authorsProg", "IMAP.Tunnel", "Submodule.Lib.Update"})
        CHECK(SalGitConfigKeyHoldsCommand(k)); // (the keys this round adds)
    // 2: secret names - "key", "auth", "credential(s)", "cookie(s)", "session", the '-' / '_' forms, any case
    const char* secretKeys[] = {"openai.key", "foo.KEY", "foo.accessKey", "foo.access-key", "foo.access_key", "foo.secretKey",
                                "foo.apiKey", "foo.api-key", "foo.api_key", "foo.privateKey", "foo.private-key", "foo.clientSecret",
                                "foo.client-secret", "foo.client_secret", "foo.auth", "foo.basicAuth", "foo.oauth",
                                "foo.credentials", "foo.credential", "foo.password", "foo.pass", "foo.pwd", "foo.passphrase",
                                "foo.cookie", "foo.cookies", "foo.session", "foo.sessionId", "foo.session-id", "foo.token",
                                "foo.accessToken", "foo.authorization", "foo.bearer", "user.signingKey", "sendemail.smtpPass",
                                "sendemail.smtpAuth", "x.https://h/.key"};
    for (const char* k : secretKeys)
    {
        CHECK(SalGitConfigKeyMayHoldSecret(k));
        bothHidden(k, "SEKS");
    }
    // controls: readable keys (a name, an address, a bool, a path Git reads, a tool's name, a cookie file)
    const char* plain[][2] = {{"user.name", "Alice Example"}, {"user.email", "alice@example.com"}, {"core.autocrlf", "true"}, {"remote.origin.url", "https://h/x.git"}, {"branch.main.merge", "refs/heads/main"}, {"init.defaultBranch", "main"}, {"http.sslVerify", "true"}, {"include.path", "a.inc"}, {"includeIf.gitdir:~/w/.path", "w.inc"}, {"core.hooksPath", ".githooks"}, {"merge.tool", "bc"}, {"diff.tool", "bc"}, {"man.viewer", "w3m"}, {"web.browser", "firefox"}, {"instaweb.browser", "firefox"}, {"color.pager", "true"}, {"http.cookieFile", "c.txt"}, {"http.minSessions", "1"}, {"gpg.format", "ssh"}, {"ssh.variant", "plink"}, {"core.fsmonitorHookVersion", "2"}, {"sendemail.smtpServerPort", "587"}, {"sendemail.smtpUser", "alice"}, {"submodule.lib.url", "https://h/lib.git"}, {"diff.patience", "true"}, {"merge.ours.name", "keep ours"}, {"core.keyword", "x"}};
    for (auto& p : plain)
    {
        CHECK(!SalGitConfigKeyMayHoldSecret(p[0]));
        CHECK(SalGitRedactConfigValue(p[0], p[1]) == p[1]);
        std::string l = std::string(p[0]) + "=" + p[1] + "\n";
        CHECK(SalGitRedactConfigOutput(l, false, '=') == l);
    }
    CHECK(SalGitRedactConfigValue("remote.origin.url", "https://bob:SEKU@h/x") == "https://bob:SEKU@h/x"); // (SalGitRedact's)
    CHECK(none(SalGitRedact(SalGitRedactConfigOutput("remote.origin.url=https://bob:SEKU@h/x\n", false, '=')), "SEKU"));

    // 3: the line form - a hidden value goes on while its shell text is open, the next entry needs the separator
    auto line = [](const std::string& out, char sep)
    { return SalGitRedactConfigOutput(out, false, sep); };
    CHECK(line("alias.x=!f() {\nfoo.bar -u bob -p S\n}; f\nuser.name=Alice\n", 0) == "alias.x=***\n***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!f() {\nfoo.bar=-p S\n}; f\nuser.name=Alice\n", '=') == "alias.x=***\n***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!sh -c 'echo\nfoo.bar=-p S'\nuser.name=Alice\n", '=') == "alias.x=***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!sh -c \"echo \\\" \nfoo.bar=-p S\"\nuser.name=Alice\n", '=') == "alias.x=***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!tool \\\nfoo.bar=-p S\nuser.name=Alice\n", '=') == "alias.x=***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!echo a # it's\nuser.name=Alice\n", '=') == "alias.x=***\nuser.name=Alice\n"); // (a comment)
    CHECK(line("alias.x=!echo a\nfoo.bar -u bob -p S\nuser.name=Alice\n", '=') == "alias.x=***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x=!echo a\nfoo.bar -u bob -p S\nuser.name=Alice\n", 0) == "alias.x=***\n***\nuser.name=Alice\n");
    CHECK(line("alias.x !f() {\nfoo.bar -p S\n}; f\nuser.name Alice\n", ' ') == "alias.x ***\n***\n***\nuser.name Alice\n");
    CHECK(line("alias.x !echo a\nuser.name Alice\n", ' ') == "alias.x ***\nuser.name Alice\n");
    CHECK(line("alias.x=!f() {\r\nfoo.bar=S\r\n}; f\r\nuser.name=Alice\r\n", '=') == "alias.x=***\r\n***\r\n***\r\nuser.name=Alice\r\n");
    // (the safe side: an odd quote in a hidden value hides the rest of the listing; the limit: a closed value's next
    // line that looks like an entry is read as one)
    CHECK(line("foo.password=pa'ss\nuser.name=Alice\n", '=') == "foo.password=***\n***\n");
    CHECK(line("alias.x=!echo a\nfoo.bar=b\n", '=') == "alias.x=***\nfoo.bar=b\n");
    // (a subsection that holds the separator: the key that holds a command or a secret ends at a later one)
    CHECK(line("diff.my drv.textconv=cmd -p S\nuser.name=Alice\n", '=') == "diff.my drv.textconv=***\nuser.name=Alice\n");
    CHECK(line("diff.my drv.textconv cmd -p S\nuser.name Alice\n", ' ') == "diff.my drv.textconv ***\nuser.name Alice\n");
    CHECK(line("filter.a=b.process=cmd -p S\n", '=') == "filter.a=b.process=***\n");
    CHECK(line("diff.my drv.binary=true\n", '=') == "diff.my drv.binary=true\n");
    CHECK(line("user.name=John Doe.token x\n", '=') == "user.name=John Doe.token x\n");
    CHECK(line("local\tfile:.git/config\tdiff.my drv.textconv=cmd S\n", '=') == "local\tfile:.git/config\tdiff.my drv.textconv=***\n");

    // 4: command lines
    using V = std::vector<std::string>;
    CHECK(SalGitRedactConfigArgs(V{"clone", "-c", "alias.x=!docker login -p S", "u"}) == V({"clone", "-c", "alias.x=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "--config", "core.sshCommand=plink -i S", "u"}) ==
          V({"clone", "--config", "core.sshCommand=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "--config=alias.x=!t S", "u"}) == V({"clone", "--config=alias.x=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "-calias.x=!t S", "u"}) == V({"clone", "-calias.x=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "--progress", "-c", "foo.key=S", "--", "u", "d"}) ==
          V({"clone", "--progress", "-c", "foo.key=***", "--", "u", "d"}));
    CHECK(SalGitRedactConfigArgs(V{"-cimap.pass=S", "fetch"}) == V({"-cimap.pass=***", "fetch"}));
    CHECK(SalGitRedactConfigArgs(V{"-c", "alias.x=S", "clone", "-c", "core.editor=S", "u"}) ==
          V({"-c", "alias.x=***", "clone", "-c", "core.editor=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "--upload-pack", "t S", "u"}) == V({"clone", "--upload-pack", "***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "--upload-pack=t S", "u"}) == V({"clone", "--upload-pack=***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"clone", "-u", "t S", "u"}) == V({"clone", "-u", "***", "u"}));
    CHECK(SalGitRedactConfigArgs(V{"fetch", "--upload-pack=t S", "o"}) == V({"fetch", "--upload-pack=***", "o"}));
    CHECK(SalGitRedactConfigArgs(V{"ls-remote", "--upload-pack", "t S", "o"}) == V({"ls-remote", "--upload-pack", "***", "o"}));
    CHECK(SalGitRedactConfigArgs(V{"push", "--receive-pack=t S", "o"}) == V({"push", "--receive-pack=***", "o"}));
    CHECK(SalGitRedactConfigArgs(V{"push", "--exec", "t S", "o"}) == V({"push", "--exec", "***", "o"}));
    CHECK(SalGitRedactConfigArgs(V{"archive", "--exec=t S", "HEAD"}) == V({"archive", "--exec=***", "HEAD"}));
    CHECK(SalGitRedactConfigArgs(V{"rebase", "-x", "make S", "main"}) == V({"rebase", "-x", "***", "main"}));
    CHECK(SalGitRedactConfigArgs(V{"rebase", "--exec=make S"}) == V({"rebase", "--exec=***"}));
    CHECK(SalGitRedactConfigArgs(V{"rebase", "-xmake S"}) == V({"rebase", "-x***"}));
    CHECK(SalGitRedactConfigArgs(V{"difftool", "-x", "t S"}) == V({"difftool", "-x", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"difftool", "--extcmd=t S"}) == V({"difftool", "--extcmd=***"}));
    CHECK(SalGitRedactConfigArgs(V{"filter-branch", "--tree-filter", "rm S", "HEAD"}) ==
          V({"filter-branch", "--tree-filter", "***", "HEAD"}));
    CHECK(SalGitRedactConfigArgs(V{"submodule", "foreach", "docker login -p S"}) == V({"submodule", "foreach", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"submodule", "--quiet", "foreach", "--recursive", "echo", "S"}) ==
          V({"submodule", "--quiet", "foreach", "--recursive", "***", "***"}));
    CHECK(SalGitRedactConfigArgs(V{"bisect", "run", "sh", "-c", "S"}) == V({"bisect", "run", "***", "***", "***"}));
    V keep[] = {{"clone", "--progress", "--", "https://h/x.git", "C:/w/x"},
                {"clone", "-c", "core.autocrlf=true", "u"},
                {"--config-env", "core.sshCommand=GIT_SSH_X", "fetch"},
                {"--config-env=core.sshCommand=GIT_SSH_X", "fetch"},
                {"fetch", "-u", "origin"},
                {"fetch", "--all", "--quiet"},
                {"rebase", "--continue"},
                {"rebase", "-i", "main"},
                {"submodule", "update", "--init", "--recursive"},
                {"bisect", "start"},
                {"switch", "-c", "alias.x=y"},
                {"log", "-x", "--format=%H"},
                {"push", "--", "--exec"},
                {}};
    for (const V& v : keep)
        CHECK(SalGitRedactConfigArgs(v) == v);
    CHECK(SalGitOptionTakesCommand("filter-branch", "--index-filter") && SalGitOptionTakesCommand("filter-branch", "--msg-filter"));
    CHECK(!SalGitOptionTakesCommand("filter-branch", "--prune-empty") && !SalGitOptionTakesCommand("log", "-x") &&
          !SalGitOptionTakesCommand("fetch", "-u") && !SalGitOptionTakesCommand("rev-list", "--filter"));
    CHECK(SalGitCommandIndex(V{"-c", "a=b", "-C", "d", "--no-pager", "config"}) == 5);
    CHECK(SalGitCommandIndex(V{"--config-env", "a=B", "--git-dir=x", "fetch"}) == 3 && SalGitCommandIndex(V{}) == 0);

    // 5: the config read forms - the classic options and Git 2.46's subcommands
    auto cls = [](V a)
    { return SalGitClassifyConfigArgs(a); };
    SalGitConfigRead c = cls({"config", "list"});
    CHECK(c.Config && c.Listing == '=' && !c.Z && !c.NamesOnly && !c.UnknownKeys && c.Key.empty());
    c = cls({"config", "--list"});
    CHECK(c.Listing == '=' && cls({"config", "-l", "-z"}).Listing == '=' && cls({"config", "-l", "-z"}).Z);
    c = cls({"config", "list", "--show-origin", "--show-scope", "-z", "--includes"});
    CHECK(c.Listing == '=' && c.Z);
    CHECK(cls({"config", "list", "--name-only"}).NamesOnly && cls({"config", "--get-regexp", "--name-only", "^a"}).NamesOnly);
    c = cls({"config", "--get-regexp", "^alias\\."});
    CHECK(c.Listing == ' ' && c.Key == "^alias\\.");
    c = cls({"config", "get", "--regexp", "^alias\\."});
    CHECK(c.Listing == 0 && c.UnknownKeys);
    c = cls({"config", "get", "--all", "--regexp", "--show-names", "^alias\\."});
    CHECK(c.Listing == ' ' && !c.UnknownKeys);
    c = cls({"config", "get", "--show-names", "user.name"});
    CHECK(c.Listing == ' ' && c.Key == "user.name");
    c = cls({"config", "get", "--all", "user.name"});
    CHECK(c.Listing == 0 && !c.UnknownKeys && c.Key == "user.name" && !c.SecretKey);
    c = cls({"config", "get", "alias.x"});
    CHECK(c.Listing == 0 && c.Key == "alias.x" && c.SecretKey);
    CHECK(cls({"config", "get", "--url=https://h/x", "http"}).Listing == ' ');
    CHECK(cls({"config", "get", "--url", "https://h/x", "http"}).Listing == ' ');
    c = cls({"config", "get", "--url=https://h/x", "http.extraheader"});
    CHECK(c.Listing == 0 && c.SecretKey);
    CHECK(cls({"config", "--get-urlmatch", "http", "https://h/x"}).Listing == ' ');
    CHECK(cls({"config", "--get-urlmatch", "http.sslverify", "https://h/x"}).Listing == 0);
    c = cls({"config", "--type=bool", "--get", "mergetool.keepTemporaries"});
    CHECK(c.Listing == 0 && c.Key == "mergetool.keepTemporaries" && !c.SecretKey);
    c = cls({"config", "--file", "list", "--get", "user.name"});
    CHECK(c.Listing == 0 && c.Key == "user.name"); // (an option's value is no subcommand)
    c = cls({"config", "--get-all", "--end-of-options", "remote.origin.fetch"});
    CHECK(c.Key == "remote.origin.fetch" && c.Listing == 0);
    CHECK(cls({"-c", "a=b", "config", "list"}).Listing == '=' && !cls({"fetch", "--all"}).Config && !cls({}).Config);
    // ... and what the log keeps of each
    auto log = [](V a, const std::string& out)
    { return SalGitConfigLogOutput(a, out); };
    std::string list = "user.name=Alice\nalias.x=!docker login -p S\n";
    CHECK(log({"config", "list"}, list) == "user.name=Alice\nalias.x=***\n");
    CHECK(log({"config", "--list"}, list) == "user.name=Alice\nalias.x=***\n");
    CHECK(log({"config", "list", "-z"}, "user.name\nAlice" + z + "alias.x\n!t S" + z) == "user.name\nAlice" + z + "alias.x\n***" + z);
    CHECK(log({"config", "list", "--show-origin"}, "file:c\tuser.name=Alice\nfile:c\talias.x=!t S\n") ==
          "file:c\tuser.name=Alice\nfile:c\talias.x=***\n");
    CHECK(log({"config", "get", "--regexp", "^alias\\."}, "!t S\n\nlog\n") == "***\n\n***\n");
    CHECK(log({"config", "get", "--regexp", "--show-names", "^alias\\."}, "alias.x !t S\n") == "alias.x ***\n");
    CHECK(log({"config", "get", "--all", "openai.key"}, "S\n") == "***");
    CHECK(log({"config", "get", "user.name"}, "Alice\n") == "Alice\n");
    CHECK(log({"config", "--get", "user.name"}, "Alice\n") == "Alice\n");
    CHECK(log({"config", "get", "--url=https://h/x", "http"}, "http.extraheader Authorization: Basic S\nhttp.sslverify true\n") ==
          "http.extraheader ***\nhttp.sslverify true\n");
    CHECK(log({"config", "--get-urlmatch", "foo", "https://h/x"}, "foo.key S\nfoo.name bob\n") == "foo.key ***\nfoo.name bob\n");
    CHECK(log({"config", "--get-urlmatch", "foo.key", "https://h/x"}, "S\n") == "***");
    CHECK(log({"config", "list", "--name-only"}, "user.name\nalias.x\n") == "user.name\nalias.x\n");
    CHECK(log({"config", "--get", "http.proxy"}, "bob:S@proxy:8080\n") == "***@proxy:8080\n");
    CHECK(log({"fetch"}, "x S") == "x S" && log({"config", "list"}, "") == "");
}

// 458 review round 11: (S1) Git's and the shell's echoes of a configured command in Git's error output - the
// lines measured with Git 2.51.1 (probe/r11/measured.log); (N1) config's --default / --value / --comment;
// (N2) the config log with Git's options before "config"; (4) short option clusters
static void TestGit458R11()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    // S1: each measured stderr text - the log, the message and the progress window keep no secret
    auto window = [](const std::string& err)
    {
        CSalGitOutputBuffer b;
        for (size_t p = 0; p < err.size();)
        {
            size_t e = err.find_first_of("\r\n", p);
            size_t stop = e == std::string::npos ? err.size() : e;
            b.Add(err.substr(p, stop - p), e != std::string::npos && err[e] == '\r', true);
            p = e == std::string::npos ? err.size() : e + 1;
        }
        return b.Text();
    };
    auto hidden = [&](const std::string& err, const char* secret)
    {
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        CHECK(none(window(err), secret));
    };
    const std::string fatalUser = "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n";
    const std::string fatalSsh = "fatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\n"
                                 "and the repository exists.\n";
    // credential.helper with a syntax error (the reviewer's rows: bash echoes $0 = the command and quotes it)
    std::string e1 = "f() { echo username=bob; echo password=SEK01; ; f get: -c: line 1: syntax error near unexpected token `;'\n"
                     "f() { echo username=bob; echo password=SEK01; ; f get: -c: line 1: `f() { echo username=bob; echo password=SEK01; ; f get'\n" +
                     fatalUser;
    CHECK(SalGitRedact(e1) == "***: -c: line 1: syntax error near unexpected token ***\n***: -c: line 1: ***\n" + fatalUser);
    hidden(e1, "SEK01");
    hidden("f() { curl -u bob:SEK02 https://x; }; f; ) get: -c: line 1: syntax error near unexpected token `)'\n"
           "f() { curl -u bob:SEK02 https://x; }; f; ) get: -c: line 1: `f() { curl -u bob:SEK02 https://x; }; f; ) get'\n" +
               fatalUser,
           "SEK02");
    std::string e3 = "nonexistent-tool --password SEK03 get: line 1: nonexistent-tool: command not found\n" + fatalUser;
    CHECK(SalGitRedact(e3) == "***: line 1: ***: command not found\n" + fatalUser);
    hidden(e3, "SEK03");
    std::string e5 = "fatal: credential helper '!f() { echo quit=1; }; f --token SEK05' told us to quit\n";
    CHECK(SalGitRedact(e5) == "fatal: credential helper '***' told us to quit\n");
    hidden(e5, "SEK05");
    // a command of several lines: bash prints it whole as $0 - its earlier lines come before the marker's line
    std::string e6 = "f() { echo username=bob\necho password=SEK06; ; }; f get: -c: line 2: syntax error near unexpected token `;'\n"
                     "f() { echo username=bob\necho password=SEK06; ; }; f get: -c: line 2: `echo password=SEK06; ; }; f get'\n" +
                     fatalUser;
    CHECK(SalGitRedact(e6) == "***\n***: -c: line 2: syntax error near unexpected token ***\n***\n***: -c: line 2: ***\n" + fatalUser);
    hidden(e6, "SEK06");
    hidden("f() { echo SEK26\n; }; f: -c: line 2: syntax error near unexpected token `;'\nf() { echo SEK26\n; }; f: -c: line 2: `; }; f \"$@\"'\n" +
               fatalSsh,
           "SEK26");
    std::string e7 = "echo \"unterminated SEK07 get: -c: line 1: unexpected EOF while looking for matching `\"'\n" + fatalUser;
    CHECK(SalGitRedact(e7) == "***: -c: line 1: unexpected EOF while looking for matching ***\n" + fatalUser);
    hidden(e7, "SEK07");
    hidden("C:/Program Files/Git/nonexistent/dir/tool --pw SEK10 get: line 1: C:/Program: No such file or directory\n" + fatalUser, "SEK10");
    hidden("f() { echo username=bob; echo password=SEK11; }; f > /nonexistent/x get: line 1: /nonexistent/x: No such file or directory\n" +
               fatalUser,
           "SEK11");
    std::string e12 = "f() { ${SEK12; }; f get: -c: line 2: syntax error: unexpected end of file\n" + fatalUser;
    CHECK(SalGitRedact(e12) == "***: -c: line 2: syntax error: unexpected end of file\n" + fatalUser);
    // core.sshCommand / GIT_SSH_COMMAND / a ProxyCommand inside it
    std::string e21 = "sshpass -p SEK21 ssh (: -c: line 1: syntax error near unexpected token `('\n"
                      "sshpass -p SEK21 ssh (: -c: line 1: `sshpass -p SEK21 ssh ( \"$@\"'\n" +
                      fatalSsh;
    CHECK(SalGitRedact(e21) == "***: -c: line 1: syntax error near unexpected token ***\n***: -c: line 1: ***\n" + fatalSsh);
    hidden(e21, "SEK21");
    hidden("sshpass -p SECRETZ ssh ( -o x: -c: line 1: syntax error near unexpected token `('\n", "SECRETZ"); // (the reviewer's)
    hidden("nonexistent-ssh -pw SEK22: line 1: nonexistent-ssh: command not found\n" + fatalSsh, "SEK22");
    hidden("C:/Program Files/Git/nonexistent/plink -pw SEK23: line 1: C:/Program: No such file or directory\n" + fatalSsh, "SEK23");
    hidden("/usr/bin/bash: -c: line 1: syntax error near unexpected token `('\n/usr/bin/bash: -c: line 1: `exec echo SEK24 ('\n"
           "Connection closed by UNKNOWN port 65535\n" +
               fatalSsh,
           "SEK24");
    hidden("plink -pw SEK25 -batch: line 1: plink: command not found\n" + fatalSsh, "SEK25");
    // Git's own messages that name the command
    std::string e28 = "error: cannot spawn nonexistent-proxy --pw SEK28: No such file or directory\nfatal: cannot start proxy nonexistent-proxy --pw SEK28\n";
    CHECK(SalGitRedact(e28) == "error: cannot spawn ***: No such file or directory\nfatal: cannot start proxy ***\n");
    hidden(e28, "SEK28");
    std::string e31 = "nonexistent-clean --pw SEK31: line 1: nonexistent-clean: command not found\n"
                      "error: external filter 'nonexistent-clean --pw SEK31' failed 127\nerror: external filter 'nonexistent-clean --pw SEK31' failed\n";
    CHECK(SalGitRedact(e31) ==
          "***: line 1: ***: command not found\nerror: external filter '***' failed 127\nerror: external filter '***' failed\n");
    hidden(e31, "SEK31");
    hidden("sed -e s/SEK32/x/ (: -c: line 1: syntax error near unexpected token `('\nsed -e s/SEK32/x/ (: -c: line 1: `sed -e s/SEK32/x/ ('\n"
           "error: external filter 'sed -e s/SEK32/x/ (' failed 2\nerror: external filter 'sed -e s/SEK32/x/ (' failed\n",
           "SEK32");
    std::string e33 = "fatal: a.t: clean filter 'sek' failed\n"; // (the driver's name: readable)
    CHECK(SalGitRedact(e33) == e33);
    hidden("nonexistent-proc --pw SEK34: line 1: nonexistent-proc: command not found\nfatal: the remote end hung up unexpectedly\n", "SEK34");
    hidden("cat SEK38 (: -c: line 1: syntax error near unexpected token `('\ncat SEK38 (: -c: line 1: `cat SEK38 ( \"$@\"'\n"
           "fatal: unable to read files to diff\n",
           "SEK38");
    std::string e41 = "error: cannot spawn nonexistent-gpg --passphrase SEK41: No such file or directory\nerror: gpg failed to sign the data:\n"
                      "(no gpg output)\nfatal: failed to write commit object\n";
    CHECK(SalGitRedact(e41) == "error: cannot spawn ***: No such file or directory\nerror: gpg failed to sign the data:\n(no gpg output)\n"
                               "fatal: failed to write commit object\n");
    hidden(e41, "SEK41");
    std::string e44 = "nonexistent-ed --pw SEK44: line 1: nonexistent-ed: command not found\n"
                      "error: there was a problem with the editor 'nonexistent-ed --pw SEK44'\nPlease supply the message using either -m or -F option.\n";
    CHECK(SalGitRedact(e44) == "***: line 1: ***: command not found\nerror: there was a problem with the editor '***'\n"
                               "Please supply the message using either -m or -F option.\n");
    hidden(e44, "SEK44");
    std::string e49 = "nonexistent-tr --pw SEK49: line 1: nonexistent-tr: command not found\nerror: running trailer command 'nonexistent-tr --pw SEK49' failed\n";
    CHECK(SalGitRedact(e49) == "***: line 1: ***: command not found\nerror: running trailer command '***' failed\n");
    hidden("nonexistent-md --pw SEK52 .merge_file_Yw21vR .merge_file_7XDeCO .merge_file_LgJfBu: line 1: nonexistent-md: command not found\n",
           "SEK52");
    std::string e53 = "nonexistent-su --pw SEK53: line 1: nonexistent-su: command not found\n"
                      "fatal: Execution of 'nonexistent-su --pw SEK53 97594b233f9b9fbae855000e8c6abfe524a3b8bd' failed in submodule path 'lib'\n";
    CHECK(SalGitRedact(e53) == "***: line 1: ***: command not found\nfatal: Execution of '***' failed in submodule path 'lib'\n");
    hidden(e53, "SEK53");
    hidden("path='lib'; nonexistent-fe --pw SEK55: line 1: nonexistent-fe: command not found\nfatal: run_command returned non-zero status for lib\n.\n",
           "SEK55");
    hidden("nonexistent-up --pw SEK57 'C:/work/sub': line 1: nonexistent-up: command not found\n" + fatalSsh, "SEK57");
    std::string e60 = "Rebasing (2/2)\rExecuting: nonexistent-rx --pw SEK60\nnonexistent-rx --pw SEK60: line 1: nonexistent-rx: command not found\n"
                      "warning: execution failed: nonexistent-rx --pw SEK60\nYou can fix the problem, and then run\n";
    // (458 review round 16, the final rule: "Executing: " is no line of Git's unambiguous form - hidden before the echo)
    CHECK(SalGitRedact(e60) == "Rebasing (2/2)\r***\n***: line 1: ***: command not found\nwarning: execution failed: ***\n"
                               "You can fix the problem, and then run\n");
    hidden(e60, "SEK60");
    // a quoted command that goes on over lines: hidden to the text that ends it
    std::string e62 = "fatal: credential helper '!f() {\necho quit=1; }; f --token SEK62' told us to quit\n";
    CHECK(SalGitRedact(e62) == "fatal: credential helper '***\n***' told us to quit\n");
    hidden(e62, "SEK62");
    std::string e64 = "environment: line 2: nonexistent-cl: command not found\nerror: external filter 'f() { echo SEK64\nnonexistent-cl; }; f' failed 127\n"
                      "error: external filter 'f() { echo SEK64\nnonexistent-cl; }; f' failed\n";
    CHECK(SalGitRedact(e64) == "***: line 2: ***: command not found\nerror: external filter '***\n***' failed 127\nerror: external filter '***\n***' failed\n");
    hidden(e64, "SEK64");
    // idempotent (SalGitRunMessage redacts twice)
    for (const std::string& t : {e1, e6, e28, e44, e53, e60, e62, e64})
        CHECK(SalGitRedact(SalGitRedact(t)) == SalGitRedact(t));
    // the progress window: a quoted command over two pieces, the earlier line of a command of several lines
    {
        CSalGitOutputBuffer b;
        b.Add("fatal: credential helper '!f() {", false, true);
        b.Add("echo quit=1; }; f --token SEK62' told us to quit", false, true);
        CHECK(b.Text() == "fatal: credential helper '***\r\n***' told us to quit");
        CSalGitOutputBuffer c;
        c.Add("Cloning into 'x'...", false, true);
        c.Add("f() { echo SEK26", false, true);
        c.Add("; }; f: -c: line 2: syntax error near unexpected token `;'", false, true);
        CHECK(c.Text() == "***\r\n***\r\n***: -c: line 2: syntax error near unexpected token ***"); // (458 review round 16, the final rule: "Cloning into " too)
    }
    // controls: ordinary Git errors and a script file's own error stay as Git wrote them
    for (const char* t : {"fatal: repository 'https://h/x/' not found\n", "error: failed to push some refs to 'https://h/x'\n",
                          "Permission denied (publickey).\nfatal: Could not read from remote repository.\n",
                          "fatal: unable to access 'https://nonexistent.invalid/x/': Could not resolve host: nonexistent.invalid\n",
                          "fatal: unable to access 'http://127.0.0.1:1/x/': Failed to connect to 127.0.0.1 port 1 after 2069 ms: Could not "
                          "connect to server\n",
                          ".git/hooks/pre-commit: line 2: nonexistent-lint: command not found\n",
                          "C:/work/cred-script.sh: line 2: nonexistent-cred-tool: command not found\n",
                          " ! [rejected]        main -> main (fetch first)\nhint: Updates were rejected because the remote contains work that you do not\n",
                          "Auto-merging a.txt\nCONFLICT (content): Merge conflict in a.txt\nAutomatic merge failed; fix conflicts and then commit the result.\n",
                          "error: Your local changes to the following files would be overwritten by checkout:\n\ta.txt\nAborting\n",
                          "fatal: pathspec 'nonexistent-file' did not match any files\n",
                          "fatal: not a git repository (or any of the parent directories): .git\n",
                          "fatal: refusing to merge unrelated histories\n", "fatal: a.t: clean filter 'sek' failed\n",
                          "Receiving objects: 100% (3/3), done.\nResolving deltas:  50% (1/2)\r", "fatal: bad config line 1 in file .git/config\n"})
        CHECK(SalGitRedact(t) == t);
    CHECK(SalGitRedact("error: cannot spawn nonexistentssh: No such file or directory\n") ==
          "error: cannot spawn ***: No such file or directory\n"); // (a one-word program: hidden too, the safe side)
    // a shell's own name as $0 is no script file: what follows is the command's ("bash -c <command>")
    CHECK(SalGitRedact("/usr/bin/bash: line 1: SEKB: command not found\n") == "***: line 1: ***: command not found\n");
    CHECK(SalGitRedact("bash: line 1: SEKB: command not found\n") == "***: line 1: ***: command not found\n");
    // dash / ash's form "<$0>: <n>: <message>" (not Git for Windows' bash - before a known kind only)
    CHECK(SalGitRedact("sshpass -p SEKD ssh: 1: sshpass: not found\n") == "***: 1: ***: not found\n");
    CHECK(SalGitRedact("f() { echo SEKD; ; }: 1: Syntax error: \";\" unexpected\n") == "***: 1: Syntax error: ***\n");
    CHECK(SalGitRedact("Total 3 (delta 0), reused 0 (delta 0), pack-reused 0 (from 0)\n") ==
          "Total 3 (delta 0), reused 0 (delta 0), pack-reused 0 (from 0)\n");

    // N1: config's --default / --value / --comment, separate or after '='
    auto args = [](std::vector<std::string> a)
    {
        std::string t;
        for (auto& x : SalGitRedactConfigArgs(a))
            t += (t.empty() ? "" : " ") + x;
        return t;
    };
    CHECK(args({"config", "--default", "!f() { echo password=SECRETD; }; f", "--get", "credential.helper"}) ==
          "config --default *** --get credential.helper");
    CHECK(args({"config", "--get", "--default=sshpass -p S ssh", "core.sshCommand"}) == "config --get --default=*** core.sshCommand");
    CHECK(args({"config", "--get", "--default", "ghp_S", "github.token"}) == "config --get --default *** github.token");
    CHECK(args({"config", "--get", "--default", "x --password S", "user.name"}) == "config --get --default *** user.name");
    CHECK(args({"config", "unset", "--value=sshpass -p S ssh", "core.sshCommand"}) == "config unset --value=*** core.sshCommand");
    CHECK(args({"config", "set", "--value", "sshpass -p S ssh", "core.sshCommand", "ssh"}) == "config set --value *** core.sshCommand ***");
    CHECK(args({"config", "--unset", "--value", "!f S", "alias.x"}) == "config --unset --value *** alias.x");
    CHECK(args({"config", "--replace-all", "--fixed-value", "alias.x", "!new", "!old S"}) == "config --replace-all --fixed-value alias.x *** ***");
    CHECK(args({"config", "set", "--comment", "token S", "user.name", "x"}) == "config set --comment *** user.name x");
    CHECK(args({"config", "set", "--comment=token S", "user.name", "x"}) == "config set --comment=*** user.name x");
    CHECK(args({"config", "--default", "x --password S"}) == "config --default ***"); // (no key: hidden)
    CHECK(args({"config", "--get", "--default", "main", "init.defaultBranch"}) == "config --get --default main init.defaultBranch");
    CHECK(args({"config", "set", "--value=^bob$", "user.name", "Alice"}) == "config set --value=^bob$ user.name Alice");
    CHECK(args({"config", "--type", "bool", "--get", "core.bare"}) == "config --type bool --get core.bare");
    CHECK(args({"config", "set", "--comment", "", "user.name", "x"}) == "config set --comment  user.name x");
    // the classification still skips their values (not taken for the key)
    CHECK(SalGitClassifyConfigArgs({"config", "--default", "alias.x", "--get", "user.name"}).Key == "user.name");
    CHECK(SalGitClassifyConfigArgs({"config", "--get", "--default=alias.x", "user.name"}).Key == "user.name");

    // N2: what the log keeps of a "git config" read with Git's options before "config" - GcConfigLogOut passes
    // every command to SalGitConfigLogOutput (the plug-in's guard read only args[0]; probe/r11/fixture.sh)
    CHECK(SalGitConfigLogOutput({"-c", "x.y=z", "config", "--get", "openai.key"}, "S\n") == "***");
    CHECK(SalGitConfigLogOutput({"-C", "d", "config", "--list"}, "alias.x=!f S\nuser.name=Alice\n") == "alias.x=***\nuser.name=Alice\n");
    CHECK(SalGitConfigLogOutput({"--git-dir", "d", "config", "get", "alias.x"}, "!docker login -p S\n") == "***");
    CHECK(SalGitConfigLogOutput({"-c", "x.y=z", "log", "--oneline"}, "abc S\n") == "abc S\n"); // (another command: unchanged)
    CHECK(SalGitConfigLogOutput({"-c", "x.y=z"}, "S\n") == "S\n");

    // 4: short option clusters of clone / rebase / difftool
    CHECK(args({"clone", "-qc", "http.extraHeader=Authorization: Bearer S", "https://h/x"}) == "clone -qc http.extraHeader=*** https://h/x");
    CHECK(args({"clone", "-qchttp.extraHeader=Authorization: Bearer S", "https://h/x"}) == "clone -qchttp.extraHeader=*** https://h/x");
    CHECK(args({"clone", "-nlqc", "core.sshCommand=plink -pw S", "u", "d"}) == "clone -nlqc core.sshCommand=*** u d");
    CHECK(args({"clone", "-c", "alias.x=!S", "u"}) == "clone -c alias.x=*** u");
    CHECK(args({"clone", "-calias.x=!S", "u"}) == "clone -calias.x=*** u");
    CHECK(args({"clone", "-qu", "docker login -p S", "u"}) == "clone -qu *** u");
    CHECK(args({"clone", "-qudocker login -p S", "u"}) == "clone -qu*** u");
    CHECK(args({"clone", "-u", "docker login -p S", "u"}) == "clone -u *** u");
    CHECK(args({"rebase", "-ix", "docker login -p S", "main"}) == "rebase -ix *** main");
    CHECK(args({"rebase", "-ixdocker login -p S", "main"}) == "rebase -ix*** main");
    CHECK(args({"rebase", "-x", "make test S", "main"}) == "rebase -x *** main");
    CHECK(args({"difftool", "-yx", "docker login -p S"}) == "difftool -yx ***");
    CHECK(args({"difftool", "-t", "bc", "-x", "d S"}) == "difftool -t bc -x ***");
    // controls: a letter that takes a value before 'c' takes the rest (clone -bc: the branch "c"), rebase -S /
    // -r take the rest of the word, other commands' clusters untouched
    CHECK(args({"clone", "-bc", "https://h/x", "d"}) == "clone -bc https://h/x d");
    CHECK(args({"clone", "-qb", "main", "https://h/x"}) == "clone -qb main https://h/x");
    CHECK(args({"clone", "-qo", "up", "-j", "4", "https://h/x"}) == "clone -qo up -j 4 https://h/x");
    CHECK(args({"clone", "-c", "user.name=Alice", "https://h/x"}) == "clone -c user.name=Alice https://h/x");
    CHECK(args({"rebase", "-Sx", "main"}) == "rebase -Sx main");
    CHECK(args({"rebase", "-rx", "main"}) == "rebase -rx main");
    CHECK(args({"rebase", "-Xours", "-C3", "main"}) == "rebase -Xours -C3 main");
    CHECK(args({"switch", "-qc", "topic"}) == "switch -qc topic");
    CHECK(args({"commit", "-qam", "x"}) == "commit -qam x");
}

// 458 review round 12: round 11's echo rules hid errors the user needs to understand a failure (a script under a
// folder with a space, ssh's message about its configuration file, a server's hook, a hook that could not start,
// Git's own submodule command, a message without its end hid all later output), let the secret of a quoted command
// of several lines through and were quadratic (probe/r12: the reviewer's o.cpp, w.cpp, p.cpp, l.cpp)
static void TestGit458R12()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto window = [](const std::string& err)
    {
        CSalGitOutputBuffer b;
        for (size_t p = 0; p < err.size();)
        {
            size_t e = err.find_first_of("\r\n", p);
            size_t stop = e == std::string::npos ? err.size() : e;
            b.Add(err.substr(p, stop - p), e != std::string::npos && err[e] == '\r', true);
            p = e == std::string::npos ? err.size() : e + 1;
        }
        return b.Text();
    };
    // the window's text of 't' when every line stays: its lines joined with "\r\n"
    auto joined = [](const std::string& t)
    {
        std::string r;
        for (size_t p = 0; p < t.size();)
        {
            size_t e = t.find('\n', p);
            if (e == std::string::npos)
                e = t.size();
            if (p > 0)
                r += "\r\n";
            r += t.substr(p, e - p);
            p = e + 1;
        }
        return r;
    };
    auto readable = [&](const std::string& t)
    {
        CHECK(SalGitRedact(t) == t);
        CHECK(SalGitLogExcerpt(t, 64 * 1024) == t);
        CHECK(window(t) == joined(t));
    };
    // 458 review round 16 (the final rule): 't' becomes 'want' in every sink - the accepted cost
    auto cost = [&](const std::string& t, const std::string& want)
    {
        CHECK(SalGitRedact(t) == want);
        CHECK(SalGitLogExcerpt(t, 64 * 1024) == want);
        CHECK(window(t) == joined(want));
    };
    auto hidden = [&](const std::string& err, const char* secret)
    {
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        CHECK(none(window(err), secret));
    };
    const std::string fatalUser = "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n";

    // SHOULD 1: a script file's own error - its path with a space or a backslash - stays readable, and so do the
    // lines before it (the reviewer's rows: lint output, then the script's error). 458 review round 16 (the final
    // rule): its $0 stays, the lines before it are hidden, and so is its failed word - the accepted cost
    cost("Running lint-staged...\nsrc/app.js: 3 problems (3 errors, 0 warnings)\n  12:5  error  'x' is not defined  no-undef\n"
         "/c/Users/John Doe/repo/scripts/check.sh: line 5: eslint: command not found\n",
         "***\n***\n***\n/c/Users/John Doe/repo/scripts/check.sh: line 5: ***: command not found\n");
    cost("src/a.js: 3 problems\nC:/Users/John Doe/my repo/scripts/check.sh: line 1: nosuchtool_y: command not found\n",
         "***\nC:/Users/John Doe/my repo/scripts/check.sh: line 1: ***: command not found\n");
    cost("lint ok\nC:/Users/x/OneDrive - Contoso/repo/.git/hooks/pre-commit: line 3: npx: command not found\n",
         "***\nC:/Users/x/OneDrive - Contoso/repo/.git/hooks/pre-commit: line 3: ***: command not found\n");
    cost("lint ok\nC:\\hooks/pre-commit: line 3: npx: command not found\n", "***\nC:\\hooks/pre-commit: line 3: ***: command not found\n");
    cost("lint ok\nC:\\Users\\John Doe\\my repo\\check.sh: line 2: tool: command not found\n",
         "***\nC:\\Users\\John Doe\\my repo\\check.sh: line 2: ***: command not found\n");
    cost("lint ok\n~/bin/my hooks/check.sh: line 2: tool: command not found\n", "***\n~/bin/my hooks/check.sh: line 2: ***: command not found\n");
    cost("lint ok\n./scripts/check.sh: 12: tool: not found\n", "***\n./scripts/check.sh: 12: ***: not found\n");
    // ... alone, the script's error stays whole
    readable("/c/Users/John Doe/repo/scripts/check.sh: line 5: eslint: command not found\n");
    readable("./scripts/check.sh: 12: tool: not found\n");
    // ... and in the progress window: an echo never hides Git's lines, the window's command lines, the other
    // stream or an earlier step (the reviewer's w.cpp)
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git fetch origin");
        b.Add("From https://h/x", false, true);
        b.Add("   1111111..2222222  main       -> origin/main", false, true);
        b.AddCommand("> git merge --ff-only origin/main");
        b.Add("Updating 1111111..2222222", false, false);
        b.Add("Fast-forward", false, false);
        b.Add(" src/a.c | 2 +-", false, false);
        b.Add("lint: 3 problems", false, true);
        b.Add("C:/Users/John Doe/my repo/scripts/post-merge.sh: line 1: nosuchtool_y: command not found", false, true);
        CHECK(b.Text() == "> git fetch origin\r\nFrom https://h/x\r\n   1111111..2222222  main       -> origin/main\r\n"
                          "> git merge --ff-only origin/main\r\nUpdating 1111111..2222222\r\nFast-forward\r\n src/a.c | 2 +-\r\n"
                          "***\r\nC:/Users/John Doe/my repo/scripts/post-merge.sh: line 1: ***: command not found"); // (458 review round 16, the final rule: the cost)
        CSalGitOutputBuffer c;
        c.AddCommand("> git fetch origin");
        c.Add("From https://h/x", false, true);
        c.Add("f() { echo SEKW0", false, true); // (an earlier step: never hidden by a later step's echo)
        c.AddCommand("> git merge --ff-only origin/main");
        c.Add("Updating 1111111..2222222", false, false);
        c.Add("Fast-forward", false, false);
        c.Add(" src/a.c | 2 +-", false, false);
        c.Add("the hook's stdout", false, false);
        c.Add("f() { echo SEKW1", false, true);
        c.Add("; }; f: -c: line 2: syntax error near unexpected token `;'", false, true);
        CHECK(c.Text() == "> git fetch origin\r\nFrom https://h/x\r\nf() { echo SEKW0\r\n> git merge --ff-only origin/main\r\n"
                          "Updating 1111111..2222222\r\nFast-forward\r\n src/a.c | 2 +-\r\nthe hook's stdout\r\n***\r\n"
                          "***: -c: line 2: syntax error near unexpected token ***");
    }
    // still hidden: a program with arguments whose first word the shell failed to run (a path with a space, a
    // Windows path bash read without its backslashes, an option), the earlier lines of a command of several lines
    CHECK(SalGitRedact("/opt/helper store SEKR1: line 1: /opt/helper: No such file or directory\n") ==
          "***: line 1: ***: No such file or directory\n");
    hidden("/c/Users/John Doe/bin/helper SEKR2: line 1: /c/Users/John: No such file or directory\n" + fatalUser, "SEKR2");
    hidden("C:\\tools\\helper.exe SEKR3: line 1: C:toolshelper.exe: command not found\n", "SEKR3");
    hidden("/usr/bin/sshpass -p SEKR4 ssh: line 1: /usr/bin/sshpass: No such file or directory\n", "SEKR4");
    std::string r5 = "Cloning into 'x'...\nnosuchtool --pw SEKR5\necho done: line 1: nosuchtool: command not found\n";
    CHECK(SalGitRedact(r5) == "***\n***\n***: line 1: ***: command not found\n"); // (458 review round 16, the final rule: "Cloning into " too)
    hidden(r5, "SEKR5");
    std::string r6 = "progress\nprintf SEKR6 |\nnosuch: line 1: nosuch: command not found\n";
    // (458 review round 15, 5: line 1 proves no command of one line - the usual scan, "progress" hidden too)
    CHECK(SalGitRedact(r6) == "***\n***\n***: line 1: ***: command not found\n");
    hidden(r6, "SEKR6");
    hidden("export T=SEKR7\n/usr/local/bin/helper: line 2: /usr/local/bin/helper: No such file or directory\n", "SEKR7");
    // the hiding of earlier lines stops at an empty line, a line of Git's own and after 64 lines; a single-line
    // command's echo hides nothing before it (458 review round 15, security before readability: no longer - every
    // earlier line of the stream but Git's own and empty ones is hidden, no cap)
    CHECK(SalGitRedact("kept\n\nf() { echo SEKR8\n; }; f: -c: line 2: syntax error near unexpected token `;'\n") ==
          "***\n\n***\n***: -c: line 2: syntax error near unexpected token ***\n");
    CHECK(SalGitRedact("Total 3 (delta 0)\nf() { echo SEKR9\n; }; f: -c: line 2: syntax error near unexpected token `;'\n") ==
          "***\n***\n***: -c: line 2: syntax error near unexpected token ***\n"); // (458 review round 16, the final rule: "Total " too)
    CHECK(SalGitRedact("kept\nsshpass -p SEKRA ssh: line 1: sshpass: command not found\n") == "***\n***: line 1: ***: command not found\n");
    {
        std::string t;
        for (int i = 0; i < 100; i++)
            t += "text " + std::to_string(i) + "\n";
        t += "a b c: line 2: x: command not found\n"; // (458 review round 13: a "-c:" marker has no cap - TestGit458R13)
        std::string r = SalGitRedact(t);
        // (458 review round 15: no cap - every earlier line)
        CHECK(r.find("text ") == std::string::npos);
        std::string w = window(t);
        CHECK(w.find("text ") == std::string::npos);
    }

    // SHOULD 2: ssh's own message about its configuration file (a home folder with a space, Windows OpenSSH's
    // doubled backslashes, parentheses in a folder)
    readable("/c/Users/John Doe/.ssh/config: line 2: Bad configuration option: usekeychain\n"
             "/c/Users/John Doe/.ssh/config: terminating, 1 bad configuration options\nfatal: Could not read from remote repository.\n");
    readable("C:\\\\Users\\\\user/.ssh/config: line 2: Bad configuration option: usekeychain\n"
             "C:\\\\Users\\\\user/.ssh/config: terminating, 1 bad configuration options\n");
    readable("C:\\Users\\John Doe\\.ssh\\config: line 4: Bad configuration option: x\n");
    readable("/c/Users/x (old)/.ssh/config: line 2: Bad configuration option: usekeychain\n");
    readable("/etc/ssh/ssh_config: line 7: Missing argument.\n");
    CHECK(SalGitRedact("f() { tool -p SEKS; }; f ~/.ssh/config: line 1: tool: command not found\n") ==
          "***: line 1: ***: command not found\n"); // (a command that names the file: its shell syntax stays hidden)

    // SHOULD 4: a quoted command of several lines - Git's own text after it ends it, not an inner quote (the
    // reviewer's l.cpp: filter.x.clean = "sh -c 'cat >/dev/null'<LF>curl -s -u bob:SEKRET77 ...")
    std::string q1 = "error: external filter 'sh -c 'cat >/dev/null'\ncurl -s -u bob:SEKQ1 http://127.0.0.1:1/ ; exit 1' failed 1\n"
                     "error: external filter 'sh -c 'cat >/dev/null'\ncurl -s -u bob:SEKQ1 http://127.0.0.1:1/ ; exit 1' failed\n"
                     "fatal: a.t: clean filter 'x' failed\n";
    CHECK(SalGitRedact(q1) == "error: external filter '***\n***' failed 1\nerror: external filter '***\n***' failed\n"
                              "fatal: a.t: clean filter 'x' failed\n");
    hidden(q1, "SEKQ1");
    std::string q2 = "error: cannot fork to run external filter 'sh -c 'x'\ncurl -u bob:SEKQ2 h'\nfatal: a.t: clean filter 'x' failed\n";
    CHECK(SalGitRedact(q2) == "error: cannot fork to run external filter '***\n***'\nfatal: a.t: clean filter 'x' failed\n");
    hidden(q2, "SEKQ2");
    hidden("error: there was a problem with the editor 'vi -c 'set x'\n:!curl -u bob:SEKQ3 h'\nPlease supply the message\n", "SEKQ3");
    hidden("fatal: credential helper '!f() { echo 'quit=1'\necho SEKQ4; }; f' told us to quit\n", "SEKQ4");
    hidden("error: running trailer command 'sh -c 'a'\nb SEKQ5' failed\n", "SEKQ5");
    hidden("error: failed to run command 'sh -c 'a'\nb SEKQ6': No such file or directory\n", "SEKQ6");
    CHECK(SalGitRedact("error: external filter 'a 'b' failed c' failed 1\n") == "error: external filter '***' failed 1\n");
    {
        CSalGitOutputBuffer b; // (over two pieces of the window)
        b.Add("error: external filter 'sh -c 'cat >/dev/null'", false, true);
        b.Add("curl -s -u bob:SEKQ7 http://127.0.0.1:1/ ; exit 1' failed 1", false, true);
        CHECK(b.Text() == "error: external filter '***\r\n***' failed 1");
    }

    // SHOULD 5: a message's start without its end hides only up to a line of Git's own or SALGIT_ECHO_MAX_LINES
    // lines; "unable to start '%s' filter" needs its end on the line ("unable to start 'show' for object" is
    // another message); a step of the window begins without the earlier step's state
    readable("error: unable to start 'show' for object 'abc123'\nfatal: could not write rewritten commit\nhint: Resolve all conflicts manually\n"
             "plain output\n");
    CHECK(SalGitRedact("error: unable to start 'nonexistent --pw SEKP1' filter\n") == "error: unable to start '***' filter\n");
    // (458 review round 14, 2: a line like Git's own no longer ends the command Git quoted - a here-document's line
    // may look so; its end text, a shell's echo or the step's start does)
    CHECK(SalGitRedact("error: running trailer command 'a\nfatal: b SEKP0' failed\nplain output\n") ==
          "error: running trailer command '***\n***' failed\nplain output\n");
    CHECK(SalGitRedact("error: running trailer command 'a\nb\nx: line 2: x: command not found\nplain output\n") ==
          "error: running trailer command '***\n***\n***: line 2: ***: command not found\nplain output\n");
    {
        // (458 review round 13: "error: " has no cap - TestGit458R13; 458 review round 14, 2: a phrase on a line that
        // is not Git's message never goes on over lines - all later lines stay)
        std::string t = "x running trailer command 'a\n";
        for (int i = 0; i < 100; i++)
            t += "text " + std::to_string(i) + "\n";
        std::string r = SalGitRedact(t);
        CHECK(r == "x running trailer command '***\n" + t.substr(t.find('\n') + 1));
        std::string w = window(t);
        CHECK(w.find("text 0\r\n") != std::string::npos && w.find("text 63\r\n") != std::string::npos);
        CSalGitOutputBuffer b;
        b.AddCommand("> git commit");
        b.Add("error: running trailer command 'a", false, true);
        b.AddCommand("> git status");
        b.Add("plain output", false, true);
        CHECK(b.Text() == "> git commit\r\nerror: running trailer command '***\r\n> git status\r\nplain output");
    }

    // 6 (note): a server's hook, a hook that could not start, Git's own submodule command, the path of "signaled
    // that" stay readable
    readable("remote: Checking commit policy\nremote: /srv/git/hooks/pre-receive: line 3: jq: command not found\nTo ssh://h/x.git\n"
             " ! [remote rejected] main -> main (pre-receive hook declined)\nerror: failed to push some refs to 'ssh://h/x.git'\n");
    readable("error: cannot spawn .git/hooks/pre-commit: No such file or directory\n");
    readable("error: cannot spawn C:/Users/John Doe/my repo/.git/hooks/commit-msg: No such file or directory\n");
    readable("error: cannot spawn C:\\hooks\\pre-push: Permission denied\n");
    readable("fatal: Execution of 'git checkout -q 1234abcd' failed in submodule path 'sub'\n");
    readable("fatal: Execution of 'git rebase --quiet 97594b233f9b9fbae855000e8c6abfe524a3b8bd' failed in submodule path 'my sub'\n");
    CHECK(SalGitRedact("error: external filter 'lfs' signaled that 'big/file.bin' is now available although it has not been delayed "
                       "earlier\n") ==
          "error: external filter '***' signaled that 'big/file.bin' is now available although it has not been delayed earlier\n");
    CHECK(SalGitRedact("error: cannot spawn gpg --passphrase SEKN1: No such file or directory\n") ==
          "error: cannot spawn ***: No such file or directory\n");
    CHECK(SalGitRedact("error: cannot spawn .git/hooks/pre-commit --pw SEKN2: No such file or directory\n") ==
          "error: cannot spawn ***: No such file or directory\n");
    CHECK(SalGitRedact("fatal: Execution of 'git -c http.extraheader=SEKN3 fetch 1234abcd' failed in submodule path 'sub'\n") ==
          "fatal: Execution of '***' failed in submodule path 'sub'\n");
    CHECK(SalGitRedact("fatal: Execution of 'git fetch SEKN4 1234abcd' failed in submodule path 'sub'\n") ==
          "fatal: Execution of '***' failed in submodule path 'sub'\n");

    // idempotent (SalGitRunMessage redacts twice)
    for (const std::string& t : {q1, q2, r5, r6, std::string("error: running trailer command 'a\nb\nfatal: x\n")})
        CHECK(SalGitRedact(SalGitRedact(t)) == SalGitRedact(t));

    // SHOULD 3: linear in the text - a line of 1 MiB or 100,000 lines each under 10 s per sink (the log's redaction,
    // the message, the progress window). Measured in a Debug build: 100,000 lines through the message 0.8 - 1.9 s
    // (it redacts twice; the higher beside a build), a 1 MiB line at most 0.15 s; the quadratic rule of round 11 took
    // 26 s for one line of 64 KiB, hours for 1 MiB - the bound catches any quadratic rule and leaves room for a loaded
    // machine
    {
        auto line = [](const char* unit, size_t n)
        {
            std::string s;
            while (s.size() < n)
                s += unit;
            return s;
        };
        auto lines = [](const std::string& unit, int n)
        {
            std::string s;
            for (int i = 0; i < n; i++)
                s += unit + std::to_string(i) + "\n";
            return s;
        };
        const size_t MiB = 1024 * 1024;
        std::vector<std::string> inputs = {
            line("x: 1: ", MiB),
            line("a: 1: b ", MiB),
            line("a: line 1: ", MiB),
            "commit abc\n    " + line("x: 1: ", MiB) + "\n",
            line("a", MiB) + "://u:p@h/",
            "remote: " + line(" ", MiB) + "x",
            "Receiving objects: 1" + line(", a", MiB),
            "error: external filter '" + line("' failed", MiB),
            "error: external filter '" + line("'' x", MiB),
            "error: cannot spawn " + line(": ", MiB),
            lines("f() { echo S", 100000) + "; }; f: -c: line 2: syntax error near unexpected token `;'\n",
            "error: running trailer command 'a\n" + lines("x", 100000),
            lines("/c/Users/John Doe/repo/s.sh: line 1: tool: command not found ", 100000),
            lines("printf x |\nnosuch: line 1: nosuch: command not found ", 50000),
            lines("a b c: line 2: x: command not found ", 100000),
        };
        for (const std::string& t : inputs)
        {
            DWORD t0 = ThreadCpuMs();
            std::string a = SalGitRedact(t);
            DWORD t1 = ThreadCpuMs();
            std::string m = SalGitRunMessage(t, "", false);
            DWORD t2 = ThreadCpuMs();
            CSalGitOutputBuffer b;
            for (size_t p = 0; p < t.size();)
            {
                size_t e = t.find('\n', p);
                if (e == std::string::npos)
                    e = t.size();
                b.Add(t.substr(p, e - p), false, true);
                p = e + 1;
            }
            DWORD t3 = ThreadCpuMs();
            CHECK(t1 - t0 < LINEAR_COST_LIMIT_MS);
            CHECK(t2 - t1 < LINEAR_COST_LIMIT_MS);
            CHECK(t3 - t2 < LINEAR_COST_LIMIT_MS);
            if (t1 - t0 >= LINEAR_COST_LIMIT_MS || t2 - t1 >= LINEAR_COST_LIMIT_MS || t3 - t2 >= LINEAR_COST_LIMIT_MS)
                printf("  458 R12 cost: %zu B: redact %lu ms, message %lu ms, window %lu ms\n", t.size(), t1 - t0, t2 - t1, t3 - t2);
        }
    }
}

// 458 review round 13: the echo rules against a matrix measured with real bash and Git 2.51.1 (git458_matrix.inc,
// generated by specs/458-git-credential-security-audit/probe/r13/matrix.sh + mkmatrix.py: every combination of
// where a configured command comes from, its shape, how it fails and its program word; hooks, scripts, ssh's
// configuration errors and Git's own errors that must stay readable), then the review's findings one by one
#include "git458_matrix.inc"
#include "git458_matrix_check.inc"

static void TestGit458R13()
{
    // the matrix: each case through the redaction, the log, the message and the progress window (a stdout line at
    // every position)
    {
        int failed = 0;
        for (const CGit458MatrixCase& c : Git458Matrix)
        {
            int f = Git458MatrixCheck(c.Err, c.Readable, "SEKRET13", c.Exempt);
            CHECK(f == 0);
            if (f != 0 && failed++ < 10)
                printf("  458 R13 matrix: %s (%s) fails %d\n", c.Id, c.Dims, f);
        }
        CHECK(Git458MatrixMeasured >= 8000);                           // (458 review round 16: 8107)
        CHECK(sizeof(Git458Matrix) / sizeof(Git458Matrix[0]) >= 6100); // (6211)
    }
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto window = [](const std::string& err)
    {
        CSalGitOutputBuffer b;
        for (size_t p = 0; p < err.size();)
        {
            size_t e = err.find_first_of("\r\n", p);
            size_t stop = e == std::string::npos ? err.size() : e;
            b.Add(err.substr(p, stop - p), e != std::string::npos && err[e] == '\r', true);
            p = e == std::string::npos ? err.size() : e + 1;
        }
        return b.Text();
    };
    auto hidden = [&](const std::string& err, const char* secret)
    {
        CHECK(none(SalGitRedact(err), secret));
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        CHECK(none(window(err), secret));
    };
    auto readable = [&](const std::string& t)
    {
        CHECK(SalGitRedact(t) == t);
        CHECK(SalGitLogExcerpt(t, 64 * 1024) == t);
        CHECK(none(window(t), "***"));
    };
    // 458 review round 16 (the final rule): 't' becomes 'want' - the accepted cost
    auto cost = [&](const std::string& t, const std::string& want)
    {
        CHECK(SalGitRedact(t) == want);
        CHECK(SalGitLogExcerpt(t, 64 * 1024) == want);
    };

    // 1: a syntax error on line 1 of a command of several lines (bash prints $0 whole, its last line before the
    // marker): a "-c:" marker always hides the lines before; a word that failed is not on the last line,
    // whatever it holds (the reviewer's T3, T4 - Git 2.51.1's stderr)
    std::string t3 = "f() { curl -u bob:SEKT3 x; ) \necho done: -c: line 1: syntax error near unexpected token `)'\n"
                     "f() { curl -u bob:SEKT3 x; ) \necho done: -c: line 1: `f() { curl -u bob:SEKT3 x; ) '\n"
                     "error: external filter 'f() { curl -u bob:SEKT3 x; ) \necho done' failed 2\n"
                     "error: external filter 'f() { curl -u bob:SEKT3 x; ) \necho done' failed\nfatal: fT3.txt: clean filter 'x' failed\n";
    CHECK(SalGitRedact(t3) == "***\n***: -c: line 1: syntax error near unexpected token ***\n***\n***: -c: line 1: ***\n"
                              "error: external filter '***\n***' failed 2\nerror: external filter '***\n***' failed\n"
                              "fatal: fT3.txt: clean filter 'x' failed\n");
    hidden(t3, "SEKT3");
    std::string t4 = "\"my tool\" SEKT4\necho done: line 1: my tool: command not found\n";
    CHECK(SalGitRedact(t4) == "***\n***: line 1: ***: command not found\n");
    hidden(t4, "SEKT4");

    // 2: bash's reading of the word that failed - a tilde path, an escaped space, a backslash path (T1, T2, T5, T6)
    hidden("~/bin/myhelper SEKT1: line 1: /tmp/W/home/bin/myhelper: No such file or directory\n"
           "error: external filter '~/bin/myhelper SEKT1' failed 127\nfatal: fT1.txt: clean filter 'x' failed\n",
           "SEKT1");
    CHECK(SalGitRedact("C:/Program\\ Files/nosuch/helper.exe SEKT2: line 1: C:/Program Files/nosuch/helper.exe: No such file or "
                       "directory\n") == "***: line 1: ***: No such file or directory\n");
    std::string t5 = "export TOK=SEKT5\n~/bin/myhelper: line 2: /tmp/W/home/bin/myhelper: No such file or directory\n"
                     "error: external filter 'export TOK=SEKT5\n~/bin/myhelper' failed 127\n";
    // (458 review round 16, the final rule: a path without an argument as $0's last line keeps its $0, not its failed word)
    CHECK(SalGitRedact(t5) == "***\n~/bin/myhelper: line 2: ***: No such file or directory\nerror: external filter '***\n***' failed 127\n");
    hidden(t5, "SEKT5");
    std::string t6 = "export TOK=SEKT6\nC:\\nosuch\\helper.exe: line 2: C:nosuchhelper.exe: command not found\n";
    CHECK(SalGitRedact(t6) == "***\nC:\\nosuch\\helper.exe: line 2: ***: command not found\n");
    hidden(t6, "SEKT6");
    // (458 review round 16: the words as bash reads them - SalGitEchoBashWords, SalGitEchoLineHoldsWord - are deleted
    // with the proofs that used them)
    // ... a script's own error stays (its path as bash read it is not the word that failed) - 458 review round 16, the final rule: the lines before it
    // and its failed word are hidden, the accepted cost)
    cost("lint ok\n~/bin/my hooks/check.sh: line 2: tool: command not found\n", "***\n~/bin/my hooks/check.sh: line 2: ***: command not found\n");
    cost("lint ok\nC:\\Users\\John Doe\\my repo\\check.sh: line 2: tool: command not found\n",
         "***\nC:\\Users\\John Doe\\my repo\\check.sh: line 2: ***: command not found\n");

    // 3: a hook or script under a folder with parentheses (the reviewer's O1, Git 2.51.1) stays readable; a word
    // with parentheses that is no name stays hidden
    // (458 review round 16, the final rule: the lines before and the failed word hidden; a file's name with a space is no proof of a path)
    cost("src/a.c:3: error: missing semicolon\n"
         "C:/W/Program Files (x86)/Tool/hooks/pre-commit: line 3: nosuchlint_q: command not found\n",
         "***\nC:/W/Program Files (x86)/Tool/hooks/pre-commit: line 3: ***: command not found\n");
    cost("lint: 2 problems\nC:\\W\\project (1)\\hooks/pre-commit: line 4: npx: command not found\n",
         "***\nC:\\W\\project (1)\\hooks/pre-commit: line 4: ***: command not found\n");
    cost("lint: 2 problems\n/c/Users/John Doe/x (old)/check (1).sh: line 4: npx: command not found\n", "***\n***: line 4: ***: command not found\n");
    readable("C:/W/Program Files (x86)/Tool/hooks/pre-commit: line 3: nosuchlint_q: command not found\n");
    readable("error: cannot spawn C:/Program Files (x86)/Tool/hooks/pre-push: No such file or directory\n");
    readable("C:\\\\W\\\\Program Files (x86)\\\\Tool\\\\.ssh\\\\config: line 2: Bad configuration option: usekeychain\r\n");
    CHECK(SalGitEchoParensAreNames("C:/Program Files (x86)/a") && SalGitEchoParensAreNames("a (1) (2).sh"));
    CHECK(!SalGitEchoParensAreNames("(/opt/x)") && !SalGitEchoParensAreNames("/opt/a () b") && !SalGitEchoParensAreNames("/a (b/c)") &&
          !SalGitEchoParensAreNames("/a ((b))") && !SalGitEchoParensAreNames("/a (b") && !SalGitEchoParensAreNames("/a b)"));
    CHECK(SalGitRedact("/opt/a () (/opt/b SEKP1): line 1: /opt/b: No such file or directory\n") ==
          "***: line 1: ***: No such file or directory\n");
    // ... and an echo that read as a script's error is hidden when a later echo of the same $0 shows it a command
    // (measured: a last line with parentheses is a syntax error bash reports after the earlier line ran)
    std::string p2 = "nosuch13 --token=SEKP2\nC:/W/Tools (x86)/x: line 1: nosuch13: command not found\n"
                     "nosuch13 --token=SEKP2\nC:/W/Tools (x86)/x: -c: line 2: syntax error near unexpected token `x86'\n"
                     "nosuch13 --token=SEKP2\nC:/W/Tools (x86)/x: -c: line 2: `C:/W/Tools (x86)/x \"$@\"'\n";
    CHECK(SalGitRedact(p2) == "***\n***: line 1: ***: command not found\n***\n***: -c: line 2: syntax error near unexpected "
                              "token ***\n***\n***: -c: line 2: ***\n");
    hidden(p2, "SEKP2");

    // 4: the window - a stdout line between the command's stderr lines is stepped over, not hidden (h2 row 2)
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git pull");
        b.Add("export TOK=SEKW4", false, true);
        b.Add("Updating 1111111..2222222", false, false);
        b.Add("nosuchprog: line 2: nosuchprog: command not found", false, true);
        CHECK(b.Text() == "> git pull\r\n***\r\nUpdating 1111111..2222222\r\n***: line 2: ***: command not found");
        CSalGitOutputBuffer c; // (never past the step's start)
        c.AddCommand("> git fetch");
        c.Add("kept SEKW5", false, true);
        c.AddCommand("> git pull");
        c.Add("plain", false, false);
        c.Add("x; }: -c: line 9: syntax error near unexpected token `}'", false, true);
        CHECK(c.Text() == "> git fetch\r\nkept SEKW5\r\n> git pull\r\nplain\r\n***: -c: line 9: syntax error near unexpected token ***");
    }

    // 5: the log excerpt redacts past its cut - a command's first line before the cut, bash's marker after it (h2 row 1)
    {
        std::string noise;
        while (noise.size() < 64 * 1024 - 60)
            noise += "remote: Entering 'sub/module-with-a-long-name'\n"; // (458 review round 16: a line of Git's own form)
        noise.resize(64 * 1024 - 40, 'x');
        noise += "\n";
        std::string err = noise + "export TOK=SEKX5 # " + std::string(80, '-') + "\nnosuchprog: line 2: nosuchprog: command not found\n";
        std::string log = SalGitLogExcerpt(err, 64 * 1024);
        std::string own = noise.substr(0, noise.rfind('\n', noise.size() - 2) + 1); // (Git's "remote: " lines stay)
        CHECK(none(log, "SEKX5") && log.size() <= 64 * 1024 && log.compare(0, own.size(), own) == 0);
        // the cost stays linear: 1 MiB of lines through a 16 KiB excerpt
        std::string big;
        while (big.size() < 1024 * 1024)
            big += "a b c: line 2: x: command not found\nf() { echo S\n";
        DWORD t0 = ThreadCpuMs();
        std::string e = SalGitLogExcerpt(big, 16 * 1024);
        CHECK(ThreadCpuMs() - t0 < LINEAR_COST_LIMIT_MS && e.size() <= 16 * 1024);
    }

    // 6: bash's line number makes that many earlier lines the command's (a 66-line command, the secret on line 1 -
    // h2 row 3), and no more when the command that failed is on the last line; a "-c:" marker hides back without a
    // cap; Git's own message of a quoted command goes on to its end without a cap (h2 row 4); an uncertain echo
    // and a phrase without Git's prefix keep the cap
    {
        std::string cmd = "kept before\n\nexport TOK=SEKC1\n";
        for (int i = 0; i < 64; i++)
            cmd += i == 30 ? std::string("\n") : "echo " + std::to_string(i) + "\n"; // (an empty line inside)
        std::string e = cmd + "nosuchprog: line 66: nosuchprog: command not found\n";
        std::string r = SalGitRedact(e);
        CHECK(r.compare(0, 5, "***\n\n") == 0 && none(r, "SEKC1") && none(r, "echo ")); // (458 review round 15: no cap)
        hidden(e, "SEKC1");
        std::string x = "Entering 'sub'\nexport TOK=1\nnosuchprog: line 2: nosuchprog: command not found\n";
        CHECK(SalGitRedact(x) == "***\n***\n***: line 2: ***: command not found\n"); // (458 review round 16, the final rule: "Entering '" too)
        // the last line may repeat the command that failed: more lines than n - 1, and an earlier echo of the same $0
        // (on line 1: read as a command of one line) is hidden with its lines when a later one shows more
        std::string rr1 = "export X=SEKR1\nnosuch\nnosuch: line 2: nosuch: command not found\nexport X=SEKR1\nnosuch\n"
                          "nosuch: line 3: nosuch: command not found\n";
        CHECK(SalGitRedact(rr1) == "***\n***\n***: line 2: ***: command not found\n***\n***\n***: line 3: ***: command not found\n");
        hidden(rr1, "SEKR1");
        std::string rr2 = "Cloning into 'x'...\nnosuch --pw SEKR2\nnosuch: line 1: nosuch: command not found\nnosuch --pw SEKR2\n"
                          "nosuch: line 2: nosuch: command not found\nfatal: x\n";
        CHECK(SalGitRedact(rr2) == "***\n***\n***: line 1: ***: command not found\n***\n***: line 2: ***: command not "
                                   "found\nfatal: x\n"); // (458 review round 16, the final rule: "Cloning into " too)
        hidden(rr2, "SEKR2");
        {
            CSalGitOutputBuffer b; // (the window: a stdout line between)
            b.AddCommand("> git fetch");
            for (const char* l : {"nosuch --pw SEKR3", "nosuch: line 1: nosuch: command not found", "nosuch --pw SEKR3"})
                b.Add(l, false, true);
            b.Add("Updating 1111111..2222222", false, false);
            b.Add("nosuch: line 2: nosuch: command not found", false, true);
            CHECK(b.Text() == "> git fetch\r\n***\r\n***: line 1: ***: command not found\r\n***\r\nUpdating 1111111..2222222\r\n"
                              "***: line 2: ***: command not found");
        }
        std::string q = "error: external filter 'f() {\n";
        for (int i = 0; i < 65; i++)
            q += "echo " + std::to_string(i) + "\n";
        q += "curl -u bob:SEKC2 x; }; f' failed 1\nfatal: a.t: clean filter 'x' failed\n";
        CHECK(SalGitRedact(q).find("***' failed 1\nfatal: a.t: clean filter 'x' failed\n") != std::string::npos);
        hidden(q, "SEKC2");
        std::string t;
        for (int i = 0; i < 100; i++)
            t += "text " + std::to_string(i) + "\n";
        std::string c1 = t + "; }; f: -c: line 2: syntax error near unexpected token `;'\n";
        CHECK(none(SalGitRedact(c1), "text ") && none(window(c1), "text "));
        std::string c2 = t + "a b c: line 2: x: command not found\n";
        std::string r2 = SalGitRedact(c2), w2 = window(c2);
        // (458 review round 15: no cap - every earlier line)
        CHECK(none(r2, "text ") && none(w2, "text "));
        std::string c3 = "x running trailer command 'a\n" + t;
        std::string r3 = SalGitRedact(c3); // (458 review round 14, 2: no line of Git's message - the phrase never goes on)
        CHECK(r3 == "x running trailer command '***\n" + t);
    }

    // 7: "> " is no line of Git's own in a text - a quoted command's line may start so (h2 row 5)
    std::string g7 = "error: external filter 'cat\n> /dev/null; curl -u b:SEKG7 x' failed 1\n";
    CHECK(SalGitRedact(g7) == "error: external filter '***\n***' failed 1\n");
    hidden(g7, "SEKG7");
    CHECK(!SalGitLineIsGitOwn("> git fetch origin"));

    // idempotent (SalGitRunMessage redacts twice)
    for (const std::string& s : {t3, t4, t5, t6, p2, g7})
        CHECK(SalGitRedact(SalGitRedact(s)) == SalGitRedact(s));

    // linear (as TestGit458R12's bound): bash's line numbers far beyond the text, a sure echo after 100,000 lines,
    // echoes kept as a script's error and proved a command by a later one, long words read as bash reads them
    {
        auto rep = [](const std::string& unit, size_t n)
        {
            std::string s;
            while (s.size() < n)
                s += unit;
            return s;
        };
        const size_t MiB = 1024 * 1024;
        std::vector<std::string> inputs = {
            rep("x: line 999999999: x: command not found\n", MiB),
            rep("plain\nx: line 999999999: x: command not found\n", MiB),
            rep("a\n", 200000) + "x; }: -c: line 999999999: syntax error near unexpected token `}'\n",
            rep("a\nx; }: -c: line 99999: syntax error: unexpected end of file\n", MiB),
            rep("S\n/a/b: line 1: q: command not found\n", MiB / 2) + rep("S\n/a/b: -c: line 1: syntax error near unexpected token `x'\n", MiB / 2),
            rep("\"a\" ", MiB) + ": line 2: a: command not found\n",
            rep("\\\\", MiB) + ": line 2: a: command not found\n",
            rep("'", MiB) + ": line 2: a: command not found\n",
            "error: external filter 'a\n" + rep("x\n", MiB),
        };
        for (const std::string& t : inputs)
        {
            DWORD t0 = ThreadCpuMs();
            std::string a = SalGitRedact(t);
            DWORD t1 = ThreadCpuMs();
            std::string m = SalGitLogExcerpt(t, 64 * 1024);
            DWORD t2 = ThreadCpuMs();
            CSalGitOutputBuffer b;
            for (size_t p = 0; p < t.size();)
            {
                size_t e = t.find('\n', p);
                if (e == std::string::npos)
                    e = t.size();
                b.Add(t.substr(p, e - p), false, (p / 7) % 3 != 0); // (the streams mixed)
                p = e + 1;
            }
            DWORD t3 = ThreadCpuMs();
            CHECK(t1 - t0 < LINEAR_COST_LIMIT_MS);
            CHECK(t2 - t1 < LINEAR_COST_LIMIT_MS);
            CHECK(t3 - t2 < LINEAR_COST_LIMIT_MS);
            if (t1 - t0 >= LINEAR_COST_LIMIT_MS || t2 - t1 >= LINEAR_COST_LIMIT_MS || t3 - t2 >= LINEAR_COST_LIMIT_MS)
                printf("  458 R13 cost: %zu B: redact %lu ms, log %lu ms, window %lu ms\n", t.size(), t1 - t0, t2 - t1, t3 - t2);
        }
    }
}

// 458 review round 14: the reviewer's findings of round 13, measured with Git 2.51.1 (probe/r14/err): a phrase of
// Git's on a line of the command, a phrase's start on a line of the command, a program's own diagnostic before
// the echo, a placeholder for $0, the alias in "while expanding alias"
static void TestGit458R14()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    auto window = [](const std::string& err, const char* between = nullptr)
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git fetch origin");
        for (size_t p = 0; p < err.size();)
        {
            size_t e = err.find_first_of("\r\n", p);
            size_t stop = e == std::string::npos ? err.size() : e;
            if (between != nullptr)
                b.Add(between, false, false);
            b.Add(err.substr(p, stop - p), e != std::string::npos && err[e] == '\r', true);
            p = e == std::string::npos ? err.size() : e + 1;
        }
        return b.Text();
    };
    // 'err' through every sink: 'secret' reaches none, the text is 'want' (the redaction; the window's lines the
    // same, after its command line - also with a stdout line between every two)
    auto exact = [&](const std::string& err, const char* secret, const std::string& want)
    {
        std::string r = SalGitRedact(err);
        CHECK(r == want);
        if (r != want)
            printf("  458 R14: got\n%s  want\n%s", r.c_str(), want.c_str());
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        std::string w = want;
        while (!w.empty() && w.back() == '\n')
            w.pop_back();
        std::string crlf;
        for (char c : w)
            crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
        std::string got = window(err);
        CHECK(got == "> git fetch origin\r\n" + crlf);
        if (got != "> git fetch origin\r\n" + crlf)
            printf("  458 R14 window: got\n%s\n", got.c_str());
        std::string mixed = window(err, "Updating 1111111..2222222");
        CHECK(none(mixed, secret));
        size_t k = 0;
        for (size_t p = 0; p <= crlf.size(); k++) // (each stderr line in its place)
        {
            size_t e = crlf.find("\r\n", p);
            std::string line = crlf.substr(p, e == std::string::npos ? std::string::npos : e - p);
            CHECK(mixed.find("Updating 1111111..2222222\r\n" + line) != std::string::npos);
            p = e == std::string::npos ? crlf.size() + 1 : e + 2;
        }
    };

    // 1 (MUST): a line of the command that a phrase of Git's rewrote ("Executing: ") ends no hiding of the lines
    // bash's line number makes the command's (L1, L1b - Git 2.51.1's stderr)
    exact("Executing: deploy\nexport TOK=SEKL1\necho Executing: deploy >&2\nnosuch13 --x: line 3: nosuch13: command not found\n", "SEKL1",
          "***\n***\n***\n***: line 3: ***: command not found\n"); // (458 review round 16, the final rule: "Executing: " too)
    exact("export TOK=SEKL1B\necho Executing: deploy >/dev/null\nnosuch13 --x get: line 3: nosuch13: command not found\n"
          "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n",
          "SEKL1B",
          "***\n***\n***: line 3: ***: command not found\nfatal: could not read Username for 'https://127.0.0.1': terminal prompts "
          "disabled\n");
    // ... also when the failed word is on two lines (the rules of round 13: 'Must' lines, then the usual scan)
    exact("export TOK=SEKL1C\necho Executing: deploy >&2\nnosuch --x\nnosuch --y: line 4: nosuch: command not found\n", "SEKL1C",
          "***\n***\n***\n***: line 4: ***: command not found\n");
    exact("export TOK=SEKL1D\necho 'cannot spawn it'\nnosuch13 --x: line 3: nosuch13: command not found\n", "SEKL1D",
          "***\n***\n***: line 3: ***: command not found\n");

    // 2 (MUST): a phrase's start goes on over lines only from a line of Git's message ("error: ", "fatal: ",
    // "warning: ", the bare "failed to run command '"); bash's marker ends a pending phrase and is read as a
    // marker (L2)
    exact("export TOK=SEKL2\necho 'textconv command ' >/dev/null\nnosuch13 --x: line 3: nosuch13: command not found\n"
          "fatal: unable to read files to diff\n",
          "SEKL2", "***\n***\n***: line 3: ***: command not found\nfatal: unable to read files to diff\n");
    CHECK(SalGitRedact("echo 'textconv command ' >/dev/null\nlater line\n") == "echo 'textconv command '***\nlater line\n");
    CHECK(SalGitRedact("x external filter 'a\nb\n") == "x external filter '***\nb\n");
    CHECK(SalGitRedact("error: external filter 'a\nb' failed 1\n") == "error: external filter '***\n***' failed 1\n");
    CHECK(SalGitRedact("failed to run command 'a\nb': No such file or directory\n") == "failed to run command '***\n***': No such file or "
                                                                                       "directory\n");
    // ... and a line like Git's own inside the command Git quoted (a here-document's line, measured: clean filter)
    // does not end it
    exact("error: external filter 'cat >&2 <<'E13'\nExecuting: deploy\nfatal: no way\nE13\nexport TOK=SEKL2C\nnosuch13 --x' failed 127\n"
          "fatal: f.txt: clean filter 'x' failed\n",
          "SEKL2C", "error: external filter '***\n***\n***\n***\n***\n***' failed 127\nfatal: f.txt: clean filter 'x' failed\n");
    exact("error: external filter 'cat\nexport T=SEKL2B\nnosuch: line 2: nosuch: command not found\ndone\n", "SEKL2B",
          "error: external filter '***\n***\n***: line 2: ***: command not found\ndone\n");

    // 3 (SHOULD): a program's own diagnostic before the echo stays - (a) bash's syntax error and its quoted line
    // give the exact count of $0's earlier lines (the earlier echo's hiding is undone past them), (b) the line that
    // failed is found among the lines before (P2, P3, Git 2.51.1's stderr); the window as the text, a stdout
    // line between or not. 458 review round 15 (the design rule at SalGitEchoScanBack): no longer - both were
    // inferences that leaked (TestGit458R15); the diagnostic is hidden with the command's lines up to the usual
    // stops, the rows below now show it
    const char* p2 = "vault13: the vault is locked, run vault13 unlock\nvault13 get\n"
                     "export T=SEKP2; f ) get: -c: line 2: syntax error near unexpected token `)'\nvault13 get\n"
                     "export T=SEKP2; f ) get: -c: line 2: `export T=SEKP2; f ) get'\n"
                     "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n";
    exact(p2, "SEKP2",
          "***\n***\n***: -c: line 2: syntax error near unexpected token ***\n***\n"
          "***: -c: line 2: ***\nfatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n");
    const char* p3 = "vault13: the vault is locked, run vault13 unlock\nvault13 get --token=SEKP3\n"
                     "nosuch13 --x get: line 2: nosuch13: command not found\n"
                     "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n";
    exact(p3, "SEKP3",
          "***\n***\n***: line 2: ***: command not found\n"
          "fatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n");
    // ... three lines of it; a compound command's body (the line that failed is not $0's last); the same command
    // failing twice (the pair); a redirection's file; a pipeline over two lines (bash counts it from its first)
    exact("vault13: locked\n  run vault13 unlock\n  then retry\nif true; then\n  nosuch --token=SEKP4\nfi: line 2: nosuch: command not "
          "found\n",
          "SEKP4", "***\n***\n***\n***\n***\n***: line 2: ***: command not found\n");
    exact("vault13: locked\nprintf SEKP9 |\nnosuch: line 1: nosuch: command not found\n", "SEKP9",
          "***\n***\n***: line 1: ***: command not found\n");
    exact("vault13: locked\nnosuch --token=SEKP5\nnosuch --x: line 1: nosuch: command not found\nnosuch --token=SEKP5\n"
          "nosuch --x: line 2: nosuch: command not found\n",
          "SEKP5", "***\n***\n***: line 1: ***: command not found\n***\n***: line 2: ***: command not found\n");
    exact("vault13: locked\nexport T=SEKP6\ncat < /nonexistent13/in --x: line 2: /nonexistent13/in: No such file or directory\n", "SEKP6",
          "***\n***\n***: line 2: ***: No such file or directory\n");
    // ... and on the safe side when the line that failed is not known for sure: the failed word on an earlier line
    // and on the last one ("|| exit": the last line never ran) - everything back to the usual stops is hidden
    {
        std::string e = "vault13: locked\nexport T=SEKP7\nnosuch get || exit 1\nnosuch store: line 2: nosuch: command not found\n";
        CHECK(SalGitRedact(e) == "***\n***\n***\n***: line 2: ***: command not found\n");
        CHECK(none(SalGitLogExcerpt(e, 64 * 1024), "SEKP7") && none(window(e), "SEKP7") && none(window(e, "x"), "SEKP7"));
    }
    // ... the pair needs the same lines: a program's output between two echoes of the same $0 is no proof
    {
        std::string e = "nosuch --token=SEKP8\nfails13\nnosuch --x: line 1: nosuch: command not found\nfails13: cannot reach the server\n"
                        "nosuch --token=SEKP8\nfails13\nnosuch --x: line 3: nosuch: command not found\n";
        CHECK(SalGitRedact(e) == "***\n***\n***: line 1: ***: command not found\n***\n***\n***\n***: line 3: ***: command not found\n");
        CHECK(none(SalGitLogExcerpt(e, 64 * 1024), "SEKP8") && none(window(e), "SEKP8") && none(window(e, "x"), "SEKP8"));
    }

    // 4 (SHOULD): a placeholder for $0 ("bash -c '<cmd>' -- <args>", "xargs sh -c '<cmd>' _") is no command text:
    // the hook's lint output before stays (O1, O3); a command of several lines whose last line is such a word
    // still hides its lines
    // (458 review round 16, the final rule: a placeholder proves nothing - the lint output before it is hidden, the accepted cost)
    exact("src/a.c:3: lint warning\n1 problem\n--: line 1: shellcheck13: command not found\n", "shellcheck13",
          "***\n***\n***: line 1: ***: command not found\n");
    exact("src/a.c:3: lint warning\n1 problem\n_: line 1: shellcheck13: command not found\n", "shellcheck13",
          "***\n***\n***: line 1: ***: command not found\n");
    exact("src/a.c:3: lint warning\n-: line 1: /nonexistent13/x: No such file or directory\n", "nonexistent13",
          "***\n***: line 1: ***: No such file or directory\n");
    // (458 review round 15: the whole stream before the second echo is hidden, "lint" too)
    exact("lint\nnosuch --tok=SEKO4\n_: line 1: nosuch: command not found\nnosuch --tok=SEKO4\n_: line 2: _: command not found\n", "SEKO4",
          "***\n***\n***: line 1: ***: command not found\n***\n***: line 2: ***: command not found\n");
    exact("export T=SEKO5\n--: line 2: --: command not found\n", "SEKO5", "***\n***: line 2: ***: command not found\n");

    // 5 (NOTE): the alias' value of "while expanding alias" hidden as "cannot spawn" hides it (L9)
    exact("error: cannot spawn nosuch13SEKL9: No such file or directory\n"
          "fatal: while expanding alias 'zz': 'nosuch13SEKL9': No such file or directory\n",
          "SEKL9",
          "error: cannot spawn ***: No such file or directory\nfatal: while expanding alias 'zz': '***': No such file or "
          "directory\n");
    CHECK(SalGitRedact("fatal: while expanding alias 'zz': 'a 'b': c': No such file or directory\n") ==
          "fatal: while expanding alias 'zz': '***': No such file or directory\n");
    CHECK(SalGitRedact("fatal: while expanding alias 'zz'\n") == "fatal: while expanding alias 'zz'\n");

    // (458 review round 16: SalGitEchoLineHoldsWord is deleted; "Executing: " and "failed to run command '" are no
    // longer of Git's own unambiguous form for the hiding - TestGit458R16)
    CHECK(!SalGitLineIsGitOwn("Executing: make test") && !SalGitLineIsGitOwn("failed to run command 'x': y"));

    // idempotent (SalGitRunMessage redacts twice)
    for (const char* s : {p2, p3})
        CHECK(SalGitRedact(SalGitRedact(s)) == SalGitRedact(s));

    // linear (TestGit458R12's bound): pairs that undo an unbounded hiding, the line that failed searched far back
    {
        auto rep = [](const std::string& unit, size_t n)
        {
            std::string s;
            while (s.size() < n)
                s += unit;
            return s;
        };
        const size_t MiB = 1024 * 1024;
        std::vector<std::string> inputs = {
            rep("a\n", 200000) + "x; }: -c: line 1: syntax error near unexpected token `}'\nx; }: -c: line 1: `x; }'\n",
            rep("p\nx; }: -c: line 2: syntax error near unexpected token `}'\np\nx; }: -c: line 2: `x; }'\n", MiB),
            rep("w\n", 200000) + "x y: line 999999999: x: command not found\n",
            rep("nosuch\n", 200000) + "nosuch: line 999999999: nosuch: command not found\n",
            rep("vault13: locked\nnosuch --t=S\nnosuch --x: line 2: nosuch: command not found\n", MiB),
            rep("q\n_: line 1: q: command not found\n", MiB),
        };
        for (const std::string& t : inputs)
        {
            DWORD t0 = ThreadCpuMs();
            std::string a = SalGitRedact(t);
            DWORD t1 = ThreadCpuMs();
            std::string m = SalGitLogExcerpt(t, 64 * 1024);
            DWORD t2 = ThreadCpuMs();
            CSalGitOutputBuffer b;
            for (size_t p = 0; p < t.size();)
            {
                size_t e = t.find('\n', p);
                if (e == std::string::npos)
                    e = t.size();
                b.Add(t.substr(p, e - p), false, (p / 7) % 3 != 0); // (the streams mixed)
                p = e + 1;
            }
            DWORD t3 = ThreadCpuMs();
            CHECK(t1 - t0 < LINEAR_COST_LIMIT_MS);
            CHECK(t2 - t1 < LINEAR_COST_LIMIT_MS);
            CHECK(t3 - t2 < LINEAR_COST_LIMIT_MS);
            if (t1 - t0 >= LINEAR_COST_LIMIT_MS || t2 - t1 >= LINEAR_COST_LIMIT_MS || t3 - t2 >= LINEAR_COST_LIMIT_MS)
                printf("  458 R14 cost: %zu B: redact %lu ms, log %lu ms, window %lu ms\n", t.size(), t1 - t0, t2 - t1, t3 - t2);
        }
    }
}

// 458 review round 15 - security before readability (the maintainer's decision of 2026-12-08, SalGitEchoScanBack):
// a shell's echo hides every earlier line of its stream back to the step's start but Git's own and empty ones; less
// only on positive proof. The texts are Git 2.51.1's stderr (probe/r15)
static void TestGit458R15()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    // the progress window as the plug-in feeds it: the reader's pieces (CSalGitLineBuffer, here in pieces of
    // 'chunk' bytes), a stdout line between every two when 'between'
    auto window = [](const std::string& err, size_t chunk = 4096, const char* between = nullptr)
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git fetch origin");
        CSalGitLineBuffer lb(64 * 1024);
        auto on = [&](const std::string& l, bool cr)
        {
            if (between != nullptr)
                b.Add(between, false, false);
            b.Add(l, cr, true, true);
        };
        for (size_t p = 0; p < err.size(); p += chunk)
            lb.Feed(err.data() + p, (std::min)(chunk, err.size() - p), on);
        if (!lb.Rest().empty())
            b.Add(lb.Rest(), false, true, true);
        return b.Text();
    };
    // 'secret' reaches no sink: the redaction, the log, the message, the window (whole, in pieces of 1 / 3 bytes,
    // with a stdout line between); the redaction is 'want' when given
    auto hidden = [&](const std::string& err, const char* secret, const char* want = nullptr)
    {
        std::string r = SalGitRedact(err);
        CHECK(none(r, secret));
        if (want != nullptr)
        {
            CHECK(r == want);
            if (r != want)
                printf("  458 R15: got\n%s  want\n%s", r.c_str(), want);
        }
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        for (size_t chunk : {(size_t)4096, (size_t)1, (size_t)3})
        {
            std::string w = window(err, chunk), m = window(err, chunk, "Updating 1111111..2222222");
            CHECK(none(w, secret) && none(m, secret));
            if (!none(w, secret))
                printf("  458 R15 window: %s\n", w.c_str());
        }
        CHECK(SalGitRedact(r) == r); // (idempotent: the message redacts twice)
    };

    // 1 (MUST): bash failed on an earlier line with an indirect program name, the last line names it literally (A1,
    // A2, A4) - no line number bounds the hiding any more
    hidden("export VAULT_TOKEN=SEKA1\n\"${VAULT:-vault15}\" login || exit 1\nvault15 read -field=password secret/git get: line 2: vault15: "
           "command not found\nfatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n",
           "SEKA1",
           "***\n***\n***: line 2: ***: command not found\nfatal: could not read Username for 'https://127.0.0.1': terminal prompts "
           "disabled\n");
    hidden("export VAULT_TOKEN=SEKA2\ncommand vault15 login || exit 1\nvault15 read x get: line 2: vault15: command not found\n", "SEKA2",
           "***\n***\n***: line 2: ***: command not found\n");
    hidden("export TOK=SEKA4\nP=vault15; $P login || exit 1\nvault15 read: line 2: vault15: command not found\n", "SEKA4",
           "***\n***\n***: line 2: ***: command not found\n");
    // ... A3: the last line is reached and fails too - the window never shows the secret between the two echoes
    {
        std::string first = "export VAULT_TOKEN=SEKA3\n\"${VAULT:-vault15}\" login\nvault15 read x get: line 2: vault15: command not found\n";
        CHECK(none(window(first), "SEKA3") && none(window(first, 1), "SEKA3"));
        hidden(first + "export VAULT_TOKEN=SEKA3\n\"${VAULT:-vault15}\" login\nvault15 read x get: line 3: vault15: command not found\n",
               "SEKA3");
    }
    // ... a word bash names that no line holds, an empty line in the command
    hidden("export T=SEKA5\n\n$P x: line 3: vault: command not found\n", "SEKA5", "***\n\n***: line 3: ***: command not found\n");

    // 2 (MUST): two commands that end in the same line (two credential helpers) - nothing a scan hid is shown
    // again (B4, B1, B5)
    hidden("export T=SEKB4\nf15 get: line 2: f15: command not found\nf15 get: line 1: f15: command not found\nfatal: could not read "
           "Username for 'https://127.0.0.1': terminal prompts disabled\n",
           "SEKB4",
           "***\n***: line 2: ***: command not found\n***: line 1: ***: command not found\nfatal: could not read Username for "
           "'https://127.0.0.1': terminal prompts disabled\n");
    hidden("export T=SEKB1\nexport U=x\nf15 get: line 3: f15: command not found\nexport U=x\nf15 get: line 2: f15: command not found\n",
           "SEKB1", "***\n***\n***: line 3: ***: command not found\n***\n***: line 2: ***: command not found\n");
    hidden("export T=SEKB5\nf15 get: line 2: f15: command not found\nf15 --verbose get: line 1: f15: command not found\n", "SEKB5");
    // ... bash's syntax error pair: the lines before the earlier echo are hidden whatever they look
    // like (a here-document's "Executing: " line - the matrix's phrase cases, measured)
    hidden("export TOK=SEKPA )\ncat >&2 <<'E13'\nExecuting: deploy ph13\nE13\nnosuch13 --x: -c: line 1: syntax error near unexpected "
           "token `)'\nexport TOK=SEKPA )\ncat >&2 <<'E13'\nExecuting: deploy ph13\nE13\nnosuch13 --x: -c: line 1: `export TOK=SEKPA )'\n",
           "SEKPA");

    // 3 (SHOULD): a CR at the end of $0's lines (a helper read from a file with Windows line ends) - the CR before
    // ": " is the line's, in every sink and in the window's reader (C9)
    hidden("export T=SEKC9\r\nnosuch15 x\r: line 2: nosuch15: command not found\n", "SEKC9",
           "***\r\n***: line 2: ***: command not found\n");
    hidden("export TOK=SEKC9B\r\nnosuch13\r: line 2: nosuch13\r: command not found\n", "SEKC9B",
           "***\r\n***: line 2: ***: command not found\n");
    hidden("nosuch13 --token=SEKC9C\r\nnosuch13 )\r: -c: line 2: syntax error near unexpected token `)'\nnosuch13 --token=SEKC9C\r\n"
           "nosuch13 )\r: -c: line 2: `nosuch13 )\r'\n",
           "SEKC9C");
    CHECK(SalGitLineEnd("a\r: line 2: b\rc\nd", 0) == 13 && SalGitLineEnd("a\r\n", 0) == 1 && SalGitLineEnd("a\r:x", 0) == 1 &&
          SalGitLineEnd("abc", 0) == std::string::npos && SalGitCrInLine("x\r: ", 1) && !SalGitCrInLine("x\r:", 1));
    {
        // the reader: a CR held across pieces, a progress line still ends at its CR, "\r\n" as before
        CSalGitLineBuffer b(64);
        std::vector<std::string> got;
        std::vector<bool> crs;
        auto on = [&](const std::string& l, bool cr)
        {
            got.push_back(l);
            crs.push_back(cr);
        };
        const char* t = "50%\r60%\rx y\r: line 2: z\r\nlast\r:";
        for (const char* p = t; *p != 0; p++)
            b.Feed(p, 1, on);
        CHECK(got.size() == 4 && got[0] == "50%" && crs[0] && got[1] == "60%" && crs[1] && got[2] == "x y\r: line 2: z" && crs[2] &&
              got[3].empty() && !crs[3]);
        CHECK(b.Rest() == "last\r:");
        b.Clear();
        CHECK(b.Rest().empty());
    }

    // 4 (NOTE): a script named without a folder ("bash check.sh" in a hook) is no proof - a configured command's last
    // line may run a script found on PATH: over-hidden, a documented limit (the file system is not asked: the sinks
    // are pure and the log and the message are written after the run)
    CHECK(SalGitRedact("src/a.c:3: warning: unused\ncheck.sh: line 3: clang-tidy: command not found\n") ==
          "***\n***: line 3: ***: command not found\n");

    // 5 (NOTE): bash's line 1 with the failed word alone on the last line - $0's earlier lines are hidden (C17)
    hidden("\"${P:-nosuch15}\" SEKC17 || exit 2\necho ok\nnosuch15: line 1: nosuch15: command not found\n", "SEKC17",
           "***\n***\n***: line 1: ***: command not found\n");

    // met on the way: a script's path with a folder is no proof when a line before holds the failed word - a
    // configured command whose last line runs a script (the matrix's lastscript cases, measured); a hook's own
    // error after its lint output stays readable
    hidden("export TOK=SEKLS\nnosuch13 --x\n./check13.sh: line 2: nosuch13: command not found\n", "SEKLS",
           "***\n***\n./check13.sh: line 2: ***: command not found\n"); // (458 review round 16, the final rule: $0 a path: kept, its failed word not)
    hidden("nosuch13 --token=SEKLS2\nC:/W/home/bin/check13.sh: line 1: nosuch13: command not found\n", "SEKLS2");
    {
        const char* hook = "src/a.c:3: error: missing semicolon\n1 problem (1 error, 0 warnings)\nC:/W/hooks/pre-commit: line 4: "
                           "nosuchlint13: command not found\n";
        // (458 review round 16, the final rule: the lint output and the failed word hidden, the accepted cost)
        CHECK(SalGitRedact(hook) == "***\n***\nC:/W/hooks/pre-commit: line 4: ***: command not found\n");
        std::string w = window(hook);
        CHECK(w.find("***\r\n***\r\nC:/W/hooks/pre-commit: line 4: ***: command not found") != std::string::npos);
    }

    // linear (TestGit458R12's bound): kept script echoes with huge line numbers, pairs, CRs held in the reader
    {
        auto rep = [](const std::string& unit, size_t n)
        {
            std::string s;
            while (s.size() < n)
                s += unit;
            return s;
        };
        const size_t MiB = 1024 * 1024;
        std::vector<std::string> inputs = {
            rep("lint\n./s.sh: line 999999999: x: command not found\n", MiB),
            rep("x --y\n./s.sh: line 999999999: x: command not found\n", MiB),
            rep("a\nb\nf: line 3: f: command not found\n", MiB),
            rep("a\r: line 2: b\r", MiB),
            rep("w\n", 200000) + "q: line 1: q: command not found\n",
        };
        for (const std::string& t : inputs)
        {
            DWORD t0 = ThreadCpuMs();
            std::string a = SalGitRedact(t);
            DWORD t1 = ThreadCpuMs();
            std::string w = window(t);
            DWORD t2 = ThreadCpuMs();
            CHECK(t1 - t0 < LINEAR_COST_LIMIT_MS);
            CHECK(t2 - t1 < LINEAR_COST_LIMIT_MS);
            if (t1 - t0 >= LINEAR_COST_LIMIT_MS || t2 - t1 >= LINEAR_COST_LIMIT_MS)
                printf("  458 R15 cost: %zu B: redact %lu ms, window %lu ms\n", t.size(), t1 - t0, t2 - t1);
        }
    }
}

// 458 review round 16 - the maintainer's FINAL rule (decisions.md "Security before readability", SalGitEchoScanBack):
// every shell's echo hides every earlier line of its stream back to the step's start except Git's own unambiguous
// lines (SalGitLineIsGitOwn) and empty ones - no proof about $0 skips it; a proof decides only whether the echo line
// keeps its $0. The texts are Git 2.51.1's stderr (probe/r16/err, the reviewer's D / E cases)
static void TestGit458R16()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    // the progress window as the plug-in feeds it: the reader's pieces (CSalGitLineBuffer, in pieces of 'chunk'
    // bytes), a stdout line between every two when 'between'
    auto window = [](const std::string& err, size_t chunk = 4096, const char* between = nullptr)
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git fetch origin");
        CSalGitLineBuffer lb(64 * 1024);
        auto on = [&](const std::string& l, bool cr)
        {
            if (between != nullptr)
                b.Add(between, false, false);
            b.Add(l, cr, true, true);
        };
        for (size_t p = 0; p < err.size(); p += chunk)
            lb.Feed(err.data() + p, (std::min)(chunk, err.size() - p), on);
        if (!lb.Rest().empty())
            b.Add(lb.Rest(), false, true, true);
        return b.Text();
    };
    // 'secret' reaches no sink (the redaction, the log, the message, the window whole / in pieces of 1 and 3 bytes /
    // with a stdout line between); the redaction is 'want' when given
    auto hidden = [&](const std::string& err, const char* secret, const char* want = nullptr)
    {
        std::string r = SalGitRedact(err);
        CHECK(none(r, secret));
        if (want != nullptr)
        {
            CHECK(r == want);
            if (r != want)
                printf("  458 R16: got\n%s  want\n%s", r.c_str(), want);
        }
        CHECK(none(SalGitLogExcerpt(err, 64 * 1024), secret));
        CHECK(none(SalGitRunMessage(err, "", false), secret));
        for (size_t chunk : {(size_t)4096, (size_t)1, (size_t)3})
        {
            std::string w = window(err, chunk), m = window(err, chunk, "Updating 1111111..2222222");
            CHECK(none(w, secret) && none(m, secret));
            if (!none(w, secret) || !none(m, secret))
                printf("  458 R16 window: %s\n", (none(w, secret) ? m : w).c_str());
        }
        CHECK(SalGitRedact(r) == r); // (idempotent: the message redacts twice)
    };
    // nothing of 'err' changes in any sink
    auto readable = [&](const std::string& err)
    {
        std::string r = SalGitRedact(err);
        CHECK(r == err);
        if (r != err)
            printf("  458 R16 readable: got\n%s  want\n%s", r.c_str(), err.c_str());
        CHECK(SalGitLogExcerpt(err, 64 * 1024).find("***") == std::string::npos);
        CHECK(SalGitRunMessage(err, "", false).find("***") == std::string::npos);
        for (size_t chunk : {(size_t)4096, (size_t)1})
            CHECK(window(err, chunk, "Updating 1111111..2222222").find("***") == std::string::npos);
    };

    // MUST 1: an empty $0 (its last line empty: D1, D10 with CR line ends, E3 a command that begins with an empty
    // line), a shell's name (D3 "/usr/bin/bash", D4 "bash", D13 "/bin/sh", E4 "exec /bin/bash"), "environment" (D12),
    // a placeholder (E1 "--") - each was taken for proof that $0 is no command's text and skipped the scan back
    hidden("export TOK=S3CRET\nnosuch16 x\n: line 2: nosuch16: command not found\n", "S3CRET",
           "***\n***\n: line 2: ***: command not found\n");
    hidden("export TOK=S3CRET\r\nnosuch16 x\r\n: line 2: nosuch16: command not found\n", "S3CRET",
           "***\r\n***\r\n: line 2: ***: command not found\n");
    hidden("export SSHPASS=S3CRET\nnosuch16 -e\n: line 2: nosuch16: command not found\nexport SSHPASS=S3CRET\nnosuch16 -e\n: line 3: -o: "
           "command not found\nfatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand "
           "the repository exists.\n",
           "S3CRET",
           "***\n***\n: line 2: ***: command not found\n***\n***\n: line 3: ***: command not found\nfatal: Could not read from remote "
           "repository.\n\nPlease make sure you have the correct access rights\nand the repository exists.\n");
    hidden("export T=S3CRET\nnosuch16\n/usr/bin/bash: line 2: nosuch16: command not found\nAborting commit due to empty commit message.\n",
           "S3CRET", "***\n***\n***: line 2: ***: command not found\nAborting commit due to empty commit message.\n");
    hidden("export TOK=S3CRET\nnosuch16 x\nbash: line 2: nosuch16: command not found\n", "S3CRET",
           "***\n***\n***: line 2: ***: command not found\n");
    hidden("export TOK=S3CRET\nnosuch16 x\nenvironment: line 2: nosuch16: command not found\nexport TOK=S3CRET\nnosuch16 x\nenvironment: "
           "line 3: environment: command not found\n",
           "S3CRET", "***\n***\n***: line 2: ***: command not found\n***\n***\n***: line 3: ***: command not found\n");
    hidden("export SSHPASS=S3CRET\nnosuch16\n/bin/sh: line 2: nosuch16: command not found\n/bin/sh: line 0: /bin/sh: SendEnv=GIT_PROTOCOL: "
           "invalid option name\nfatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand "
           "the repository exists.\n",
           "S3CRET",
           "***\n***\n***: line 2: ***: command not found\n***: line 0: ***: ***: ***\nfatal: Could not read from remote repository.\n\n"
           "Please make sure you have the correct access rights\nand the repository exists.\n");
    hidden("export TOK=S3CRET\nnosuch16 x || exit 1\n--: line 2: nosuch16: command not found\n", "S3CRET",
           "***\n***\n***: line 2: ***: command not found\n");
    hidden("\n  sshpass -p S3CRET ssh\n: line 2: sshpass: command not found\n\n  sshpass -p S3CRET ssh\n: line 3: -o: command not found\nfatal: "
           "Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand the repository exists.\n",
           "S3CRET",
           "\n***\n: line 2: ***: command not found\n\n***\n: line 3: ***: command not found\nfatal: Could not read from remote "
           "repository.\n\nPlease make sure you have the correct access rights\nand the repository exists.\n");
    hidden("export TOK=S3CRET\nnosuch16 x\nexec /bin/bash: line 2: nosuch16: command not found\n", "S3CRET",
           "***\n***\n***: line 2: ***: command not found\n");
    // ... the placeholders "-" and "_", a "-c:" syntax error after a shell's name
    hidden("export TOK=SEK16P\nnosuch16 x\n-: line 2: nosuch16: command not found\n", "SEK16P",
           "***\n***\n***: line 2: ***: command not found\n");
    hidden("export TOK=SEK16U\nnosuch16 x\n_: line 2: nosuch16: command not found\n", "SEK16U",
           "***\n***\n***: line 2: ***: command not found\n");
    hidden("export TOK=SEK16C )\nbash: -c: line 1: syntax error near unexpected token `)'\n", "SEK16C",
           "***\n***: -c: line 1: syntax error near unexpected token ***\n");

    // MUST 2: a script's path as $0's last line (D5 an unbound variable, D6 a readonly variable, D7 "<path> get") -
    // the echo line keeps a path's $0, the lines before it are hidden, and so is its failed word when it hid a line
    // (bash names the word it expanded: "$TOK" run as a command); a path with an argument is no script
    hidden("set -u\nexport TOK=S3CRET; echo \"$UNDEF16\"\n/usr/bin/true: line 2: UNDEF16: unbound variable\n", "S3CRET",
           "***\n***\n/usr/bin/true: line 2: ***: unbound variable\n");
    hidden("export TOK=SEK16X; $TOK\n/usr/bin/true: line 1: SEK16X: command not found\n", "SEK16X",
           "***\n/usr/bin/true: line 1: ***: command not found\n");
    hidden("export TOK=x\n$TOK > ~/SEK16F/out\n/usr/bin/true: line 2: /home/x/SEK16F/out: No such file or directory\n", "SEK16F",
           "***\n***\n/usr/bin/true: line 2: ***: No such file or directory\n");
    hidden("export SSHPASS=S3CRET; UID=1\n/usr/bin/ssh: line 1: UID: readonly variable\nfatal: Could not read from remote repository.\n\nPlease "
           "make sure you have the correct access rights\nand the repository exists.\n",
           "S3CRET",
           "***\n/usr/bin/ssh: line 1: ***: readonly variable\nfatal: Could not read from remote repository.\n\nPlease make sure you have "
           "the correct access rights\nand the repository exists.\n");
    hidden("set -u; T=S3CRET; : \"$UNDEF16\"\n/usr/bin/false get: line 1: UNDEF16: unbound variable\nfatal: could not read Username for "
           "'https://127.0.0.1': terminal prompts disabled\n",
           "S3CRET",
           "***\n***: line 1: ***: unbound variable\nfatal: could not read Username for 'https://127.0.0.1': terminal prompts disabled\n");
    // ... round 15's "left" case: the program run indirectly on an earlier line, a script as the last line
    hidden("export T=SEK16L\n$P x\n./check.sh: line 2: nosuch: command not found\n", "SEK16L",
           "***\n***\n./check.sh: line 2: ***: command not found\n");
    hidden("export T=SEK16M\nnosuch x\n./check.sh: line 2: nosuch: command not found\n", "SEK16M",
           "***\n***\n./check.sh: line 2: ***: command not found\n");
    // ... a path with an argument as $0's last line keeps nothing of it (a base64 token holds '/' and '+')
    hidden("export T=x; nosuch16\n/usr/local/bin/helper store aB3/xYz9+SEK16B: line 1: nosuch16: command not found\n", "SEK16B",
           "***\n***: line 1: ***: command not found\n");
    hidden("export T=x; nosuch16\n/usr/bin/helper SEK16H: line 1: nosuch16: command not found\n", "SEK16H");
    // ... a file's name alone is no ssh message: a configured command whose last line is that path
    hidden("export T=SEK16S; nosuch16\n/home/x/.ssh/config: line 1: nosuch16: command not found\n", "SEK16S",
           "***\n/home/x/.ssh/config: line 1: ***: command not found\n");
    hidden("echo SEK16T\nC:/x/.ssh/config get: line 1: SEK16T: command not found\n", "SEK16T", "***\n***: line 1: ***: command not found\n");

    // SHOULD (E2): a command's line like a diffstat line - Git's own form is only the decision's set
    hidden("  printf %s S3CRET | 2>/dev/null tee /dev/null\nnosuch16: line 2: nosuch16: command not found\n", "S3CRET",
           "***\n***: line 2: ***: command not found\n");
    for (const char* line : {" src/S3CRET | 2 +-", " 1 file changed S3CRET", " rename S3CRET", " create mode S3CRET", "Total S3CRET",
                             "Updating S3CRET", "Your branch S3CRET", "Switched to S3CRET", "Cloning into S3CRET", "Executing: S3CRET",
                             "*** S3CRET", "***S3CRET", " ! curl -u b:S3CRET x", " * [x] printf %s S3CRET", " * [new branchx] S3CRET",
                             "Counting objects: 5, S3CRET", "Counting objects: 50% (1/S3CRET)", "Fast-forward S3CRET", "Auto-merging S3CRET",
                             "CONFLICT (S3CRET", "Entering 'S3CRET'", "HEAD is now at S3CRET", "Rebasing (S3CRET", "   abcd..ef S3CRET",
                             " + 1234 S3CRET"})
    {
        std::string t = std::string(line) + "\nnosuch16 x: line 2: nosuch16: command not found\n";
        hidden(t, "S3CRET");
        CHECK(!SalGitLineIsGitOwn(line));
        if (SalGitLineIsGitOwn(line))
            printf("  458 R16 Git's own: %s\n", line);
    }
    // ... exactly the decision's set stays
    for (const char* line : {"fatal: x", "error: x", "warning: x", "hint: x", "remote: x", "From https://h/x", "To https://h/x",
                             " * [new branch]      main       -> origin/main", "   1111111..2222222  main -> origin/main",
                             " + 1111111...2222222 main -> main (forced update)", " ! [rejected]        main -> main (fetch first)",
                             " ! [remote rejected] main -> main (pre-receive hook declined)", " - [deleted]         x",
                             " = [up to date]      main -> main", " t [tag update]      v1 -> v1", " * [new tag]         v1 -> v1",
                             "Receiving objects:  50% (1/2)", "Receiving objects: 100% (2/2), 1.20 MiB | 2.00 MiB/s, done.",
                             "Resolving deltas: 100% (1/1), completed with 1 local object.", "Enumerating objects: 5, done.",
                             "remote: Counting objects: 100% (3/3), done.", "Rebasing (3/12)", "Updating files: 100% (5/5), done.",
                             "Uploading LFS objects: 100% (1/1), 12 B | 0 B/s, done.", "Writing objects:  33% (1/3)",
                             "Checking connectivity: 1503", "Compressing objects: 100% (2/2), done.   ",
                             "Receiving objects:  10% (1/10), 512 bytes | 512.00 KiB/s"})
    {
        CHECK(SalGitLineIsGitOwn(line));
        if (!SalGitLineIsGitOwn(line))
            printf("  458 R16 not Git's own: %s\n", line);
        std::string t = "export T=SEK16G\n" + std::string(line) + "\nnosuch16 x: line 3: nosuch16: command not found\n";
        hidden(t, "SEK16G", ("***\n" + std::string(line) + "\n***: line 3: ***: command not found\n").c_str());
    }

    // ordinary Git failures without a shell's echo marker stay whole (a pathspec, a rejected push, a missing
    // repository, a refused key, a host not found, a conflict, Git LFS)
    readable("error: pathspec 'nosuch.txt' did not match any file(s) known to git\n");
    readable("To https://example.invalid/r.git\n ! [rejected]        main -> main (fetch first)\nerror: failed to push some refs to "
             "'https://example.invalid/r.git'\nhint: Updates were rejected because the remote contains work that you do not\nhint: have "
             "locally.\n");
    readable("remote: Repository not found.\nfatal: repository 'https://example.invalid/x/y.git/' not found\n");
    readable("git@127.0.0.1: Permission denied (publickey).\nfatal: Could not read from remote repository.\n\nPlease make sure you have the "
             "correct access rights\nand the repository exists.\n");
    readable("ssh: Could not resolve host name nosuch.invalid: Name or service not known\nfatal: Could not read from remote repository.\n");
    readable("fatal: unable to access 'https://nosuch.invalid/x.git/': Could not resolve host: nosuch.invalid\n");
    readable("Auto-merging a.c\nCONFLICT (content): Merge conflict in a.c\nAutomatic merge failed; fix conflicts and then commit the result.\n");
    readable("batch response: This repository is over its data quota. Account responsible for LFS bandwidth should purchase more data "
             "packs to restore access.\nerror: failed to push some refs to 'https://example.invalid/x.git'\n");
    readable("Downloading big.bin (12 MB)\nError downloading object: big.bin (abc1234): Smudge error: Error downloading big.bin "
             "(abc1234): batch response: Repository or object not found: https://example.invalid/x.git/info/lfs/objects/batch\n");
    // ... ssh's configuration error and a script's own error stay readable as lines (nothing before them)
    readable("/home/x/.ssh/config: line 2: Bad configuration option: usekeychain\n/home/x/.ssh/config: terminating, 1 bad configuration "
             "options\nfatal: Could not read from remote repository.\n\nPlease make sure you have the correct access rights\nand the "
             "repository exists.\n");
    readable("C:\\\\Users\\\\John Doe/.ssh/config: line 2: Bad configuration option: usekeychain\n");
    readable("/repo/my hooks/check.sh: line 1: tool: command not found\n");
    readable("C:/Users/John Doe/my repo/.git/hooks/pre-commit: line 3: clang-tidy: command not found\n");
    readable("warning: the index is stale\nhint: run make lint\nerror: 1 problem\n/repo/my hooks/pre-commit: line 5: tool: command not "
             "found\n");

    // the accepted cost (the maintainer's): a hook's / a program's own output before any echo of the same stream is
    // hidden - lint output before a script's error under a folder (and the failed word of that echo), a nested
    // "bash -c", ssh's first bad option
    CHECK(SalGitRedact("src/a.c:3: error: missing semicolon\n/repo/my hooks/check.sh: line 3: tool: command not found\n") ==
          "***\n/repo/my hooks/check.sh: line 3: ***: command not found\n");
    CHECK(SalGitRedact("lint: 1 file checked\nbash: line 1: nosuchlint16: command not found\n") ==
          "***\n***: line 1: ***: command not found\n");
    CHECK(SalGitRedact("/home/x/.ssh/config: line 2: Bad configuration option: usekeychain\n/home/x/.ssh/config: line 3: Bad configuration "
                       "option: addkeystoagentx\n") ==
          "***: line 2: ***: ***\n/home/x/.ssh/config: line 3: Bad configuration option: addkeystoagentx\n");
    // ... a script whose file name holds a space keeps nothing of its $0 (no proof it is a path)
    CHECK(SalGitRedact("/repo/hooks/my check: line 1: tool: command not found\n") == "***: line 1: ***: command not found\n");
    CHECK(SalGitEchoIsScript("/repo/my hooks/check.sh") && SalGitEchoIsScript("C:/Users/John Doe/r/.git/hooks/pre-commit") &&
          SalGitEchoIsScript("/usr/bin/true") && SalGitEchoIsScript("./check.sh"));
    CHECK(!SalGitEchoIsScript("/usr/bin/false get") && !SalGitEchoIsScript("/usr/local/bin/helper store aB3/xYz9+q") &&
          !SalGitEchoIsScript("/usr/bin/bash") && !SalGitEchoIsScript("exec /bin/bash") && !SalGitEchoIsScript("bash") &&
          !SalGitEchoIsScript("--") && !SalGitEchoIsScript("") && !SalGitEchoIsScript("check.sh"));

    // NOTE: the reader passes a progress line that a CR ends on at once (a stall showed it only with the next byte);
    // any other line's CR is still held until the next two characters show it (round 15, 3)
    {
        std::vector<std::pair<std::string, bool>> got;
        CSalGitLineBuffer lb(64 * 1024);
        auto on = [&](const std::string& l, bool cr)
        { got.push_back({l, cr}); };
        auto feed = [&](const char* t)
        { lb.Feed(t, strlen(t), on); };
        feed("Receiving objects:  50% (1/2)\r");
        CHECK(got.size() == 1 && got[0].first == "Receiving objects:  50% (1/2)" && got[0].second);
        feed("remote: Counting objects: 100% (3/3), done.\r");
        CHECK(got.size() == 2 && got[1].first == "remote: Counting objects: 100% (3/3), done." && got[1].second);
        feed("\n"); // ("\r\n": the empty line after it, as before)
        CHECK(got.size() == 3 && got[2].first.empty() && !got[2].second);
        feed("nosuch x\r");
        CHECK(got.size() == 3 && lb.Rest() == "nosuch x\r");
        feed(": line 2: nosuch: command not found\n");
        CHECK(got.size() == 4 && got[3].first == "nosuch x\r: line 2: nosuch: command not found");
        feed("Counting objects: 5, S3CRET\r"); // (no progress of Git's exact form: held)
        CHECK(got.size() == 4);
    }
    // ... safe: a progress line before a marker that a CR and ": " follow - hidden all the same in every sink
    hidden("export T=SEK16N\nCounting objects: 50% (1/2)\r: line 2: nosuch: command not found\n", "SEK16N");
    hidden("Receiving objects:  50% (1/2)\rexport T=SEK16O\r\nnosuch16 x: line 2: nosuch16: command not found\n", "SEK16O");

    // met on the way: the window's status line takes Git's exact progress form only - the wider classifier put the
    // text after a comma into Amount ("Token: 5, <secret>", a line of an echoed command)
    {
        CHECK(SalGitProgressClassify("Token: 5, SEK16W").IsProgress && SalGitProgressClassify("Token: 5, SEK16W").Amount == "SEK16W");
        CHECK(!SalGitProgressForStatus("Token: 5, SEK16W").IsProgress && SalGitProgressForStatus("Token: 5, SEK16W").Amount.empty());
        CHECK(!SalGitProgressForStatus("Counting objects: 5, sshpass -p SEK16W").IsProgress);
        CHECK(!SalGitProgressForStatus("remote: Compressing objects: 50% (1/2), SEK16W | x").IsProgress);
        // ... Git's own progress lines keep their phase, counts, amount and rate
        for (const char* g : {"Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s", "remote: Counting objects: 100% (12/12), done.",
                              "Enumerating objects: 1503, done.", "Checking connectivity: 1503",
                              "Resolving deltas: 100% (1/1), completed with 1 local object.", "Rebasing (3/12)",
                              "Unpacking objects: 100% (3/3), 255 bytes | 21.00 KiB/s, done.",
                              "Filtering content: 100% (2/2), 1.20 MiB | 0 bytes/s, done.", "Updating files: 100% (5/5), done.",
                              "Writing objects: 100% (3/3), 260 bytes | 260.00 KiB/s, done.", "remote: Total 3 (delta 0)"})
        {
            CSalGitProgressLine a = SalGitProgressClassify(g), b = SalGitProgressForStatus(g);
            CHECK(a.IsProgress == b.IsProgress && a.Phase == b.Phase && a.Name == b.Name && a.Done == b.Done && a.Total == b.Total &&
                  a.Percent == b.Percent && a.Amount == b.Amount && a.Rate == b.Rate && a.Server == b.Server);
        }
        CHECK(SalGitProgressForStatus("Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s").Rate == "2.00 MiB/s");
    }

    // linear: 1 MiB lines, 100,000 lines, many markers (the text and the window)
    {
        auto rep = [](const std::string& unit, size_t bytes)
        {
            std::string s;
            while (s.size() < bytes)
                s += unit;
            return s;
        };
        const size_t MiB = 1024 * 1024;
        std::vector<std::string> inputs = {
            std::string(MiB, 'a') + "\n" + std::string(MiB, 'b') + ": line 1: x: command not found\n",
            rep("plain line\n", 100000 * 11) + "x: line 2: x: command not found\n",
            rep("p\n: line 1: x: command not found\n", MiB),
            rep("export T=S\nbash: line 2: x: command not found\n", MiB),
            rep("Receiving objects:  50% (1/2)\r", MiB) + "x: line 2: y: oops\n",
            rep("q\r: line 1: q\r: command not found\n", MiB),
        };
        for (const std::string& t : inputs)
        {
            DWORD t0 = ThreadCpuMs();
            std::string a = SalGitRedact(t);
            DWORD t1 = ThreadCpuMs();
            std::string m = SalGitRunMessage(t, "", false);
            DWORD t2 = ThreadCpuMs();
            std::string w = window(t);
            DWORD t3 = ThreadCpuMs();
            CHECK(t1 - t0 < LINEAR_COST_LIMIT_MS && t2 - t1 < LINEAR_COST_LIMIT_MS && t3 - t2 < LINEAR_COST_LIMIT_MS);
            if (t1 - t0 >= LINEAR_COST_LIMIT_MS || t2 - t1 >= LINEAR_COST_LIMIT_MS || t3 - t2 >= LINEAR_COST_LIMIT_MS)
                printf("  458 R16 cost: %zu B: redact %lu ms, message %lu ms, window %lu ms\n", t.size(), t1 - t0, t2 - t1, t3 - t2);
        }
    }
}

// 458 review round 17 (MUST 1): a cut text - the plug-in keeps the first 1 MiB of stderr (CGcResult::ErrCut), stdout
// to the run's limit (OutCut), SalGitLogExcerpt cuts further, the window's reader passes at most 64 KiB of a line - may
// end inside a shell's echo before its marker; it ends as if an echo marker followed it
static void TestGit458R17()
{
    auto none = [](const std::string& s, const char* secret)
    { return s.find(secret) == std::string::npos; };
    // the reviewer's stream (m2.sh, measured: 400 files through the filter "export TOKEN=S3CRET<1500 J><LF>nosuch17 x",
    // 1,879,200 bytes of Git 2.51.1's stderr), 'files' files of it
    auto fixture = [](int files)
    {
        std::string cmd = "export TOKEN=S3CRET" + std::string(1500, 'J') + "\nnosuch17 x", all;
        for (int i = 0; i < files; i++)
            all += cmd + ": line 2: nosuch17: command not found\nerror: external filter '" + cmd + "' failed 127\nerror: external filter '" +
                   cmd + "' failed\n";
        return all;
    };
    // the cut sweep: 320 cuts 13 bytes apart around 64 KiB of a 40 files' stream, as stderr and as stdout (the
    // message's source when stderr is empty), the message and the log; without the cut flag some cut leaks (the
    // finding - the sweep sees it)
    {
        std::string all = fixture(40);
        int leaks = 0, leaksWithoutFlag = 0, n = 0;
        for (size_t c = 64 * 1024 - 2080; c < 64 * 1024 + 2080; c += 13, n++)
        {
            std::string t = all.substr(0, c);
            if (!none(SalGitRunMessage(t, "", false, true), "S3CRET") || !none(SalGitRunMessage("", t, false, false, true), "S3CRET") ||
                !none(SalGitLogExcerpt(t, 64 * 1024, true), "S3CRET") || !none(SalGitLogExcerpt(t, 16 * 1024, true), "S3CRET"))
                leaks++;
            if (!none(SalGitRunMessage(t, "", false), "S3CRET"))
                leaksWithoutFlag++;
        }
        CHECK(n == 320);
        CHECK(leaks == 0);
        CHECK(leaksWithoutFlag > 0);
        if (leaks != 0 || leaksWithoutFlag == 0)
            printf("  458 R17 cut sweep: %d of %d cuts leak (without the flag %d)\n", leaks, n, leaksWithoutFlag);
    }
    // SalGitLogExcerpt's own cut (limit + 1 MiB) of the reviewer's whole stream: leaked before
    CHECK(none(SalGitLogExcerpt(fixture(400), 64 * 1024), "S3CRET"));

    // a cut text: the lines back to the previous echo but Git's own and empty ones are hidden, the cut last line too
    CHECK(SalGitRedact("export T=S3CRET\n", true) == "***\n");
    CHECK(SalGitRedact("export T=S3CRET", true) == "***");
    CHECK(SalGitRunMessage("export T=S3CRET\nnosuch17 x", "", false, true) == "***\n***");
    CHECK(SalGitRunMessage("", "export T=S3CRET\nnosuch17 x", false, false, true) == "***\n***");
    CHECK(SalGitRedact("fatal: one\n\nexport T=S3CRET\nnosu", true) == "fatal: one\n\n***\n***");
    CHECK(SalGitRedact("a: line 1: b: command not found\nexport T=S3CRET\n", true) == "***: line 1: ***: command not found\n***\n");
    // ... a cut inside Git's quoted command, an address cut before its '@' (no address for the redaction)
    CHECK(SalGitRedact("error: external filter 'export T=S3CRET", true) == "error: external filter '***");
    CHECK(SalGitRedact("fatal: unable to access 'https://tok", true) == "***");
    // ... Git's own lines stay; an uncut text as before
    CHECK(SalGitRedact("Enumerating objects: 5, done.\nfatal: could not read from remote repository\n", true) ==
          "Enumerating objects: 5, done.\nfatal: could not read from remote repository\n");
    CHECK(SalGitRedact("export T=S3CRET\n") == "export T=S3CRET\n");
    CHECK(SalGitRunMessage("plain line\n", "", false) == "plain line");
    CHECK(SalGitLogExcerpt("plain line\n", 64 * 1024) == "plain line\n");

    // the window: a line longer than its reader passes (64 KiB) - its marker in the dropped rest
    {
        auto window = [](const std::string& err)
        {
            CSalGitOutputBuffer b;
            b.AddCommand("> git fetch origin");
            CSalGitLineBuffer lb(64 * 1024);
            lb.Feed(err.data(), err.size(), [&](const std::string& l, bool cr)
                    { b.Add(l, cr, true, true); });
            if (!lb.Rest().empty())
                b.Add(lb.Rest(), false, true, true);
            return b.Text();
        };
        std::string w(70000, 'x');
        std::string t = window("hint: before\nexport T=S3CRET\n" + w + ": line 2: " + w + ": command not found\nfatal: after\n");
        CHECK(t == "> git fetch origin\r\nhint: before\r\n***\r\n***\r\nfatal: after");
        // ... a long line of Git's own form stays, a short one as before
        std::string r = window("hint: before\nremote: " + w + "\n");
        CHECK(r == "> git fetch origin\r\nhint: before\r\nremote: " + w.substr(0, 64 * 1024 - 8));
        CHECK(window("plain line\n") == "> git fetch origin\r\nplain line");
    }
}

static void TestGit458()
{
    TestGit458R4();
    TestGit458R5();
    TestGit458R6();
    TestGit458R8();
    TestGit458R9();
    TestGit458R10();
    TestGit458R11();
    TestGit458R12();
    TestGit458R13();
    TestGit458R14();
    TestGit458R15();
    TestGit458R16();
    TestGit458R17();
    TestGit458R2();
    TestGitConfigLog458R1();
    TestGitPartialCase458R1();
    TestGitApplyEdits458();
    TestGitClientGone458();
    TestGitLfsSsh458();
    TestGitUrlMatchEscapes458();
    TestGitSshAncestors458();
    TestGitRefuseFor458();
    TestGitUserPrograms458();
    TestGitSshAlias458();
    TestGitUrlOf458();
    TestGitUseHttpPath458();
    TestGitSshHost458();
    TestGitRefuseRule458();
    TestGitStoreName458();
    TestGitEraseWiped458();
    TestGitPort458();
    TestGitDecode458();
    TestGitPromptCase458();
    TestGitRefusedHeal458();
    TestGitPartialMatch458();
}

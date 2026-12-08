// R3 audit harness: salgitcred.h against Git 2.51.1's measured credential requests and prompts
// (helper.log of genv.sh runs: `git credential fill` and `git ls-remote` against srv.py)
#include <windows.h>
#include <cstdio>
#include "salgitcred.h"

static int fails = 0, checks = 0;
static void check(bool ok, const char* id, const char* what)
{
    checks++;
    if (!ok)
        fails++;
    printf("%s %-6s %s\n", ok ? "PASS" : "FAIL", id, what);
}

static CSalGitCredFields Req(const char* text)
{
    CSalGitCredFields f;
    if (!SalGitCredParseFields(text, &f))
        printf("  (request did not parse)\n");
    return f;
}

int main()
{
    // ---- A: an explicit default port. Measured: remote http://127.0.0.1:80/x.git -> Git's get
    // "protocol=http host=127.0.0.1:80"; url https://example.com:443/x.git -> host=example.com:443
    {
        std::vector<std::string> allowed = {SalGitCredAllowedOf("http://127.0.0.1:80/x.git")};
        CSalGitCredFields g = Req("protocol=http\nhost=127.0.0.1:80\nwwwauth[]=Basic realm=\"r3\"\n\n");
        printf("  allowed entry = '%s', Git's host = '%s'\n", allowed[0].c_str(), g.Host.c_str());
        check(SalGitCredHostAllowed(allowed, g.Protocol, g.Host), "A1", "remote http://127.0.0.1:80 allows Git's request host=127.0.0.1:80");
        std::vector<std::string> allowed2 = {SalGitCredAllowedOf("https://example.com:443/x.git")};
        CSalGitCredFields g2 = Req("protocol=https\nhost=example.com:443\n\n");
        check(SalGitCredHostAllowed(allowed2, g2.Protocol, g2.Host), "A2", "remote https://example.com:443 allows Git's request host=example.com:443");
        // the Sign-In dialog / Passwords page key: SalGitCredHostOf(SalGitParseCredUrl(remote))
        CSalGitCredUrl u = SalGitParseCredUrl("https://example.com:443/x.git");
        CSalGitCredRecord r;
        r.Protocol = u.Scheme, r.Host = SalGitCredHostOf(u), r.User = "alice", r.Secret = "s";
        std::vector<CSalGitCredRecord> recs = {r};
        check(SalGitCredFind(recs, g2.Protocol, g2.Host, g2.Path, "alice") == 0, "A3",
              "a password entered in Sign-In for https://example.com:443/x is found by Git's get host=example.com:443");
    }
    // ---- C: a percent-encoded user name. Measured: remote https://User%40Corp.com@Example.COM/Org/x.git
    // -> Git's get "username=User@Corp.com"; prompt "Password for 'https://User%40Corp.com@Example.COM'"
    {
        CSalGitCredUrl u = SalGitParseCredUrl("https://User%40Corp.com@example.com/Org/x.git");
        printf("  SalGitParseCredUrl User = '%s' (Git: 'User@Corp.com')\n", u.User.c_str());
        check(u.User == "User@Corp.com", "C1", "SalGitParseCredUrl decodes the user name as Git's credential_from_url does");
        // Sign-In "Enter Password" (st.Ours): the record's user is st.Url.User (prefilled field)
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = SalGitCredHostOf(u), r.User = u.User, r.Secret = "s";
        std::vector<CSalGitCredRecord> recs = {r};
        CSalGitCredFields g = Req("protocol=https\nhost=example.com\nusername=User@Corp.com\n\n");
        check(SalGitCredFind(recs, g.Protocol, g.Host, g.Path, g.User) == 0, "C2",
              "the entry Sign-In stores for that remote (user from the URL) is found by Git's get");
        // positive control: the askpass question matching is right for the encoded user
        std::vector<CSalGitCredFields> c = {g};
        check(SalGitPromptMatch("https://User%40Corp.com@example.com", c) == 0, "C3", "(control) prompt with %40 matches the get");
    }
    // ---- E: a host with upper-case letters. Measured: remote http://LOCALHOST:18631/x.git -> get
    // "host=LOCALHOST:18631", prompts "Username for 'http://LOCALHOST:18631': ",
    // "Password for 'http://testuser@LOCALHOST:18631': "
    {
        CSalGitCredFields g = Req("capability[]=authtype\nprotocol=http\nhost=LOCALHOST:18631\nwwwauth[]=Basic realm=\"r3\"\n\n");
        std::vector<CSalGitCredFields> c = {g};
        check(SalGitPromptMatch("http://LOCALHOST:18631", c) == 0, "E1", "the user name question of an upper-case host names its request");
        CSalGitCredFields t = g;
        t.User = "testuser";
        std::vector<CSalGitCredFields> c2 = {t};
        check(SalGitPromptMatch("http://testuser@LOCALHOST:18631", c2) == 0, "E2", "the password question of an upper-case host names its request");
        // the same with a lower-case host (control)
        CSalGitCredFields l = Req("protocol=http\nhost=localhost:18631\n\n");
        std::vector<CSalGitCredFields> c3 = {l};
        check(SalGitPromptMatch("http://localhost:18631", c3) == 0, "E3", "(control) lower-case host matches");
    }
    // ---- F: controls - Git's other measured shapes are matched
    {
        CSalGitCredFields g = Req("protocol=https\nhost=b@example.com\nusername=a\n\n");
        std::vector<CSalGitCredFields> c = {g};
        check(SalGitPromptMatch("https://a@b%40example.com", c) == 0, "F1", "(control) https://a@b@example.com: user a, host b@example.com");
        CSalGitCredFields z = Req("protocol=https\nhost=[fe80::1%eth0]:8443\n\n");
        std::vector<CSalGitCredFields> cz = {z};
        check(SalGitPromptMatch("https://[fe80::1%25eth0]:8443", cz) == 0, "F2", "(control) IPv6 zone prompt matches its get");
        CSalGitCredFields d = Req("protocol=https\nhost=example.com.\n\n");
        std::vector<CSalGitCredFields> cd = {d};
        check(SalGitPromptMatch("https://example.com.", cd) == 0, "F3", "(control) a trailing-dot host matches its get");
        // a stored https password is never the answer to an http request of the same host (H7)
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = "example.com", r.User = "alice", r.Secret = "s";
        std::vector<CSalGitCredRecord> recs = {r};
        check(SalGitCredFind(recs, "http", "example.com", "", "alice") < 0, "F4", "(control) https entry never found for http");
        // a redirect target is no remote: the allowed set of http://127.0.0.1:18632 does not hold localhost:18631
        std::vector<std::string> allowed = {SalGitCredAllowedOf("http://127.0.0.1:18632/x.git")};
        check(!SalGitCredHostAllowed(allowed, "http", "localhost:18631"), "F5", "(control) a redirect's host is not allowed");
    }
    // ---- G: percent-encoded host / IPv6 zone. Measured: url https://git%68ub.com/a%20b/ -> host=github.com;
    // https://[fe80::1%25eth0]:8443/x -> host=[fe80::1%eth0]:8443 (fail-closed today: not allowed)
    {
        std::vector<std::string> allowed = {SalGitCredAllowedOf("https://git%68ub.com/x")};
        check(SalGitCredHostAllowed(allowed, "https", "github.com"), "G1", "remote https://git%68ub.com allows Git's host=github.com");
        std::vector<std::string> allowed2 = {SalGitCredAllowedOf("https://[fe80::1%25eth0]:8443/x")};
        check(SalGitCredHostAllowed(allowed2, "https", "[fe80::1%eth0]:8443"), "G2", "remote with an IPv6 zone allows Git's decoded host");
    }
    // ---- R: a refused entry whose very password Git just used successfully (foreground, Git's setup,
    // no Remember): the store still holds the refused mark
    {
        CSalGitCredAction a = SalGitCredDecide(gcoStore, false, false, true, true, true, false, true, false);
        check(a == gcaReplace, "R1", "a store of the refused entry's own password (it just worked) clears the refused mark");
        // controls: background never clears it; another password without Remember is not kept
        check(SalGitCredDecide(gcoStore, false, true, true, true, true, false, true, false) == gcaNone, "R2", "(control) background: nothing");
        check(SalGitCredDecide(gcoStore, false, false, true, true, false, false, true, false) == gcaNone, "R3", "(control) another password: nothing");
    }
    printf("%d checks, %d failed\n", checks, fails);
    return 0;
}

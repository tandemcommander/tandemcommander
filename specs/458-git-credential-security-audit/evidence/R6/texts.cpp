// R6 harness: secrets in texts the user sees (pure rules of salgitparse.h / salgitcred.h)
#include <windows.h>
#include <cstdio>
#include "salgitcred.h"

static int fails = 0;
static void Expect(const char* what, const std::string& text, const char* secret)
{
    bool leaks = text.find(secret) != std::string::npos;
    printf("%-58s -> \"%s\"  %s\n", what, text.c_str(), leaks ? "LEAKS" : "ok");
    if (leaks)
        fails++;
}

int main()
{
    // the Sign-In dialog's and the Remotes dialog's list: SalGitUrlWithoutPassword (gcsignin.cpp:629,
    // gcdialogs.cpp:1273); the log and the output: SalGitRedact (455 S5: the whole user-info is secret)
    std::string tokUrl = "https://ghp_R6TokenAAAAAAAAAAAAAAAAAAAAAAAAAAAA@github.com/o/r.git";
    Expect("SalGitRedact(token as user name)", SalGitRedact(tokUrl), "ghp_R6Token");
    Expect("SalGitUrlWithoutPassword(token as user name)", SalGitUrlWithoutPassword(tokUrl), "ghp_R6Token");
    Expect("SalGitUrlWithoutPassword(user:password)", SalGitUrlWithoutPassword("https://u:pw_R6x@h.example/x"), "pw_R6x");
    // a password with a literal '/' (Git itself does not take it as a password; shown verbatim)
    Expect("SalGitRedact(user:pa/ss@host - literal slash)", SalGitRedact("fatal: unable to access 'https://u:pa/ssR6@h/x'"), "pa/ssR6");
    printf("SalGitUrlHasPassword(user:pa/ss@host) = %d\n", (int)SalGitUrlHasPassword("https://u:pa/ssR6@h/x"));

    // an inline helper of the user's configuration with a literal secret (a common CI / docs pattern)
    std::string helper = "!f() { echo username=bot; echo password=hunter2R6; }; f";
    CSalGitHelperKind k = SalGitCredHelperKind(helper);
    printf("SalGitCredHelperKind(inline) = %d (gchOther = %d)\n", (int)k, (int)gchOther);
    // GcStorageName: IDS_SI_ST_OTHER "the program %s" with SalGitDisplayText(h.Value, 300, false)
    Expect("storage name (the program <value>)", "the program " + SalGitDisplayText(helper, 300, false), "hunter2R6");
    // the command log of "git config --show-scope --show-origin -z --get-regexp ^credential\\."
    std::string out = std::string("global\0file:C:/u/.gitconfig\0credential.helper\n", 46) + helper + std::string("\0", 1);
    Expect("command log: SalGitRedact(config output)", SalGitRedact(out), "hunter2R6");
    printf("leaks: %d\n", fails);
    return 0;
}

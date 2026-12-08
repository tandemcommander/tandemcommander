// "before" rows of the G1 rules that are new functions: the old header's / old plug-in code's behaviour
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <algorithm>
#include "salgitcred.h"

static size_t Count(const std::vector<CSalGitCredRecord>& v, const char* what)
{
    const char* b = (const char*)v.data();
    size_t n = v.capacity() * sizeof(CSalGitCredRecord), w = strlen(what), c = 0;
    for (size_t i = 0; i + w <= n; i++)
        if (memcmp(b + i, what, w) == 0)
            c++;
    return c;
}

int main()
{
    // R5-5: gccred.cpp GcSessionAllowed took p.Host of the ssh:// URL; GcHandleAskpass compared
    // SalGitLower(p.Host) of the question with it
    CSalGitCredUrl u = SalGitParseCredUrl("ssh://git@Git.Example:2222/x.git");
    CSalGitPrompt p = SalGitParsePrompt("The authenticity of host '[git.example]:2222 ([10.0.0.1]:2222)' can't be established.\n"
                                        "Are you sure you want to continue connecting (yes/no/[fingerprint])? ");
    std::vector<std::string> ssh = {u.Host};
    bool remote = std::find(ssh.begin(), ssh.end(), SalGitLower(p.Host)) != ssh.end();
    printf("R5-5 before: SshHosts=[%s] prompt host=[%s] HostIsRemote=%d (expected 1)\n", u.Host.c_str(), p.Host.c_str(), remote);
    // R6-3: gcsignin.cpp erased with GcWipe(Secret) + recs.erase()
    std::vector<CSalGitCredRecord> recs;
    recs.reserve(4);
    const char* sec[] = {"Asecret-458a", "Bsecret-458b", "Csecret-458c"};
    for (const char* s : sec)
    {
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = "h", r.User = "u", r.Secret = s;
        recs.push_back(r);
    }
    SalGitWipe(recs[0].Secret);
    recs.erase(recs.begin());
    printf("R6-3 before: copies of the last secret in the vector's storage after erase = %zu (expected 1)\n", Count(recs, "ecret-458c"));
    return 0;
}

// R4 harness: the pure rules of the Git Client's credential / trust code, driven from files
// h4 neutral <config -z file>         : the -c values of an untrusted network run (GcFullArgs order)
// h4 helpers <scoped -z file> <url>   : SalGitCredHelpersFor
// h4 match <pattern> <url>            : SalGitCredUrlMatch
// h4 kind <value>                     : SalGitCredHelperKind
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "salgitparse.h"
#include "salgitrules.h"
#include "salgitcred.h"

static std::string ReadAll(const char* f)
{
    std::ifstream in(f, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    std::string m = argv[1];
    if (m == "neutral" && argc >= 3)
    {
        std::vector<std::pair<std::string, std::string>> cfg;
        for (auto& e : SalGitParseConfigZ(ReadAll(argv[2])))
            cfg.push_back({e.Key, e.Value});
        auto f = SalGitTrustFindingsAt(cfg, {}, "");
        for (auto& x : f)
            fprintf(stderr, "finding: %s = %s\n", x.Key.c_str(), x.Value.c_str());
        // GcFullArgs order for an untrusted network run (no cred args: GcCredArgs returns for untrusted)
        std::vector<std::string> a;
        for (auto& v : SalGitGlobalConfigArgs())
            a.push_back(v);
        a.push_back("core.fsmonitor=false");
        a.push_back("core.hooksPath=NUL");
        a.push_back("protocol.ext.allow=never");
        for (auto& v : SalGitNeutralizeArgs(f))
            a.push_back(v);
        a.push_back("credential.protectProtocol=true");
        a.push_back("credential.sanitizePrompt=true");
        a.push_back("credential.helper=");
        for (auto& v : a)
            printf("%s\n", v.c_str());
        return 0;
    }
    if (m == "helpers" && argc >= 4)
    {
        for (auto& h : SalGitCredHelpersFor(SalGitParseScopedConfigZ(ReadAll(argv[2])), argv[3]))
            printf("%s\t%s\t%s\tkind=%d\n", h.Scope.c_str(), h.Url.c_str(), h.Value.c_str(), (int)h.Kind);
        return 0;
    }
    if (m == "match" && argc >= 4)
    {
        printf("%d\n", SalGitCredUrlMatch(argv[2], argv[3]) ? 1 : 0);
        return 0;
    }
    if (m == "kind" && argc >= 3)
    {
        std::string file;
        printf("%d file=%s\n", (int)SalGitCredHelperKind(argv[2], &file), file.c_str());
        return 0;
    }
    return 2;
}

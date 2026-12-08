// reviewer round 12: progress lines and percentages; the window's state at a step boundary
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"
#include "salgitprogress.h"

int main()
{
    for (const char* l : {"Receiving objects:  50% (1/2), 1.00 KiB | 1.00 MiB/s", "remote: Counting objects: 100% (3/3), done.",
                          "remote:      Compressing objects:  33% (1/3)", "Resolving deltas: 100% (5/5), completed with 2 local objects.",
                          "Updating files:  10% (10/100)", "Rebasing (3/12)", "remote: Enumerating objects: 5, done."})
    {
        CSalGitProgressLine p = SalGitProgressClassify(l);
        printf("progress=%d percent=%d [%s] redacted-same=%d\n", p.IsProgress, (int)p.Percent, l, SalGitRedact(l) == l);
    }
    CSalGitOutputBuffer b;
    b.AddCommand("> git fetch origin");
    b.Add("error: external filter 'curl -u bob:SEKRET77 x", false, true); // a pending quote, never closed
    b.AddCommand("> git merge --ff-only");
    b.Add("Lint: src/a.c:3 missing semicolon", false, true);
    b.Add("Updating 1111111..2222222", false, false);
    b.Add("hook says: please run make", false, true);
    printf("window:\n%s\n", b.Text().c_str());
}

// 458 review round 13: the measured matrix (src/saltests/git458_matrix.inc) through the three sinks, with counts.
// Build: cl /nologo /EHsc /O2 /std:c++latest /utf-8 /I <headers>\src\common /I <repo>\src\saltests matrix.cpp
// (<headers> = the tree, or HEAD's copy for the "before" numbers). Prints the pass counts, the failures by
// dimension and sink, and with SHOW=<id prefix> the sinks' text of the cases whose id starts so.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "salgitcred.h"
#include "salgitprogress.h"
#include "git458_matrix.inc"
#include "git458_matrix_check.inc"

int main()
{
    const char* show = getenv("SHOW");
    int hidden = 0, readable = 0, hiddenPass = 0, readablePass = 0, measuredPass = 0;
    std::map<std::string, int> byDim;
    std::map<int, int> bySink;
    std::vector<std::string> failed;
    DWORD t0 = GetTickCount();
    for (const CGit458MatrixCase& c : Git458Matrix)
    {
        int f = Git458MatrixCheck(c.Err, c.Readable, "SEKRET13", c.Exempt);
        (c.Readable ? readable : hidden)++;
        if (f == 0)
        {
            (c.Readable ? readablePass : hiddenPass)++;
            measuredPass += c.Measured;
        }
        else
        {
            failed.push_back(c.Id);
            for (int bit = 1; bit <= 16; bit <<= 1)
                if (f & bit)
                    bySink[bit]++;
            std::string d = c.Dims;
            size_t p = 0;
            int k = 0;
            while (!c.Readable && p < d.size() && k < 4)
            {
                size_t e = d.find(' ', p);
                if (e == std::string::npos)
                    e = d.size();
                static const char* names[] = {"source", "shape", "fails", "word"};
                byDim[std::string(names[k]) + "=" + d.substr(p, e - p)]++;
                p = e + 1;
                k++;
            }
            if (c.Readable)
                byDim["readable"]++;
        }
        if (show != nullptr && std::string(c.Id).compare(0, strlen(show), show) == 0)
        {
            std::string err = c.Err;
            printf("=== %s (%s) fails=%d\n--err:\n%s--redact:\n%s\n--message:\n%s\n", c.Id, c.Dims, f, err.c_str(),
                   SalGitRedact(err).c_str(), SalGitRunMessage(err, "", false).c_str());
        }
    }
    DWORD t1 = GetTickCount();
    printf("matrix: %d measured cases, %d distinct texts (%d hidden, %d readable)\n", Git458MatrixMeasured, hidden + readable, hidden,
           readable);
    printf("pass: hidden %d/%d, readable %d/%d, measured cases %d/%d (%lu ms)\n", hiddenPass, hidden, readablePass, readable,
           measuredPass, Git458MatrixMeasured, t1 - t0);
    for (auto& s : bySink)
        printf("  failing sink %s: %d\n",
               s.first == 1 ? "redaction" : s.first == 2 ? "log"
                                        : s.first == 4   ? "message"
                                        : s.first == 8   ? "window"
                                                         : "kept-lines",
               s.second);
    for (auto& d : byDim)
        printf("  failing %s: %d\n", d.first.c_str(), d.second);
    for (size_t i = 0; i < failed.size() && i < 40; i++)
        printf("  failed: %s\n", failed[i].c_str());
}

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
    // (458 review round 15: the accepted cost of security before readability - the program's own lines before an
    // echo, "locked13", and the lines of the limit cases, Exempt "*", that stay readable)
    int ownLines = 0, ownKept = 0, limitLines = 0, limitKept = 0;
    // (458 review round 16: the final rule's cost - the lines before the last echo marker that are not Git's own,
    // Git458MatrixCost, how many stay; the readable cases with such a line hidden, and those without any marker)
    int costLines[2] = {0, 0}, costKept[2] = {0, 0}, readableCost = 0, readableNoMarker = 0, readableNoMarkerPass = 0;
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
        {
            std::vector<std::string> in = Git458MatrixLines(c.Err), out = Git458MatrixLines(SalGitRedact(c.Err));
            bool limit = strcmp(c.Exempt, "*") == 0;
            long long lastMarker = Git458MatrixLastMarker(in);
            bool hiddenOne = false;
            for (size_t k = 0; k < in.size(); k++)
                if (Git458MatrixCost(in, k, lastMarker))
                {
                    bool kept = k < out.size() && out[k] == in[k];
                    costLines[c.Readable]++;
                    costKept[c.Readable] += kept;
                    hiddenOne |= !kept;
                }
            if (c.Readable)
            {
                readableCost += hiddenOne;
                if (lastMarker < 0)
                    readableNoMarker++, readableNoMarkerPass += f == 0;
            }
            for (size_t k = 0; k < in.size(); k++)
            {
                bool own = !c.Readable && in[k].find("locked13") != std::string::npos;
                bool kept = k < out.size() && out[k] == in[k];
                if (own)
                    ownLines++, ownKept += kept;
                if (limit && !in[k].empty())
                    limitLines++, limitKept += kept;
            }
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
    printf("readability (the accepted cost): a program's own lines before an echo kept %d/%d, the limit cases' lines kept %d/%d\n",
           ownKept, ownLines, limitKept, limitLines);
    printf("the final rule's cost (458 review round 16): lines before the last echo marker not of Git's own form kept - hidden "
           "cases %d/%d, readable cases %d/%d; readable cases with such a line hidden %d/%d; readable cases without a marker "
           "passing whole %d/%d\n",
           costKept[0], costLines[0], costKept[1], costLines[1], readableCost, readable, readableNoMarkerPass, readableNoMarker);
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

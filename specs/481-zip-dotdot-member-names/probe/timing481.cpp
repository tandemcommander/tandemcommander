// timing481 - feature 481, SC-006: the name pass ProcessName had before 481 against SalZipCleanMemberName
// (the old pass + SalArcCleanItemPath) on 100,000 realistic member names; median of 5 runs of 10 passes.
//
//   cl /nologo /EHsc /O2 /MD /std:c++latest /I<repo>\src\common timing481.cpp
//   timing481.exe
//
// Prints the time per name of both and the ratio. The ZIP plug-in's listing does far more per member
// (reading the header, the core's directory insert), so the difference here bounds the listing's.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include "salzipname.h"

// ProcessName's pass before 481 (src/plugins/zip/common.cpp at 1a968776), into a caller's buffer
static int OldPass(const char* sour, size_t len, char* outputName, bool* dir)
{
    const char* end = sour + len;
    char* dest = outputName;
    *dir = false;
    while ((sour < end) && (*sour == '/' || *sour == '\\'))
        sour++;
    while ((sour < end) && *sour == ' ')
    {
        *dest++ = '_';
        sour++;
    }
    while ((sour < end) && *sour != 0)
    {
        if (*sour == '/' || *sour == '\\')
        {
            sour++;
            while ((sour < end) && (*sour == '/' || *sour == '\\'))
                sour++;
            char* iter = dest - 1;
            while ((iter >= outputName) && *iter == ' ')
                *iter-- = '_';
            *dest++ = '\\';
            while ((sour < end) && *sour == ' ')
            {
                *dest++ = '_';
                sour++;
            }
        }
        else if (((unsigned char)*sour < 32) || strchr("*?<>|\":", *sour))
        {
            *dest++ = '_';
            sour++;
        }
        else
            *dest++ = *sour++;
    }
    if (dest > outputName && *(dest - 1) == '\\')
    {
        dest--;
        *dir = true;
    }
    char* iter = dest - 1;
    while ((iter >= outputName) && *iter == ' ')
        *iter-- = '_';
    *dest = 0;
    return (int)(dest - outputName);
}

static double NowMs()
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return c.QuadPart * 1000.0 / f.QuadPart;
}

int main()
{
    std::vector<std::string> names;
    for (int i = 0; i < 100000; i++)
    {
        char b[200];
        sprintf(b, "project-%d/src/module_%d/sub folder %d/file_%05d%s", i % 37, i % 211, i % 7, i,
                (i % 5 == 0) ? ".txt" : (i % 5 == 1) ? "/" : (i % 5 == 2) ? ".cpp" : (i % 5 == 3) ? ".\xC4\x8D" : ".h");
        names.push_back(b);
    }
    static char out[3 * 65536];
    size_t sink = 0;
    double oldMs[5], newMs[5];
    for (int run = 0; run < 5; run++)
    {
        double t0 = NowMs();
        for (int rep = 0; rep < 10; rep++)
            for (const std::string& n : names)
            {
                bool d;
                sink += OldPass(n.c_str(), n.size(), out, &d);
            }
        double t1 = NowMs();
        for (int rep = 0; rep < 10; rep++)
            for (const std::string& n : names)
            {
                bool d;
                sink += SalZipCleanMemberName(n.c_str(), n.size(), out, sizeof(out), &d);
            }
        double t2 = NowMs();
        oldMs[run] = t1 - t0;
        newMs[run] = t2 - t1;
    }
    std::sort(oldMs, oldMs + 5);
    std::sort(newMs, newMs + 5);
    double perOld = oldMs[2], perNew = newMs[2]; // ns per name: ms * 1e6 ns / 1,000,000 names
    printf("1,000,000 names per run, median of 5: old pass %.1f ms (%.1f ns/name), new %.1f ms (%.1f ns/name), "
           "new - old %.1f ns/name, ratio %.2f (sink %zu)\n",
           oldMs[2], perOld, newMs[2], perNew, perNew - perOld, newMs[2] / oldMs[2], sink);
    printf("per 100,000-member listing: +%.1f ms\n", (newMs[2] - oldMs[2]) / 10.0);
    return 0;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git504_tests.inc - feature 504 (a very large diff stays within 455 P8's memory bound again): saltests of the
// bounded read of the command log's excerpt and the failed-run message (SalGitExcerptEnd, SalGitLogExcerpt,
// SalGitRunMessage in src/common/salgitcred.h). Included by saltests.cpp after git503_tests.inc.

#include "salgitcred.h"
#include <crtdbg.h>

// the excerpt's end before 504 (458 review round 13): the first line end at or after limit + AHEAD, unbounded
static size_t OldExcerptEnd504(const std::string& text, size_t limit)
{
    size_t end = text.size();
    if (limit < text.size() && text.size() - limit > SALGIT_EXCERPT_AHEAD)
    {
        end = text.find_first_of("\r\n", limit + SALGIT_EXCERPT_AHEAD);
        if (end == std::string::npos)
            end = text.size();
    }
    return end;
}

static std::string OldLogExcerpt504(const std::string& text, size_t limit, bool cut = false)
{
    size_t end = OldExcerptEnd504(text, limit);
    std::string r = SalGitRedact(SalGitDropInternalLines(text.substr(0, end)), cut || end < text.size());
    if (r.size() > limit)
    {
        size_t n = limit;
        while (n > 0 && ((unsigned char)r[n] & 0xC0) == 0x80)
            n--;
        r.resize(n);
    }
    return r;
}

static std::string OldRunMessage504(const std::string& errIn, const std::string& outIn, bool secret, bool errCut = false,
                                    bool outCut = false)
{
    std::string err = SalGitRedact(SalGitDropInternalLines(errIn), errCut),
                out = secret ? std::string() : SalGitRedact(SalGitDropInternalLines(outIn), outCut);
    std::string clean = SalGitErrorMessage(!err.empty() ? err : out);
    if (clean.empty() && !err.empty())
        clean = SalGitErrorMessage(out);
    clean = SalGitDropInternalLines(clean);
    while (!clean.empty() && (clean.back() == '\n' || clean.back() == '\r'))
        clean.pop_back();
    return SalGitRedact(clean);
}

// the contract's table (specs/504-git-diff-peak-memory/contracts/excerpt-bound.md), row by row
static void TestGitExcerptEndRows504()
{
    const size_t L = 16 * 1024, A = SALGIT_EXCERPT_AHEAD, M = SALGIT_EXCERPT_LINE_MAX, from = L + A;
    // row 1: no longer than limit + AHEAD - whole
    CHECK(SalGitExcerptEnd("", L) == 0 && SalGitExcerptEnd("abc", 0) == 3 && SalGitExcerptEnd("abc", 10) == 3);
    std::string s(from, 'x');
    CHECK(SalGitExcerptEnd(s, L) == from);
    // row 2: the first line end in [from, from + M)
    std::string t(from + 5, 'a');
    t += "\nrest";
    t += std::string(3 * M, 'b');
    CHECK(SalGitExcerptEnd(t, L) == from + 5 && OldExcerptEnd504(t, L) == from + 5);
    t[from] = '\r';
    CHECK(SalGitExcerptEnd(t, L) == from); // (a CR right at the start of the window)
    std::string u(from + M - 1, 'a');
    u += "\n" + std::string(M, 'c');
    CHECK(SalGitExcerptEnd(u, L) == from + M - 1); // the last byte of the window
    // row 4 at once: a line end one byte past the window is not reached
    std::string w = "head\n" + std::string(from + M - 5, 'a') + "\n" + std::string(10, 'c');
    CHECK(w[from + M] == '\n' && SalGitExcerptEnd(w, L) == 5);
    // row 3: no line end, the text ends within the window - whole
    std::string x = "head\n" + std::string(from + M - 5, 'a');
    CHECK(x.size() == from + M && SalGitExcerptEnd(x, L) == x.size());
    // row 4: the line goes on past the window - the end of the last line before 'from', or 0
    std::string y = "first line\nsecond\r\n" + std::string(from + M + 100, 'z');
    CHECK(SalGitExcerptEnd(y, L) == 19);
    std::string z(from + M + 1, 'z');
    CHECK(SalGitExcerptEnd(z, L) == 0);
    std::string z2 = "only a CR\r" + std::string(from + M, 'z');
    CHECK(SalGitExcerptEnd(z2, L) == 10);
    // a line end just before 'from' is the last line kept
    std::string z3(from - 1, 'a');
    z3 += "\n" + std::string(M + 10, 'z');
    CHECK(SalGitExcerptEnd(z3, L) == from);
}

// within the bound the excerpt is what it was before 504; outside it never reads past the bound and never ends
// inside a line - texts around every edge, with line ends at random places
static void TestGitExcerptIdentity504()
{
    const size_t L = 16 * 1024, A = SALGIT_EXCERPT_AHEAD, M = SALGIT_EXCERPT_LINE_MAX, from = L + A;
    unsigned seed = 504;
    auto rnd = [&seed](unsigned n)
    {
        seed = seed * 1103515245u + 12345u;
        return (size_t)((seed >> 8) % n);
    };
    const size_t sizes[] = {0, 1, L, L + 1, from - 1, from, from + 1, from + M - 1, from + M, from + M + 1, from + 2 * M + 7};
    int same = 0, bounded = 0;
    for (size_t size : sizes)
        for (int k = 0; k < 6; k++)
        {
            std::string text(size, 'a');
            int ends = k == 0 ? 0 : (int)rnd(6);
            for (int e = 0; e < ends && size > 0; e++)
                text[rnd((unsigned)size)] = rnd(2) ? '\n' : '\r';
            if (k == 5 && size > from) // a line end right at 'from'
                text[from] = '\n';
            size_t oldEnd = OldExcerptEnd504(text, L), newEnd = SalGitExcerptEnd(text, L);
            CHECK(newEnd <= text.size() && newEnd <= from + M);
            if (oldEnd < from + M || text.size() <= from + M)
            {
                CHECK(newEnd == oldEnd);
                same++;
            }
            else
            {
                CHECK(newEnd <= from && (newEnd == 0 || text[newEnd - 1] == '\n' || text[newEnd - 1] == '\r'));
                bounded++;
            }
        }
    CHECK(same > 20 && bounded > 3);
    // the excerpt itself: a text with ordinary lines (2.5 MiB, an address with a token near the limit) is the old one
    std::string lines;
    for (int i = 0; lines.size() < from + M + M / 2; i++)
        lines += "line " + std::to_string(i) + " of the output, https://user:TOKEN" + std::to_string(i % 7) + "@host.example/x\n";
    CHECK(SalGitLogExcerpt(lines, L) == OldLogExcerpt504(lines, L));
    CHECK(SalGitLogExcerpt(lines, L, true) == OldLogExcerpt504(lines, L, true));
    CHECK(SalGitLogExcerpt(lines, L).find("TOKEN") == std::string::npos);
}

// a line longer than the bound is left out whole: nothing of it (its token neither) reaches the log
static void TestGitExcerptLongLine504()
{
    const size_t L = 16 * 1024;
    std::string text = "fatal: before\nhttps://user:SECRET504@host/" + std::string(3 * 1024 * 1024, 'q') + "\nafter\n";
    std::string ex = SalGitLogExcerpt(text, L);
    CHECK(ex.find("SECRET504") == std::string::npos && ex.find('q') == std::string::npos);
    CHECK(ex.find("fatal: before") != std::string::npos); // Git's own line before it stays (458's echo rule)
    std::string one = "https://user:SECRET504@host/" + std::string(3 * 1024 * 1024, 'q');
    CHECK(SalGitLogExcerpt(one, L).empty());
    // a long line that ends within the bound is read to its end and redacted, as before
    // (the line spans limit + AHEAD and ends inside the window; short lines follow)
    std::string fits = "x https://user:SECRET504@host/" + std::string(1024 * 1024 + 100 * 1024, 'q') + "\n";
    while (fits.size() < 4 * 1024 * 1024)
        fits += "short line\n";
    CHECK(SalGitExcerptEnd(fits, L) == fits.find('\n'));
    CHECK(SalGitLogExcerpt(fits, L) == OldLogExcerpt504(fits, L) && SalGitLogExcerpt(fits, L).find("SECRET504") == std::string::npos);
}

// the failed-run message: unchanged within the bound; a huge output is read only to the bound
static void TestGitRunMessage504()
{
    CHECK(SalGitRunMessage("fatal: no\n", "", false) == OldRunMessage504("fatal: no\n", "", false));
    CHECK(SalGitRunMessage("", "out line\n", false) == OldRunMessage504("", "out line\n", false));
    CHECK(SalGitRunMessage("", "out line\n", true) == OldRunMessage504("", "out line\n", true));
    CHECK(SalGitRunMessage("error: x https://u:SEC@h/\n", "o\n", false, true, true) ==
          OldRunMessage504("error: x https://u:SEC@h/\n", "o\n", false, true, true));
    std::string err1m;
    while (err1m.size() < 1024 * 1024) // stderr as GcRun keeps it (at most 1 MiB): always within the bound
        err1m += "error: a line https://u:SEC@h/ " + std::to_string(err1m.size()) + "\n";
    CHECK(SalGitRunMessage(err1m, "", false) == OldRunMessage504(err1m, "", false));
    std::string outMid(800 * 1024, 'o');
    outMid += "\nfatal: the end\n";
    CHECK(SalGitRunMessage("", outMid, false) == OldRunMessage504("", outMid, false));
    // a huge one-line stdout and Git's error: the error is the message; nothing of the line
    std::string huge = "https://user:SECRET504@host/" + std::string(5 * 1024 * 1024, 'q');
    std::string m = SalGitRunMessage("fatal: it failed\n", huge, false);
    CHECK(m == "fatal: it failed");
    CHECK(SalGitRunMessage("", huge, false).find("SECRET504") == std::string::npos);
}

#ifdef _DEBUG
static size_t HeapSum504(const _CrtMemState& s)
{
    return s.lSizes[_NORMAL_BLOCK] + s.lSizes[_CRT_BLOCK] + s.lSizes[_CLIENT_BLOCK] + s.lSizes[_IGNORE_BLOCK];
}

// growth of the debug heap's high-water mark while 'f' runs. A ballast first brings the bytes in use up to the
// earlier high-water mark - else a peak below an earlier test's peak would not show (a vacuous pass)
template <class F>
static size_t HeapPeakGrowth504(F f)
{
    _CrtMemState a;
    _CrtMemCheckpoint(&a);
    std::string ballast;
    if (a.lHighWaterCount > HeapSum504(a))
        ballast.assign(a.lHighWaterCount - HeapSum504(a) + 4096, 'b');
    _CrtMemState b;
    _CrtMemCheckpoint(&b);
    size_t base = (std::max)(b.lHighWaterCount, HeapSum504(b));
    f();
    _CrtMemState c;
    _CrtMemCheckpoint(&c);
    return c.lHighWaterCount > base ? c.lHighWaterCount - base : 0;
}
#endif

// the memory the excerpt takes for 455 P8's diff (32 MiB kept, one line): 504's point, measured
static void TestGitExcerptMemory504()
{
#ifdef _DEBUG
    const size_t MiB = 1024 * 1024;
    std::string oneLine = "-" + std::string(32 * MiB - 1, 'L'); // the diff window keeps 32 MiB of one line
    std::string manyLines;
    manyLines.reserve(32 * MiB + 64);
    while (manyLines.size() < 32 * MiB)
        manyLines += "-line of the very large file, version one\n";
    size_t r = 0;
    size_t gNew = HeapPeakGrowth504([&]()
                                    { r += SalGitLogExcerpt(oneLine, 16 * 1024, true).size(); });
    size_t gLines = HeapPeakGrowth504([&]()
                                      { r += SalGitLogExcerpt(manyLines, 16 * 1024, true).size(); });
    size_t gMsg = HeapPeakGrowth504([&]()
                                    { r += SalGitRunMessage("", oneLine, false).size(); });
    // the positive controls: the measurement does see a whole-text redaction - the rule before 504
    size_t gOld = HeapPeakGrowth504([&]()
                                    { r += OldLogExcerpt504(oneLine, 16 * 1024, true).size(); });
    size_t gOldMsg = HeapPeakGrowth504([&]()
                                       { r += OldRunMessage504("", oneLine, false).size(); });
    printf("  504 excerpt peak growth: one line %zu KiB, lines %zu KiB, message %zu KiB; before 504: %zu KiB, message %zu KiB\n",
           gNew / 1024, gLines / 1024, gMsg / 1024, gOld / 1024, gOldMsg / 1024);
    CHECK(gNew < 8 * MiB && gLines < 16 * MiB && gMsg < 16 * MiB);
    CHECK(gOld > 64 * MiB && gOldMsg > 64 * MiB);
    CHECK(r < 64 * MiB);
#endif
}

static void TestGit504()
{
    TestGitExcerptEndRows504();
    TestGitExcerptIdentity504();
    TestGitExcerptLongLine504();
    TestGitRunMessage504();
    TestGitExcerptMemory504();
}

// timing480 - feature 480, FR-010: the old Unshrink (unshrink.cpp of main 03259f55, copied with the stub
// headers of probe/before) against SalUnshrink on the same valid streams of at least 1 MiB.
//
//   copy main's src/plugins/zip/unshrink.cpp and inflate.h next to probe/before's stub headers, then
//   cl /nologo /EHsc /O2 /MD /std:c++latest /I<before> /I<repo>\src\common /I<repo>\src\saltests
//      timing480.cpp <before>\unshrink.cpp
#include "precomp.h"
#include "inflate.h"
#include <vector>
#include <string.h>
#include "salunshrink.h"
#include "unshrink480_encoder.inc"

const ush mask_bits[] = {0x0000, 0x0001, 0x0003, 0x0007, 0x000f, 0x001f, 0x003f, 0x007f, 0x00ff,
                         0x01ff, 0x03ff, 0x07ff, 0x0fff, 0x1fff, 0x3fff, 0x7fff, 0xffff};
int Unshrink(CDecompressionObject* decompress);

static size_t g_outBytes;
static int Flush(unsigned n, CDecompressionObject*) { g_outBytes += n; return 0; }
static void Refill(CDecompressionObject* d) { d->Input->Error = 1; }

static double OldMs(const std::vector<unsigned char>& in, size_t* out)
{
    static unsigned char win[65536], outbuf[0x10000];
    std::vector<unsigned char> copy(in);
    CInputManager input = {};
    COutputManager output = {};
    CDecompressionObject dec = {};
    input.NextByte = copy.data(), input.BytesLeft = (unsigned)copy.size(), input.Refill = Refill;
    output.SlideWin = win, output.OutBuf = outbuf, output.BufSize = sizeof(outbuf), output.Flush = Flush;
    dec.Input = &input, dec.Output = &output, dec.CompBytesLeft = copy.size();
    g_outBytes = 0;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&a);
    Unshrink(&dec);
    QueryPerformanceCounter(&b);
    *out = g_outBytes;
    return (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}

static double NewMs(const std::vector<unsigned char>& in, size_t* out)
{
    static SalUnshrinkTables t;
    static unsigned char outbuf[0x10000];
    size_t pos = 0, cnt = 0, total = 0;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&a);
    SalUnshrink(&t, [&]() -> int { return pos < in.size() ? in[pos++] : SAL_UNSHRINK_EOF; },
                [&](unsigned char c) -> bool
                {
                    outbuf[cnt++] = c;
                    if (cnt == sizeof(outbuf))
                        total += cnt, cnt = 0;
                    return true;
                });
    total += cnt;
    QueryPerformanceCounter(&b);
    *out = total;
    return (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}

int main()
{
    struct
    {
        const char* name;
        std::vector<unsigned char> data;
    } sets[3];
    unsigned long long s = 480;
    auto next = [&]() { return (unsigned)((s = s * 6364136223846793005ull + 1442695040888963407ull) >> 33); };
    const char* words[] = {"the ", "archive ", "member ", "shrunk ", "file ", "of ", "PKZIP ", "code ", "\r\n"};
    sets[0].name = "text 2 MiB";
    while (sets[0].data.size() < 2u << 20)
    {
        const char* w = words[next() % 9];
        sets[0].data.insert(sets[0].data.end(), w, w + strlen(w));
    }
    sets[1].name = "random 1 MiB";
    for (int i = 0; i < (1 << 20); i++)
        sets[1].data.push_back((unsigned char)next());
    sets[2].name = "zeros 4 MiB";
    sets[2].data.assign(4u << 20, 0);
    int worst = 0;
    for (auto& set : sets)
    {
        ShrinkEncoder480* e = new ShrinkEncoder480();
        std::vector<unsigned char> stream = e->Encode(set.data.data(), set.data.size());
        delete e;
        double bestOld = 1e9, bestNew = 1e9;
        size_t o1 = 0, o2 = 0;
        for (int k = 0; k < 7; k++)
        {
            double a = OldMs(stream, &o1), b = NewMs(stream, &o2);
            if (a < bestOld)
                bestOld = a;
            if (b < bestNew)
                bestNew = b;
        }
        double ratio = bestNew / bestOld;
        printf("%-13s stream %8zu bytes: old %7.2f ms, new %7.2f ms, new/old %.2f, output %zu / %zu (data %zu)\n", set.name,
               stream.size(), bestOld, bestNew, ratio, o1, o2, set.data.size());
        if (ratio > 1.5 || o1 != set.data.size() || o2 != set.data.size())
            worst = 1;
    }
    printf(worst ? "FR-010: FAIL\n" : "FR-010: PASS (new <= 1.5 x old, outputs complete)\n");
    return worst;
}

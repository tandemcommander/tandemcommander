// Feature 490 (from feature 480's T010 harness): the ZIP plug-in's Explode, Unreduce and Inflate decoders
// compiled verbatim (copied by mutate490.py next to the stubs) with AddressSanitizer. The input buffer
// (16 KiB) and the slide window (64 KiB) are separate heap blocks, as in CZipUnpack, so any read or write
// outside them is reported by ASan.
// Refill mirrors extract.cpp Refill(): at the end of the compressed data it calls the plug-in's
// InputAtEnd(d, IDS_EOF) (inflate.cpp, feature 490). Built with /DHARNESS_OLD (the code before 490) it
// does what Refill did before: Error = IDS_EOF, NextByte / BytesLeft unchanged.
//
// Usage: harness.exe <corpus.bin> <first index>   (HARNESS480_PAD_EOF=1, old build only: zeros after the end)
// Corpus record: u8 mode ('E' explode, '2'..'5' reduce factor, 'D' deflate, 'L' deflate64),
//                u32 flag, u64 ucsize, u32 length, bytes.
// Output per case: "C <i>" before, "R <i> <ret> <outBytes> <hash>" after (stdout, flushed).
#include "precomp.h"
#include "inflate.h"
#include "explode.h"
#include "unreduce.h"
#include "zip.rh2"
#include <stdlib.h>
#include <string.h>
#include <vector>

static const unsigned IN_BUF = 16 * 1024;
static const unsigned WIN = 64 * 1024;
static const unsigned long long OUT_CAP = 64ull * 1024 * 1024;

struct Case
{
    unsigned char mode;
    unsigned flag;
    unsigned long long ucsize;
    std::vector<unsigned char> data;
};

struct Ctx
{
    const Case* c;
    size_t pos;
    unsigned char* inBuf;
    unsigned long long outBytes;
    unsigned long long hash;
    bool padEof;
};

static Ctx g;

static void HRefill(CDecompressionObject* d)
{
    size_t left = g.c->data.size() - g.pos;
    if (left == 0)
    {
#ifndef HARNESS_OLD
        InputAtEnd(d, IDS_EOF); // as extract.cpp Refill() since feature 490
        return;
#endif
        d->Input->Error = IDS_EOF; // as extract.cpp Refill() before 490: NextByte / BytesLeft untouched
        if (g.padEof)
        {
            // second pass: hand out zeros after the end, so the known end-of-input over-read of
            // Explode does not hide other defects
            memset(g.inBuf, 0, IN_BUF);
            d->Input->NextByte = g.inBuf;
            d->Input->BytesLeft = IN_BUF;
        }
        return;
    }
    unsigned s = (unsigned)(left < IN_BUF ? left : IN_BUF);
    memcpy(g.inBuf, g.c->data.data() + g.pos, s);
    g.pos += s;
    d->Input->NextByte = g.inBuf;
    d->Input->BytesLeft = s;
}

static int HFlush(unsigned n, CDecompressionObject* d)
{
    const unsigned char* p = d->Output->SlideWin;
    for (unsigned i = 0; i < n; i++)
        g.hash = (g.hash ^ p[i]) * 1099511628211ull;
    g.outBytes += n;
    return g.outBytes > OUT_CAP ? 1 : 0;
}

static bool ReadCorpus(const char* path, std::vector<Case>& out)
{
    FILE* f = fopen(path, "rb");
    if (!f)
        return false;
    for (;;)
    {
        Case c;
        unsigned len;
        if (fread(&c.mode, 1, 1, f) != 1)
            break;
        if (fread(&c.flag, 4, 1, f) != 1 || fread(&c.ucsize, 8, 1, f) != 1 || fread(&len, 4, 1, f) != 1)
            return false;
        c.data.resize(len);
        if (len && fread(c.data.data(), 1, len, f) != len)
            return false;
        out.push_back(std::move(c));
    }
    fclose(f);
    return true;
}

int main(int argc, char** argv)
{
    if (argc < 3)
        return 2;
    std::vector<Case> cases;
    if (!ReadCorpus(argv[1], cases))
    {
        printf("bad corpus\n");
        return 2;
    }
    size_t first = (size_t)atoll(argv[2]);
    g.padEof = getenv("HARNESS480_PAD_EOF") != NULL;
    huft *ftl64 = NULL, *ftd64 = NULL, *ftl32 = NULL, *ftd32 = NULL;
    int fbl64 = 0, fbd64 = 0, fbl32 = 0, fbd32 = 0;
    for (size_t i = first; i < cases.size(); i++)
    {
        const Case& c = cases[i];
        printf("C %zu\n", i);
        fflush(stdout);
        unsigned char* inBuf = (unsigned char*)malloc(IN_BUF);
        unsigned char* win = (unsigned char*)malloc(WIN);
        memset(inBuf, 0xA5, IN_BUF);
        memset(win, 0x5A, WIN);
        g.c = &c;
        g.pos = 0;
        g.inBuf = inBuf;
        g.outBytes = 0;
        g.hash = 1469598103934665603ull;

        CInputManager input = {};
        COutputManager output = {};
        CDecompressionObject d = {};
        input.NextByte = inBuf;
        input.BytesLeft = 0;
        input.Error = 0;
        input.Refill = HRefill;
        output.SlideWin = win;
        output.WinSize = WIN;
        output.Flush = HFlush;
        d.Input = &input;
        d.Output = &output;
        d.HeapInfo = NULL;
        d.fixed_tl64 = ftl64;
        d.fixed_td64 = ftd64;
        d.fixed_bl64 = fbl64;
        d.fixed_bd64 = fbd64;
        d.fixed_tl32 = ftl32;
        d.fixed_td32 = ftd32;
        d.fixed_bl32 = fbl32;
        d.fixed_bd32 = fbd32;
        int ret = -1;
        switch (c.mode)
        {
        case 'E':
            d.csize = c.data.size();
            d.ucsize = c.ucsize;
            d.Flag = c.flag;
            ret = Explode(&d);
            break;
        case '2':
        case '3':
        case '4':
        case '5':
            d.ucsize = c.ucsize;
            d.CompBytesLeft = c.data.size();
            d.Method = c.mode - '0';
            ret = Unreduce(&d);
            break;
        case 'D':
        case 'L':
            ret = Inflate(&d, c.mode == 'L');
            break;
        }
        ftl64 = d.fixed_tl64;
        ftd64 = d.fixed_td64;
        fbl64 = d.fixed_bl64;
        fbd64 = d.fixed_bd64;
        ftl32 = d.fixed_tl32;
        ftd32 = d.fixed_td32;
        fbl32 = d.fixed_bl32;
        fbd32 = d.fixed_bd32;
        printf("R %zu %d %llu %016llx\n", i, ret, g.outBytes, g.hash);
        fflush(stdout);
        free(inBuf);
        free(win);
    }
    printf("END\n");
    return 0;
}

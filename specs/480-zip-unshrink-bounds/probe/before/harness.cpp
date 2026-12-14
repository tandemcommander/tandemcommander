// Measurement harness: the HEAD ZIP Unshrink decoder (unshrink.cpp copied verbatim) on crafted streams.
// The 64 KiB slide window sits between two 256 KiB guard zones filled with 0xEE.
#include "precomp.h"
#include "inflate.h"
#include <vector>
#include <string>

const ush mask_bits[] = {
    0x0000,
    0x0001, 0x0003, 0x0007, 0x000f, 0x001f, 0x003f, 0x007f, 0x00ff,
    0x01ff, 0x03ff, 0x07ff, 0x0fff, 0x1fff, 0x3fff, 0x7fff, 0xffff};

int Unshrink(CDecompressionObject* decompress);

static std::vector<unsigned char> g_out;
static int Flush(unsigned n, CDecompressionObject* d)
{
    g_out.insert(g_out.end(), d->Output->OutBuf, d->Output->OutBuf + n);
    return 0;
}
static void Refill(CDecompressionObject* d) { d->Input->Error = 1; }

struct Bits
{
    std::vector<unsigned char> v;
    unsigned long long acc = 0;
    int n = 0;
    void put(unsigned code, int size)
    {
        acc |= (unsigned long long)code << n;
        n += size;
        while (n >= 8)
        {
            v.push_back((unsigned char)acc);
            acc >>= 8;
            n -= 8;
        }
    }
    std::vector<unsigned char> done()
    {
        if (n > 0)
            v.push_back((unsigned char)acc);
        n = 0;
        return v;
    }
};

const size_t GUARD = 256 * 1024, WIN = 64 * 1024;
static unsigned char* g_mem;
static int g_ret;
static bool g_plant;

static int RunSeh(CDecompressionObject* d)
{
    __try
    {
        g_ret = Unshrink(d);
        return 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return (int)GetExceptionCode();
    }
}

static std::string g_want;
static void Run(const char* name, const std::vector<unsigned char>& in)
{
    if (!g_want.empty() && g_want != name)
        return;
    memset(g_mem, 0xEE, GUARD + WIN + GUARD);
    memset(g_mem + GUARD, 0, WIN);
    g_out.clear();
    if (g_plant) // a free-looking short (0x2000) in the heap 4 KiB before the 64 KiB block
        g_mem[GUARD - 4096] = 0x00, g_mem[GUARD - 4095] = 0x20;
    static unsigned char outbuf[16384];
    CInputManager input = {};
    COutputManager output = {};
    CDecompressionObject dec = {};
    std::vector<unsigned char> inCopy(in);
    input.NextByte = inCopy.data();
    input.BytesLeft = (unsigned)inCopy.size();
    input.Refill = Refill;
    output.SlideWin = g_mem + GUARD;
    output.OutBuf = outbuf;
    output.BufSize = sizeof(outbuf);
    output.Flush = Flush;
    dec.Input = &input;
    dec.Output = &output;
    dec.CompBytesLeft = inCopy.size();
    g_ret = -1;
    int seh = RunSeh(&dec);
    size_t before = 0, after = 0;
    long long lowest = 0, highest = 0;
    for (size_t i = 0; i < GUARD; i++)
        if (g_mem[i] != 0xEE)
        {
            before++;
            if (lowest == 0)
                lowest = -(long long)(GUARD - i);
        }
    for (size_t i = 0; i < GUARD; i++)
        if (g_mem[GUARD + WIN + i] != 0xEE)
        {
            after++;
            highest = (long long)(WIN + i);
        }
    size_t ee = 0;
    for (unsigned char c : g_out)
        if (c == 0xEE)
            ee++;
    if (g_plant)
        printf("planted short at -4096 now %02X %02X (was 00 20)\n", g_mem[GUARD - 4096], g_mem[GUARD - 4095]);
    printf("%-10s ret=%d seh=0x%08X out=%zu bytes (0xEE bytes in output: %zu) guard-before written=%zu (lowest offset %lld) guard-after written=%zu (highest offset %lld)\n",
           name, g_ret, (unsigned)seh, g_out.size(), ee, before, lowest, after, highest);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    g_want = argc > 1 ? argv[1] : "";
    g_mem = (unsigned char*)VirtualAlloc(NULL, GUARD + WIN + GUARD, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    {
        Bits b; // valid: A B AB -> "ABAB"
        b.put(65, 9), b.put(66, 9), b.put(257, 9);
        Run("valid", b.done());
    }
    {
        Bits b; // code size raised to 16 bits, then code 0x8001 (a negative short)
        b.put(65, 9);
        int cs = 9;
        for (int i = 0; i < 7; i++)
            b.put(256, cs), b.put(1, cs), cs++;
        b.put(0x8001, cs);
        b.put(66, cs);
        Run("codesize", b.done());
    }
    {
        Bits b; // self-linked orphan: A B 257 <clear> B 257
        b.put(65, 9), b.put(66, 9), b.put(257, 9);
        b.put(256, 9), b.put(2, 9);
        b.put(66, 9), b.put(257, 9);
        Run("selfloop", b.done());
    }
    {
        Bits b; // orphan whose parent is free: A B C 258 <clear> D 257
        b.put(65, 9), b.put(66, 9), b.put(67, 9), b.put(258, 9);
        b.put(256, 9), b.put(2, 9);
        b.put(68, 9), b.put(257, 9);
        Run("orphan", b.done());
    }
    {
        Bits b; // full dictionary: 1 + 7935 codes fill 257..8191, then 40000 more codes
        b.put(65, 9);
        for (int i = 0; i < 7935 + 40000; i++)
            b.put(65, 9);
        Run("full", b.done());
        Bits c; // the same, with one code after the dictionary is full, and a planted free-looking short
        c.put(65, 9);
        for (int i = 0; i < 7935 + 1; i++)
            c.put(65, 9);
        g_plant = true;
        Run("fullplant", c.done());
        g_plant = false;
    }
    return 0;
}

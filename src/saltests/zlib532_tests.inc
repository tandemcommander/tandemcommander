// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// zlib532_tests.inc - feature 532 (zlib 1.4): saltests of the vendored zlib in src/common/dep/zlib, the
// copy the core compiles and offers to plug-ins (src/salzlib.cpp). Included by saltests.cpp.
//
// CVE-2018-25032: with Z_FIXED and matches whose length and distance codes take 31 bits, deflate of
// 1.2.11 wrote its output over the symbols it had not coded yet. The data below (a random 32 KB
// window, then only matches of 227-257 bytes at distances of 24,600-31,599) made 1.2.11 store a
// damaged stream at memLevel 1-5 while deflate and deflateEnd reported success.

#include "dep/zlib/zlib.h"
#include "../plugins/shared/spl_zlib.h"
#include "dep/pnglite/pnglite.h"

// the service hands these numbers to plug-ins as they are (interface contract)
static_assert(SAL_Z_NO_FLUSH == Z_NO_FLUSH && SAL_Z_SYNC_FLUSH == Z_SYNC_FLUSH && SAL_Z_FULL_FLUSH == Z_FULL_FLUSH &&
              SAL_Z_FINISH == Z_FINISH && SAL_Z_BLOCK == Z_BLOCK);
static_assert(SAL_Z_OK == Z_OK && SAL_Z_STREAM_END == Z_STREAM_END && SAL_Z_NEED_DICT == Z_NEED_DICT &&
              SAL_Z_ERRNO == Z_ERRNO && SAL_Z_STREAM_ERROR == Z_STREAM_ERROR && SAL_Z_DATA_ERROR == Z_DATA_ERROR &&
              SAL_Z_MEM_ERROR == Z_MEM_ERROR && SAL_Z_BUF_ERROR == Z_BUF_ERROR && SAL_Z_VERSION_ERROR == Z_VERSION_ERROR);

static std::vector<unsigned char> FarMatches532(size_t size)
{
    std::vector<unsigned char> d(size);
    unsigned s = 12345;
    size_t p = 0;
    for (; p < 32768 && p < size; p++)
    {
        s = s * 1103515245 + 12345;
        d[p] = (unsigned char)((s >> 16) & 0xFF);
    }
    while (p < size)
    {
        size_t len = 227 + (s >> 20) % 31;
        size_t dist = 24600 + (s >> 8) % 7000;
        s = s * 1103515245 + 12345;
        for (size_t i = 0; i < len && p < size; i++, p++)
            d[p] = d[p - dist];
    }
    return d;
}

static std::vector<unsigned char> Deflate532(const std::vector<unsigned char>& in, int level, int memLevel, int strategy)
{
    std::vector<unsigned char> out(in.size() * 2 + 1000);
    z_stream z = {};
    CHECK(deflateInit2(&z, level, Z_DEFLATED, 15, memLevel, strategy) == Z_OK);
    z.next_in = (Bytef*)in.data();
    z.avail_in = (uInt)in.size();
    z.next_out = out.data();
    z.avail_out = (uInt)out.size();
    CHECK(deflate(&z, Z_FINISH) == Z_STREAM_END);
    out.resize(z.total_out);
    CHECK(deflateEnd(&z) == Z_OK);
    return out;
}

// inflates in input pieces of 'step' bytes, as FTP and the ISO plug-in feed it; returns the last code
static int Inflate532(const std::vector<unsigned char>& in, size_t outSize, size_t step, std::vector<unsigned char>& out)
{
    out.assign(outSize + 16, 0xA5); // the last 16 bytes are a guard
    z_stream z = {};
    if (inflateInit(&z) != Z_OK)
        return Z_MEM_ERROR;
    z.next_out = out.data();
    z.avail_out = (uInt)outSize;
    int ret = Z_OK;
    size_t pos = 0;
    while (ret == Z_OK && pos < in.size())
    {
        size_t n = in.size() - pos < step ? in.size() - pos : step;
        z.next_in = (Bytef*)in.data() + pos;
        z.avail_in = (uInt)n;
        ret = inflate(&z, Z_SYNC_FLUSH);
        pos += n - z.avail_in;
        if (z.avail_in == n) // no progress
            break;
    }
    for (size_t i = outSize; i < out.size(); i++)
        CHECK(out[i] == 0xA5);
    out.resize(z.total_out);
    inflateEnd(&z);
    return ret;
}

// a heap for pnglite that notices a write past the end of a block
static bool Overrun532 = false;
static void* Alloc532(size_t size)
{
    unsigned char* p = (unsigned char*)malloc(size + 8 + 64);
    if (p == NULL)
        return NULL;
    memcpy(p, &size, sizeof(size));
    memset(p + 8 + size, 0xA5, 64);
    return p + 8;
}
static void Free532(void* ptr)
{
    if (ptr == NULL)
        return;
    unsigned char* p = (unsigned char*)ptr - 8;
    size_t size;
    memcpy(&size, p, sizeof(size));
    for (size_t i = 0; i < 64; i++)
        if (p[8 + size + i] != 0xA5)
            Overrun532 = true;
    free(p);
}
struct CPng532
{
    std::vector<unsigned char> Data;
    size_t Pos = 0;
};
static unsigned Write532(void* input, size_t size, size_t numel, void* user)
{
    CPng532* f = (CPng532*)user;
    f->Data.insert(f->Data.end(), (unsigned char*)input, (unsigned char*)input + size * numel);
    return (unsigned)numel;
}
static unsigned Read532(void* output, size_t size, size_t numel, void* user)
{
    CPng532* f = (CPng532*)user;
    size_t n = size * numel;
    if (n > f->Data.size() - f->Pos)
        return 0;
    if (output != NULL)
        memcpy(output, f->Data.data() + f->Pos, n);
    f->Pos += n;
    return (unsigned)numel;
}

// the plug-in icons are saved as a PNG: also a picture that does not compress must come back, and
// nothing may be written past the block (pnglite took no reserve for it)
static void TestPng532(unsigned width, unsigned height, bool noise)
{
    std::vector<unsigned char> pic((size_t)width * height * 4);
    unsigned s = 532;
    for (unsigned char& c : pic)
    {
        s = s * 1103515245 + 12345;
        c = noise ? (unsigned char)(s >> 16) : 7;
    }
    CPng532 file;
    png_t png;
    Overrun532 = false;
    CHECK(png_init(Alloc532, Free532) == PNG_NO_ERROR);
    CHECK(png_open_write(&png, Write532, &file) == PNG_NO_ERROR);
    CHECK(png_set_data(&png, width, height, 8, PNG_TRUECOLOR_ALPHA, pic.data()) == PNG_NO_ERROR);
    CHECK(!Overrun532);
    std::vector<unsigned char> back(pic.size());
    CHECK(png_open_read(&png, Read532, &file) == PNG_NO_ERROR);
    CHECK(png.width == width && png.height == height);
    CHECK(png_get_data(&png, back.data()) == PNG_NO_ERROR);
    CHECK(back == pic);
}

static void TestZlib532()
{
    TestPng532(16, 16, false);
    TestPng532(16, 16, true);
    TestPng532(320, 32, true);

    CHECK(strcmp(zlibVersion(), ZLIB_VERSION) == 0);
    CHECK((zlibCompileFlags() & 0x20000) == 0); // not built with NO_GZIP (InflateInit2 reads gzip too)

    const unsigned char* digits = (const unsigned char*)"123456789";
    CHECK(crc32(0L, digits, 9) == 0xCBF43926);
    CHECK(adler32(1L, digits, 9) == 0x091E01DE);

    std::vector<unsigned char> far532 = FarMatches532(400000), back;
    for (int memLevel = 1; memLevel <= 9; memLevel++) // CVE-2018-25032: damaged at 1-5 in 1.2.11
    {
        std::vector<unsigned char> packed = Deflate532(far532, 9, memLevel, Z_FIXED);
        CHECK(Inflate532(packed, far532.size(), packed.size(), back) == Z_STREAM_END);
        CHECK(back == far532);
    }

    for (int level = 0; level <= 9; level++) // the service's own way: default strategy
    {
        std::vector<unsigned char> packed = Deflate532(far532, level, 8, Z_DEFAULT_STRATEGY);
        CHECK(Inflate532(packed, far532.size(), 1000 + level, back) == Z_STREAM_END);
        CHECK(back == far532);
    }

    // a stream of another zlib (Python 3's zlib.compress(b"Tandem Commander" * 4, 9))
    static const unsigned char known[] = {0x78, 0xDA, 0x0B, 0x49, 0xCC, 0x4B, 0x49, 0xCD, 0x55, 0x70, 0xCE, 0xCF, 0xCD, 0x05, 0xB1, 0x8A, 0x42, 0x48, 0xE4, 0x03, 0x00, 0x0E, 0x59, 0x18, 0x3D};
    std::vector<unsigned char> k(known, known + sizeof(known));
    CHECK(Inflate532(k, 64, 1, back) == Z_STREAM_END);
    CHECK(back.size() == 64 && memcmp(back.data(), "Tandem CommanderTandem CommanderTandem CommanderTandem Commander", 64) == 0);

    // damaged and cut input: an error or no end, never a write past the output
    std::vector<unsigned char> cut(k.begin(), k.end() - 5);
    CHECK(Inflate532(cut, 64, 7, back) != Z_STREAM_END);
    std::vector<unsigned char> sum = k;
    sum.back() ^= 1;
    CHECK(Inflate532(sum, 64, 7, back) == Z_DATA_ERROR);
    std::vector<unsigned char> packed = Deflate532(far532, 6, 8, Z_DEFAULT_STRATEGY);
    for (size_t i = 2; i < packed.size(); i += 97)
    {
        std::vector<unsigned char> bad = packed;
        bad[i] ^= 0x55;
        CHECK(Inflate532(bad, far532.size(), bad.size(), back) != Z_STREAM_END || back == far532);
    }
}

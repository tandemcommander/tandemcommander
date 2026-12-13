// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// bz471_tests.inc - feature 471 (bzip2 1.0.8, CVE-2019-12900): saltests of the vendored libbzip2 in
// src/common/dep/bzip2, the one copy the core and the TAR plug-in compile. Included by saltests.cpp;
// saltests.vcxproj compiles the library's seven .c files (BZ_NO_STDIO, as the core and TAR do).
//
// A crafted stream is built in-process: data compressed by the library (one block), its 15-bit
// selector count raised to 32,767 (the table holds BZ_MAX_SELECTORS = 18,002) and the extra
// selectors appended as single 0 bits. Before 1.0.7 the decoder stored every selector and wrote
// 14,765 bytes past DState.selectorMtf into the decoding tables (len, limit, base, perm). The
// checks fill those tables with a canary right after BZ2_bzDecompressInit and decode a stream that
// stops before the decoder writes them legitimately.

// only the DState layout and the public API are used here; the header is read without BZ_NO_STDIO
// (it would declare bz_internal_error with C++ linkage), the library sources are built with it
#include "dep/bzip2/bzlib_private.h"

// libbzip2 calls it on an internal assertion (BZ_NO_STDIO); the core's is in internal_e.cpp, TAR's
// in bzip/bunzip.cpp.
static int g_bzInternalError471 = 0;
extern "C" void bz_internal_error(int errcode)
{
    g_bzInternalError471 = errcode;
}

static int GetBit471(const std::vector<unsigned char>& s, size_t pos)
{
    return (s[pos / 8] >> (7 - pos % 8)) & 1;
}

static unsigned GetBits471(const std::vector<unsigned char>& s, size_t& pos, int n)
{
    unsigned v = 0;
    while (n-- > 0)
        v = (v << 1) | (unsigned)GetBit471(s, pos++);
    return v;
}

struct CBitWriter471
{
    std::vector<unsigned char> Bytes;
    size_t Count = 0;
    void Put(int bit)
    {
        if (Count % 8 == 0)
            Bytes.push_back(0);
        if (bit)
            Bytes[Count / 8] |= (unsigned char)(0x80 >> (Count % 8));
        Count++;
    }
    void PutBits(unsigned v, int n)
    {
        for (int i = n - 1; i >= 0; i--)
            Put((v >> i) & 1);
    }
    void CopyFrom(const std::vector<unsigned char>& s, size_t from, size_t to)
    {
        for (size_t i = from; i < to; i++)
            Put(GetBit471(s, i));
    }
};

// Where the selector count of the first block starts and where its selector list ends; false when
// the stream is not a one-block stream this parser understands.
static bool FindSelectors471(const std::vector<unsigned char>& s, size_t& countPos, size_t& selEnd, unsigned& nSel)
{
    if (s.size() < 20 || s[0] != 'B' || s[1] != 'Z' || s[2] != 'h')
        return false;
    size_t pos = 32;
    unsigned hi = GetBits471(s, pos, 24);
    unsigned lo = GetBits471(s, pos, 24);
    if (hi != 0x314159 || lo != 0x265359)
        return false;
    pos += 32 + 1 + 24; // block CRC, randomised, origPtr
    unsigned inUse16 = GetBits471(s, pos, 16);
    for (int i = 0; i < 16; i++)
        if (inUse16 & (0x8000u >> i))
            pos += 16;
    unsigned nGroups = GetBits471(s, pos, 3);
    if (nGroups < 2 || nGroups > 6)
        return false;
    countPos = pos;
    nSel = GetBits471(s, pos, 15);
    for (unsigned i = 0; i < nSel; i++)
    {
        while (pos < s.size() * 8 && GetBit471(s, pos))
            pos++;
        pos++;
    }
    selEnd = pos;
    return pos <= s.size() * 8;
}

enum CBzTail471
{
    bzTailRest,  // the rest of the block and the stream follow unchanged (valid, as lbzip2 writes)
    bzTailFF,    // 128 one bits follow: a code length of 31, refused as corrupt
    bzTailNone,  // the stream ends after the selector list
};

static std::vector<unsigned char> Craft471(const std::vector<unsigned char>& s, unsigned newCount, CBzTail471 tail)
{
    size_t countPos, selEnd;
    unsigned nSel;
    if (!FindSelectors471(s, countPos, selEnd, nSel) || newCount < nSel)
        return std::vector<unsigned char>();
    CBitWriter471 w;
    w.CopyFrom(s, 0, countPos);
    w.PutBits(newCount, 15);
    w.CopyFrom(s, countPos + 15, selEnd);
    for (unsigned i = nSel; i < newCount; i++)
        w.Put(0);
    if (tail == bzTailRest)
        w.CopyFrom(s, selEnd, s.size() * 8);
    else if (tail == bzTailFF)
        w.PutBits(0xFFFFFFFF, 32), w.PutBits(0xFFFFFFFF, 32), w.PutBits(0xFFFFFFFF, 32), w.PutBits(0xFFFFFFFF, 32);
    return w.Bytes;
}

struct CBzDecode471
{
    int Ret = 0;                    // last return of BZ2_bzDecompress
    int SaveNSelectors = -1;        // DState.save_nSelectors after the decode
    bool CanaryIntact = false;      // DState.len..minLens still hold the canary
    std::vector<unsigned char> Out; // decoded bytes
};

// Decodes 'in' fed in pieces of 'chunk' bytes (0 = all at once) with a canary over the decoding
// tables after the selector table.
static CBzDecode471 Decode471(const std::vector<unsigned char>& in, size_t chunk)
{
    CBzDecode471 r;
    bz_stream s;
    memset(&s, 0, sizeof(s));
    if (BZ2_bzDecompressInit(&s, 0, 0) != BZ_OK)
    {
        r.Ret = -100;
        return r;
    }
    DState* d = (DState*)s.state;
    unsigned char* from = (unsigned char*)d->len;
    unsigned char* to = (unsigned char*)&d->minLens[BZ_N_GROUPS];
    memset(from, 0xA5, to - from);
    std::vector<unsigned char> out(1024 * 1024);
    s.next_out = (char*)out.data();
    s.avail_out = (unsigned)out.size();
    size_t fed = 0;
    r.Ret = BZ_OK;
    for (int guard = 0; r.Ret == BZ_OK && guard < 1000000; guard++)
    {
        if (s.avail_in == 0)
        {
            size_t n = in.size() - fed;
            if (chunk != 0 && n > chunk)
                n = chunk;
            if (n == 0)
                break; // the input is exhausted, the decoder waits for more
            s.next_in = (char*)in.data() + fed;
            s.avail_in = (unsigned)n;
            fed += n;
        }
        r.Ret = BZ2_bzDecompress(&s);
        if (s.avail_out == 0)
            break; // the output buffer is full (no test stream gets here)
    }
    r.SaveNSelectors = d->save_nSelectors;
    r.CanaryIntact = true;
    for (unsigned char* p = from; p < to; p++)
        if (*p != 0xA5)
            r.CanaryIntact = false;
    r.Out.assign(out.begin(), out.begin() + (out.size() - s.avail_out));
    BZ2_bzDecompressEnd(&s);
    return r;
}

static void TestBzip2Selectors471()
{
    // the library is 1.0.8 and the table has its documented size
    CHECK(strncmp(BZ2_bzlibVersion(), "1.0.8,", 6) == 0);
    CHECK(BZ_MAX_SELECTORS == 18002);

    // deterministic text-like data, one bzip2 block (block size 9 = 900k)
    std::vector<unsigned char> data;
    unsigned seed = 12900;
    while (data.size() < 60000)
    {
        seed = seed * 1103515245u + 12345u;
        int len = 2 + (int)((seed >> 16) % 8);
        for (int i = 0; i < len; i++)
        {
            seed = seed * 1103515245u + 12345u;
            data.push_back((unsigned char)('a' + (seed >> 16) % 26));
        }
        data.push_back(' ');
    }
    std::vector<unsigned char> packed(data.size() + data.size() / 100 + 600);
    unsigned packedLen = (unsigned)packed.size();
    CHECK(BZ2_bzBuffToBuffCompress((char*)packed.data(), &packedLen, (char*)data.data(), (unsigned)data.size(), 9, 0, 0) == BZ_OK);
    packed.resize(packedLen);

    // round trip: a normal stream decodes to the data
    CBzDecode471 plain = Decode471(packed, 0);
    CHECK(plain.Ret == BZ_STREAM_END);
    CHECK(plain.Out == data);
    size_t countPos, selEnd;
    unsigned nSel = 0;
    CHECK(FindSelectors471(packed, countPos, selEnd, nSel));
    CHECK(nSel > 1 && nSel < BZ_MAX_SELECTORS);

    // a buffer-to-buffer round trip as the core's compression service uses the library
    std::vector<unsigned char> back(data.size());
    unsigned backLen = (unsigned)back.size();
    CHECK(BZ2_bzBuffToBuffDecompress((char*)back.data(), &backLen, (char*)packed.data(), packedLen, 0, 0) == BZ_OK);
    CHECK(backLen == data.size() && memcmp(back.data(), data.data(), data.size()) == 0);

    // CVE-2019-12900: 32,767 selectors, invalid coding tables - refused, nothing written past the
    // selector table (1.0.6: the canary is overwritten), the count in use clamped
    std::vector<unsigned char> corrupt = Craft471(packed, 32767, bzTailFF);
    CHECK(!corrupt.empty());
    CBzDecode471 c = Decode471(corrupt, 0);
    CHECK(c.Ret == BZ_DATA_ERROR);
    CHECK(c.CanaryIntact);
    CHECK(c.SaveNSelectors == BZ_MAX_SELECTORS);

    // the same stream fed 7 bytes at a time (the decoder saves and resumes inside the selector loop)
    CBzDecode471 c7 = Decode471(corrupt, 7);
    CHECK(c7.Ret == BZ_DATA_ERROR);
    CHECK(c7.CanaryIntact);
    CHECK(c7.SaveNSelectors == BZ_MAX_SELECTORS);

    // the largest count the field allows less one, and a count just past the table
    CBzDecode471 c18003 = Decode471(Craft471(packed, BZ_MAX_SELECTORS + 1, bzTailFF), 0);
    CHECK(c18003.Ret == BZ_DATA_ERROR);
    CHECK(c18003.CanaryIntact);
    CHECK(c18003.SaveNSelectors == BZ_MAX_SELECTORS);
    CBzDecode471 c32766 = Decode471(Craft471(packed, 32766, bzTailFF), 0);
    CHECK(c32766.Ret == BZ_DATA_ERROR);
    CHECK(c32766.CanaryIntact);
    CHECK(c32766.SaveNSelectors == BZ_MAX_SELECTORS);

    // a count exactly at the table's size is stored whole (nothing to clamp)
    CBzDecode471 c18002 = Decode471(Craft471(packed, BZ_MAX_SELECTORS, bzTailFF), 0);
    CHECK(c18002.Ret == BZ_DATA_ERROR);
    CHECK(c18002.CanaryIntact);
    CHECK(c18002.SaveNSelectors == BZ_MAX_SELECTORS);

    // the stream ends right after the selector list: no write past the table, no output
    CBzDecode471 cut = Decode471(Craft471(packed, 32767, bzTailNone), 0);
    CHECK(cut.Ret == BZ_OK || cut.Ret == BZ_DATA_ERROR);
    CHECK(cut.CanaryIntact);
    CHECK(cut.Out.empty());

    // an otherwise valid stream with 32,767 selectors (some compressors round the count up) still
    // decodes to the data: 1.0.8 ignores selectors past the table
    CBzDecode471 over = Decode471(Craft471(packed, 32767, bzTailRest), 0);
    CHECK(over.Ret == BZ_STREAM_END);
    CHECK(over.Out == data);
    CHECK(over.SaveNSelectors == BZ_MAX_SELECTORS);
    CBzDecode471 over5 = Decode471(Craft471(packed, 32767, bzTailRest), 5);
    CHECK(over5.Ret == BZ_STREAM_END);
    CHECK(over5.Out == data);

    // no internal assertion fired in any of the above
    CHECK(g_bzInternalError471 == 0);
}

// keep libbzip2's private macros out of the rest of saltests.cpp
#undef True
#undef False
#undef AssertH
#undef AssertD
#undef VPrintf0
#undef VPrintf1
#undef VPrintf2
#undef VPrintf3
#undef VPrintf4
#undef VPrintf5
#undef BZALLOC
#undef BZFREE

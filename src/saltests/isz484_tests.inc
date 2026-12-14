// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// isz484_tests.inc - feature 484 (the ISO plug-in's ISZ reader refuses a crafted header before using it):
// saltests of src/common/salisz.h (contract specs/484-uniso-isz-header/contracts/salisz.md). Included by
// saltests.cpp.

#include "salisz.h"

// the geometry of the probe's valid images: 36 sectors of 2048 bytes in 32 KiB chunks (3 chunks, the last
// holding 4 sectors), the pointer table at 48
static bool IszGeo484(unsigned sect, unsigned long long total, unsigned long long n, unsigned long long block,
                      unsigned width, unsigned long long ofs, unsigned long long fileSize, SalIszGeometry* g = NULL)
{
    SalIszGeometry tmp = {7, 7, 7};
    bool ok = SalIszGeometryValid(sect, total, n, block, width, ofs, fileSize, g != NULL ? g : &tmp);
    if (!ok && g == NULL && (tmp.tableBytes != 7 || tmp.imageSize != 7 || tmp.lastBlockSize != 7))
        return true; // a refusal that wrote 'out' - make the caller's CHECK(!...) fail
    return ok;
}

static void TestIszGeometry484()
{
    const unsigned long long K32 = 32 * 1024;
    const unsigned long long MiB = 1024 * 1024;
    SalIszGeometry g;

    // valid geometries (the probe's images)
    {
        CHECK(IszGeo484(2048, 36, 3, K32, 3, 48, 1196, &g) && g.tableBytes == 9 && g.imageSize == 36 * 2048 &&
              g.lastBlockSize == 4 * 2048);
        CHECK(IszGeo484(2048, 36, 3, K32, 4, 48, 1199, &g) && g.tableBytes == 12 && g.lastBlockSize == 8192);
        CHECK(IszGeo484(512, 144, 3, K32, 3, 48, 1196, &g) && g.imageSize == 73728 && g.lastBlockSize == 8192);
        // a sector size other than 512 / 2048 that divides the chunk size (2352 x 14 = 32,928)
        CHECK(IszGeo484(2352, 30, 3, 2352 * 14, 3, 48, 1000, &g) && g.imageSize == 2352 * 30 &&
              g.lastBlockSize == 2352 * 2);
        // the image an exact multiple of the chunk size: the last chunk is whole
        CHECK(IszGeo484(2048, 48, 3, K32, 3, 48, 1196, &g) && g.lastBlockSize == K32);
        // one chunk; one sector in it
        CHECK(IszGeo484(2048, 1, 1, K32, 3, 48, 51, &g) && g.lastBlockSize == 2048 && g.tableBytes == 3);
        // the pointer table ending exactly at the end of the file
        CHECK(IszGeo484(2048, 36, 3, K32, 3, 48, 57));
        CHECK(!IszGeo484(2048, 36, 3, K32, 3, 48, 56));     // one byte past the file
        CHECK(!IszGeo484(2048, 36, 3, K32, 3, 2000, 1196)); // the table starts past the file
        CHECK(!IszGeo484(2048, 36, 3, K32, 3, ~0ull, 1196));
    }

    // the sector size
    {
        CHECK(!IszGeo484(0, 36, 3, K32, 3, 48, 1196));        // the item: a divide by zero at HEAD
        CHECK(!IszGeo484(2048, 36, 3, K32 + 1, 3, 48, 1196)); // the chunk size not a multiple of it
        CHECK(!IszGeo484(3000, 36, 3, K32, 3, 48, 1196));
        CHECK(IszGeo484(1, 36 * 2048, 3, K32, 3, 48, 1196)); // 1 divides everything
        CHECK(!IszGeo484(65535, 1, 1, 65534, 3, 48, 1196));  // larger than the chunk
    }

    // the chunk size
    {
        CHECK(!IszGeo484(2048, 36, 3, 0, 3, 48, 1196));
        CHECK(IszGeo484(2048, 32768, 1, 64 * MiB, 3, 48, 1196, &g) && g.lastBlockSize == 64 * MiB);
        CHECK(!IszGeo484(1, 64 * MiB + 1, 1, 64 * MiB + 1, 3, 48, 1196)); // above the cap
        CHECK(!IszGeo484(2048, 1048576, 1, 0x80000000ull, 3, 48, 1196));  // the probe's C-BIGBLOCK (2 GiB)
        CHECK(!IszGeo484(2048, 36, 1, 0xFFFFFFFFull, 3, 48, 1196));
    }

    // the pointer width
    {
        CHECK(!IszGeo484(2048, 36, 3, K32, 0, 48, 1196)); // the item: a read before the table at HEAD
        CHECK(IszGeo484(2048, 36, 3, K32, 1, 48, 1196));
        CHECK(IszGeo484(2048, 36, 3, K32, 4, 48, 1196));
        CHECK(!IszGeo484(2048, 36, 3, K32, 5, 48, 1196)); // a shift by 32 bits at HEAD
        CHECK(!IszGeo484(2048, 36, 3, K32, 255, 48, 1196));
        // the item's overflow: 255 x 16,843,010 = 2^32 + 254 (a 254-byte table at HEAD)
        CHECK(!IszGeo484(2048, 36, 16843010, K32, 255, 48, 1441));
        CHECK(!IszGeo484(2048, 16843010ull * 16, 16843010, K32, 255, 48, ~0ull));
    }

    // the chunk count
    {
        CHECK(!IszGeo484(2048, 36, 0, K32, 3, 48, 1196)); // no chunks
        unsigned long long m = SAL_ISZ_MAX_CHUNKS;
        CHECK(IszGeo484(2048, m * 16, m, K32, 4, 48, 48 + m * 4, &g) && g.tableBytes == m * 4 &&
              g.lastBlockSize == K32);
        CHECK(!IszGeo484(2048, (m + 1) * 16, m + 1, K32, 4, 48, ~0ull));
        CHECK(!IszGeo484(2048, 0xFFFFFFFFull, 0xFFFFFFFFull, K32, 1, 0, ~0ull));
        CHECK(!IszGeo484(2048, 36, 0x01000000, K32, 3, 48, 1196)); // the probe's C-TABLEPAST
    }

    // the image against the chunks
    {
        CHECK(!IszGeo484(2048, 0, 3, K32, 3, 48, 1196));                                // no image
        CHECK(!IszGeo484(2048, 36, 4, K32, 3, 48, 1196));                               // one chunk too many (C-MORE)
        CHECK(!IszGeo484(2048, 52, 3, K32, 3, 48, 1196));                               // one chunk too few (C-FEWER)
        CHECK(!IszGeo484(2048, 49, 3, K32, 3, 48, 1196));                               // one sector more than the chunks hold
        CHECK(IszGeo484(2048, 33, 3, K32, 3, 48, 1196, &g) && g.lastBlockSize == 2048); // one sector in the last
        CHECK(!IszGeo484(2048, 32, 3, K32, 3, 48, 1196));                               // the last chunk empty
        // maximal fields: no overflow, refused
        CHECK(!IszGeo484(65535, 0xFFFFFFFFull, 3, K32, 3, 48, 1196));
        CHECK(!IszGeo484(1, ~0ull, SAL_ISZ_MAX_CHUNKS, 64 * MiB, 1, 0, ~0ull));
        CHECK(!IszGeo484(0xFFFFFFFFu, ~0ull, ~0ull, ~0ull, 0xFFFFFFFFu, ~0ull, ~0ull));
        // the largest image the rule accepts: 2^26 chunks of 64 MiB = 2^52 bytes
        CHECK(IszGeo484(1, 1ull << 52, SAL_ISZ_MAX_CHUNKS, 64 * MiB, 1, 0, SAL_ISZ_MAX_CHUNKS, &g) &&
              g.imageSize == (1ull << 52) && g.lastBlockSize == 64 * MiB);
    }

    // a refusal leaves 'out' untouched; NULL out accepted
    {
        SalIszGeometry keep = {1, 2, 3};
        CHECK(!SalIszGeometryValid(0, 36, 3, K32, 3, 48, 1196, &keep) && keep.tableBytes == 1 && keep.imageSize == 2 &&
              keep.lastBlockSize == 3);
        CHECK(SalIszGeometryValid(2048, 36, 3, K32, 3, 48, 1196, NULL));
    }

    // chunk pointers
    {
        unsigned t = 99;
        unsigned long long s = 99;
        const unsigned char p1[] = {0xFF}; // width 1: type bits 11 (bzip2), size 0x3F
        CHECK(SalIszChunkPointer(p1, 1, &t, &s) && t == SAL_ISZ_CHUNK_BZIP2 && s == 0x3F);
        const unsigned char p3[] = {0xE4, 0x03, 0x80}; // the probe's first zlib chunk: 996 bytes
        CHECK(SalIszChunkPointer(p3, 3, &t, &s) && t == SAL_ISZ_CHUNK_ZLIB && s == 996);
        const unsigned char p3c[] = {0x00, 0x80, 0x40}; // a stored chunk of 32 KiB
        CHECK(SalIszChunkPointer(p3c, 3, &t, &s) && t == SAL_ISZ_CHUNK_COPY && s == 0x8000);
        const unsigned char p4[] = {0xFF, 0xFF, 0xFF, 0xBF}; // width 4: the largest stored size, 2^30 - 1
        CHECK(SalIszChunkPointer(p4, 4, &t, &s) && t == SAL_ISZ_CHUNK_ZLIB && s == (1ull << 30) - 1);
        const unsigned char p2[] = {0x34, 0x12};
        CHECK(SalIszChunkPointer(p2, 2, &t, &s) && t == SAL_ISZ_CHUNK_ZERO && s == 0x1234);
        const unsigned char p5[] = {1, 2, 3, 4, 5};
        t = 99;
        s = 99;
        CHECK(!SalIszChunkPointer(p5, 0, &t, &s) && t == 99 && s == 99);
        CHECK(!SalIszChunkPointer(p5, 5, &t, &s) && t == 99 && s == 99);
        CHECK(!SalIszChunkPointer(p5, 255, &t, &s) && t == 99 && s == 99);
    }

    // the binary block search (review 1): the block holding a position, -1 outside every block
    {
        struct B484
        {
            unsigned long long outPos;
            unsigned long long outSize;
        };
        const B484 b[] = {{0, 10}, {10, 10}, {20, 5}};
        CHECK(SalSortedBlockFind(b, 3, 0) == 0);
        CHECK(SalSortedBlockFind(b, 3, 9) == 0);
        CHECK(SalSortedBlockFind(b, 3, 10) == 1);
        CHECK(SalSortedBlockFind(b, 3, 19) == 1);
        CHECK(SalSortedBlockFind(b, 3, 24) == 2);
        CHECK(SalSortedBlockFind(b, 3, 25) == -1);
        CHECK(SalSortedBlockFind(b, 3, ~0ull) == -1);
        CHECK(SalSortedBlockFind(b, 0, 0) == -1);
        CHECK(SalSortedBlockFind(b, 1, 9) == 0 && SalSortedBlockFind(b, 1, 10) == -1);
        const B484 gap[] = {{5, 10}, {20, 10}};
        CHECK(SalSortedBlockFind(gap, 2, 4) == -1);  // before the first block
        CHECK(SalSortedBlockFind(gap, 2, 15) == -1); // in the gap
        CHECK(SalSortedBlockFind(gap, 2, 20) == 1);
        // the reader's layout (chunks of 2048, the last shorter) against a linear search
        std::vector<B484> v(100001);
        for (size_t i = 0; i < v.size(); i++)
            v[i] = {i * 2048ull, i + 1 < v.size() ? 2048ull : 100ull};
        bool same = true;
        unsigned long long end = (v.size() - 1) * 2048ull + 100;
        for (unsigned long long pos = 0; pos < end + 5000; pos += 997)
        {
            int lin = -1;
            for (size_t j = 0; j < v.size(); j++)
                if (pos >= v[j].outPos && pos < v[j].outPos + v[j].outSize)
                {
                    lin = (int)j;
                    break;
                }
            if (SalSortedBlockFind(v.data(), (int)v.size(), pos) != lin)
                same = false;
            if (pos > 3000000)
                pos += 2000000; // keep the linear reference short: sample the rest sparsely
        }
        CHECK(same);
        CHECK(SalSortedBlockFind(v.data(), (int)v.size(), end - 1) == (int)v.size() - 1);
        CHECK(SalSortedBlockFind(v.data(), (int)v.size(), end) == -1);
    }

    // a compressed chunk's stored size
    {
        CHECK(SalIszChunkValid(SAL_ISZ_CHUNK_ZLIB, SAL_ISZ_MAX_CHUNK_IN));
        CHECK(!SalIszChunkValid(SAL_ISZ_CHUNK_ZLIB, SAL_ISZ_MAX_CHUNK_IN + 1));
        CHECK(SalIszChunkValid(SAL_ISZ_CHUNK_BZIP2, SAL_ISZ_MAX_CHUNK_IN));
        CHECK(!SalIszChunkValid(SAL_ISZ_CHUNK_BZIP2, (1ull << 30) - 1)); // the probe's C-BIGCHUNK
        CHECK(SalIszChunkValid(SAL_ISZ_CHUNK_COPY, (1ull << 30) - 1));
        CHECK(SalIszChunkValid(SAL_ISZ_CHUNK_ZERO, (1ull << 30) - 1));
        CHECK(SalIszChunkValid(SAL_ISZ_CHUNK_ZLIB, 0));
    }
}

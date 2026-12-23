// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// imagebuf537_tests.inc - feature 537 (PictView refuses image sizes it cannot hold): saltests of
// src/common/salimagebuf.h. Included by saltests.cpp.

static bool BufIs537(unsigned int w, unsigned int h, unsigned int bpp, unsigned int stride, unsigned int size)
{
    unsigned int st = 1, sz = 1;
    return SalImageBufferSize(w, h, bpp, &st, &sz) && st == stride && sz == size;
}

static bool BufRefused537(unsigned int w, unsigned int h, unsigned int bpp)
{
    unsigned int st = 1, sz = 1;
    return !SalImageBufferSize(w, h, bpp, &st, &sz) && st == 0 && sz == 0;
}

static void TestImageBuf537()
{
    // --- ordinary pictures: the numbers the old 32-bit computation gave
    CHECK(BufIs537(1, 1, 32, 4, 4));
    CHECK(BufIs537(4000, 3000, 32, 16000, 48000000));
    CHECK(BufIs537(1, 1, 8, 4, 4));
    CHECK(BufIs537(3, 2, 24, 12, 24));
    CHECK(BufIs537(5, 2, 24, 16, 32));
    CHECK(BufIs537(33, 1, 1, 8, 8));
    bool same = true;
    static const unsigned int depths[] = {8, 16, 24, 32, 48, 64, 96, 128};
    for (unsigned int bpp : depths)
        for (unsigned int w = 1; w <= 200; w++)
        {
            unsigned int st = (w * bpp + 7) / 8; // the old lines of TryReducedDecode
            st = (st + 3) & ~3u;
            same = same && BufIs537(w, 7, bpp, st, st * 7);
        }
    CHECK(same);

    // --- the limit itself
    CHECK(BufIs537(0x3FFFFFFF, 1, 32, 0xFFFFFFFC, 0xFFFFFFFC));
    CHECK(BufIs537(1, 0x3FFFFFFF, 32, 4, 0xFFFFFFFC));
    CHECK(BufRefused537(0x40000000, 1, 32)); // 2^32: the old size was 0
    CHECK(BufRefused537(1, 0x40000000, 32));
    CHECK(BufRefused537(32768, 32768, 32)); // 2^32 again
    CHECK(BufRefused537(0xFFFFFFFF, 1, 8)); // fits before the alignment, not after it

    // --- the measured sizes that wrapped
    CHECK(BufRefused537(65536, 16385, 32));   // was 262144
    CHECK(BufRefused537(40000, 30000, 32));   // was 505032704
    CHECK(BufRefused537(0x40000010, 1, 32));  // was 64
    CHECK(BufRefused537(0x10000010, 8, 128)); // a stride of 256
    CHECK(BufRefused537(32768, 16385, 128));
    CHECK(BufRefused537(0x80000001, 1, 32)); // negative as an int
    CHECK(BufRefused537(1, 0x80000001, 32));
    CHECK(BufRefused537(0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF)); // not even 64 bits wrap

    // --- nothing to hold
    CHECK(BufRefused537(0, 1, 32));
    CHECK(BufRefused537(1, 0, 32));
    CHECK(BufRefused537(1, 1, 0));

    // --- the size shown
    CHECK(SalImageBytes(4000, 3000, 32) == 48000000ull);
    CHECK(SalImageBytes(40000, 30000, 32) == 4800000000ull);
    CHECK(SalImageBytes(0x40000010, 1, 32) == 4294967360ull);
    CHECK(SalImageBytes(3, 2, 1) == 2);
    CHECK(SalImageBytes(10, 0, 32) == 0);
    CHECK(SalImageBytes(0xFFFFFFFF, 0xFFFFFFFF, 32) == 0xFFFFFFFFFFFFFFFFull);

    // --- the ranges of the viewer
    CHECK(SalImageShownWidth(0) == 1);
    CHECK(SalImageShownWidth(1000) == 1000);
    CHECK(SalImageShownWidth(0x7FFFFFFF) == 0x7FFFFFFF);
    CHECK(SalImageShownWidth(0x90000000) == 0x7FFFFFFF); // was negative
    CHECK(SalImageShownHeight(768, 96, 96) == 768);
    CHECK(SalImageShownHeight(768, 0, 96) == 768);
    CHECK(SalImageShownHeight(768, 96, 0) == 768);
    CHECK(SalImageShownHeight(100, 72, 36) == 200);
    CHECK(SalImageShownHeight(1, 72, 300) == 1);                  // was 0
    CHECK(SalImageShownHeight(0x40000010, 96, 96) == 0x40000010); // the product wrapped
    CHECK(SalImageShownHeight(0xFFFFFFFF, 0xFFFFFFFF, 1) == 0x7FFFFFFF);

    // --- the thumbnail limit
    CHECK(!SalImageOverMegapixels(4000, 3000, 90));
    CHECK(!SalImageOverMegapixels(1024, 92160, 90)); // exactly 90
    CHECK(SalImageOverMegapixels(1025, 92160, 90));
    CHECK(SalImageOverMegapixels(65536, 65536, 90));  // the old product was 0
    CHECK(!SalImageOverMegapixels(4000, 3000, 4096)); // the old limit was 0: no thumbnail at all
    CHECK(!SalImageOverMegapixels(65536, 65536, 4096));
    CHECK(SalImageOverMegapixels(65537, 65536, 4096));
    CHECK(SalImageOverMegapixels(1, 1, 0));
}

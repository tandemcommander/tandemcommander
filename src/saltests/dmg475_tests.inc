// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dmg475_tests.inc - feature 475 (the ISO plug-in's DMG reader refuses crafted ADC blocks, property lists
// and block tables): saltests of src/common/saldmg.h (contract specs/475-uniso-dmg-adc-bounds/contracts/
// saldmg.md). Included by saltests.cpp.

#include "saldmg.h"

// Decodes 'in' into a buffer of outSize bytes that sits between two guard zones, and the input into a copy
// with a guard after it; true when neither guard was written (the decoder stayed inside its buffers).
// 'outCopy' gets the decoded bytes.
static bool AdcGuarded475(const std::vector<unsigned char>& in, size_t outSize, SalAdcResult* res, size_t* produced,
                          std::vector<unsigned char>* outCopy)
{
    const size_t guard = 4096;
    std::vector<unsigned char> buf(guard + outSize + guard, 0xEE);
    std::vector<unsigned char> inBuf(in);
    inBuf.resize(in.size() + guard, 0x81); // a guard that would decode as a literal run if read
    *res = SalAdcDecode(inBuf.data(), in.size(), buf.data() + guard, outSize, produced);
    if (outCopy != NULL)
        outCopy->assign(buf.begin() + guard, buf.begin() + guard + outSize);
    for (size_t i = 0; i < guard; i++)
        if (buf[i] != 0xEE || buf[guard + outSize + i] != 0xEE)
            return false;
    return true;
}

static std::vector<unsigned char> Lit475(const char* s)
{
    std::vector<unsigned char> v;
    size_t n = strlen(s);
    v.push_back((unsigned char)(0x80 | (n - 1)));
    v.insert(v.end(), s, s + n);
    return v;
}

static void Add475(std::vector<unsigned char>& v, std::initializer_list<unsigned char> b)
{
    v.insert(v.end(), b.begin(), b.end());
}

// the 2-byte token: length 3..18, offset 1..1024
static void Ref2_475(std::vector<unsigned char>& v, unsigned len, unsigned ofs)
{
    v.push_back((unsigned char)(((len - 3) << 2) | ((ofs - 1) >> 8)));
    v.push_back((unsigned char)((ofs - 1) & 0xFF));
}

// the 3-byte token: length 4..67, offset 1..65536
static void Ref3_475(std::vector<unsigned char>& v, unsigned len, unsigned ofs)
{
    v.push_back((unsigned char)(0x40 | (len - 4)));
    v.push_back((unsigned char)((ofs - 1) >> 8));
    v.push_back((unsigned char)((ofs - 1) & 0xFF));
}

static void TestDmgAdc475()
{
    SalAdcResult r;
    size_t n;
    std::vector<unsigned char> out;

    // literals: exact fill, one too many, output 0
    {
        std::vector<unsigned char> in = Lit475("ABCD");
        CHECK(AdcGuarded475(in, 4, &r, &n, &out) && r == SAL_ADC_OK && n == 4 && memcmp(out.data(), "ABCD", 4) == 0);
        CHECK(AdcGuarded475(in, 3, &r, &n, NULL) && r == SAL_ADC_OVERFLOW && n == 0);
        CHECK(AdcGuarded475(in, 0, &r, &n, NULL) && r == SAL_ADC_OVERFLOW && n == 0);
        CHECK(AdcGuarded475(std::vector<unsigned char>(), 0, &r, &n, NULL) && r == SAL_ADC_OK && n == 0);
        CHECK(AdcGuarded475(in, 8, &r, &n, NULL) && r == SAL_ADC_SHORT && n == 4);
        // input left once the output is complete: the next token would write past the block (main: 3 bytes)
        std::vector<unsigned char> pad = in;
        Add475(pad, {0x00, 0x00});
        CHECK(AdcGuarded475(pad, 4, &r, &n, NULL) && r == SAL_ADC_OVERFLOW && n == 4);
        CHECK(AdcGuarded475(pad, 7, &r, &n, &out) && r == SAL_ADC_OK && n == 7 && memcmp(out.data(), "ABCDDDD", 7) == 0);
        // an empty input for a non-empty block
        CHECK(AdcGuarded475(std::vector<unsigned char>(), 1, &r, &n, NULL) && r == SAL_ADC_SHORT && n == 0);
    }

    // the item's input: ten literal runs of 128 bytes (1290 input bytes) into a 512-byte block
    {
        std::vector<unsigned char> in;
        for (int k = 0; k < 10; k++)
        {
            in.push_back(0xFF);
            in.insert(in.end(), 128, (unsigned char)('A' + k));
        }
        CHECK(in.size() == 1290);
        CHECK(AdcGuarded475(in, 512, &r, &n, &out) && r == SAL_ADC_OVERFLOW && n == 512 && out[511] == 'D'); // 6 runs left
        CHECK(AdcGuarded475(in, 1280, &r, &n, &out) && r == SAL_ADC_OK && n == 1280 && out[1279] == 'J');
    }

    // truncated tokens
    {
        std::vector<unsigned char> in;
        in.push_back(0xFF);
        in.insert(in.end(), 10, 'Z'); // claims 128, has 10
        CHECK(AdcGuarded475(in, 512, &r, &n, NULL) && r == SAL_ADC_TRUNCATED && n == 0);
        in.insert(in.end(), 118, 'Z'); // now exactly 128
        CHECK(AdcGuarded475(in, 128, &r, &n, NULL) && r == SAL_ADC_OK && n == 128);
        std::vector<unsigned char> t3 = Lit475("Q");
        t3.push_back(0x40); // a 3-byte token without its two offset bytes
        CHECK(AdcGuarded475(t3, 16, &r, &n, NULL) && r == SAL_ADC_TRUNCATED && n == 1);
        t3.push_back(0x00); // one of them
        CHECK(AdcGuarded475(t3, 16, &r, &n, NULL) && r == SAL_ADC_TRUNCATED && n == 1);
        t3.push_back(0x00); // both: length 4 at offset 1
        CHECK(AdcGuarded475(t3, 5, &r, &n, &out) && r == SAL_ADC_OK && n == 5 && memcmp(out.data(), "QQQQQ", 5) == 0);
        std::vector<unsigned char> t2 = Lit475("Q");
        t2.push_back(0x00); // a 2-byte token without its second byte
        CHECK(AdcGuarded475(t2, 16, &r, &n, NULL) && r == SAL_ADC_TRUNCATED && n == 1);
    }

    // back-reference offsets: equal to the bytes produced (the block's first byte) is the last one allowed
    {
        std::vector<unsigned char> in = Lit475("ABCD");
        Ref2_475(in, 3, 4);
        CHECK(AdcGuarded475(in, 7, &r, &n, &out) && r == SAL_ADC_OK && memcmp(out.data(), "ABCDABC", 7) == 0);
        std::vector<unsigned char> bad = Lit475("ABCD");
        Ref2_475(bad, 3, 5);
        CHECK(AdcGuarded475(bad, 7, &r, &n, NULL) && r == SAL_ADC_BAD_OFFSET && n == 4);
        std::vector<unsigned char> in3 = Lit475("ABCD");
        Ref3_475(in3, 4, 4);
        CHECK(AdcGuarded475(in3, 8, &r, &n, &out) && r == SAL_ADC_OK && memcmp(out.data(), "ABCDABCD", 8) == 0);
        std::vector<unsigned char> bad3 = Lit475("ABCD");
        Ref3_475(bad3, 4, 5);
        CHECK(AdcGuarded475(bad3, 8, &r, &n, NULL) && r == SAL_ADC_BAD_OFFSET && n == 4);
        // the probe's A-BACK: 4096 bytes before the start of the block
        std::vector<unsigned char> back = Lit475("X");
        Ref3_475(back, 67, 4096);
        CHECK(AdcGuarded475(back, 512, &r, &n, NULL) && r == SAL_ADC_BAD_OFFSET && n == 1);
        // a back reference as the very first token
        std::vector<unsigned char> first;
        Ref2_475(first, 3, 1);
        CHECK(AdcGuarded475(first, 3, &r, &n, NULL) && r == SAL_ADC_BAD_OFFSET && n == 0);
    }

    // overlapping copies repeat the bytes just written, forward
    {
        std::vector<unsigned char> in = Lit475("A");
        Ref3_475(in, 67, 1);
        CHECK(AdcGuarded475(in, 68, &r, &n, &out) && r == SAL_ADC_OK && n == 68 &&
              std::count(out.begin(), out.end(), 'A') == 68);
        std::vector<unsigned char> ab = Lit475("AB");
        Ref2_475(ab, 5, 2);
        CHECK(AdcGuarded475(ab, 7, &r, &n, &out) && r == SAL_ADC_OK && memcmp(out.data(), "ABABABA", 7) == 0);
        std::vector<unsigned char> abc = Lit475("ABC");
        Ref2_475(abc, 18, 3); // the longest 2-byte token
        CHECK(AdcGuarded475(abc, 21, &r, &n, &out) && r == SAL_ADC_OK &&
              memcmp(out.data(), "ABCABCABCABCABCABCABC", 21) == 0);
    }

    // back references past the block (the probe's A-REF): a 4-byte literal then tokens of 67 at offset 1
    {
        std::vector<unsigned char> in = Lit475("ABCD");
        for (int k = 0; k < 30; k++)
            Ref3_475(in, 67, 1);
        CHECK(AdcGuarded475(in, 512, &r, &n, NULL) && r == SAL_ADC_OVERFLOW && n == 4 + 7 * 67);
        CHECK(AdcGuarded475(in, 4 + 30 * 67, &r, &n, NULL) && r == SAL_ADC_OK);
        // one byte short of the token's length
        std::vector<unsigned char> one = Lit475("A");
        Ref3_475(one, 67, 1);
        CHECK(AdcGuarded475(one, 67, &r, &n, NULL) && r == SAL_ADC_OVERFLOW && n == 1);
    }

    // the largest offsets of both forms
    {
        std::vector<unsigned char> in;
        for (int k = 0; k < 512; k++) // 65536 literal bytes
        {
            in.push_back(0xFF);
            for (int j = 0; j < 128; j++)
                in.push_back((unsigned char)(k * 128 + j));
        }
        std::vector<unsigned char> big = in;
        Ref3_475(big, 4, 65536); // the block's first 4 bytes
        CHECK(AdcGuarded475(big, 65540, &r, &n, &out) && r == SAL_ADC_OK && memcmp(out.data() + 65536, out.data(), 4) == 0);
        std::vector<unsigned char> two = in;
        Ref2_475(two, 3, 1024);
        CHECK(AdcGuarded475(two, 65539, &r, &n, &out) && r == SAL_ADC_OK &&
              memcmp(out.data() + 65536, out.data() + 65536 - 1024, 3) == 0);
        // 65536 is the largest the 3-byte form can encode: with 65535 produced it is one too far
        std::vector<unsigned char> under(in.begin(), in.end() - 1);
        under[under.size() - 128] = 0xFE; // the last run 127 bytes: 65535 produced
        Ref3_475(under, 4, 65536);
        CHECK(AdcGuarded475(under, 65539, &r, &n, NULL) && r == SAL_ADC_BAD_OFFSET && n == 65535);
    }

    // property-list range (footer at 5000)
    {
        unsigned long long s = 0;
        CHECK(SalDmgPlistRange(1000, 0, 5000, &s) && s == 4000);
        CHECK(!SalDmgPlistRange(5001, 0, 5000, &s)); // offset past the footer: the size would underflow (P-PAST)
        CHECK(!SalDmgPlistRange(5000, 0, 5000, &s)); // nothing left
        CHECK(SalDmgPlistRange(4986, 0, 5000, &s) && s == 14);
        CHECK(!SalDmgPlistRange(4987, 0, 5000, &s));
        CHECK(!SalDmgPlistRange(1000, 999, 5000, &s)); // the end before the start: SIZE_MAX before (P-UNDER)
        CHECK(!SalDmgPlistRange(1000, 1000, 5000, &s));
        CHECK(SalDmgPlistRange(1000, 1014, 5000, &s) && s == 14);
        CHECK(!SalDmgPlistRange(1000, 1013, 5000, &s));
        CHECK(SalDmgPlistRange(1000, 5000, 5000, &s) && s == 4000);
        CHECK(!SalDmgPlistRange(1000, 5001, 5000, &s)); // into the footer
        CHECK(!SalDmgPlistRange(~0ull, 0, 5000, &s));
        CHECK(!SalDmgPlistRange(0, ~0ull, 5000, &s));
        // the end before the start where the wrapped difference would pass the size limits (only the order
        // check refuses it; a mutant without it survived the cases above)
        CHECK(!SalDmgPlistRange(~0ull - 100, 1, ~0ull, &s));
        const unsigned long long big = 1ull << 40;
        CHECK(SalDmgPlistRange(0, 0, SAL_DMG_MAX_PLIST, &s) && s == SAL_DMG_MAX_PLIST);
        CHECK(!SalDmgPlistRange(0, 0, SAL_DMG_MAX_PLIST + 1, &s));
        CHECK(!SalDmgPlistRange(0, 0, big, &s));
        CHECK(SalDmgPlistRange(big - 1000, 0, big, &s) && s == 1000);
    }

    // 'mish' record length
    {
        size_t c = 99;
        CHECK(!SalDmgMishBlockCount(-1, &c));
        CHECK(!SalDmgMishBlockCount(0, &c));
        CHECK(!SalDmgMishBlockCount(100, &c)); // the probe's B-SHORTMISH
        CHECK(!SalDmgMishBlockCount(0xCB, &c));
        CHECK(SalDmgMishBlockCount(0xCC, &c) && c == 0);
        CHECK(SalDmgMishBlockCount(0xCC + 39, &c) && c == 0);
        CHECK(SalDmgMishBlockCount(0xCC + 40, &c) && c == 1);
        CHECK(SalDmgMishBlockCount(0xCC + 400, &c) && c == 10);
    }

    // block entries
    {
        SalDmgBlock b = {1, 2, 3, 4};
        const unsigned long long F = 10000; // the file's size
        // a valid ADC block
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ADC, 4096, 2, 16, 100, 50, 300, F, &b) && b.outPos == 4096 + 1024 &&
              b.outSize == 8192 && b.inPos == 150 && b.inSize == 300);
        // the input range: up to the end of the file, not one byte past it
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ZLIB, 0, 0, 1, 100, 9800, 100, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZLIB, 0, 0, 1, 100, 9800, 101, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZLIB, 0, 0, 1, 0, 1ull << 33, 100, F, &b)); // the probe's B-INPAST
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, F + 1, 0, 1, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 1, ~0ull, 1, F, &b)); // dataOffset + inPos overflows
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 0, 1, ~0ull, F, &b)); // inPos + inSize overflows
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 0, 0, F, F, &b) && b.inSize == F);
        // review 1: a COPY block is read as its output size from its input - 512 bytes at the end of the file
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 0, F - 512, 512, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 0, F - 511, 511, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_COPY, 0, 0, 1, 0, F, 0, F, &b));     // the reviewer's xcopy
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ADC, 0, 0, 1, 0, F - 10, 10, F, &b)); // compressed: input only
        // a compressed block's sizes
        const unsigned long long maxSect = SAL_DMG_MAX_BLOCK_OUT / 512;
        const unsigned long long hugeF = 1ull << 40;
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_BZIP2, 0, 0, maxSect, 0, 0, 1, F, &b) && b.outSize == SAL_DMG_MAX_BLOCK_OUT);
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_BZIP2, 0, 0, maxSect + 1, 0, 0, 1, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZLIB, 0, 0, 1ull << 31, 0, 0, 1, F, &b)); // the probe's B-HUGE
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ADC, 0, 0, 1, 0, 0, 0, F, &b));           // no input
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ADC, 0, 0, 1, 0, 0, SAL_DMG_MAX_BLOCK_IN, hugeF, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ADC, 0, 0, 1, 0, 0, SAL_DMG_MAX_BLOCK_IN + 1, hugeF, &b));
        // a compressed block of no sectors is skipped by the caller - no check of its input
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ADC, 0, 5, 0, 0, 0, 0, F, &b) && b.outSize == 0);
        // ZERO / COMMENT: large, no input
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ZERO, 0, 0, (1ull << 40) - 1, 0, ~0ull, ~0ull, F, &b) && b.inPos == 0 &&
              b.inSize == 0 && b.outSize == ((1ull << 40) - 1) * 512);
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ZERO2, 0, 0, 8, 0, 0, 0, F, &b));
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_COMMENT, 0, 0, 8, 0, 0, 0, F, &b) && b.inSize == 0);
        // sector numbers and counts
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZERO, 0, 0, 1ull << 40, 0, 0, 0, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZERO, 0, 1ull << 40, 1, 0, 0, 0, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZERO, 0, ~0ull, 1, 0, 0, 0, F, &b));
        // the image's end
        const unsigned long long endSect = SAL_DMG_MAX_IMAGE / 512;
        CHECK(SalDmgBlockValid(SAL_DMG_TYPE_ZERO, SAL_DMG_MAX_IMAGE - 1024, 0, 2, 0, 0, 0, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZERO, SAL_DMG_MAX_IMAGE - 1024, 0, 3, 0, 0, 0, F, &b));
        CHECK(!SalDmgBlockValid(SAL_DMG_TYPE_ZERO, SAL_DMG_MAX_IMAGE + 1, 0, 0, 0, 0, 0, F, &b));
        CHECK(endSect > (1ull << 40)); // a single entry cannot reach the end: its sectors are refused first
        // an unknown type: refused when it has output
        CHECK(!SalDmgBlockValid(0x80000007u, 0, 0, 1, 0, 0, 1, F, &b));
        CHECK(SalDmgBlockValid(0x80000007u, 0, 0, 0, 0, 0, 1, F, &b) && b.outSize == 0);
    }
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// unshrink480_tests.inc - feature 480 (the ZIP plug-in's Shrink decoder refuses crafted streams):
// saltests of src/common/salunshrink.h (contract specs/480-zip-unshrink-bounds/contracts/salunshrink.md).
// Included by saltests.cpp.

#include "salunshrink.h"
#include "unshrink480_encoder.inc"

// ---- the old decoder, as a reference -------------------------------------------------------------
//
// Info-ZIP 5.20 unshrink.c 1.21 exactly as src/plugins/zip/unshrink.cpp had it before feature 480 (short
// codes, the do-while chain walk, the unbounded free-code search), with one difference: every index into
// its tables and into mask_bits is checked, and the first one outside them stops the decoding with
// 'violation' set instead of being performed. Used to show the old code's out-of-table accesses on the
// crafted streams and to compare the output of valid streams.

struct LegacyViolation480
{
    const char* what;
};

struct LegacyResult480
{
    bool violation = false;
    const char* what = "";
    std::vector<unsigned char> out;
};

static int Short480(int v) // what storing v in a 16-bit short gives
{
    int w = v & 0xFFFF;
    return w >= 0x8000 ? w - 0x10000 : w;
}

static LegacyResult480 LegacyUnshrink480(const std::vector<unsigned char>& in)
{
    static const unsigned short maskBits[17] = {0x0000, 0x0001, 0x0003, 0x0007, 0x000f, 0x001f, 0x003f,
                                                0x007f, 0x00ff, 0x01ff, 0x03ff, 0x07ff, 0x0fff, 0x1fff,
                                                0x3fff, 0x7fff, 0xffff};
    const int HSIZE = 8192, BOGUSCODE = 256, CODE_MASK = HSIZE - 1, FREE_CODE = HSIZE, HAS_CHILD = HSIZE << 1;
    LegacyResult480 res;
    std::vector<int> parentT(HSIZE, 0);
    std::vector<unsigned char> valueT(HSIZE, 0), stackT(HSIZE, 0);
    auto P = [&](int i) -> int&
    {
        if (i < 0 || i >= HSIZE)
            throw LegacyViolation480{"parent[] index outside the table"};
        return parentT[i];
    };
    auto V = [&](int i) -> unsigned char&
    {
        if (i < 0 || i >= HSIZE)
            throw LegacyViolation480{"Value[] index outside the table"};
        return valueT[i];
    };
    auto S = [&](int i) -> unsigned char&
    {
        if (i < 0 || i >= HSIZE)
            throw LegacyViolation480{"stack[] index below the stack"};
        return stackT[i];
    };
    size_t pos = 0;
    unsigned long bitBuf = 0;
    int bitCount = 0;
    int done = 0;
    auto readBits = [&](int nbits) -> int
    {
        if (nbits > bitCount)
        {
            done = 1;
            while (bitCount <= 24 && pos < in.size())
            {
                bitBuf |= (unsigned long)in[pos++] << bitCount;
                bitCount += 8;
                done = 0;
            }
        }
        if (nbits < 0 || nbits > 16)
            throw LegacyViolation480{"mask_bits[] read past its end"};
        int z = Short480((int)(bitBuf & maskBits[nbits]));
        bitBuf >>= nbits;
        bitCount -= nbits;
        return z;
    };
    try
    {
        int codesize = 9, len, KwKwK;
        int code, oldcode, freecode, curcode, lastfreecode = BOGUSCODE;
        for (code = 0; code < BOGUSCODE; ++code)
        {
            V(code) = (unsigned char)code;
            P(code) = BOGUSCODE;
        }
        P(BOGUSCODE) = BOGUSCODE; // uninitialised in the plug-in; the same value as SalUnshrink uses
        for (code = BOGUSCODE + 1; code < HSIZE; ++code)
            P(code) = FREE_CODE;
        const int stacktop = HSIZE - 1;
        int newstr;
        oldcode = readBits(codesize);
        if (!done)
            res.out.push_back((unsigned char)(oldcode & 0xFF));
        do
        {
            code = readBits(codesize);
            if (done)
                break;
            if (code == BOGUSCODE)
            {
                code = readBits(codesize);
                if (code == 1)
                    ++codesize;
                else if (code == 2)
                {
                    for (int c = BOGUSCODE + 1; c < HSIZE; ++c)
                    {
                        int cparent = Short480(P(c) & CODE_MASK);
                        if (cparent > BOGUSCODE && cparent != FREE_CODE)
                            P(cparent) = Short480(P(cparent) | HAS_CHILD);
                    }
                    for (int c = BOGUSCODE + 1; c < HSIZE; ++c)
                    {
                        if (P(c) & HAS_CHILD)
                            P(c) = Short480(P(c) & ~HAS_CHILD);
                        else
                            P(c) = FREE_CODE;
                    }
                    lastfreecode = BOGUSCODE;
                }
                continue;
            }
            newstr = stacktop;
            curcode = code;
            if (P(curcode) == FREE_CODE)
            {
                KwKwK = 1;
                --newstr;
                curcode = oldcode;
            }
            else
                KwKwK = 0;
            do
            {
                S(newstr--) = V(curcode);
                curcode = Short480(P(curcode) & CODE_MASK);
            } while (curcode != BOGUSCODE);
            len = stacktop - newstr++;
            if (KwKwK)
                S(stacktop) = S(newstr);
            for (int p = newstr; p < newstr + len; ++p)
                res.out.push_back(S(p));
            freecode = Short480(lastfreecode + 1);
            while (P(freecode) != FREE_CODE)
                freecode = Short480(freecode + 1);
            lastfreecode = freecode;
            V(freecode) = S(newstr);
            P(freecode) = oldcode;
            oldcode = code;
        } while (!done);
    }
    catch (const LegacyViolation480& v)
    {
        res.violation = true;
        res.what = v.what;
    }
    return res;
}

// ---- helpers --------------------------------------------------------------------------------------

struct Bits480
{
    std::vector<unsigned char> v;
    unsigned long long acc = 0;
    int n = 0;
    Bits480& Put(unsigned code, int size)
    {
        acc |= (unsigned long long)code << n;
        n += size;
        while (n >= 8)
        {
            v.push_back((unsigned char)(acc & 0xFF));
            acc >>= 8;
            n -= 8;
        }
        return *this;
    }
    std::vector<unsigned char> Done()
    {
        std::vector<unsigned char> r = v;
        if (n > 0)
            r.push_back((unsigned char)(acc & 0xFF));
        return r;
    }
};

struct UnshrinkRun480
{
    SalUnshrinkResult r;
    std::vector<unsigned char> out;
    bool guardsOk;
};

// SalUnshrink with its tables between two 64 KiB guard zones; readAt / writeAt make the callbacks fail at
// that byte (-1 = never)
static UnshrinkRun480 RunGuarded480(const std::vector<unsigned char>& in, int failReadAt = -1, int failWriteAt = -1)
{
    static std::vector<unsigned char> mem;
    const size_t guard = 65536;
    mem.assign(guard + sizeof(SalUnshrinkTables) + guard, 0xEE);
    SalUnshrinkTables* t = (SalUnshrinkTables*)(mem.data() + guard);
    UnshrinkRun480 run;
    size_t pos = 0;
    run.r = SalUnshrink(
        t,
        [&]() -> int
        {
            if (failReadAt >= 0 && (int)pos == failReadAt)
                return SAL_UNSHRINK_READ_ERROR;
            return pos < in.size() ? in[pos++] : SAL_UNSHRINK_EOF;
        },
        [&](unsigned char b) -> bool
        {
            if (failWriteAt >= 0 && (int)run.out.size() == failWriteAt)
                return false;
            run.out.push_back(b);
            return true;
        });
    run.guardsOk = true;
    for (size_t i = 0; i < guard; i++)
        if (mem[i] != 0xEE || mem[guard + sizeof(SalUnshrinkTables) + i] != 0xEE)
            run.guardsOk = false;
    return run;
}

static std::vector<unsigned char> Str480(const char* s)
{
    return std::vector<unsigned char>(s, s + strlen(s));
}

struct Lcg480
{
    unsigned long long s;
    explicit Lcg480(unsigned long long seed) : s(seed) {}
    unsigned Next()
    {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return (unsigned)(s >> 33);
    }
};

static std::vector<unsigned char> Text480(size_t n, unsigned seed)
{
    static const char* words[] = {"the", "archive", "member", "shrunk", "file", "of", "PKZIP", "and", "code",
                                  "table", "string", "a", "to", "in", "is", "decoder", "1990", "ZIP", "with",
                                  "partial", "clear", "size", "bits", "data", "old", "new", "byte", "\r\n"};
    Lcg480 r(seed);
    std::vector<unsigned char> v;
    while (v.size() < n)
    {
        const char* w = words[r.Next() % (sizeof(words) / sizeof(words[0]))];
        v.insert(v.end(), w, w + strlen(w));
        v.push_back((r.Next() % 9) == 0 ? ',' : ' ');
    }
    v.resize(n);
    return v;
}

// a valid stream: the encoder's output decodes to the data with SalUnshrink (guards intact) and with the
// old decoder (no violation)
static bool RoundTrip480(const std::vector<unsigned char>& data, int forcedClearEvery, ShrinkEncoder480* statsOut = NULL)
{
    ShrinkEncoder480* enc = new ShrinkEncoder480();
    enc->forcedClearEvery = forcedClearEvery;
    std::vector<unsigned char> stream = enc->Encode(data.data(), data.size());
    bool ok = !enc->failed;
    UnshrinkRun480 run = RunGuarded480(stream);
    ok = ok && run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == data;
    LegacyResult480 old = LegacyUnshrink480(stream);
    ok = ok && !old.violation && old.out == data;
    if (statsOut != NULL)
    {
        statsOut->maxCodesize = enc->maxCodesize;
        statsOut->clears = enc->clears;
        statsOut->kwkwk = enc->kwkwk;
    }
    if (!ok)
        printf("RoundTrip480: %zu bytes, forced %d: enc failed %d, new r=%d guards %d same %d, old violation %d (%s) same %d\n",
               data.size(), forcedClearEvery, (int)enc->failed, (int)run.r, (int)run.guardsOk, (int)(run.out == data),
               (int)old.violation, old.what, (int)(old.out == data));
    delete enc;
    return ok;
}

// ---- the tests --------------------------------------------------------------------------------------

static void TestUnshrink480()
{
    // the four streams measured at HEAD 03259f55 (specs/480-zip-unshrink-bounds/fix-log.md)
    {
        // code size raised to 16 bits, then code 0x8001 (a negative short in the old decoder)
        Bits480 b;
        b.Put(65, 9);
        int cs = 9;
        for (int i = 0; i < 7; i++)
            b.Put(256, cs).Put(1, cs), cs++;
        b.Put(0x8001, cs).Put(66, cs);
        std::vector<unsigned char> s = b.Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_CODESIZE && run.guardsOk && run.out == Str480("A"));
        CHECK(LegacyUnshrink480(s).violation); // the old one read parent[] outside the table
    }
    {
        // a self-linked orphan: A B 257, partial clear, B 257 (257 becomes its own parent)
        std::vector<unsigned char> s =
            Bits480().Put(65, 9).Put(66, 9).Put(257, 9).Put(256, 9).Put(2, 9).Put(66, 9).Put(257, 9).Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_CHAIN && run.guardsOk && run.out == Str480("ABABB"));
        LegacyResult480 old = LegacyUnshrink480(s);
        CHECK(old.violation && strstr(old.what, "stack") != NULL); // wrote below the stack
    }
    {
        // an orphan whose parent was cleared: A B C 258, partial clear, D 257
        std::vector<unsigned char> s = Bits480()
                                           .Put(65, 9)
                                           .Put(66, 9)
                                           .Put(67, 9)
                                           .Put(258, 9)
                                           .Put(256, 9)
                                           .Put(2, 9)
                                           .Put(68, 9)
                                           .Put(257, 9)
                                           .Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_FREE_NODE && run.guardsOk && run.out == Str480("ABCBCD"));
        LegacyResult480 old = LegacyUnshrink480(s);
        CHECK(!old.violation && old.out.size() == 9); // the old one gave garbage ("\0CD" for 257), in bounds
    }
    {
        // a full dictionary: 1 + 7935 codes fill 257..8191 (accepted); one more code needs a slot
        Bits480 b;
        b.Put(65, 9);
        for (int i = 0; i < 7935; i++)
            b.Put(65, 9);
        std::vector<unsigned char> fullOk = b.Done();
        UnshrinkRun480 run = RunGuarded480(fullOk);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == std::vector<unsigned char>(7936, 'A'));
        CHECK(!LegacyUnshrink480(fullOk).violation);
        b.Put(65, 9);
        std::vector<unsigned char> full = b.Done();
        run = RunGuarded480(full);
        CHECK(run.r == SAL_UNSHRINK_BAD_FULL && run.guardsOk && run.out == std::vector<unsigned char>(7937, 'A'));
        LegacyResult480 old = LegacyUnshrink480(full);
        CHECK(old.violation && strstr(old.what, "parent") != NULL); // the search ran past parent[8191]
    }

    // code sizes: 13 is the last valid one
    {
        Bits480 b;
        b.Put(65, 9);
        int cs = 9;
        for (int i = 0; i < 4; i++)
            b.Put(256, cs).Put(1, cs), cs++;
        CHECK(cs == 13);
        std::vector<unsigned char> s13 = Bits480(b).Put(66, 13).Put(8000, 13).Done();
        // 8000 is free and not the next code: read as KwKwK of B -> "BB" (5.20 and 6.0)
        UnshrinkRun480 run = RunGuarded480(s13);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("ABBB"));
        LegacyResult480 old = LegacyUnshrink480(s13);
        CHECK(!old.violation && old.out == run.out);
        std::vector<unsigned char> s14 = Bits480(b).Put(256, 13).Put(1, 13).Put(66, 14).Done();
        run = RunGuarded480(s14);
        CHECK(run.r == SAL_UNSHRINK_BAD_CODESIZE && run.guardsOk && run.out == Str480("A"));
        CHECK(!LegacyUnshrink480(s14).violation); // 14 bits alone stay inside the old tables here
    }

    // a loop of two nodes: A B C 258, clear (257..259 freed, the previous code 258 among them), 257 (a
    // KwKwK of the freed 258: the old decoder puts 257 -> 258), E (258 -> 257), 257 (the loop)
    {
        std::vector<unsigned char> s = Bits480()
                                           .Put(65, 9)
                                           .Put(66, 9)
                                           .Put(67, 9)
                                           .Put(258, 9)
                                           .Put(256, 9)
                                           .Put(2, 9)
                                           .Put(257, 9)
                                           .Put(69, 9)
                                           .Put(257, 9)
                                           .Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_FREE_NODE && run.guardsOk && run.out == Str480("ABCBC")); // refused before the loop exists
        LegacyResult480 old = LegacyUnshrink480(s);
        CHECK(old.violation && strstr(old.what, "stack") != NULL);
    }

    // a chain that loops without passing a free node can only be self-linked (the decoder refuses any
    // chain through a free node first): the stack bound is reached exactly at 8192 steps
    {
        // longest valid string: A, then A 257 258 ... - each code extends the previous by one byte
        Bits480 b;
        b.Put(65, 9);
        int cs = 9;
        unsigned next = 257;
        std::vector<unsigned char> expect(1, 'A');
        size_t prevLen = 1;
        for (int i = 0; i < 7935; i++)
        {
            unsigned code = next++;
            while (code >= (1u << cs))
                b.Put(256, cs).Put(1, cs), cs++;
            b.Put(code, cs); // KwKwK each time: the previous string plus its first byte
            prevLen++;
            expect.insert(expect.end(), prevLen, 'A');
        }
        std::vector<unsigned char> s = b.Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == expect); // the last string: 7936 bytes
        LegacyResult480 old = LegacyUnshrink480(s);
        CHECK(!old.violation && old.out == expect);
        // 8191 ("A" x 7936) once more: decoded, but the node it implies has no free slot: refused
        std::vector<unsigned char> s2 = Bits480(b).Put(8191, 13).Done();
        run = RunGuarded480(s2);
        CHECK(run.r == SAL_UNSHRINK_BAD_FULL && run.guardsOk);
    }

    // escapes: an unknown value is ignored, an escape at the end ends decoding
    {
        std::vector<unsigned char> s = Bits480().Put(65, 9).Put(256, 9).Put(5, 9).Put(66, 9).Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("AB"));
        CHECK(LegacyUnshrink480(s).out == run.out);
        s = Bits480().Put(65, 9).Put(66, 9).Put(256, 9).Done();
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("AB"));
        CHECK(LegacyUnshrink480(s).out == run.out);
        // an escape at the end at 13 bits, its padding bit set: the leftover "1" is not read as 256,1
        // (that would raise the code size to 14 and refuse a valid stream)
        {
            Bits480 b;
            b.Put(65, 9);
            int cs = 9;
            for (int i = 0; i < 4; i++)
                b.Put(256, cs).Put(1, cs), cs++;
            b.Put(66, 13).Put(256, 13); // 119 bits
            b.Put(1, 1);                // the padding bit of the last byte
            s = b.Done();
            CHECK(s.size() == 15);
            run = RunGuarded480(s);
            CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("AB"));
            CHECK(LegacyUnshrink480(s).out == run.out);
        }
        // consecutive escapes: 256,1 then 256,2
        s = Bits480().Put(65, 9).Put(256, 9).Put(1, 9).Put(256, 10).Put(2, 10).Put(66, 10).Done();
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("AB"));
        CHECK(LegacyUnshrink480(s).out == run.out);
    }

    // the first code: above 255 (nothing defined) - its low byte is written as before, any later use of
    // it as a string is refused; 256 as the first code, then a KwKwK of it
    {
        std::vector<unsigned char> s = Bits480().Put(300, 9).Put(65, 9).Put(257, 9).Done();
        UnshrinkRun480 run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_FREE_NODE && run.guardsOk && run.out == std::vector<unsigned char>({0x2C, 'A'}));
        s = Bits480().Put(300, 9).Put(301, 9).Done();
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_FREE_NODE && run.guardsOk);
        s = Bits480().Put(256, 9).Put(65, 9).Done();
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == std::vector<unsigned char>({0x00, 'A'}));
        CHECK(LegacyUnshrink480(s).out == run.out);
        s = Bits480().Put(256, 9).Put(257, 9).Done();
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_BAD_FREE_NODE && run.guardsOk);
    }

    // the end of the input: empty, one code, a trailing partial code
    {
        UnshrinkRun480 run = RunGuarded480(std::vector<unsigned char>());
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out.empty());
        run = RunGuarded480(Bits480().Put(65, 9).Done());
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("A"));
        run = RunGuarded480(std::vector<unsigned char>(1, 0x41)); // 8 bits: a partial first code
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("A"));
        CHECK(LegacyUnshrink480(std::vector<unsigned char>(1, 0x41)).out == run.out);
        // "A B" cut to 2 bytes: 7 bits of the second code left and no byte to read - decoding ends (as 5.20)
        std::vector<unsigned char> s = Bits480().Put(65, 9).Put(66, 9).Done();
        s.resize(2);
        run = RunGuarded480(s);
        CHECK(run.r == SAL_UNSHRINK_OK && run.guardsOk && run.out == Str480("A") && LegacyUnshrink480(s).out == run.out);
    }

    // the callbacks: a read error, a write refusal
    {
        std::vector<unsigned char> s = Bits480().Put(65, 9).Put(66, 9).Put(257, 9).Done();
        CHECK(RunGuarded480(s, 0).r == SAL_UNSHRINK_INPUT_ERROR);
        CHECK(RunGuarded480(s, 2).r == SAL_UNSHRINK_INPUT_ERROR);
        UnshrinkRun480 run = RunGuarded480(s, -1, 0);
        CHECK(run.r == SAL_UNSHRINK_OUTPUT_ERROR && run.out.empty());
        run = RunGuarded480(s, -1, 3);
        CHECK(run.r == SAL_UNSHRINK_OUTPUT_ERROR && run.out == Str480("ABA"));
        CHECK(SalUnshrinkIsBadData(SAL_UNSHRINK_BAD_CODESIZE) && SalUnshrinkIsBadData(SAL_UNSHRINK_BAD_FULL) &&
              !SalUnshrinkIsBadData(SAL_UNSHRINK_OK) && !SalUnshrinkIsBadData(SAL_UNSHRINK_INPUT_ERROR) &&
              !SalUnshrinkIsBadData(SAL_UNSHRINK_OUTPUT_ERROR));
    }

    // valid streams from the reference encoder: new decoder == data == old decoder
    {
        ShrinkEncoder480 st;
        CHECK(RoundTrip480(Str480("A"), 0));
        CHECK(RoundTrip480(Str480("ABABABABABABABABABABAB"), 0, &st) && st.kwkwk > 0);
        CHECK(RoundTrip480(std::vector<unsigned char>(100000, 'x'), 0, &st) && st.kwkwk > 0 && st.maxCodesize >= 9);
        CHECK(RoundTrip480(Str480("TOBEORNOTTOBEORTOBEORNOT#"), 0));
        std::vector<unsigned char> text = Text480(160 * 1024, 7);
        CHECK(RoundTrip480(text, 0, &st) && st.maxCodesize == 13 && st.clears >= 3);
        CHECK(RoundTrip480(text, 997, &st) && st.clears >= 3); // clears while the dictionary is not full
        CHECK(RoundTrip480(text, 40, &st) && st.clears >= 100);
        Lcg480 r(480);
        std::vector<unsigned char> rnd(200 * 1024);
        for (auto& c : rnd)
            c = (unsigned char)(r.Next() & 0xFF);
        CHECK(RoundTrip480(rnd, 0, &st) && st.maxCodesize == 13 && st.clears >= 3);
        std::vector<unsigned char> mixed(text.begin(), text.begin() + 50000);
        mixed.insert(mixed.end(), rnd.begin(), rnd.begin() + 50000);
        mixed.insert(mixed.end(), 30000, 0);
        mixed.insert(mixed.end(), text.begin(), text.begin() + 50000);
        CHECK(RoundTrip480(mixed, 0, &st) && st.maxCodesize == 13);
        std::vector<unsigned char> all;
        for (int k = 0; k < 4; k++)
            for (int c = 0; c < 256; c++)
                all.push_back((unsigned char)c);
        CHECK(RoundTrip480(all, 0));
    }

    // a campaign of 10,000 random and mutated streams: the guards always intact; whenever SalUnshrink
    // accepts a stream, the old decoder decodes it the same way without leaving its tables
    {
        Lcg480 r(0x480);
        ShrinkEncoder480* enc = new ShrinkEncoder480();
        std::vector<unsigned char> base = enc->Encode(Text480(40000, 3).data(), 40000);
        delete enc;
        int guardsBad = 0, mismatches = 0, accepted = 0, refused = 0;
        for (int k = 0; k < 10000; k++)
        {
            std::vector<unsigned char> s;
            if (k % 2 == 0)
            {
                s.resize(1 + r.Next() % 3000);
                for (auto& c : s)
                    c = (unsigned char)(r.Next() & 0xFF);
                if (k % 4 == 0) // bias towards escapes: many 256,1 / 256,2 pairs
                    for (size_t i = 0; i + 3 < s.size(); i += 2 + r.Next() % 40)
                    {
                        Bits480 e;
                        e.Put(256, 9).Put(1 + r.Next() % 2, 9);
                        std::vector<unsigned char> eb = e.Done();
                        memcpy(&s[i], eb.data(), 3);
                    }
            }
            else
            {
                s = base;
                int flips = 1 + (int)(r.Next() % 6);
                for (int f = 0; f < flips; f++)
                    s[r.Next() % s.size()] ^= (unsigned char)(1 + r.Next() % 255);
                if (r.Next() % 3 == 0)
                    s.resize(r.Next() % s.size());
            }
            UnshrinkRun480 run = RunGuarded480(s);
            if (!run.guardsOk)
                guardsBad++;
            if (run.r == SAL_UNSHRINK_OK)
            {
                accepted++;
                LegacyResult480 old = LegacyUnshrink480(s);
                if (old.violation || old.out != run.out)
                    mismatches++;
            }
            else
            {
                refused++;
                if (!SalUnshrinkIsBadData(run.r))
                    mismatches++;
            }
        }
        printf("TestUnshrink480: campaign 10000 streams: %d accepted, %d refused, %d guard hits, %d mismatches\n",
               accepted, refused, guardsBad, mismatches);
        CHECK(guardsBad == 0 && mismatches == 0 && accepted > 0 && refused > 0);
    }
}

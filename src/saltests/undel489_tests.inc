// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// undel489_tests.inc - feature 489 (the Undelete plug-in checks every on-disk NTFS, FAT and exFAT value
// before using it): saltests of src/common/salundeletedisk.h (contract
// specs/489-undelete-disk-structures/contracts/salundeletedisk.md). Included by saltests.cpp.

// bytes placed so that the last one is the last byte of a committed page and the next page is
// PAGE_NOACCESS: a read or write past them ends saltests with an access violation
struct CGuarded489
{
    unsigned char* Base;
    unsigned char* Data;
    CGuarded489(const void* bytes, size_t size) : Base(NULL), Data(NULL)
    {
        if (size > 4 * 65536)
            return;
        Base = (unsigned char*)VirtualAlloc(NULL, 5 * 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (Base == NULL)
            return;
        DWORD old;
        VirtualProtect(Base + 4 * 65536, 65536, PAGE_NOACCESS, &old);
        Data = Base + 4 * 65536 - size;
        if (bytes != NULL && size > 0)
            memcpy(Data, bytes, size);
    }
    ~CGuarded489()
    {
        if (Base != NULL)
            VirtualFree(Base, 0, MEM_RELEASE);
    }
};

static void Put16_489(unsigned char* p, unsigned int v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static void Put32_489(unsigned char* p, unsigned int v)
{
    Put16_489(p, v & 0xFFFF);
    Put16_489(p + 2, v >> 16);
}

// a resident attribute of 'type' with a value of 'valueLen' bytes (and a name of 'nameLen' units) at
// 'off'; returns its length (8-aligned)
static unsigned int PutResident489(unsigned char* rec, unsigned int off, unsigned int type, unsigned int valueLen,
                                   unsigned int nameLen = 0)
{
    unsigned int nameOff = 24;
    unsigned int valueOff = nameOff + 2 * nameLen;
    valueOff = (valueOff + 7) & ~7u;
    unsigned int len = (valueOff + valueLen + 7) & ~7u;
    memset(rec + off, 0, len);
    Put32_489(rec + off, type);
    Put32_489(rec + off + 4, len);
    rec[off + 8] = 0;
    rec[off + 9] = (unsigned char)nameLen;
    Put16_489(rec + off + 10, nameLen ? nameOff : 0);
    Put32_489(rec + off + 16, valueLen);
    Put16_489(rec + off + 20, valueOff);
    return len;
}

// a non-resident attribute with 'runsLen' bytes of runs at offset 64
static unsigned int PutNonResident489(unsigned char* rec, unsigned int off, unsigned int type, unsigned int runsLen,
                                      unsigned char cu = 0)
{
    unsigned int len = (64 + runsLen + 7) & ~7u;
    memset(rec + off, 0, len);
    Put32_489(rec + off, type);
    Put32_489(rec + off + 4, len);
    rec[off + 8] = 1;
    Put16_489(rec + off + 32, 64);
    rec[off + 34] = cu;
    rec[off + 64] = 0x11; // one run: length 1 byte, offset 1 byte
    rec[off + 65] = 1;
    rec[off + 66] = 8;
    return len;
}

// what ntfs.h ParseRecord reads of an attribute the check called usable, stated byte by byte: TRUE when
// each byte lies inside the attribute (and so inside the record)
static bool ParserReadsInside489(const unsigned char* rec, unsigned int recSize, unsigned int off)
{
    const unsigned char* a = rec + off;
    unsigned int len = SalUndRd32(a + 4);
    if ((unsigned long long)off + len > recSize)
        return false;
    unsigned int type = SalUndRd32(a);
    unsigned int nameLen = a[9], nameOff = SalUndRd16(a + 10);
    if (nameLen && (unsigned long long)nameOff + 2 * nameLen > len)
        return false;
    if (a[8])
    {
        if (len < 64 || SalUndRd16(a + 32) > len) // the runs: [DataRunsOffset, Length)
            return false;
    }
    else
    {
        unsigned int vlen = SalUndRd32(a + 16), voff = SalUndRd16(a + 20);
        if (len < 24 || (unsigned long long)voff + vlen > len)
            return false;
        if (type == 0x10 && vlen < 48)
            return false;
        if (type == 0x30 && (vlen < 66 || 66 + 2 * (unsigned int)a[voff + 64] > vlen))
            return false;
        if (type == 0x70 && vlen < 12)
            return false;
    }
    return true;
}

static unsigned long long BruteChainLength489(const unsigned int* next, unsigned int n, unsigned int first,
                                              unsigned int lo, unsigned int hi, unsigned long long cap,
                                              unsigned int endMark)
{
    if (first < lo || first >= hi || cap == 0)
        return 0;
    static bool seen[4096];
    memset(seen, 0, sizeof(seen));
    unsigned long long len = 0;
    unsigned int c = first;
    for (;;)
    {
        if (seen[c])
            break;
        seen[c] = true;
        len++;
        if (len >= cap)
            return cap;
        unsigned int v = next[c];
        if (v == endMark || v < lo || v >= hi || v >= n)
            break;
        c = v;
    }
    return len;
}

static unsigned int g_lcg489 = 489;
static unsigned int Rand489()
{
    g_lcg489 = g_lcg489 * 1103515245u + 12345u;
    return g_lcg489 >> 8;
}

static void TestUndeleteDisk489()
{
    // ------------------------------------------------------------------ shared
    CHECK(SalUndIsPow2(1) && SalUndIsPow2(512) && SalUndIsPow2(1ULL << 63));
    CHECK(!SalUndIsPow2(0) && !SalUndIsPow2(3) && !SalUndIsPow2(255));

    // ------------------------------------------------------------------ NTFS record geometry
    {
        DWORD b = 0, s = 0;
        CHECK(SalNtfsRecordGeometry(512, 8, -10, &b, &s) && b == 1024 && s == 2);   // the usual 1 KB record
        CHECK(SalNtfsRecordGeometry(4096, 1, -12, &b, &s) && b == 4096 && s == 1);  // 4 KB sectors
        CHECK(SalNtfsRecordGeometry(512, 8, 1, &b, &s) && b == 4096 && s == 8);     // a count of clusters
        CHECK(SalNtfsRecordGeometry(4096, 1, -9, &b, &s) && b == 512 && s == 0);    // smaller than a sector
        CHECK(SalNtfsRecordGeometry(512, 1, -8, &b, &s) && b == 256 && s == 0);     // the smallest
        CHECK(SalNtfsRecordGeometry(4096, 1, 16, &b, &s) && b == 65536 && s == 16); // the largest
        CHECK(!SalNtfsRecordGeometry(512, 8, -128, &b, &s));                        // 1 << 128 (the fixture cpmr-neg)
        CHECK(!SalNtfsRecordGeometry(512, 8, 127, &b, &s));                         // 508 KB (cpmr-pos)
        CHECK(!SalNtfsRecordGeometry(512, 8, -7, &b, &s) && !SalNtfsRecordGeometry(512, 8, -17, &b, &s));
        CHECK(!SalNtfsRecordGeometry(4096, 1, 17, &b, &s));
        CHECK(!SalNtfsRecordGeometry(512, 8, 0, &b, &s));
        CHECK(!SalNtfsRecordGeometry(0, 8, -10, &b, &s) && !SalNtfsRecordGeometry(500, 8, -10, &b, &s));
        CHECK(!SalNtfsRecordGeometry(128, 8, -10, &b, &s) && !SalNtfsRecordGeometry(8192, 8, -10, &b, &s));
        CHECK(!SalNtfsRecordGeometry(512, 0, -10, &b, &s));
        CHECK(!SalNtfsRecordGeometry(512, 255, 1, &b, &s)); // 127.5 KB
        // every boot-sector combination: an accepted one is 256 B .. 64 KB, a whole number of sectors
        int bad = 0;
        for (DWORD bps = 0; bps <= 8192; bps += (bps < 1024 ? 1 : 256))
            for (DWORD spc = 0; spc < 256; spc += 17)
                for (int c = -128; c < 128; c++)
                    if (SalNtfsRecordGeometry(bps, spc, (signed char)c, &b, &s))
                        if (b < 256 || b > 65536 || (b > bps && b % bps != 0) || s != b / bps)
                            bad++;
        CHECK(bad == 0);
    }

    // ------------------------------------------------------------------ NTFS update sequence, record numbers
    CHECK(SalNtfsUsaFits(48, 2, 1024));
    CHECK(SalNtfsUsaFits(1018, 2, 1024));  // the last word ends at the record's end
    CHECK(!SalNtfsUsaFits(1019, 2, 1024)); // one byte past it
    CHECK(!SalNtfsUsaFits(0xFFF0, 2, 1024)); // the fixture usa-off
    CHECK(SalNtfsUsaFits(0, 0, 256) && !SalNtfsUsaFits(255, 0, 256));
    {
        unsigned long long idx = 99;
        CHECK(SalNtfsRecordNumber(0x0005000000000010ULL, 100, &idx) && idx == 16); // sequence number ignored
        CHECK(SalNtfsRecordNumber(99, 100, &idx) && idx == 99);
        CHECK(!SalNtfsRecordNumber(100, 100, &idx));
        CHECK(!SalNtfsRecordNumber(0x7FFFFFF0, 100, &idx)); // the fixtures base-huge / parent-huge
        CHECK(!SalNtfsRecordNumber(0x0000FFFFFFFFFFFFULL, 0xFFFFFFFFFFFFULL, &idx));
        CHECK(SalNtfsRecordNumber(0xFFFF000000000005ULL, 10, &idx) && idx == 5);
        CHECK(!SalNtfsRecordNumber(0, 0, &idx)); // an MFT of no records holds none
    }

    // ------------------------------------------------------------------ NTFS attributes
    {
        unsigned char rec[1024];
        memset(rec, 0, sizeof(rec));
        unsigned int off = 56;
        off += PutResident489(rec, off, 0x10, 72);       // $STANDARD_INFORMATION
        unsigned int fnOff = off;
        off += PutResident489(rec, off, 0x30, 66 + 2 * 5); // $FILE_NAME of 5 units
        rec[fnOff + 24 + 64] = 5;
        unsigned int dataOff = off;
        off += PutNonResident489(rec, off, 0x80, 8, 4); // $DATA, compression unit 4
        unsigned int viOff = off;
        off += PutResident489(rec, off, 0x70, 12);
        Put32_489(rec + off, 0xFFFFFFFF);
        DWORD next = 0;
        CHECK(SalNtfsRecordAttributesOk(rec, 1024, 56));
        CHECK(SalNtfsCheckAttribute(rec, 1024, 56, &next) == salNtfsAttrOk && next == fnOff);
        CHECK(SalNtfsCheckAttribute(rec, 1024, off, &next) == salNtfsAttrEnd);
        CHECK(SalNtfsCheckAttribute(rec, 1024, 1021, &next) == salNtfsAttrEnd); // fewer than 4 bytes left
        CHECK(SalNtfsCheckAttribute(rec, 1024, 0xFFFF, &next) == salNtfsAttrEnd);
        CHECK(SalNtfsRecordAttributesOk(rec, 1024, 1020 + 4)); // a walk that starts at the end has nothing

        unsigned char m[1024];
        // length 0 (the fixture attr-len0) and lengths below the header / past the record
        memcpy(m, rec, 1024);
        Put32_489(m + 56 + 4, 0);
        CHECK(SalNtfsCheckAttribute(m, 1024, 56, &next) == salNtfsAttrBad && !SalNtfsRecordAttributesOk(m, 1024, 56));
        Put32_489(m + 56 + 4, 16);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        Put32_489(m + 56 + 4, 1024 - 56 + 8);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        Put32_489(m + dataOff + 4, 56); // a non-resident attribute shorter than its 64-byte header
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        // a $DATA type in the last 4..15 bytes: its header does not fit (the fixture first-off)
        memcpy(m, rec, 1024);
        Put32_489(m + 1016, 0x80);
        CHECK(SalNtfsCheckAttribute(m, 1024, 1016, &next) == salNtfsAttrBad);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 1016));
        // data runs past the attribute (runs-off), compression unit 5 and 255 (cu-255)
        memcpy(m, rec, 1024);
        Put16_489(m + dataOff + 32, 0xFFF0);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        m[dataOff + 34] = 5;
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        m[dataOff + 34] = 255;
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        // a resident value past the attribute (resident-len), a name past it (name-off)
        memcpy(m, rec, 1024);
        Put32_489(m + 56 + 16, 0x7FFFFFF0);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        Put16_489(m + 56 + 20, 0xFFF8);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        m[56 + 9] = 200;
        Put16_489(m + 56 + 10, 24);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        // short values the parser reads: SI < 48, FN < 66 or its name past the value, VI < 12
        memcpy(m, rec, 1024);
        Put32_489(m + 56 + 16, 47);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        Put32_489(m + 56 + 16, 48);
        CHECK(SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        m[fnOff + 24 + 64] = 6; // one unit more than the value holds (the fixture fname-len)
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        memcpy(m, rec, 1024);
        Put32_489(m + viOff + 16, 11);
        CHECK(!SalNtfsRecordAttributesOk(m, 1024, 56));
        // the walk ends at the end marker: what follows it is never checked
        memcpy(m, rec, 1024);
        Put32_489(m + fnOff, 0xFFFFFFFF);
        Put32_489(m + fnOff + 4, 0);
        CHECK(SalNtfsRecordAttributesOk(m, 1024, 56));

        // every single-byte change of the attribute area (to 0, 1, 0x40, 0x7F, 0x80, 0xFF), in a record
        // that ends at a no-access page: the check never reads past the record, and a record it accepts
        // is one whose every attribute the parser reads inside the record
        int notInside = 0, accepted = 0;
        const unsigned char vals[] = {0, 1, 0x40, 0x7F, 0x80, 0xFF};
        for (unsigned int pos = 56; pos < off + 4; pos++)
        {
            for (size_t v = 0; v < sizeof(vals); v++)
            {
                CGuarded489 g(rec, 1024);
                if (g.Data == NULL)
                    continue;
                g.Data[pos] = vals[v];
                if (!SalNtfsRecordAttributesOk(g.Data, 1024, 56))
                    continue;
                accepted++;
                DWORD o = 56;
                for (int k = 0; k < 64; k++)
                {
                    DWORD n2 = 0;
                    CSalNtfsAttrCheck r = SalNtfsCheckAttribute(g.Data, 1024, o, &n2);
                    if (r != salNtfsAttrOk)
                        break;
                    if (!ParserReadsInside489(g.Data, 1024, o) || n2 <= o)
                        notInside++;
                    o = n2;
                }
            }
        }
        CHECK(notInside == 0);
        CHECK(accepted > 0);
        // random records (no-access page after them): the check ends and never reads past the record
        int randBad = 0;
        for (int t = 0; t < 3000; t++)
        {
            CGuarded489 g(NULL, 256);
            if (g.Data == NULL)
                continue;
            for (int i = 0; i < 256; i++)
                g.Data[i] = (unsigned char)Rand489();
            DWORD first = Rand489() % 300;
            if (SalNtfsRecordAttributesOk(g.Data, 256, first))
            {
                DWORD o = first;
                for (int k = 0; k < 64; k++)
                {
                    DWORD n2 = 0;
                    if (SalNtfsCheckAttribute(g.Data, 256, o, &n2) != salNtfsAttrOk)
                        break;
                    if (!ParserReadsInside489(g.Data, 256, o))
                        randBad++;
                    o = n2;
                }
            }
        }
        CHECK(randBad == 0);
    }

    // ------------------------------------------------------------------ NTFS data runs
    {
        const unsigned char ff[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        const unsigned char v[8] = {0x34, 0x12, 0x80, 0x00, 0, 0, 0, 0};
        CHECK(SalNtfsRunFieldsOk(8, 8) && SalNtfsRunFieldsOk(0, 0) && SalNtfsRunFieldsOk(1, 4));
        CHECK(!SalNtfsRunFieldsOk(9, 1) && !SalNtfsRunFieldsOk(1, 9) && !SalNtfsRunFieldsOk(15, 15)); // runs-wide
        CHECK(SalNtfsRunValueUnsigned(v, 0) == 0);
        CHECK(SalNtfsRunValueUnsigned(v, 2) == 0x1234);
        CHECK(SalNtfsRunValueUnsigned(v, 3) == 0x801234);
        CHECK(SalNtfsRunValueUnsigned(ff, 8) == ~0ULL);
        CHECK(SalNtfsRunValueSigned(v, 0) == 0);
        CHECK(SalNtfsRunValueSigned(v, 3) == (long long)0xFFFFFFFFFF801234ULL); // sign from the third byte
        CHECK(SalNtfsRunValueSigned(v, 4) == 0x801234);
        CHECK(SalNtfsRunValueSigned(ff, 1) == -1 && SalNtfsRunValueSigned(ff, 8) == -1);
        const unsigned char p7f[1] = {0x7F}, m80[2] = {0x00, 0x80};
        CHECK(SalNtfsRunValueSigned(p7f, 1) == 127 && SalNtfsRunValueSigned(m80, 2) == -32768);
        // the documented examples of dataruns.h
        const unsigned char ex1[3] = {0xB8, 0xC8, 0xFF};
        CHECK(SalNtfsRunValueSigned(ex1, 3) == (long long)0xFFFFFFFFFFFFC8B8ULL);
        const unsigned char ex2[5] = {0x61, 0x38, 0x00, 0x06, 0xFF};
        CHECK(SalNtfsRunValueSigned(ex2, 5) == -4194289567LL);
    }

    // ------------------------------------------------------------------ LZNT1
    {
        // literals "abc", then a reference of 6 bytes 3 back: "abcabcabc"
        const unsigned char chunk[] = {0x08, 'a', 'b', 'c', 0x03, 0x20};
        unsigned char out[4096];
        memset(out, 0xEE, sizeof(out));
        CHECK(SalLznt1DecompressChunk(chunk, sizeof(chunk), out, 4096) == 9 && memcmp(out, "abcabcabc", 9) == 0);
        CHECK(SalLznt1DecompressChunk(chunk, sizeof(chunk), out, 8) == -1);  // output past its room
        CHECK(SalLznt1DecompressChunk(chunk, sizeof(chunk) - 1, out, 4096) == -1); // reference cut off
        const unsigned char before[] = {0x02, 'a', 0x00, 0x30}; // a reference 4 back after 1 byte
        CHECK(SalLznt1DecompressChunk(before, sizeof(before), out, 4096) == -1);
        const unsigned char lits[] = {0x00, '1', '2', '3', '4', '5', '6', '7', '8', 0x00, '9'};
        CHECK(SalLznt1DecompressChunk(lits, sizeof(lits), out, 4096) == 9 && memcmp(out, "123456789", 9) == 0);
        const unsigned char maskOnly[] = {0x00};
        CHECK(SalLznt1DecompressChunk(maskOnly, 1, out, 4096) == 0);
        // a chunk can never give more than 4096 bytes, whatever room the caller has
        unsigned char longRef[4 + 2 * 3];
        longRef[0] = 0x0E; // literal, then three references
        longRef[1] = 'x';
        Put16_489(longRef + 2, 0x0FFF); // 4098 bytes 1 back
        Put16_489(longRef + 4, 0x0FFF);
        Put16_489(longRef + 6, 0x0FFF);
        unsigned char big[16384];
        CHECK(SalLznt1DecompressChunk(longRef, 8, big, sizeof(big)) == -1);

        // units: a compressed chunk (header 0xB000 | len - 1), a stored chunk of 4096, a 0 header
        unsigned char unit[2 + sizeof(chunk) + 2 + 4096 + 2];
        Put16_489(unit, 0xB000 | (sizeof(chunk) - 1));
        memcpy(unit + 2, chunk, sizeof(chunk));
        Put16_489(unit + 2 + sizeof(chunk), 0x3FFF);
        memset(unit + 4 + sizeof(chunk), 'S', 4096);
        Put16_489(unit + 4 + sizeof(chunk) + 4096, 0);
        unsigned char dst[8192];
        memset(dst, 0xEE, sizeof(dst));
        CHECK(SalLznt1DecompressUnit(unit, sizeof(unit), dst, 8192) == 9);
        CHECK(memcmp(dst, "abcabcabc", 9) == 0 && dst[9] == 'S' && dst[9 + 4095] == 'S' && dst[9 + 4096] == 0 &&
              dst[8191] == 0);
        CHECK(SalLznt1DecompressUnit(unit, sizeof(unit), dst, 9 + 4095) == -1); // the stored chunk does not fit
        CHECK(SalLznt1DecompressUnit(unit, 1, dst, 8192) == -1);                // a header cut off
        CHECK(SalLznt1DecompressUnit(unit, 2 + sizeof(chunk) - 1, dst, 8192) == -1); // a chunk cut off
        CHECK(SalLznt1DecompressUnit(unit + 2 + sizeof(chunk), 2 + 4096, dst, 8192) == -1); // no compressed chunk
        CHECK(SalLznt1DecompressUnit(unit, 0, dst, 8192) == -1);

        // review 2 of 489: a unit whose data ends one byte before the end of its last cluster - one
        // all-literal chunk of 4093 bytes (header + data = 4095), then a single 0 byte: decoded, the rest
        // zeroed (the old reader's zeroed tail made that byte a 0 header)
        {
            static unsigned char oneByte[4096];
            static unsigned char out1[65536];
            memset(oneByte, 0, sizeof(oneByte));
            Put16_489(oneByte, 0xB000 | (4093 - 1));
            size_t pos = 2, lits = 0;
            while (pos < 2 + 4093)
            {
                oneByte[pos++] = 0x00; // flag: eight literals
                for (int k = 0; k < 8 && pos < 2 + 4093; k++, lits++)
                    oneByte[pos++] = (unsigned char)('a' + lits % 26);
            }
            memset(out1, 0xEE, sizeof(out1));
            CGuarded489 g(oneByte, sizeof(oneByte));
            if (g.Data != NULL)
            {
                int r = SalLznt1DecompressUnit(g.Data, sizeof(oneByte), out1, sizeof(out1));
                CHECK(r == (int)lits && out1[0] == 'a' && out1[lits - 1] == (unsigned char)('a' + (lits - 1) % 26) &&
                      out1[lits] == 0 && out1[65535] == 0);
                g.Data[4095] = 0x07; // a nonzero byte there is a header cut off: damaged
                CHECK(SalLznt1DecompressUnit(g.Data, sizeof(oneByte), out1, sizeof(out1)) == -1);
            }
            else
                CHECK(!"VirtualAlloc for the one-byte unit failed");
        }
        // a full unit (16 chunks of 4096 bytes: a literal, then a 4095-byte reference) ends when the output
        // is full: a byte or a header of the cluster's slack after it is not read as a chunk
        {
            unsigned char full[16 * 6 + 2];
            for (int c = 0; c < 16; c++)
            {
                Put16_489(full + c * 6, 0xB000 | 3);
                full[c * 6 + 2] = 0x02; // literal, reference
                full[c * 6 + 3] = (unsigned char)('A' + c);
                Put16_489(full + c * 6 + 4, 4095 - 3); // 4095 bytes, 1 back
            }
            full[96] = 0x55;
            full[97] = 0x01;
            static unsigned char out2[65536];
            int r1 = SalLznt1DecompressUnit(full, 97, out2, sizeof(out2));
            CHECK(r1 == 4096 && out2[0] == 'A' && out2[4095] == 'A' && out2[15 * 4096] == 'P' && out2[65535] == 'P');
            CHECK(SalLznt1DecompressUnit(full, 98, out2, sizeof(out2)) == 4096);
            CHECK(SalLznt1DecompressUnit(full, 96, out2, sizeof(out2)) == 4096);
        }
        // the unit at the end of a page and the output buffer at the end of another: random units are
        // decoded without reading or writing past either
        int ok = 0;
        for (int t = 0; t < 2000; t++)
        {
            size_t srcLen = 1 + Rand489() % 600, dstLen = 1 + Rand489() % 9000;
            CGuarded489 s(NULL, srcLen), d(NULL, dstLen);
            if (s.Data == NULL || d.Data == NULL)
                continue;
            for (size_t i = 0; i < srcLen; i++)
                s.Data[i] = (unsigned char)Rand489();
            if (t % 3 == 0) // mostly well-formed headers
                Put16_489(s.Data, 0xB000 | (unsigned int)((srcLen > 2 ? srcLen - 3 : 0) & 0xFFF));
            int r = SalLznt1DecompressUnit(s.Data, srcLen, d.Data, dstLen);
            if (r >= -1 && r <= 4096)
                ok++;
        }
        CHECK(ok > 1900);
    }

    // ------------------------------------------------------------------ cluster chains
    {
        const unsigned int END = 0xFFFFFFFF;
        unsigned int fat[64];
        for (int i = 0; i < 64; i++)
            fat[i] = 0;
        auto nextOf = [&fat](DWORD c) -> DWORD { return fat[c]; };
        auto isEnd = [](DWORD v) -> bool { return v == 0xFFFFFFFF || v == 0; };
        fat[2] = 3, fat[3] = 4, fat[4] = END;
        CHECK(SalClusterChainLength(2, 2, 64, 62, nextOf, isEnd) == 3);
        CHECK(SalClusterChainLength(4, 2, 64, 62, nextOf, isEnd) == 1);
        fat[10] = 11, fat[11] = 10; // a cycle of two
        CHECK(SalClusterChainLength(10, 2, 64, 62, nextOf, isEnd) == 2);
        fat[12] = 12; // a cluster pointing to itself (the fixtures dir-cycle / root-cycle)
        CHECK(SalClusterChainLength(12, 2, 64, 62, nextOf, isEnd) == 1);
        fat[20] = 21, fat[21] = 22, fat[22] = 23, fat[23] = 21; // rho: 20, then the cycle 21-22-23
        CHECK(SalClusterChainLength(20, 2, 64, 62, nextOf, isEnd) == 4);
        CHECK(SalClusterChainLength(20, 2, 64, 3, nextOf, isEnd) == 3); // capped
        fat[30] = 31, fat[31] = 99; // a link outside the volume: the clusters up to it
        CHECK(SalClusterChainLength(30, 2, 64, 62, nextOf, isEnd) == 2);
        fat[32] = 1; // below the first cluster
        CHECK(SalClusterChainLength(32, 2, 64, 62, nextOf, isEnd) == 1);
        CHECK(SalClusterChainLength(1, 2, 64, 62, nextOf, isEnd) == 0);  // not a cluster
        CHECK(SalClusterChainLength(64, 2, 64, 62, nextOf, isEnd) == 0); // past the volume
        CHECK(SalClusterChainLength(2, 2, 64, 0, nextOf, isEnd) == 0);
        // a long straight chain capped, a long tail before a cycle of one
        static unsigned int big[5000];
        for (unsigned int i = 0; i < 5000; i++)
            big[i] = i + 1;
        big[4999] = 4000;
        unsigned long long calls = 0;
        auto nextBig = [&calls](DWORD c) -> DWORD
        {
            calls++;
            return big[c];
        };
        auto never = [](DWORD) -> bool { return false; };
        CHECK(SalClusterChainLength(2, 2, 5000, 100, nextBig, never) == 100);
        CHECK(calls <= 3 * 100 + 10);
        calls = 0;
        CHECK(SalClusterChainLength(2, 2, 5000, 5000, nextBig, never) == 4998); // 2..4999, the cycle 4000..4999
        CHECK(calls <= 3 * 5000 + 10);
        // random functional graphs against a walk that remembers every cluster
        static unsigned int g[256];
        int diff = 0;
        for (int t = 0; t < 400; t++)
        {
            unsigned int n = 8 + Rand489() % 248;
            for (unsigned int i = 0; i < n; i++)
            {
                unsigned int r = Rand489() % 20;
                g[i] = r == 0 ? 0xFFFFFFFF : (r == 1 ? n + 5 : 2 + Rand489() % (n - 2));
            }
            auto nextG = [](DWORD c) -> DWORD { return g[c]; };
            auto endG = [](DWORD v) -> bool { return v == 0xFFFFFFFF; };
            for (unsigned int first = 0; first < n + 2; first++)
            {
                unsigned long long cap = 1 + Rand489() % (n + 4);
                unsigned long long a = SalClusterChainLength(first, 2, n, cap, nextG, endG);
                unsigned long long b = BruteChainLength489(g, n, first, 2, n, cap, 0xFFFFFFFF);
                if (a != b)
                    diff++;
            }
        }
        CHECK(diff == 0);
    }

    // ------------------------------------------------------------------ data-run clipping
    CHECK(SalClusterRunEnd(10, 5, 100, 1000) == 15);
    CHECK(SalClusterRunEnd(10, 50, 5, 1000) == 15);  // the stream's clusters left
    CHECK(SalClusterRunEnd(990, 50, 100, 1000) == 1000); // the bitmap's end
    CHECK(SalClusterRunEnd(1000, 5, 100, 1000) == 1000 && SalClusterRunEnd(5000, 5, 100, 1000) == 5000);
    CHECK(SalClusterRunEnd(1ULL << 62, ~0ULL, ~0ULL, ~0ULL) == ~0ULL); // no wrap
    CHECK(SalClusterRunEnd(10, 1ULL << 40, 1ULL << 40, 2000) == 2000); // a run of 2^40 clusters

    // ------------------------------------------------------------------ FAT geometry
    {
        CSalFatGeometry g;
        CHECK(SalFatGeometryCheck(512, 1, 1, 2, 224, 2880, 9, 0, &g)); // a 1.44 MB floppy
        CHECK(g.FatBits == 12 && g.CountOfClusters == 2847 && g.FirstDataSec == 33 && g.RootDirSectors == 14 &&
              g.DataSec == 2847 && g.FatEntries == 3072);
        CHECK(SalFatGeometryCheck(512, 1, 1, 2, 224, 699, 2, 0, &g) && g.CountOfClusters == 680 && g.FatEntries == 682); // fat2: exactly
        CHECK(!SalFatGeometryCheck(512, 1, 1, 2, 224, 700, 2, 0, &g)); // one cluster more than the FAT holds
        CHECK(!SalFatGeometryCheck(512, 1, 1, 2, 224, 2880, 1, 0, &g)); // fat-small
        CHECK(!SalFatGeometryCheck(512, 1, 1, 2, 224, 28, 9, 0, &g));   // totsec-low
        CHECK(!SalFatGeometryCheck(512, 1, 1, 2, 224, 33, 9, 0, &g));   // no data sector
        CHECK(SalFatGeometryCheck(512, 1, 1, 2, 224, 34, 9, 0, &g) && g.CountOfClusters == 1);
        // FAT32 of 66000 clusters (the fixture fat32-base) and its root cluster
        CHECK(SalFatGeometryCheck(512, 1, 32, 2, 0, 32 + 2 * 516 + 66000, 516, 2, &g) && g.FatBits == 32 &&
              g.CountOfClusters == 66000);
        CHECK(SalFatGeometryCheck(512, 1, 32, 2, 0, 32 + 2 * 516 + 66000, 516, 66001, &g));
        CHECK(!SalFatGeometryCheck(512, 1, 32, 2, 0, 32 + 2 * 516 + 66000, 516, 66002, &g));
        CHECK(!SalFatGeometryCheck(512, 1, 32, 2, 0, 32 + 2 * 516 + 66000, 516, 0x0FFFFFF0, &g)); // rootclus
        CHECK(!SalFatGeometryCheck(512, 1, 32, 2, 0, 32 + 2 * 516 + 66000, 516, 1, &g));
        // FAT16 between the limits
        CHECK(SalFatGeometryCheck(512, 4, 4, 2, 512, 4 + 2 * 256 + 32 + 4 * 65000, 256, 0, &g) && g.FatBits == 16);
        // a FAT32 of more than 0x0FFFFFF5 clusters
        CHECK(!SalFatGeometryCheck(512, 1, 32, 1, 0, 0xFFFFFFFF, 0x00800000, 2, &g));
        CHECK(!SalFatGeometryCheck(0, 1, 1, 2, 224, 2880, 9, 0, &g) && !SalFatGeometryCheck(500, 1, 1, 2, 224, 2880, 9, 0, &g));
        CHECK(!SalFatGeometryCheck(64, 1, 1, 2, 224, 2880, 9, 0, &g) && !SalFatGeometryCheck(8192, 1, 1, 2, 224, 2880, 9, 0, &g));
        CHECK(!SalFatGeometryCheck(512, 0, 1, 2, 224, 2880, 9, 0, &g));
        CHECK(!SalFatGeometryCheck(512, 1, 1, 0, 224, 2880, 9, 0, &g));
        CHECK(!SalFatGeometryCheck(512, 1, 1, 2, 224, 2880, 0, 0, &g));
        CHECK(!SalFatGeometryCheck(4096, 255, 0xFFFF, 255, 0xFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 2, &g)); // no wrap
        // any accepted layout: the data area inside the volume, a FAT entry for every cluster
        int bad = 0;
        for (int t = 0; t < 20000; t++)
        {
            DWORD bps = 128u << (Rand489() % 6), spc = Rand489() % 70, rsvd = Rand489() % 40, nf = Rand489() % 4;
            DWORD root = Rand489() % 1024, tot = Rand489() % 300000, fsz = Rand489() % 600, rc = Rand489() % 80000;
            if (SalFatGeometryCheck(bps, spc, rsvd, nf, root, tot, fsz, rc, &g))
            {
                unsigned long long need = (unsigned long long)g.CountOfClusters + 2;
                unsigned long long holds = (unsigned long long)fsz * bps * 8 / g.FatBits;
                if (g.FirstDataSec + (unsigned long long)g.CountOfClusters * spc > tot || holds < need ||
                    g.CountOfClusters == 0 || (g.FatBits == 32 && (rc < 2 || rc >= need)))
                    bad++;
            }
        }
        CHECK(bad == 0);
    }

    // ------------------------------------------------------------------ exFAT geometry
    CHECK(SalExFatGeometryCheck(9, 3, 1, 64, 8064, 4));
    CHECK(SalExFatGeometryCheck(12, 13, 2, 1, 1, 2)); // 4 KB sectors, 32 MB clusters
    CHECK(!SalExFatGeometryCheck(12, 14, 2, 1, 1, 2)); // 64 MB clusters
    CHECK(!SalExFatGeometryCheck(9, 40, 1, 64, 8064, 4)); // spc-exp
    CHECK(!SalExFatGeometryCheck(8, 3, 1, 64, 8064, 4) && !SalExFatGeometryCheck(13, 3, 1, 64, 8064, 4));
    CHECK(!SalExFatGeometryCheck(9, 3, 0, 64, 8064, 4) && !SalExFatGeometryCheck(9, 3, 3, 64, 8064, 4));
    CHECK(!SalExFatGeometryCheck(9, 3, 1, 64, 0, 4));
    CHECK(!SalExFatGeometryCheck(9, 3, 1, 0xFFFFFFFF, 0xFFFFFFF6, 4));
    CHECK(!SalExFatGeometryCheck(9, 3, 1, 1, 8064, 4)); // fat-short
    CHECK(SalExFatGeometryCheck(9, 3, 1, 64, 8190, 4) && !SalExFatGeometryCheck(9, 3, 1, 64, 8191, 4)); // 8192 entries
    CHECK(!SalExFatGeometryCheck(9, 3, 1, 64, 8064, 1) && !SalExFatGeometryCheck(9, 3, 1, 64, 8064, 8066)); // root-far
    CHECK(SalExFatGeometryCheck(9, 3, 1, 64, 8064, 8065));
    CHECK(SalExFatDirClusterLimit(512, 1000) == 1000);
    CHECK(SalExFatDirClusterLimit(512, 0xFFFFFFFF) == 524288);
    CHECK(SalExFatDirClusterLimit(32u << 20, 100) == 8);
    CHECK(SalExFatDirClusterLimit(0, 5) == 1 && SalExFatDirClusterLimit(0x80000000u, 5) == 1);
    {
        unsigned long long n = 0;
        CHECK(SalExFatContiguousFits(2, 4096, 4096, 100, 100, &n) && n == 1);
        CHECK(SalExFatContiguousFits(2, 4097, 4096, 100, 100, &n) && n == 2);
        CHECK(SalExFatContiguousFits(101, 4096, 4096, 100, 100, &n) && n == 1); // the heap's last cluster
        CHECK(!SalExFatContiguousFits(101, 4097, 4096, 100, 100, &n));
        CHECK(SalExFatContiguousFits(100, 4097, 4096, 100, 100, &n) && n == 2);
        CHECK(!SalExFatContiguousFits(102, 1, 4096, 100, 100, &n) && !SalExFatContiguousFits(1, 1, 4096, 100, 100, &n));
        CHECK(!SalExFatContiguousFits(2, 0, 4096, 100, 100, &n)); // dir-empty
        CHECK(!SalExFatContiguousFits(2, 11 * 4096, 4096, 100, 10, &n));
        CHECK(!SalExFatContiguousFits(2, ~0ULL, 4096, 0xFFFFFFFF, 0xFFFFFFFF, &n));
        CHECK(!SalExFatContiguousFits(2, 4096, 0, 100, 100, &n));
    }

    // ------------------------------------------------------------------ directory visits
    {
        CSalVisitCounter v;
        CHECK(v.Visit(0) == -1);
        CHECK(v.Visit(7) == 1 && v.Visit(7) == 2 && v.Visit(8) == 1 && v.Visit(7) == 3);
        int wrong = 0;
        for (DWORD k = 2; k < 20002; k++)
            if (v.Visit(k * 7919) != (k * 7919 == 7 ? 4 : 1))
                wrong++;
        for (DWORD k = 2; k < 20002; k++)
            if (v.Visit(k * 7919) != 2)
                wrong++;
        CHECK(wrong == 0);
        for (int i = 0; i < 300; i++)
            v.Visit(5);
        CHECK(v.Visit(5) == 255);
        v.Clear();
        CHECK(v.Visit(7) == 1);
        CHECK(SALEXFAT_MAX_DIR_DEPTH == 200 && SALEXFAT_MAX_DIR_VISITS == 8);
    }

    // ------------------------------------------------------------------ readable clusters (review 2 of 489)
    {
        CHECK(SalReadableClusters(0, 512, 128, 8, 1000) == 1000);       // a volume: the claimed count
        CHECK(SalReadableClusters(4096, 0, 128, 8, 1000) == 1000);      // no geometry: unchanged
        CHECK(SalReadableClusters(128 * 512, 512, 128, 8, 1000) == 0);  // ends where the heap starts
        CHECK(SalReadableClusters(100 * 512, 512, 128, 8, 1000) == 0);  // ends before it
        CHECK(SalReadableClusters(129 * 512, 512, 128, 8, 1000) == 1);  // one sector of cluster 2
        CHECK(SalReadableClusters(136 * 512, 512, 128, 8, 1000) == 1);  // cluster 2 whole
        CHECK(SalReadableClusters(136 * 512 + 1, 512, 128, 8, 1000) == 2); // one byte of cluster 3
        CHECK(SalReadableClusters(1ULL << 40, 512, 128, 8, 1000) == 1000); // a larger image: the claim
        CHECK(SalReadableClusters(~0ULL, 4096, 0, 1, 0xFFFFFFF5) == 0xFFFFFFF5);
        // the exFAT case of the review: a 1 MB image claiming 65,736 clusters of 4 KB
        CHECK(SalReadableClusters(1 << 20, 512, 128, 8, 65736) == (1048576 / 512 - 128) / 8);
    }

    // ------------------------------------------------------------------ the loaded path (review 4 of 489)
    {
        const DWORD path[] = {5, 9, 12};
        CHECK(SalClusterOnPath(path, 3, 5) && SalClusterOnPath(path, 3, 12) && !SalClusterOnPath(path, 3, 7));
        CHECK(!SalClusterOnPath(path, 2, 12)); // only the first 'depth' entries are the path
        CHECK(!SalClusterOnPath(path, 0, 5) && !SalClusterOnPath(NULL, 3, 5));
    }

    // ------------------------------------------------------------------ directory clusters of a listing (review 3 of 489)
    {
        CHECK(SalDirClustersTotal(0) == 8 && SalDirClustersTotal(2847) == 8 * 2847 + 8);
        CHECK(SalDirClustersTotal(0xFFFFFFF5) == 8ULL * 0xFFFFFFF5 + 8);
        CHECK(SalDirClustersCap(100, 1000) == 100 && SalDirClustersCap(1000, 100) == 100 && SalDirClustersCap(5, 0) == 0);
        // the review's model: a 1.44 MB FAT12 image (2,847 clusters) whose directories start at every
        // cluster of one chain through the whole volume, each scheduled 8 times - the budget ends the
        // reading after 8 x N + 8 clusters instead of about 8 x N x N / 2
        unsigned __int64 left = SalDirClustersTotal(2847), read = 0;
        for (int pass = 0; pass < 8; pass++)
            for (DWORD first = 2; first < 2847 + 2; first++)
            {
                unsigned __int64 len = SalDirClustersCap(2847 + 2 - first, left);
                left -= len;
                read += len;
            }
        CHECK(read == SalDirClustersTotal(2847) && left == 0);
        // review 5 of 489: the budget is by the clusters the medium holds - a 10 MB exFAT image (512-byte
        // clusters, heap at sector 128) claiming 2^30 - 16 clusters gets 8 x 20,352 + 8 reads, not 8.6 billion
        DWORD claimed = (1u << 30) - 16;
        DWORD held = SalReadableClusters(10ULL * 1024 * 1024, 512, 128, 1, claimed);
        CHECK(held == 20480 - 128);
        CHECK(SalDirClustersTotal(held) == 8ULL * 20352 + 8);
        CHECK(SalDirClustersTotal(SalReadableClusters(0, 512, 128, 1, claimed)) == 8ULL * claimed + 8); // unknown size: the claim
        // the review's live lattice: 40 levels, each naming the next twice (2^40 reads unbounded) - the
        // budget ends it after at most 8 x 20,352 + 8 one-cluster reads
        unsigned __int64 budget = SalDirClustersTotal(held), reads = 0;
        unsigned __int64 levelReads = 1;
        for (int level = 0; level < 40 && budget > 0; level++, levelReads *= 2)
            for (unsigned __int64 r = 0; r < levelReads && budget > 0; r++)
            {
                unsigned __int64 len = SalDirClustersCap(1, budget);
                budget -= len;
                reads += len;
            }
        CHECK(reads == SalDirClustersTotal(held) && budget == 0);
    }

    // ------------------------------------------------------------------ directory bytes held (review 2 of 489)
    {
        const unsigned __int64 MB = 1024 * 1024;
        CHECK(SALEXFAT_MAX_DIR_BYTES_HELD == 1024 * MB);
        CHECK(SalExFatDirClusterBudget(4096, 0xFFFFFFF5, 0) == 256 * MB / 4096);           // the directory limit
        CHECK(SalExFatDirClusterBudget(4096, 100, 0) == 100);                              // the volume's clusters
        CHECK(SalExFatDirClusterBudget(4096, 0xFFFFFFF5, 900 * MB) == 124 * MB / 4096);    // what is left
        CHECK(SalExFatDirClusterBudget(4096, 0xFFFFFFF5, 1024 * MB) == 0);
        CHECK(SalExFatDirClusterBudget(4096, 0xFFFFFFF5, 5000 * MB) == 0);
        CHECK(SalExFatDirClusterBudget(32 * MB, 0xFFFFFFF5, 1000 * MB) == 0);              // less than a cluster left
        CHECK(SalExFatDirClusterBudget(32 * MB, 0xFFFFFFF5, 0) == 8);
        CHECK(SalExFatDirClusterBudget(0, 100, 0) == 0);
        // the review's case: 200 nested directories of 256 MB - at most four are held at once
        unsigned __int64 held = 0;
        int full = 0;
        for (int level = 0; level < 200; level++)
        {
            unsigned __int64 n = SalExFatDirClusterBudget(4096, 0xFFFFFFF5, held);
            held += n * 4096;
            if (n > 0)
                full++;
        }
        CHECK(full == 4 && held == SALEXFAT_MAX_DIR_BYTES_HELD);
    }

    // ------------------------------------------------------------------ exFAT directory scan (review of 489)
    {
        DWORD sets = 99;
        CHECK(SalExFatScanDirectory(NULL, 4096, true, &sets) == 0 && sets == 0);
        unsigned char dir[4096];
        CHECK(SalExFatScanDirectory(dir, 0, true, &sets) == 0 && sets == 0);

        // padding entries, a file set of SecondaryCount 255 in the last slot: the end is the buffer's
        // end (the unclamped scan ended 255 entries past it); the second pass, modelled as a read of
        // every 32-byte entry up to the end, stays inside a buffer followed by a PAGE_NOACCESS page
        memset(dir, 0, sizeof(dir));
        for (int i = 0; i < 4096; i += 32)
            dir[i] = 0x21;
        dir[4096 - 32] = 0x85;
        dir[4096 - 31] = 255;
        {
            CGuarded489 g(dir, sizeof(dir));
            if (g.Data != NULL)
            {
                size_t end = SalExFatScanDirectory(g.Data, sizeof(dir), false, &sets);
                CHECK(end == 4096 && sets == 1);
                unsigned char entry[32];
                int read = 0;
                for (size_t off = 0; off < end; off += 32)
                {
                    memcpy(entry, g.Data + off, 32);
                    read += entry[0] != 0;
                }
                CHECK(read == 128);
                // the same file entry in every slot: the scan jumps, never reads past the buffer
                for (int i = 0; i < 4096; i += 32)
                {
                    g.Data[i] = 0x05;
                    g.Data[i + 1] = (unsigned char)(i / 32);
                }
                CHECK(SalExFatScanDirectory(g.Data, sizeof(dir), false, &sets) <= 4096 && sets >= 1);
            }
            else
                CHECK(!"VirtualAlloc for the guarded directory failed");
        }

        // a file set of 2 secondaries, another of 0, then the end of the directory
        memset(dir, 0, sizeof(dir));
        dir[0] = 0x85;
        dir[1] = 2;
        dir[32] = 0xC0;
        dir[64] = 0xC1;
        dir[96] = 0x05;
        CHECK(SalExFatScanDirectory(dir, sizeof(dir), false, &sets) == 128 && sets == 2);
        // an unknown type ends the scan after it
        dir[96] = 0x10;
        CHECK(SalExFatScanDirectory(dir, sizeof(dir), false, &sets) == 128 && sets == 1);
        // root-only entries: kept in the root, end the scan elsewhere
        memset(dir, 0, sizeof(dir));
        dir[0] = 0x81;
        dir[32] = 0x82;
        dir[64] = 0x83;
        dir[96] = 0x85;
        CHECK(SalExFatScanDirectory(dir, sizeof(dir), true, &sets) == 128 && sets == 1);
        CHECK(SalExFatScanDirectory(dir, sizeof(dir), false, &sets) == 32 && sets == 0);
        // a buffer that is not a whole number of entries: the partial entry is not read
        memset(dir, 0x21, sizeof(dir));
        CHECK(SalExFatScanDirectory(dir, 100, false, &sets) == 96 && sets == 0);
    }
}

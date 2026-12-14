// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// rpmbounds488_tests.inc - feature 488 (the TAR plug-in's RPM viewer and cpio reader stay inside what
// the file holds): saltests of src/common/salrpmbounds.h (contract
// specs/488-rpm-cpio-bounds/contracts/salrpmbounds.md). Included by saltests.cpp.

// the reads the RPM viewer makes for one entry (rpmview.cpp PrintIndexEntry), stated byte by byte over a
// section of 'size' bytes: TRUE when every byte it reads has an index below 'size'
static bool BruteEntryFits488(unsigned int type, unsigned int offset, unsigned int count,
                              const unsigned char* section, unsigned int size)
{
    if (offset > size)
        return false;
    unsigned int elem = SalRpmElementSize(type);
    if (elem != 0)
    {
        for (unsigned long long k = 0; k < (unsigned long long)count * elem; k++)
            if ((unsigned long long)offset + k >= size)
                return false;
        return true;
    }
    unsigned int strings = type == SAL_RPM_TYPE_STRING ? 1 : count;
    unsigned long long pos = offset;
    for (unsigned int s = 0; s < strings; s++)
    {
        for (;;)
        {
            if (pos >= size)
                return false;
            if (section[pos++] == 0)
                break;
        }
    }
    return true;
}

// a section placed so that its last byte is the last byte of a committed page and the next page is
// PAGE_NOACCESS: a read past the section ends saltests with an access violation
struct CGuardedSection488
{
    unsigned char* Base;
    unsigned char* Data;
    CGuardedSection488(const unsigned char* bytes, unsigned int size) : Base(NULL), Data(NULL)
    {
        Base = (unsigned char*)VirtualAlloc(NULL, 2 * 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (Base == NULL || size > 65536)
            return;
        DWORD old;
        VirtualProtect(Base + 65536, 65536, PAGE_NOACCESS, &old);
        Data = Base + 65536 - size;
        if (size > 0)
            memcpy(Data, bytes, size);
    }
    ~CGuardedSection488()
    {
        if (Base != NULL)
            VirtualFree(Base, 0, MEM_RELEASE);
    }
};

static void TestRpmBounds488()
{
    // the type constants equal the plug-in's (rpm.h RPM_*_TYPE are 0..9 in this order)
    CHECK(SAL_RPM_TYPE_NULL == 0 && SAL_RPM_TYPE_CHAR == 1 && SAL_RPM_TYPE_INT8 == 2 && SAL_RPM_TYPE_INT16 == 3);
    CHECK(SAL_RPM_TYPE_INT32 == 4 && SAL_RPM_TYPE_INT64 == 5 && SAL_RPM_TYPE_STRING == 6 && SAL_RPM_TYPE_BIN == 7);
    CHECK(SAL_RPM_TYPE_STRING_ARRAY == 8 && SAL_RPM_TYPE_I18NSTRING == 9);

    // element sizes
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_INT16) == 2);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_INT32) == 4);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_INT64) == 8);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_STRING) == 0);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_STRING_ARRAY) == 0);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_I18NSTRING) == 0);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_NULL) == 1);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_CHAR) == 1);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_INT8) == 1);
    CHECK(SalRpmElementSize(SAL_RPM_TYPE_BIN) == 1);
    CHECK(SalRpmElementSize(10) == 1);
    CHECK(SalRpmElementSize(0xFFFFFFFF) == 1);

    // header sizes: rpm's limits and the bytes left in the file
    CHECK(SalRpmHeaderSizesFit(0, 0, 0));
    CHECK(SalRpmHeaderSizesFit(2, 20, 52));
    CHECK(!SalRpmHeaderSizesFit(2, 20, 51));
    CHECK(SalRpmHeaderSizesFit(0xFFFF, 0, 0xFFFF * 16ULL));
    CHECK(!SalRpmHeaderSizesFit(0x10000, 0, 0xFFFFFFFFFFULL));
    CHECK(SalRpmHeaderSizesFit(0, 0x0FFFFFFF, 0x0FFFFFFF));
    CHECK(!SalRpmHeaderSizesFit(0, 0x10000000, 0xFFFFFFFFFFULL));
    CHECK(!SalRpmHeaderSizesFit(0xFFFFFFFF, 0, 0xFFFFFFFFFFFFFFFFULL));     // the probe's IDX-HUGE
    CHECK(!SalRpmHeaderSizesFit(10, 0xFFFFFFF0, 0xFFFFFFFFFFFFFFFFULL));    // SEC-HUGE
    CHECK(!SalRpmHeaderSizesFit(10, 98 + 1000000, 900));                    // SEC-PAST
    CHECK(SalRpmHeaderSizesFit(0xFFFF, 0x0FFFFFFF, 0xFFFFFFFFFFFFFFFFULL)); // no wrap at the limits

    // fixed-size entries at the boundary of a 16-byte section
    unsigned char sec[16];
    for (int i = 0; i < 16; i++)
        sec[i] = (unsigned char)('a' + i);
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_BIN, 0, 16, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_BIN, 0, 17, sec, 16));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_BIN, 12, 4, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_BIN, 12, 64, sec, 16)); // the probe's BIN-PAST
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_BIN, 16, 0, sec, 16));   // count 0 at the end
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_BIN, 17, 0, sec, 16));  // past the end
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_INT16, 14, 1, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT16, 15, 1, sec, 16));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_INT32, 8, 2, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT32, 8, 3, sec, 16));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_INT64, 0, 2, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT64, 1, 2, sec, 16));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT64, 0, 0x02000000, sec, 16)); // I64-COUNT
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT16, 0xFFFFFFFE, 2, sec, 16)); // I16-WRAP
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT64, 8, 0x20000001, sec, 16)); // count x 8 wraps 32 bits to 8
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_INT32, 0, 0x40000001, sec, 16)); // count x 4 wraps to 4
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_CHAR, 0, 0xFFFFFFFF, sec, 16));

    // strings
    const unsigned char s1[] = {'a', 'b', 0, 'c', 0, 'd', 'e', 0};
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING, 0, 1, s1, 8));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING, 5, 1, s1, 8));           // NUL is the last byte
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING, 7, 1, s1, 8));           // the empty string at the end
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING, 5, 1, s1, 7));          // no NUL inside: STR-NONUL
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING, 8, 1, s1, 8));          // starts at the end
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING, 0x7FFFFFF0, 1, s1, 8)); // STR-FAR
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING, 5, 0, s1, 8));           // a STRING ignores its count
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 0, 3, s1, 8));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 0, 4, s1, 8));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 0, 3, s1, 7));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 3, 50, s1, 8)); // ARR-PAST
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 8, 0, s1, 8));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_I18NSTRING, 3, 2, s1, 8));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_I18NSTRING, 3, 3, s1, 8));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 0, 0xFFFFFFFF, s1, 8));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_STRING_ARRAY, 0, 0, NULL, 0));
    CHECK(SalRpmEntryFits(SAL_RPM_TYPE_BIN, 0, 0, NULL, 0));
    CHECK(!SalRpmEntryFits(SAL_RPM_TYPE_STRING, 0, 1, NULL, 0));

    // brute force: every type x offset x count over small sections of every NUL pattern, the section at the
    // end of a readable page (a read past it would crash saltests), the rule equal to the byte-by-byte reads
    int mismatches = 0, cases = 0;
    for (unsigned int size = 0; size <= 6; size++)
    {
        for (unsigned int pattern = 0; pattern < (1u << size); pattern++)
        {
            unsigned char bytes[8];
            for (unsigned int i = 0; i < size; i++)
                bytes[i] = (pattern >> i) & 1 ? 0 : 'x';
            CGuardedSection488 g(bytes, size);
            if (g.Data == NULL)
            {
                mismatches++;
                continue;
            }
            for (unsigned int type = 0; type <= 11; type++)
                for (unsigned int offset = 0; offset <= size + 2; offset++)
                    for (unsigned int count = 0; count <= size + 2; count++)
                    {
                        cases++;
                        if (SalRpmEntryFits(type, offset, count, g.Data, size) !=
                            BruteEntryFits488(type, offset, count, bytes, size))
                            mismatches++;
                    }
            // huge values against the guarded section (the rule must not walk past it)
            for (unsigned int type = 0; type <= 11; type++)
            {
                cases += 3;
                if (type != SAL_RPM_TYPE_STRING && SalRpmEntryFits(type, 0, 0xFFFFFFFF, g.Data, size))
                    mismatches++;
                if (SalRpmEntryFits(type, 0xFFFFFFFF, 1, g.Data, size))
                    mismatches++;
                if (SalRpmEntryFits(type, size, 0xFFFFFFFF, g.Data, size) && SalRpmElementSize(type) != 0)
                    mismatches++;
            }
        }
    }
    CHECK(cases > 100000);
    CHECK(mismatches == 0);

    // the bytes an entry prints, and the per-header budget (review of feature 488: overlapping entries)
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_BIN, 12, 4, sec, 16) == 4);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_INT64, 0, 2, sec, 16) == 16);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_BIN, 12, 64, sec, 16) == 0);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_STRING, 0, 9, s1, 8) == 3);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_STRING, 7, 1, s1, 8) == 1);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_STRING_ARRAY, 0, 3, s1, 8) == 8);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_I18NSTRING, 3, 2, s1, 8) == 5);
    CHECK(SalRpmEntryDataBytes(SAL_RPM_TYPE_STRING_ARRAY, 0, 0, s1, 8) == 0);
    CHECK(SalRpmDumpBudget(0) == 65536);
    CHECK(SalRpmDumpBudget(0x0FFFFFFF) == 2ULL * 0x0FFFFFFF + 65536);
    {
        // 65,535 entries over a 1,000,000-byte section print at most the budget, not 65,535 x 1,000,000 bytes
        unsigned __int64 budget = SalRpmDumpBudget(1000000), printed = 0;
        int shown = 0;
        for (int e = 0; e < 65535; e++)
        {
            unsigned __int64 b = 1000000; // a BIN entry at offset 0 covering the whole section
            if (b > budget)
                continue;
            budget -= b;
            printed += b;
            shown++;
        }
        CHECK(shown == 2 && printed <= SalRpmDumpBudget(1000000));
    }
    // brute force: the data bytes equal the bytes the byte-by-byte reads cover
    int dataMismatches = 0;
    for (unsigned int size = 0; size <= 6; size++)
        for (unsigned int pattern = 0; pattern < (1u << size); pattern++)
        {
            unsigned char bytes[8];
            for (unsigned int i = 0; i < size; i++)
                bytes[i] = (pattern >> i) & 1 ? 0 : 'x';
            CGuardedSection488 g(bytes, size);
            if (g.Data == NULL)
            {
                dataMismatches++;
                continue;
            }
            for (unsigned int type = 0; type <= 11; type++)
                for (unsigned int offset = 0; offset <= size + 1; offset++)
                    for (unsigned int count = 0; count <= size + 1; count++)
                    {
                        unsigned __int64 got = SalRpmEntryDataBytes(type, offset, count, g.Data, size);
                        unsigned __int64 want = 0;
                        if (BruteEntryFits488(type, offset, count, bytes, size))
                        {
                            unsigned int elem = SalRpmElementSize(type);
                            if (elem != 0)
                                want = (unsigned __int64)count * elem;
                            else
                            {
                                unsigned int strings = type == SAL_RPM_TYPE_STRING ? 1 : count, pos = offset;
                                for (unsigned int k = 0; k < strings; k++)
                                {
                                    while (bytes[pos] != 0)
                                        pos++;
                                    pos++;
                                }
                                want = pos - offset;
                            }
                        }
                        if (got != want)
                            dataMismatches++;
                    }
        }
    CHECK(dataMismatches == 0);

    // cpio name sizes: the NUL counts, so 0 is never a name
    CHECK(!SalCpioNameSizeValid(0));
    CHECK(SalCpioNameSizeValid(1));
    CHECK(SalCpioNameSizeValid(2));
    CHECK(SalCpioNameSizeValid(10000));
    CHECK(!SalCpioNameSizeValid(10001));
    CHECK(!SalCpioNameSizeValid(0xFFFFFFFF));
}

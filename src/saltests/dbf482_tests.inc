// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dbf482_tests.inc - feature 482 (the DB Viewer refuses a DBF whose fields do not fit its record):
// saltests of src/common/saldbflayout.h (contract specs/482-dbf-record-bounds/contracts/dbf-layout.md).
// Included by saltests.cpp.

// the field count as the old open computed it (dbflib.cpp before 482): the subtraction is size_t and wraps,
// the result is stored in a 32-bit U32
static unsigned long OldFieldCount482(unsigned short headerLength, size_t fixedHeaderSize, size_t fieldSize)
{
    return (unsigned long)((headerLength - fixedHeaderSize - 1) / fieldSize);
}

// a brute-force statement of "fits": every byte the viewer reads and every byte of the declared field has an
// index below the record size
static bool BruteFits482(unsigned long pos, unsigned long len, unsigned char type, bool foxPro, unsigned long recordSize)
{
    unsigned long read = SalDbfFieldReadBytes(type, foxPro, len);
    unsigned long need = read > len ? read : len;
    if (recordSize == 0)
        return false;
    if (pos > recordSize) // an empty field still starts inside the record or at its end
        return false;
    for (unsigned long k = 0; k < need; k++)
        if ((unsigned long long)pos + k >= recordSize)
            return false;
    return true;
}

static void TestDbfLayout482()
{
    // --- the bytes GetCellText reads per type
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_DATE, false, 8) == 8);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_DATE, false, 1) == 8); // a date declared too short is still read whole
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_LOGIC, false, 1) == 1);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_INT, true, 4) == 4);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_INT_V7, false, 4) == 4);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_AUTOINC, false, 4) == 4);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_CUR, true, 1) == 8);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_DOUBLE, false, 8) == 8);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_DTIME, true, 8) == 8);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_TSTAMP, false, 8) == 8);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_BIN, true, 8) == 8);   // FoxPro: a double
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_BIN, false, 10) == 0); // dBase: shown as "memo"
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_MEMO, false, 10) == 0);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_GEN, false, 10) == 0);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_CHAR, true, 65535) == 65535);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_NUM, false, 20) == 20);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_FLOAT, false, 20) == 20);
    CHECK(SalDbfFieldReadBytes(SAL_DBF_TYPE_PIC, true, 10) == 10);
    CHECK(SalDbfFieldReadBytes('Z', false, 7) == 7); // an unknown type: the default branch returns the field
    CHECK(SAL_DBF_TYPE_INT_V7 == 1);

    // --- the header length
    CHECK(!SalDbfHeaderLengthValid(0, SAL_DBF_HEADER_SIZE));
    CHECK(!SalDbfHeaderLengthValid(10, SAL_DBF_HEADER_SIZE));
    CHECK(!SalDbfHeaderLengthValid(32, SAL_DBF_HEADER_SIZE));
    CHECK(SalDbfHeaderLengthValid(33, SAL_DBF_HEADER_SIZE));
    CHECK(!SalDbfHeaderLengthValid(68, SAL_DBF7_HEADER_SIZE));
    CHECK(SalDbfHeaderLengthValid(69, SAL_DBF7_HEADER_SIZE));
    CHECK(SalDbfFieldCountFromHeader(10, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 0);
    CHECK(SalDbfFieldCountFromHeader(32, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 0);
    CHECK(SalDbfFieldCountFromHeader(33, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 0);
    CHECK(SalDbfFieldCountFromHeader(65, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 1);
    CHECK(SalDbfFieldCountFromHeader(97, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 2);
    CHECK(SalDbfFieldCountFromHeader(65535, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE) == 2046); // the bound
    CHECK(SalDbfFieldCountFromHeader(40, SAL_DBF7_HEADER_SIZE, SAL_DBF7_FIELD_SIZE) == 0);
    CHECK(SalDbfFieldCountFromHeader(68 + 48 * 2 + 1, SAL_DBF7_HEADER_SIZE, SAL_DBF7_FIELD_SIZE) == 2);
    CHECK(SalDbfFieldCountFromHeader(65535, SAL_DBF7_HEADER_SIZE, SAL_DBF7_FIELD_SIZE) == 1363);
    CHECK(SalDbfFieldCountFromHeader(100, SAL_DBF_HEADER_SIZE, 0) == 0);
    // what the old open computed for the measured short headers (the defect: a wrapped count)
    CHECK(OldFieldCount482(10, 32, 32) == 0xFFFFFFFFul);
    CHECK(OldFieldCount482(40, 68, 48) != 0);
    // every header length: the count never exceeds what the length holds, and equals the old count when valid
    bool countOk = true;
    for (unsigned long hl = 0; hl <= 65535; hl++)
    {
        unsigned long n3 = SalDbfFieldCountFromHeader(hl, SAL_DBF_HEADER_SIZE, SAL_DBF_FIELD_SIZE);
        unsigned long n7 = SalDbfFieldCountFromHeader(hl, SAL_DBF7_HEADER_SIZE, SAL_DBF7_FIELD_SIZE);
        if (SAL_DBF_HEADER_SIZE + 1 + n3 * SAL_DBF_FIELD_SIZE > (hl < SAL_DBF_HEADER_SIZE + 1 ? SAL_DBF_HEADER_SIZE + 1 : hl))
            countOk = false;
        if (SAL_DBF7_HEADER_SIZE + 1 + n7 * SAL_DBF7_FIELD_SIZE > (hl < SAL_DBF7_HEADER_SIZE + 1 ? SAL_DBF7_HEADER_SIZE + 1 : hl))
            countOk = false;
        if (hl >= SAL_DBF_HEADER_SIZE + 1 && n3 != OldFieldCount482((unsigned short)hl, 32, 32))
            countOk = false;
        if (hl >= SAL_DBF7_HEADER_SIZE + 1 && n7 != OldFieldCount482((unsigned short)hl, 68, 48))
            countOk = false;
    }
    CHECK(countOk);

    // --- a field in the record: the measured fixtures
    CHECK(!SalDbfFieldFits(1, 200, SAL_DBF_TYPE_CHAR, false, 2));         // char_past_record
    CHECK(!SalDbfFieldFits(1, 65535, SAL_DBF_TYPE_CHAR, true, 2));        // foxpro_char_64k
    CHECK(!SalDbfFieldFits(1, 1, SAL_DBF_TYPE_DATE, false, 2));           // date_short
    CHECK(!SalDbfFieldFits(1, 1, SAL_DBF_TYPE_CUR, true, 2));             // foxpro_cur_short
    CHECK(!SalDbfFieldFits(1, 1, SAL_DBF_TYPE_CHAR, false, 0));           // record_size_0
    CHECK(SalDbfFieldFits(1, 10, SAL_DBF_TYPE_CHAR, false, 24));          // ok_dbase3: NAME
    CHECK(SalDbfFieldFits(11, 8, SAL_DBF_TYPE_DATE, false, 24));          //            BORN
    CHECK(SalDbfFieldFits(19, 5, SAL_DBF_TYPE_NUM, false, 24));           //            QTY, ends at the last byte
    CHECK(SalDbfFieldFits(6, 10, SAL_DBF_TYPE_MEMO, false, 16));          // ok_memo: NOTE
    CHECK(SalDbfFieldFits(5, 4, SAL_DBF_TYPE_INT_V7, false, 9));          // ok_dbase7: ID
    // boundaries
    CHECK(SalDbfFieldFits(1, 1, SAL_DBF_TYPE_CHAR, false, 2));
    CHECK(!SalDbfFieldFits(2, 1, SAL_DBF_TYPE_CHAR, false, 2));
    CHECK(SalDbfFieldFits(1, 8, SAL_DBF_TYPE_DATE, false, 9));
    CHECK(!SalDbfFieldFits(2, 8, SAL_DBF_TYPE_DATE, false, 9));
    CHECK(!SalDbfFieldFits(1, 7, SAL_DBF_TYPE_DATE, false, 8));           // date declared 7: reads 8
    CHECK(SalDbfFieldFits(1, 10, SAL_DBF_TYPE_MEMO, false, 11));
    CHECK(!SalDbfFieldFits(1, 10, SAL_DBF_TYPE_MEMO, false, 10));         // declared length past the record
    CHECK(SalDbfFieldFits(1, 10, SAL_DBF_TYPE_BIN, false, 11));
    CHECK(!SalDbfFieldFits(1, 4, SAL_DBF_TYPE_BIN, true, 5));             // FoxPro binary reads 8
    CHECK(SalDbfFieldFits(1, 1, SAL_DBF_TYPE_CHAR, false, 65535));        // padding after the field
    CHECK(SalDbfFieldFits(1, 65534, SAL_DBF_TYPE_CHAR, true, 65535));
    CHECK(!SalDbfFieldFits(1, 65535, SAL_DBF_TYPE_CHAR, true, 65535));
    // no wrap: a position near the 32-bit maximum (the sum of 2,046 long fields can grow large)
    CHECK(!SalDbfFieldFits(0xFFFFFFFFul, 1, SAL_DBF_TYPE_CHAR, false, 65535));
    CHECK(!SalDbfFieldFits(0xFFFFFFF9ul, 8, SAL_DBF_TYPE_DATE, false, 65535));
    CHECK(!SalDbfFieldFits(0xFFFFFFFFul, 0xFFFFFFFFul, SAL_DBF_TYPE_CHAR, false, 0xFFFFFFFFul));
    CHECK(!SalDbfFieldFits(1, 0, SAL_DBF_TYPE_CHAR, false, 0));
    CHECK(SalDbfFieldFits(1, 0, SAL_DBF_TYPE_CHAR, false, 1));            // an empty character field at the end
    CHECK(!SalDbfFieldFits(3, 0, SAL_DBF_TYPE_MEMO, false, 2));           // an empty field past the end
    CHECK(SalDbfFieldFits(2, 0, SAL_DBF_TYPE_MEMO, false, 2));

    // --- the rule equals the brute-force statement over every type and small layouts
    static const unsigned char types[] = {SAL_DBF_TYPE_CHAR, SAL_DBF_TYPE_NUM, SAL_DBF_TYPE_LOGIC, SAL_DBF_TYPE_DATE,
                                          SAL_DBF_TYPE_MEMO, SAL_DBF_TYPE_FLOAT, SAL_DBF_TYPE_BIN, SAL_DBF_TYPE_GEN,
                                          SAL_DBF_TYPE_PIC, SAL_DBF_TYPE_CUR, SAL_DBF_TYPE_DTIME, SAL_DBF_TYPE_INT,
                                          SAL_DBF_TYPE_TSTAMP, SAL_DBF_TYPE_INT_V7, SAL_DBF_TYPE_AUTOINC,
                                          SAL_DBF_TYPE_DOUBLE, 'Z', 0};
    bool same = true;
    int cases = 0;
    for (unsigned char t : types)
        for (int fox = 0; fox < 2; fox++)
            for (unsigned long rs = 0; rs <= 24; rs++)
                for (unsigned long pos = 0; pos <= 24; pos++)
                    for (unsigned long len = 0; len <= 24; len++)
                    {
                        cases++;
                        if (SalDbfFieldFits(pos, len, t, fox != 0, rs) != BruteFits482(pos, len, t, fox != 0, rs))
                            same = false;
                    }
    CHECK(same);
    CHECK(cases == 18 * 2 * 25 * 25 * 25);
}

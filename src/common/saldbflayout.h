// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldbflayout.h
//
// The layout of a DBF record (feature 482). Header-only; for the DB Viewer
// plug-in (dbviewer: dbflib/dbflib.cpp, parser.cpp) and saltests.
//
// A DBF header declares a record size and, per field, a type and a length; a
// field's position in the record is 1 (the deletion flag) plus the lengths of
// the fields before it. The viewer holds one record in a buffer of exactly the
// record size and reads each cell at the field's position - so a file whose
// fields do not fit the declared record made the viewer read past its buffer
// (heap bytes shown in the grid, or a crash). The open now refuses such a file:
// every field must fit by the larger of its declared length and the bytes the
// viewer reads for its type (SalDbfFieldReadBytes), the record size must not be
// 0, and the header length must hold the fixed header and its terminator.
//
//*****************************************************************************

// field types as DBF files store them (dbflib.h DBF_FTYPE_*; dbflib.cpp asserts they are equal)
const unsigned char SAL_DBF_TYPE_CHAR = 'C';
const unsigned char SAL_DBF_TYPE_NUM = 'N';
const unsigned char SAL_DBF_TYPE_LOGIC = 'L';
const unsigned char SAL_DBF_TYPE_DATE = 'D';
const unsigned char SAL_DBF_TYPE_MEMO = 'M';
const unsigned char SAL_DBF_TYPE_FLOAT = 'F';
const unsigned char SAL_DBF_TYPE_BIN = 'B';
const unsigned char SAL_DBF_TYPE_GEN = 'G';
const unsigned char SAL_DBF_TYPE_PIC = 'P';
const unsigned char SAL_DBF_TYPE_CUR = 'Y';
const unsigned char SAL_DBF_TYPE_DTIME = 'T';
const unsigned char SAL_DBF_TYPE_INT = 'I';
const unsigned char SAL_DBF_TYPE_TSTAMP = '@';
const unsigned char SAL_DBF_TYPE_INT_V7 = 1; // the plug-in's own id of a Visual dBase 7 'I' (long)
const unsigned char SAL_DBF_TYPE_AUTOINC = '+';
const unsigned char SAL_DBF_TYPE_DOUBLE = 'O';

// the fixed headers and field descriptors (dbflib.h: DBFFILE_HDR / DBF7FILE_HDR, DBFFILE_FIELD / DBF7FILE_FIELD)
const unsigned long SAL_DBF_HEADER_SIZE = 32;
const unsigned long SAL_DBF7_HEADER_SIZE = 68;
const unsigned long SAL_DBF_FIELD_SIZE = 32;
const unsigned long SAL_DBF7_FIELD_SIZE = 48;

// The bytes CParserInterfaceDBF::GetCellText (dbviewer/parser.cpp) reads at a field's position: date 8
// (YYYYMMDD), logical 1, FoxPro integer / Visual dBase long / auto-increment 4, currency / double / date-time /
// timestamp 8, binary 8 in a FoxPro file (a double) and 0 otherwise ("memo"), memo / general 0 ("memo"),
// character and every other type its declared length. 'foxPro' = the file is a FoxPro one (DBF_FOXPRO).
// A change of what GetCellText reads must change this function.
inline unsigned long SalDbfFieldReadBytes(unsigned char type, bool foxPro, unsigned long len)
{
    switch (type)
    {
    case SAL_DBF_TYPE_DATE:
    case SAL_DBF_TYPE_CUR:
    case SAL_DBF_TYPE_DOUBLE:
    case SAL_DBF_TYPE_DTIME:
    case SAL_DBF_TYPE_TSTAMP:
        return 8;
    case SAL_DBF_TYPE_LOGIC:
        return 1;
    case SAL_DBF_TYPE_INT:
    case SAL_DBF_TYPE_INT_V7:
    case SAL_DBF_TYPE_AUTOINC:
        return 4;
    case SAL_DBF_TYPE_BIN:
        return foxPro ? 8 : 0;
    case SAL_DBF_TYPE_MEMO:
    case SAL_DBF_TYPE_GEN:
        return 0;
    default:
        return len; // character, numeric, float, picture and unknown types: the whole field
    }
}

// the header length holds the fixed header and the 0x0D terminator of the field descriptors
inline bool SalDbfHeaderLengthValid(unsigned long headerLength, unsigned long fixedHeaderSize)
{
    return headerLength >= fixedHeaderSize + 1;
}

// the number of field descriptors a header length has room for (0 when SalDbfHeaderLengthValid fails or
// the descriptor size is 0) - never wraps
inline unsigned long SalDbfFieldCountFromHeader(unsigned long headerLength, unsigned long fixedHeaderSize,
                                                unsigned long fieldDescriptorSize)
{
    if (!SalDbfHeaderLengthValid(headerLength, fixedHeaderSize) || fieldDescriptorSize == 0)
        return 0;
    return (headerLength - fixedHeaderSize - 1) / fieldDescriptorSize;
}

// the field at 'pos' of declared length 'len' fits a record of 'recordSize' bytes: everything the viewer
// reads of it and its whole declared length lie inside the record; false for a record size of 0 (64-bit
// arithmetic, no wrap)
inline bool SalDbfFieldFits(unsigned long pos, unsigned long len, unsigned char type, bool foxPro,
                            unsigned long recordSize)
{
    if (recordSize == 0)
        return false;
    unsigned long read = SalDbfFieldReadBytes(type, foxPro, len);
    unsigned long long need = read > len ? read : len;
    return (unsigned long long)pos + need <= (unsigned long long)recordSize;
}

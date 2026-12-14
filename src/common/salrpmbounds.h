// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salrpmbounds.h
//
// The bounds of an RPM header and of a cpio member name (feature 488).
// Header-only; for the TAR plug-in (rpm/rpmview.cpp, untar.cpp) and saltests.
//
// An RPM header (the signature and the main header of a package) is an index of
// 16-byte entries (tag, type, offset, count) followed by a data section; the
// entries' data lies in the section at the given offset. Both sizes come from
// the file. The RPM viewer (F3 on a .rpm) allocated the index and the section
// by them without limits and printed every entry at its offset and count
// without comparing them with the section - a crafted package showed heap bytes
// in the dump or crashed the program. Now:
//   - a header is accepted only when its index count and section size are within
//     rpm's own limits (lib/header.c hdrchkTags / hdrchkData: at most 0xFFFF
//     entries, at most 0x0FFFFFFF bytes - no package rpm builds or reads is
//     refused) and the index and the section fit the bytes left in the file
//     (SalRpmHeaderSizesFit);
//   - an entry is printed only when all of its data lies in the section: a fixed-size
//     type by offset + count x element size, a string by a NUL inside the section,
//     a string array (and an I18N string, which rpm stores the same way) by count
//     strings each ending inside the section (SalRpmEntryFits).
// A cpio member's stored name size counts the name's terminating NUL, so it is
// at least 1; the reader accepted 0 and then read the byte before its buffer's
// start + 4 GB (a crash) - SalCpioNameSizeValid refuses it.
//
//*****************************************************************************

// RPM header data types (rpm.h RPM_*_TYPE; rpmview.cpp asserts they are equal)
const unsigned int SAL_RPM_TYPE_NULL = 0;
const unsigned int SAL_RPM_TYPE_CHAR = 1;
const unsigned int SAL_RPM_TYPE_INT8 = 2;
const unsigned int SAL_RPM_TYPE_INT16 = 3;
const unsigned int SAL_RPM_TYPE_INT32 = 4;
const unsigned int SAL_RPM_TYPE_INT64 = 5;
const unsigned int SAL_RPM_TYPE_STRING = 6;
const unsigned int SAL_RPM_TYPE_BIN = 7;
const unsigned int SAL_RPM_TYPE_STRING_ARRAY = 8;
const unsigned int SAL_RPM_TYPE_I18NSTRING = 9;

// rpm's own limits of one header (lib/header.c: HEADER_TAGS_MAX, HEADER_DATA_MAX)
const unsigned int SAL_RPM_MAX_INDEX_COUNT = 0x0000FFFF;
const unsigned int SAL_RPM_MAX_SECTION_SIZE = 0x0FFFFFFF;

// the size of one index entry in the file (tag, type, offset, count - 4 bytes each)
const unsigned int SAL_RPM_INDEX_ENTRY_SIZE = 16;

// the largest stored cpio name size the TAR plug-in reads (untar.cpp ReadCpioName)
const unsigned long SAL_CPIO_MAX_NAME_SIZE = 10000;

// TRUE when a header declaring 'indexCount' entries and a data section of 'sectionSize' bytes is within
// rpm's limits and its index and section fit the 'bytesLeft' bytes the file holds after the header's
// 16-byte preamble
inline bool SalRpmHeaderSizesFit(unsigned __int64 indexCount, unsigned __int64 sectionSize, unsigned __int64 bytesLeft)
{
    if (indexCount > SAL_RPM_MAX_INDEX_COUNT || sectionSize > SAL_RPM_MAX_SECTION_SIZE)
        return false;
    // both below 2^28 here: the sum cannot wrap
    return indexCount * SAL_RPM_INDEX_ENTRY_SIZE + sectionSize <= bytesLeft;
}

// the bytes one element of a fixed-size type takes; 0 for the string types (their length is found by
// the NUL). The viewer prints NULL, CHAR, INT8, BIN and every unknown type byte by byte.
inline unsigned int SalRpmElementSize(unsigned int type)
{
    switch (type)
    {
    case SAL_RPM_TYPE_INT16:
        return 2;
    case SAL_RPM_TYPE_INT32:
        return 4;
    case SAL_RPM_TYPE_INT64:
        return 8;
    case SAL_RPM_TYPE_STRING:
    case SAL_RPM_TYPE_STRING_ARRAY:
    case SAL_RPM_TYPE_I18NSTRING:
        return 0;
    default:
        return 1;
    }
}

// TRUE when every byte the viewer reads for the entry (type, offset, count) lies in the data section
// 'section' of 'sectionSize' bytes: a fixed-size type needs offset + count x element size <= sectionSize;
// a STRING a NUL at or after offset inside the section; a STRING_ARRAY / I18NSTRING 'count' strings
// one after another from offset, each ending with a NUL inside the section (count 0: offset inside or at
// the end). 'section' may be NULL only when sectionSize is 0.
inline bool SalRpmEntryFits(unsigned int type, unsigned int offset, unsigned int count,
                            const unsigned char* section, unsigned int sectionSize)
{
    if (offset > sectionSize)
        return false;
    unsigned int elem = SalRpmElementSize(type);
    if (elem != 0)
        return (unsigned __int64)count * elem <= (unsigned __int64)(sectionSize - offset);
    unsigned int strings = (type == SAL_RPM_TYPE_STRING) ? 1 : count;
    unsigned int pos = offset;
    for (unsigned int s = 0; s < strings; s++)
    {
        // every string takes at least its NUL: more strings than bytes left cannot fit (bounds the loop)
        if (pos >= sectionSize)
            return false;
        while (pos < sectionSize && section[pos] != 0)
            pos++;
        if (pos >= sectionSize)
            return false; // no NUL inside the section
        pos++;            // past the NUL
    }
    return true;
}

// the bytes of the section the viewer reads for an entry that fits (SalRpmEntryFits TRUE): count x element
// size, or the strings with their NULs; 0 for an entry that does not fit
inline unsigned __int64 SalRpmEntryDataBytes(unsigned int type, unsigned int offset, unsigned int count,
                                             const unsigned char* section, unsigned int sectionSize)
{
    if (!SalRpmEntryFits(type, offset, count, section, sectionSize))
        return 0;
    unsigned int elem = SalRpmElementSize(type);
    if (elem != 0)
        return (unsigned __int64)count * elem;
    unsigned int strings = (type == SAL_RPM_TYPE_STRING) ? 1 : count;
    unsigned int pos = offset;
    for (unsigned int s = 0; s < strings; s++)
    {
        while (section[pos] != 0)
            pos++;
        pos++;
    }
    return pos - offset;
}

// how many section bytes the viewer prints for all entries of one header together. Well-formed entries
// do not overlap, so their data adds up to at most the section size; a crafted header can let 65,535
// entries each cover the whole section (a 2 MB package dumped 196 GB, review of feature 488). Twice the
// section plus 64 KB leaves room for any well-formed header and keeps the dump within a small multiple
// of the file.
inline unsigned __int64 SalRpmDumpBudget(unsigned int sectionSize)
{
    return 2 * (unsigned __int64)sectionSize + 65536;
}

// TRUE when a stored cpio name size can be read: it counts the terminating NUL (at least 1) and the
// reader takes at most SAL_CPIO_MAX_NAME_SIZE bytes
inline bool SalCpioNameSizeValid(unsigned long nameSize)
{
    return nameSize >= 1 && nameSize <= SAL_CPIO_MAX_NAME_SIZE;
}

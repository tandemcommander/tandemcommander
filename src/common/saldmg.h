// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldmg.h
//
// Apple DMG (UDIF) images: the bounds of the ISO plug-in's DMG reader (feature 475). Header-only; for the
// ISO plug-in (uniso: dmg.cpp) and saltests.
//
// The reader trusted the image: the ADC (Apple Data Compression) decoder copied literal runs and back
// references with no check of the input left, the output left or the bytes produced (a crafted block
// wrote chosen bytes past its heap buffer and read up to 64 KiB before it), the property list's offset
// and size were subtracted without a check (an underflow became a huge allocation - the core's memory
// box - or malloc(0)), a short 'mish' record gave a negative block count, and the block table's sizes
// went straight into allocations.
//
// SalAdcDecode decodes one block within its buffers; SalDmgPlistRange, SalDmgMishBlockCount and
// SalDmgBlockValid decide what of the image may be read before anything is allocated. The block check
// does not depend on the DMG container, so the ISZ reader (also a blocked file) can reuse its limits.
//
//*****************************************************************************

#include <cstddef>
#include <cstring>

// the block types of a 'mish' entry (big-endian in the image)
const unsigned SAL_DMG_TYPE_ZERO2 = 0x00000000u;
const unsigned SAL_DMG_TYPE_COPY = 0x00000001u;
const unsigned SAL_DMG_TYPE_ZERO = 0x00000002u;
const unsigned SAL_DMG_TYPE_ADC = 0x80000004u;
const unsigned SAL_DMG_TYPE_ZLIB = 0x80000005u;
const unsigned SAL_DMG_TYPE_BZIP2 = 0x80000006u;
const unsigned SAL_DMG_TYPE_COMMENT = 0x7FFFFFFEu;
const unsigned SAL_DMG_TYPE_END = 0xFFFFFFFFu;

const unsigned long long SAL_DMG_SECTOR = 512;
const unsigned long long SAL_DMG_MAX_SECTORS = 1ull << 40;                 // a sector number or count (512 TiB)
const unsigned long long SAL_DMG_MAX_IMAGE = 1ull << 50;                   // the decompressed image's end (1 PiB)
const unsigned long long SAL_DMG_MAX_BLOCK_OUT = 64ull * 1024 * 1024;      // a compressed block decompressed (UDIF: 1 MiB)
const unsigned long long SAL_DMG_MAX_BLOCK_IN = 128ull * 1024 * 1024;      // a compressed block's input
const unsigned long long SAL_DMG_MAX_PLIST = 128ull * 1024 * 1024;         // the property list
const unsigned long long SAL_DMG_PLIST_MIN = sizeof("<?xml version=") - 1; // what the reader compares first
const long long SAL_DMG_MISH_HEADER = 0xCC;                                // the 'mish' record before its entries
const long long SAL_DMG_MISH_ENTRY = 0x28;                                 // one block entry

enum SalAdcResult
{
    SAL_ADC_OK,         // the output is complete and the input used up
    SAL_ADC_TRUNCATED,  // the input ends inside a token
    SAL_ADC_BAD_OFFSET, // a back reference before the start of the block
    SAL_ADC_OVERFLOW,   // a token longer than the output left, or input left once the output is complete
    SAL_ADC_SHORT,      // the input ends before the output is complete
};

// Decodes the ADC stream in[0, inSize) into out[0, outSize) - exactly outSize bytes from exactly inSize
// input bytes (a token left after a complete output would write past it), never a byte read or
// written outside the two ranges. Token forms (as the plug-in always read them): b & 0x80 - a literal of
// (b & 0x7F) + 1 bytes; b & 0x40 - length (b & 0x3F) + 4, offset (b1 << 8 | b2) + 1; else length
// (b >> 2) + 3, offset ((b & 3) << 8 | b1) + 1. A back reference copies forward byte by byte (an offset
// smaller than the length repeats the bytes just written). 'produced' (may be NULL) gets the bytes written.
inline SalAdcResult SalAdcDecode(const unsigned char* in, size_t inSize, unsigned char* out, size_t outSize, size_t* produced)
{
    size_t i = 0;
    size_t o = 0;
    SalAdcResult res = SAL_ADC_OK;
    while (o < outSize)
    {
        if (i >= inSize)
        {
            res = SAL_ADC_SHORT;
            break;
        }
        unsigned char b = in[i];
        size_t len;
        if (b & 0x80)
        {
            len = (size_t)(b & 0x7F) + 1;
            if (inSize - i - 1 < len)
            {
                res = SAL_ADC_TRUNCATED;
                break;
            }
            if (outSize - o < len)
            {
                res = SAL_ADC_OVERFLOW;
                break;
            }
            memcpy(out + o, in + i + 1, len);
            i += 1 + len;
            o += len;
            continue;
        }
        size_t ofs;
        if (b & 0x40)
        {
            if (inSize - i < 3)
            {
                res = SAL_ADC_TRUNCATED;
                break;
            }
            len = (size_t)(b & 0x3F) + 4;
            ofs = ((size_t)in[i + 1] << 8) + in[i + 2] + 1;
            i += 3;
        }
        else
        {
            if (inSize - i < 2)
            {
                res = SAL_ADC_TRUNCATED;
                break;
            }
            len = (size_t)(b >> 2) + 3;
            ofs = ((size_t)(b & 3) << 8) + in[i + 1] + 1;
            i += 2;
        }
        if (ofs > o)
        {
            res = SAL_ADC_BAD_OFFSET;
            break;
        }
        if (outSize - o < len)
        {
            res = SAL_ADC_OVERFLOW;
            break;
        }
        const unsigned char* src = out + o - ofs;
        if (len <= ofs)
            memcpy(out + o, src, len); // the source ends before the destination starts
        else
        {
            for (size_t k = 0; k < len; k++)
                out[o + k] = src[k]; // overlapping: forward, byte by byte
        }
        o += len;
    }
    if (res == SAL_ADC_OK && i < inSize)
        res = SAL_ADC_OVERFLOW; // the next token would write past the block
    if (produced != NULL)
        *produced = o;
    return res;
}

// The property list's size from the footer: 'ofs' its offset, 'sizeField' the footer's second field (0 =
// the list runs up to the footer, else the list's end offset - the plug-in's reading), 'footerPos' where
// the 512-byte footer starts (the file size - 512). False (refuse the image) when the list does not lie
// wholly before the footer, a subtraction would underflow, or the size is below the XML start the reader
// compares or above SAL_DMG_MAX_PLIST.
inline bool SalDmgPlistRange(unsigned long long ofs, unsigned long long sizeField, unsigned long long footerPos,
                             unsigned long long* size)
{
    if (ofs > footerPos)
        return false;
    unsigned long long s;
    if (sizeField == 0)
        s = footerPos - ofs;
    else
    {
        if (sizeField < ofs || sizeField > footerPos)
            return false;
        s = sizeField - ofs;
    }
    if (s < SAL_DMG_PLIST_MIN || s > SAL_DMG_MAX_PLIST)
        return false;
    if (size != NULL)
        *size = s;
    return true;
}

// The block entries a decoded 'mish' record of 'decodedLen' bytes holds; false when the record is shorter
// than its fixed header (not a partition record - its fields would be read past the data).
inline bool SalDmgMishBlockCount(long long decodedLen, size_t* count)
{
    if (decodedLen < SAL_DMG_MISH_HEADER)
        return false;
    if (count != NULL)
        *count = (size_t)((decodedLen - SAL_DMG_MISH_HEADER) / SAL_DMG_MISH_ENTRY);
    return true;
}

// one block of the decompressed image: its byte range there and its input range in the file
struct SalDmgBlock
{
    unsigned long long outPos;
    unsigned long long outSize;
    unsigned long long inPos;
    unsigned long long inSize;
};

// A block entry of a 'mish' record checked before use. 'partOfs' is where the partition starts in the
// decompressed image (bytes), 'sectorNumber' / 'sectorCount' the entry's output in 512-byte sectors,
// 'dataOffset' the record's data offset and 'inPos' / 'inSize' the entry's input relative to it, 'fileSize'
// the image file's size. False (refuse the image) when: a sector number or count is 2^40 or more; the
// block ends past SAL_DMG_MAX_IMAGE; the type is unknown while the block has output; a compressed block
// (ADC, zlib, bzip2) decompresses to more than SAL_DMG_MAX_BLOCK_OUT or has no input or more than
// SAL_DMG_MAX_BLOCK_IN; the input of a COPY or compressed block is not inside the file (a COPY block's
// output size counts as its input too - it is copied from there byte for byte). ZERO and COMMENT
// blocks take no input (out->inPos / inSize 0). A block of no sectors is valid (the caller skips it).
inline bool SalDmgBlockValid(unsigned type, unsigned long long partOfs, unsigned long long sectorNumber,
                             unsigned long long sectorCount, unsigned long long dataOffset, unsigned long long inPos,
                             unsigned long long inSize, unsigned long long fileSize, SalDmgBlock* out)
{
    if (sectorNumber >= SAL_DMG_MAX_SECTORS || sectorCount >= SAL_DMG_MAX_SECTORS || partOfs > SAL_DMG_MAX_IMAGE)
        return false;
    unsigned long long outPos = sectorNumber * SAL_DMG_SECTOR;
    unsigned long long outSize = sectorCount * SAL_DMG_SECTOR;
    if (outPos + outSize > SAL_DMG_MAX_IMAGE - partOfs) // each term < 2^49, no overflow
        return false;
    bool input;
    switch (type)
    {
    case SAL_DMG_TYPE_ZERO:
    case SAL_DMG_TYPE_ZERO2:
    case SAL_DMG_TYPE_COMMENT:
        input = false;
        break;
    case SAL_DMG_TYPE_COPY:
        input = true;
        break;
    case SAL_DMG_TYPE_ADC:
    case SAL_DMG_TYPE_ZLIB:
    case SAL_DMG_TYPE_BZIP2:
        if (sectorCount > 0 && (outSize > SAL_DMG_MAX_BLOCK_OUT || inSize == 0 || inSize > SAL_DMG_MAX_BLOCK_IN))
            return false;
        input = true;
        break;
    default:
        if (sectorCount > 0)
            return false;
        input = false;
        break;
    }
    unsigned long long absIn = 0, absSize = 0;
    if (input && sectorCount > 0)
    {
        if (dataOffset > fileSize || inPos > fileSize - dataOffset)
            return false;
        absIn = dataOffset + inPos;
        if (inSize > fileSize - absIn)
            return false;
        // a COPY block is read as outSize bytes from its input (CCopyBlock): they must be in the file too
        if (type == SAL_DMG_TYPE_COPY && outSize > fileSize - absIn)
            return false;
        absSize = inSize;
    }
    if (out != NULL)
    {
        out->outPos = partOfs + outPos;
        out->outSize = outSize;
        out->inPos = absIn;
        out->inSize = absSize;
    }
    return true;
}

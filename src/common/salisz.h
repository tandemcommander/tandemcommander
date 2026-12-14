// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salisz.h
//
// ISZ (compressed ISO) images: the bounds of the ISO plug-in's ISZ reader (feature 484). Header-only; for
// the ISO plug-in (uniso: isz.cpp) and saltests.
//
// The reader took the header's sector size, chunk-pointer width, chunk count and chunk size unchecked: a
// sector size of 0 divided by zero, count x width overflowed the 32-bit size of the pointer table (a table
// of 254 bytes read gigabytes past its end), a width of 0 read before the table and a width above 4
// shifted by 32 bits or more. SalIszGeometryValid decides, before anything is allocated, whether the
// header describes an image the reader can compute with; SalIszChunkPointer decodes one chunk pointer;
// SalIszChunkValid caps a compressed chunk's stored size (its input buffer).
//
//*****************************************************************************

const unsigned long long SAL_ISZ_MAX_BLOCK = 64ull * 1024 * 1024;     // a chunk's output (as saldmg.h)
const unsigned long long SAL_ISZ_MAX_CHUNKS = 1ull << 26;             // the chunk count (an int, one ReadFile)
const unsigned long long SAL_ISZ_MAX_CHUNK_IN = 128ull * 1024 * 1024; // a compressed chunk's stored size
const unsigned SAL_ISZ_MAX_PTR_LEN = 4;                               // a chunk pointer's width in bytes

// the type of a chunk: the top two bits of a pointer's last byte
const unsigned SAL_ISZ_CHUNK_ZERO = 0x00;
const unsigned SAL_ISZ_CHUNK_COPY = 0x40;
const unsigned SAL_ISZ_CHUNK_ZLIB = 0x80;
const unsigned SAL_ISZ_CHUNK_BZIP2 = 0xC0;

struct SalIszGeometry
{
    unsigned long long tableBytes;    // the pointer table: nBlocks x ptrLen bytes
    unsigned long long imageSize;     // the decompressed image: totalSectors x sectSize bytes
    unsigned long long lastBlockSize; // the last chunk's output (1 .. blockSize); every other chunk gives blockSize
};

// The header's geometry checked before use. True only when: sectSize > 0; blockSize 1 .. SAL_ISZ_MAX_BLOCK
// and a multiple of sectSize; ptrLen 1 .. SAL_ISZ_MAX_PTR_LEN; nBlocks 1 .. SAL_ISZ_MAX_CHUNKS; the pointer
// table [ptrOffs, ptrOffs + nBlocks x ptrLen) inside a file of fileSize bytes; and the image (totalSectors x
// sectSize bytes) greater than 0 and ending inside the last chunk: (nBlocks - 1) x blockSize < image <=
// nBlocks x blockSize (the reader shortens only the last chunk). 'out' (may be NULL) is written only then.
// Every product is bounded before it is formed: no overflow for any input.
inline bool SalIszGeometryValid(unsigned sectSize, unsigned long long totalSectors, unsigned long long nBlocks,
                                unsigned long long blockSize, unsigned ptrLen, unsigned long long ptrOffs,
                                unsigned long long fileSize, SalIszGeometry* out)
{
    if (sectSize == 0 || blockSize == 0 || blockSize > SAL_ISZ_MAX_BLOCK || blockSize % sectSize != 0)
        return false;
    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)
        return false;
    if (nBlocks == 0 || nBlocks > SAL_ISZ_MAX_CHUNKS)
        return false;
    unsigned long long tableBytes = nBlocks * ptrLen; // <= 2^28
    if (ptrOffs > fileSize || tableBytes > fileSize - ptrOffs)
        return false;
    unsigned long long full = nBlocks * blockSize; // <= 2^52
    if (totalSectors == 0 || totalSectors > full / sectSize)
        return false;                                       // also: the image is not larger than all chunks
    unsigned long long imageSize = totalSectors * sectSize; // <= full
    if (imageSize <= full - blockSize)
        return false; // the last chunk (or more) would hold nothing of the image
    if (out != NULL)
    {
        out->tableBytes = tableBytes;
        out->imageSize = imageSize;
        out->lastBlockSize = imageSize - (full - blockSize);
    }
    return true;
}

// Decodes the chunk pointer p[0 .. ptrLen): the stored size is little-endian in the low bits, the type the
// top two bits of the last byte (one of SAL_ISZ_CHUNK_*). False (nothing read or written) when ptrLen is 0
// or above SAL_ISZ_MAX_PTR_LEN.
inline bool SalIszChunkPointer(const unsigned char* p, unsigned ptrLen, unsigned* type, unsigned long long* storedSize)
{
    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)
        return false;
    unsigned long long size = (unsigned long long)(p[ptrLen - 1] & 0x3F) << ((ptrLen - 1) * 8);
    for (unsigned j = 0; j + 1 < ptrLen; j++)
        size += (unsigned long long)p[j] << (j * 8);
    if (type != NULL)
        *type = p[ptrLen - 1] & 0xC0;
    if (storedSize != NULL)
        *storedSize = size;
    return true;
}

// The index of the block that holds byte 'pos' of the decompressed image, or -1 when none does. 'blocks' must
// be sorted by outPos and must not overlap (the ISZ reader's chunks follow each other without a gap); a
// binary search - the reader searched its table linearly for every chunk it loaded (review 1 of 484: 48 s to
// unpack 2 MiB from the end of an image of 2^24 chunks). 'Block' has the members outPos and outSize.
template <class Block>
int SalSortedBlockFind(const Block* blocks, int n, unsigned long long pos)
{
    int lo = 0;
    int hi = n - 1;
    int cand = -1;
    while (lo <= hi)
    {
        int mid = lo + (hi - lo) / 2;
        if (blocks[mid].outPos <= pos)
        {
            cand = mid;
            lo = mid + 1;
        }
        else
            hi = mid - 1;
    }
    if (cand >= 0 && pos - blocks[cand].outPos < blocks[cand].outSize)
        return cand;
    return -1;
}

// False when a compressed (zlib, bzip2) chunk's stored size is above SAL_ISZ_MAX_CHUNK_IN (the reader
// allocates its input whole); stored and zero chunks are not limited here.
inline bool SalIszChunkValid(unsigned type, unsigned long long storedSize)
{
    if ((type == SAL_ISZ_CHUNK_ZLIB || type == SAL_ISZ_CHUNK_BZIP2) && storedSize > SAL_ISZ_MAX_CHUNK_IN)
        return false;
    return true;
}

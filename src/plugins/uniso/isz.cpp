// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "isz.h"

#include "uniso.h"
#include "uniso.rh"
#include "uniso.rh2"
#include "lang\lang.rh"

#include "../../common/salisz.h" // feature 484: the header's geometry and the chunk pointers checked before use

static int ISZ2BF_BlockType(int blockType)
{
    switch (blockType)
    {
    case ISZ_BLOCKTYPE_ZERO:
        return BF_BLOCKTYPE_ZERO;
    case ISZ_BLOCKTYPE_COPY:
        return BF_BLOCKTYPE_COPY;
    case ISZ_BLOCKTYPE_ZLIB:
        return BF_BLOCKTYPE_ZLIB;
    case ISZ_BLOCKTYPE_BZIP2:
        return BF_BLOCKTYPE_BZIP2;
    default:
        return BF_BLOCKTYPE_UNKNOWN;
    }
}

static void DecodeBlock(void* buf, int size)
{
    static UInt8 ISZ_KEY[] = "IsZ!";
    UInt8* ptr = (UInt8*)buf;
    UInt8* key = ISZ_KEY;

    while (size-- > 0)
    {
        *ptr++ ^= ~*key++;
        if (!*key)
            key = ISZ_KEY;
    }
}

CISZFile::CISZFile(HANDLE hFile, BOOL quiet)
{
    CALL_STACK_MESSAGE2("CISZFile::CISZFile(%p,)", hFile);
    ISZHeader header;
    DWORD dwBytesRead, posLo, size;
    UInt64 inPos, outPos;
    UInt8 *pChunks, *pCurChunk;

    File = hFile;
    pBlocks = NULL;
    nBlocks = 0;
    pCurBlock = 0;
    memset(BlockCache, 0, sizeof(BlockCache));
    CurrentPos = FileSize = 0;
    MRUCachedBlock = 0;

    posLo = SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
    if (!ReadFile(hFile, &header, sizeof(header), &dwBytesRead, NULL) || (sizeof(header) != dwBytesRead))
    {
        // Too short file
        Error(IDS_ERR_ISZ_READ_HDR, FALSE);
        return;
    }
    if ((header.magic != ISZ_HEADER_MAGIC) || !header.ptr_offs)
    {
        // Not an ISZ or damaged file
        Error(IDS_ERR_ISZ_NO_HEADER, quiet);
        return;
    }
    if (header.has_password != ISZ_CRYPT_PLAIN)
    {
        Error(IDS_ERR_ISZ_ENCRYPTED, quiet);
        return;
    }
    if (header.seg_offs != 0)
    {
        // NOTE: the data at seg_offs have to be decoded using DecodeBlock()
        Error(IDS_ERR_ISZ_SEGMENTED, quiet);
        return;
    }
    // feature 484: the geometry is checked before anything is allocated - a sector size of 0 divided by zero,
    // count x width overflowed the 32-bit table size (a read gigabytes past the table), a width of 0 read
    // before it (salisz.h). Every refusal is the no-header message.
    LARGE_INTEGER fileSize;
    SalIszGeometry geo;
    if (!GetFileSizeEx(hFile, &fileSize) ||
        !SalIszGeometryValid(header.sect_size, header.total_sectors, header.nblocks, header.block_size, header.ptr_len,
                             header.ptr_offs, (unsigned long long)fileSize.QuadPart, &geo))
    {
        Error(IDS_ERR_ISZ_NO_HEADER, quiet);
        return;
    }
    posLo = SetFilePointer(hFile, header.ptr_offs, NULL, FILE_BEGIN);
    if (posLo != header.ptr_offs)
    {
        Error(IDS_ERR_BF_SEEK, quiet, header.ptr_offs);
        return;
    }
    int count = (int)header.nblocks; // at most SAL_ISZ_MAX_CHUNKS (2^26)
    size = (DWORD)geo.tableBytes;    // at most 2^28 bytes, inside the file
    pCurChunk = pChunks = (UInt8*)malloc(size);
    if (!pChunks)
    {
        Error(IDS_INSUFFICIENT_MEMORY, quiet);
        return;
    }
    if (!ReadFile(hFile, pChunks, size, &dwBytesRead, NULL) || (size != dwBytesRead))
    {
        // Not an ISZ or damaged file
        Error(IDS_ERR_ISZ_NO_HEADER, quiet);
        free(pChunks);
        return;
    }
    // feature 484: the block table exists only once it is complete; nBlocks / pBlocks stay 0 / NULL on every
    // failure (IsOK() reports it, ~CBlockedFile finds nothing to free - the table was freed but kept before)
    BlockInfo* blocks = (BlockInfo*)malloc((size_t)count * sizeof(BlockInfo));
    if (!blocks)
    {
        Error(IDS_INSUFFICIENT_MEMORY, quiet);
        free(pChunks);
        return;
    }
    DecodeBlock(pChunks, (int)size);
    inPos = header.data_offs;
    outPos = 0;
    for (int i = 0; i < count; i++)
    {
        unsigned type;
        unsigned long long storedSize;
        if (!SalIszChunkPointer(pCurChunk, header.ptr_len, &type, &storedSize) || !SalIszChunkValid(type, storedSize))
        {
            // a compressed chunk stored with more than SAL_ISZ_MAX_CHUNK_IN bytes (its input is allocated whole)
            Error(IDS_ERR_ISZ_NO_HEADER, quiet);
            free(blocks);
            free(pChunks);
            return;
        }
        blocks[i].inSize = storedSize;
        blocks[i].inPos = inPos;
        blocks[i].outPos = outPos;
        blocks[i].outSize = (i == count - 1) ? geo.lastBlockSize : header.block_size;
        blocks[i].blockType = ISZ2BF_BlockType(type);
        if (type != ISZ_BLOCKTYPE_ZERO)
        {
            inPos += storedSize;
        }
        outPos += blocks[i].outSize;
        pCurChunk += header.ptr_len;
    }
    free(pChunks);
    FileSize = geo.imageSize; // == outPos: the last chunk ends the image (salisz.h)
    nBlocks = count;
    pBlocks = blocks;
    bBlocksSorted = true; // the chunks follow each other from 0 without a gap (feature 484)
}

CISZFile::~CISZFile()
{
    Close(NULL, NULL);
}

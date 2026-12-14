// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salunshrink.h
//
// The decoder of ZIP method 1 ("Shrink", PKZIP 1.x's dynamic LZW) with its bounds (feature 480).
// Header-only; for the ZIP plug-in (unshrink.cpp) and saltests. Contract:
// specs/480-zip-unshrink-bounds/contracts/salunshrink.md.
//
// The plug-in used Info-ZIP UnZip 5.20's unshrink.c 1.21 (Greg Roelofs, 1995) unchanged: it trusted the
// stream. An escape could raise the code size past 13 bits (codes outside the tables, a short code read as
// a negative index), a loop in the code tree made the chain walk write below its stack and out of the
// plug-in's 64 KiB work block, and a full dictionary made the free-code search run past the parent table
// and write where it stopped. This decoder keeps 5.20's algorithm for every valid stream - the same output
// byte for byte - and refuses what Info-ZIP 6.0 refuses: a code size above 13, a code outside the tables, a
// chain longer than the stack, a chain through a free (cleared) node, and a new code when no slot is free.
//
// What stays 5.20's (valid streams depend on it, or may): a partial clear clears every leaf in 257..8191
// (6.0 stops at the last code used); an escape followed by a value other than 1 or 2 is ignored; any free
// code is read as KwKwK (the previous string plus its first byte); a trailing partial code is decoded when
// at least one byte was read for it (the CRC check decides).
//
// Derived from unshrink.c version 1.21 (23 Nov 95) of Info-ZIP UnZip 5.20: Copyright 1994, 1995 Greg
// Roelofs; see the copying terms of UnZip 5.20 or later (doc/third_party.txt, "Info-ZIP").
//
//*****************************************************************************

const int SAL_UNSHRINK_MAX_BITS = 13;
const int SAL_UNSHRINK_HSIZE = 1 << SAL_UNSHRINK_MAX_BITS; // 8192 codes
const int SAL_UNSHRINK_EOF = -1;                           // readByte: no more data in the member
const int SAL_UNSHRINK_READ_ERROR = -2;                    // readByte: reading failed

// The work area: 32 KiB, placed in the plug-in's 64 KiB slide window. The decoder initialises it.
struct SalUnshrinkTables
{
    unsigned short parent[SAL_UNSHRINK_HSIZE]; // the parent code; SAL_UNSHRINK_FREE = unused or cleared
    unsigned char value[SAL_UNSHRINK_HSIZE];   // the last byte of the code's string
    unsigned char stack[SAL_UNSHRINK_HSIZE];   // the string being built, backwards
};

enum SalUnshrinkResult
{
    SAL_UNSHRINK_OK = 0,
    SAL_UNSHRINK_INPUT_ERROR,   // readByte returned SAL_UNSHRINK_READ_ERROR
    SAL_UNSHRINK_OUTPUT_ERROR,  // writeByte returned false
    SAL_UNSHRINK_BAD_CODESIZE,  // an escape 256,1 raised the code size above 13 bits
    SAL_UNSHRINK_BAD_CODE,      // a code outside the tables (cannot be read once the code size is capped)
    SAL_UNSHRINK_BAD_CHAIN,     // a chain longer than the stack: a loop in the code tree
    SAL_UNSHRINK_BAD_FREE_NODE, // a chain through a free (cleared) node: an orphan, or no previous string
    SAL_UNSHRINK_BAD_FULL,      // a new code is needed and no slot is free
};

inline bool SalUnshrinkIsBadData(SalUnshrinkResult r)
{
    return r >= SAL_UNSHRINK_BAD_CODESIZE && r <= SAL_UNSHRINK_BAD_FULL;
}

namespace SalUnshrinkDetail
{
    const unsigned BOGUSCODE = 256;                        // the escape; also the "root" parent of 0..255
    const unsigned CODE_MASK = SAL_UNSHRINK_HSIZE - 1;     // 0x1fff
    const unsigned short FREE = SAL_UNSHRINK_HSIZE;        // 0x2000
    const unsigned short HAS_CHILD = SAL_UNSHRINK_HSIZE << 1; // 0x4000, only inside PartialClear

    // Clears every node without children (Info-ZIP 5.20's partial_clear, the whole range 257..8191).
    inline void PartialClear(unsigned short* parent)
    {
        for (unsigned code = BOGUSCODE + 1; code < (unsigned)SAL_UNSHRINK_HSIZE; ++code)
        {
            unsigned cparent = parent[code] & CODE_MASK;
            if (cparent > BOGUSCODE)
                parent[cparent] |= HAS_CHILD;
        }
        for (unsigned code = BOGUSCODE + 1; code < (unsigned)SAL_UNSHRINK_HSIZE; ++code)
        {
            if (parent[code] & HAS_CHILD)
                parent[code] &= (unsigned short)(~HAS_CHILD & 0xFFFF);
            else
                parent[code] = FREE;
        }
    }

    // The bit reader of 5.20's READBITS: least significant bit first; refilled byte by byte while at most
    // 24 bits are held; 'done' when the refill was needed and got no byte at all.
    template <class ReadByte>
    struct BitReader
    {
        ReadByte& readByte;
        unsigned long long buf = 0;
        int count = 0;
        bool eof = false;

        explicit BitReader(ReadByte& r) : readByte(r) {}

        // false = input error
        bool Read(int nbits, unsigned* code, bool* done)
        {
            *done = false;
            if (nbits > count)
            {
                *done = true;
                while (count <= 24 && !eof)
                {
                    int b = readByte();
                    if (b == SAL_UNSHRINK_READ_ERROR)
                        return false;
                    if (b < 0)
                    {
                        eof = true;
                        break;
                    }
                    buf |= (unsigned long long)(b & 0xFF) << (count < 0 ? 0 : count);
                    count = (count < 0 ? 0 : count) + 8;
                    *done = false;
                }
            }
            *code = (unsigned)(buf & ((1u << nbits) - 1));
            buf >>= nbits;
            count -= nbits;
            return true;
        }
    };
} // namespace SalUnshrinkDetail

// Decodes one Shrink stream. readByte() returns 0..255, SAL_UNSHRINK_EOF or SAL_UNSHRINK_READ_ERROR;
// writeByte(unsigned char) returns false to stop. Touches only *t (and what the callbacks do).
template <class ReadByte, class WriteByte>
SalUnshrinkResult SalUnshrink(SalUnshrinkTables* t, ReadByte readByte, WriteByte writeByte)
{
    using namespace SalUnshrinkDetail;
    const int HSIZE = SAL_UNSHRINK_HSIZE;
    unsigned short* parent = t->parent;
    unsigned char* value = t->value;
    unsigned char* stack = t->stack;

    for (unsigned code = 0; code < BOGUSCODE; ++code)
    {
        value[code] = (unsigned char)code;
        parent[code] = BOGUSCODE;
    }
    value[BOGUSCODE] = 0;
    parent[BOGUSCODE] = BOGUSCODE; // never a string; 5.20 left it uninitialised
    for (unsigned code = BOGUSCODE + 1; code < (unsigned)HSIZE; ++code)
    {
        value[code] = 0;
        parent[code] = FREE;
    }

    BitReader<ReadByte> bits(readByte);
    int codesize = 9;
    unsigned lastfreecode = BOGUSCODE;
    unsigned oldcode, code;
    bool done;

    // the first code is a literal, read without escape handling (as 5.20)
    if (!bits.Read(codesize, &oldcode, &done))
        return SAL_UNSHRINK_INPUT_ERROR;
    if (done)
        return SAL_UNSHRINK_OK;
    if (!writeByte((unsigned char)(oldcode & 0xFF))) // 5.20 wrote the low byte of a code above 255 too
        return SAL_UNSHRINK_OUTPUT_ERROR;

    for (;;)
    {
        if (!bits.Read(codesize, &code, &done))
            return SAL_UNSHRINK_INPUT_ERROR;
        if (done)
            break;
        if (code == BOGUSCODE)
        {
            if (!bits.Read(codesize, &code, &done))
                return SAL_UNSHRINK_INPUT_ERROR;
            if (done)
                break; // an escape at the end: 5.20 ended here too
            if (code == 1)
            {
                if (codesize >= SAL_UNSHRINK_MAX_BITS)
                    return SAL_UNSHRINK_BAD_CODESIZE;
                ++codesize;
            }
            else if (code == 2)
            {
                PartialClear(parent);
                lastfreecode = BOGUSCODE; // the free-node search starts again
            }
            continue; // any other value is ignored (5.20, 6.0)
        }
        if (code >= (unsigned)HSIZE)
            return SAL_UNSHRINK_BAD_CODE;

        // translate the code: walk from the leaf to the root, filling the stack backwards
        int n = HSIZE - 1; // the next stack slot to fill
        unsigned cur = code;
        bool kwkwk = parent[code] == FREE;
        if (kwkwk)
        {
            --n; // the last byte is the first byte of the previous string, set below
            cur = oldcode;
        }
        while (cur != BOGUSCODE)
        {
            if (n < 0)
                return SAL_UNSHRINK_BAD_CHAIN;
            if (cur >= (unsigned)HSIZE)
                return SAL_UNSHRINK_BAD_CODE;
            if (parent[cur] == FREE)
                return SAL_UNSHRINK_BAD_FREE_NODE;
            stack[n--] = value[cur];
            cur = parent[cur] & CODE_MASK;
        }
        int first = n + 1;
        if (first > HSIZE - 1 || (kwkwk && first > HSIZE - 2))
            return SAL_UNSHRINK_BAD_FREE_NODE; // no previous string (a KwKwK of the escape code)
        if (kwkwk)
            stack[HSIZE - 1] = stack[first];

        for (int i = first; i < HSIZE; ++i)
            if (!writeByte(stack[i]))
                return SAL_UNSHRINK_OUTPUT_ERROR;

        // add the new leaf (the first byte of this string) as a child of the previous code
        unsigned freecode = lastfreecode + 1;
        while (freecode < (unsigned)HSIZE && parent[freecode] != FREE)
            ++freecode;
        if (freecode >= (unsigned)HSIZE)
            return SAL_UNSHRINK_BAD_FULL;
        lastfreecode = freecode;
        value[freecode] = stack[first];
        parent[freecode] = (unsigned short)oldcode;
        oldcode = code;
    }
    return SAL_UNSHRINK_OK;
}

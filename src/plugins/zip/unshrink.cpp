﻿// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <crtdbg.h>
#include <ostream>
#include <commctrl.h>

#include "spl_base.h"
#include "dbg.h"

#include "config.h"
#include "inflate.h"
#include "zip.rh2"
#include "unshrink.h"

#include "../../common/salunshrink.h" // feature 480: the bounded Shrink decoder

/*---------------------------------------------------------------------------

  Shrinking (ZIP method 1, PKZIP 1.x) is a dynamic LZW algorithm with code sizes of up to 13 bits; code
  256 is an escape: 256,1 raises the code size, 256,2 clears the leaf nodes of the code tree.

  The decoder was Info-ZIP UnZip 5.20's unshrink.c version 1.21 (23 Nov 95, Copyright 1994, 1995 Greg
  Roelofs; see the copying terms of UnZip 5.20 or later), modified by Lukas in February 2000. It trusted
  the stream and wrote outside its tables for a crafted one; since feature 480 it is SalUnshrink in
  src/common/salunshrink.h (the same algorithm with Info-ZIP 6.0's refusals). This file connects it to the
  plug-in's input and output managers.

  ---------------------------------------------------------------------------*/

// this function replaces the NEXTBYTE macro
static __forceinline int NextByte2(CDecompressionObject* decompress)
{
    if (decompress->CompBytesLeft == 0)
        return EOF;
    decompress->CompBytesLeft--;
    if (decompress->Input->BytesLeft)
    {
        decompress->Input->BytesLeft--;
        return *decompress->Input->NextByte++;
    }
    else
    {
        decompress->Input->Refill(decompress);
        if (decompress->Input->Error)
            return EOF;
        decompress->Input->BytesLeft--;
        return *decompress->Input->NextByte++;
    }
}

// Returns 0 = done, 1 = input error (decompress->Input->Error says which), 2 = the output's Flush failed,
// 3 = the stream is not a valid Shrink stream (refused before anything outside the tables was touched).
int Unshrink(CDecompressionObject* decompress)
{
    // the tables (32 KiB) live in the 64 KiB slide window, the output goes to OutBuf
    static_assert(sizeof(SalUnshrinkTables) <= 64 * 1024, "the Shrink tables must fit the slide window (SLIDE_WINDOW_SIZE)");
    SalUnshrinkTables* tables = (SalUnshrinkTables*)decompress->Output->SlideWin;
    unsigned outbufsiz = decompress->Output->BufSize;
    uch* outptr = decompress->Output->OutBuf;
    unsigned outcnt = 0;

    decompress->Input->BitCount2 = 0;
    decompress->Input->BitBuf = 0;

    SalUnshrinkResult r = SalUnshrink(
        tables,
        [decompress]() -> int
        {
            int b = NextByte2(decompress);
            if (b == EOF)
                return decompress->Input->Error ? SAL_UNSHRINK_READ_ERROR : SAL_UNSHRINK_EOF;
            return b;
        },
        [&](unsigned char b) -> bool
        {
            *outptr++ = b;
            if (++outcnt == outbufsiz)
            {
                if (decompress->Output->Flush(outcnt, decompress))
                {
                    TRACE_E("Unshrink: flush returned error");
                    return false;
                }
                outptr = decompress->Output->OutBuf;
                outcnt = 0;
            }
            return true;
        });

    switch (r)
    {
    case SAL_UNSHRINK_OK:
        break;
    case SAL_UNSHRINK_INPUT_ERROR:
        return 1;
    case SAL_UNSHRINK_OUTPUT_ERROR:
        return 2;
    default:
        TRACE_E("Unshrink: the stream is not a valid Shrink stream (" << (int)r << ")");
        return 3;
    }

    if (outcnt > 0 && decompress->Output->Flush(outcnt, decompress))
    {
        TRACE_E("Unshrink: flush returned error");
        return 2;
    }
    return 0;
}

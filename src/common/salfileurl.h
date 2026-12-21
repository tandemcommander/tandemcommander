// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salfileurl.h
//
// Feature 520: a file:// address typed or pasted into the program is UTF-8 text; a browser or
// File Explorer writes a letter outside ASCII either as itself or %-escaped, and the escapes of
// a browser (RFC 8089, what Firefox and Chrome copy) are the bytes of its UTF-8 form
// ("%E4%B8%AD" = U+4E2D). PathCreateFromUrlW reads every %XX as one character (U+00E4 ...), so
// before it runs, every run of escapes of bytes 0x80..0xFF that forms valid UTF-8 is replaced
// by those bytes - the letters themselves. Every other escape is kept for PathCreateFromUrlW:
// an ASCII one (%20, %23 '#', %25 '%', %2F '/') keeps its meaning there, and a byte that is not
// part of valid UTF-8 ("%E1" - what UrlCreateFromPathW writes for U+00E1) stays one character.
//
// SalDecodeUtf8EscapesAlloc returns a malloc'd copy of 'url' (never longer than it) with those
// runs decoded, NULL for NULL or when there is no memory.

#include <stdlib.h>
#include <string.h>

inline int SalFileUrlHexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// the byte of the escape at s ("%XX"), or -1 when s is no escape
inline int SalFileUrlEscapeAt(const char* s)
{
    if (s[0] != '%')
        return -1;
    int h = SalFileUrlHexValue(s[1]);
    if (h < 0)
        return -1;
    int l = SalFileUrlHexValue(s[2]);
    if (l < 0)
        return -1;
    return h * 16 + l;
}

// the length of the valid UTF-8 sequence that starts at b[0] (n bytes available), 0 when none:
// no overlong form, no encoded surrogate, nothing above U+10FFFF (strict, as MB_ERR_INVALID_CHARS)
inline int SalFileUrlUtf8SeqLen(const unsigned char* b, int n)
{
    if (n <= 0)
        return 0;
    unsigned char c = b[0];
    int len;
    unsigned char lo = 0x80, hi = 0xBF; // range of the second byte
    if (c >= 0xC2 && c <= 0xDF)
        len = 2;
    else if (c >= 0xE0 && c <= 0xEF)
    {
        len = 3;
        if (c == 0xE0)
            lo = 0xA0;
        else if (c == 0xED)
            hi = 0x9F;
    }
    else if (c >= 0xF0 && c <= 0xF4)
    {
        len = 4;
        if (c == 0xF0)
            lo = 0x90;
        else if (c == 0xF4)
            hi = 0x8F;
    }
    else
        return 0;
    if (n < len || b[1] < lo || b[1] > hi)
        return 0;
    for (int i = 2; i < len; i++)
        if (b[i] < 0x80 || b[i] > 0xBF)
            return 0;
    return len;
}

inline char* SalDecodeUtf8EscapesAlloc(const char* url)
{
    if (url == NULL)
        return NULL;
    size_t len = strlen(url);
    char* out = (char*)malloc(len + 1);
    if (out == NULL)
        return NULL;
    size_t o = 0;
    size_t i = 0;
    while (i < len)
    {
        int v = (i + 2 < len) ? SalFileUrlEscapeAt(url + i) : -1;
        if (v < 0x80)
        {
            out[o++] = url[i++];
            continue;
        }
        // a run of escapes of high bytes (at most 4 needed for one sequence)
        unsigned char run[4];
        int n = 0;
        size_t j = i;
        while (n < 4 && j + 2 < len)
        {
            int b = SalFileUrlEscapeAt(url + j);
            if (b < 0x80)
                break;
            run[n++] = (unsigned char)b;
            j += 3;
        }
        int seq = SalFileUrlUtf8SeqLen(run, n);
        if (seq > 0)
        {
            memcpy(out + o, run, seq);
            o += seq;
            i += 3 * (size_t)seq;
        }
        else
        { // not UTF-8: this escape stays as it is
            memcpy(out + o, url + i, 3);
            o += 3;
            i += 3;
        }
    }
    out[o] = 0;
    return out;
}

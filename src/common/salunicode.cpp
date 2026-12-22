// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>

#include "salunicode.h"

//*****************************************************************************
//
// WTF-8 fallback codec (feature 066)
//
// Windows file names are arbitrary 16-bit unit sequences and may contain
// unpaired surrogates, which strict UTF-8 cannot represent - the strict
// WinAPI conversions below fail for them, and before feature 066 that
// failure cost the file its operational identity (the enumeration fallback
// substituted U+FFFD, so delete/copy/move targeted a name that does not
// exist). The fallbacks here extend the pair to WTF-8: each unpaired
// surrogate U+D800..U+DFFF travels as its 3-byte sequence ED A0 80..ED BF BF.
// For valid Unicode input the output stays byte-identical to strict UTF-8
// (the WinAPI fast path runs first and the encoder mirrors it), and the
// decoder keeps rejecting every OTHER malformed input - the feature-004/063
// "valid UTF-8, else ANSI" heuristics depend on that failure. Binding
// contract: specs/066-fix-surrogate-filenames/contracts/name-encoding-wtf8.md
//

// TRUE when the string contains a surrogate unit without its valid partner
// (the only input the strict W->UTF-8 conversion can reject)
static BOOL SalWHasLoneSurrogate(const WCHAR* s, int len)
{
    for (int i = 0; len < 0 ? s[i] != 0 : i < len; i++)
    {
        WCHAR c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF)
        {
            // len < 0: s[i] != 0, so s[i + 1] is readable (worst case the terminator)
            WCHAR next = (len < 0 || i + 1 < len) ? s[i + 1] : 0;
            if (next >= 0xDC00 && next <= 0xDFFF)
                i++; // valid pair, encoded as one 4-byte sequence
            else
                return TRUE;
        }
        else if (c >= 0xDC00 && c <= 0xDFFF)
            return TRUE;
    }
    return FALSE;
}

// encodes exactly 'units' UTF-16 units as WTF-8; returns the byte count, or
// -1 when 'buf' is too small (buf == NULL just measures)
static int SalWToWtf8Units(const WCHAR* src, int units, char* buf, int bufSize)
{
    int out = 0;
    for (int i = 0; i < units; i++)
    {
        DWORD cp = src[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < units &&
            src[i + 1] >= 0xDC00 && src[i + 1] <= 0xDFFF)
        { // valid pair -> one supplementary code point (identical to UTF-8)
            cp = 0x10000 + ((cp - 0xD800) << 10) + (src[i + 1] - 0xDC00);
            i++;
        }
        int seq = cp < 0x80 ? 1 : cp < 0x800 ? 2
                              : cp < 0x10000 ? 3 // BMP incl. a LONE surrogate (the WTF-8 extension)
                                             : 4;
        if (buf != NULL)
        {
            if (out + seq > bufSize)
                return -1;
            switch (seq)
            {
            case 1:
                buf[out] = (char)cp;
                break;
            case 2:
                buf[out] = (char)(0xC0 | (cp >> 6));
                buf[out + 1] = (char)(0x80 | (cp & 0x3F));
                break;
            case 3:
                buf[out] = (char)(0xE0 | (cp >> 12));
                buf[out + 1] = (char)(0x80 | ((cp >> 6) & 0x3F));
                buf[out + 2] = (char)(0x80 | (cp & 0x3F));
                break;
            case 4:
                buf[out] = (char)(0xF0 | (cp >> 18));
                buf[out + 1] = (char)(0x80 | ((cp >> 12) & 0x3F));
                buf[out + 2] = (char)(0x80 | ((cp >> 6) & 0x3F));
                buf[out + 3] = (char)(0x80 | (cp & 0x3F));
                break;
            }
        }
        out += seq;
    }
    return out;
}

// WTF-8 encoding fallback with SalWToU8's exact call semantics (terminator
// counting, too-small-buffer -> empty string + 0)
static int SalWToU8Wtf8(const WCHAR* src, int srcLen, char* buf, int bufSize)
{
    int units = srcLen < 0 ? (int)wcslen(src) + 1 : srcLen; // -1: convert the terminator too (WinAPI parity)
    if (buf == NULL)
    {
        int needed = SalWToWtf8Units(src, units, NULL, 0);
        return srcLen < 0 ? needed : needed + 1; // count includes the terminator (WinAPI/SalWToU8 parity)
    }
    int written = SalWToWtf8Units(src, units, buf, bufSize);
    if (written < 0)
    {
        if (bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    if (srcLen >= 0)
    {
        if (written >= bufSize)
        {
            buf[0] = 0;
            return 0;
        }
        buf[written] = 0;
        written++;
    }
    return written;
}

// decodes 'bytes' bytes of WTF-8 (strict UTF-8 whose 3-byte sequences may
// additionally decode to a lone surrogate); returns the unit count, -1 on
// any other malformed input, -2 when 'buf' is too small
static int SalWtf8ToWBytes(const char* src, int bytes, WCHAR* buf, int bufSize)
{
    const unsigned char* s = (const unsigned char*)src;
    int out = 0;
    int i = 0;
    while (i < bytes)
    {
        DWORD cp;
        int seq;
        unsigned char b = s[i];
        if (b < 0x80)
        {
            cp = b;
            seq = 1;
        }
        else if (b >= 0xC2 && b <= 0xDF)
        {
            cp = b & 0x1F;
            seq = 2;
        }
        else if (b >= 0xE0 && b <= 0xEF)
        {
            cp = b & 0x0F;
            seq = 3;
        }
        else if (b >= 0xF0 && b <= 0xF4)
        {
            cp = b & 0x07;
            seq = 4;
        }
        else
            return -1; // stray continuation, overlong C0/C1, or F5..FF
        if (i + seq > bytes)
            return -1; // truncated sequence
        for (int k = 1; k < seq; k++)
        {
            unsigned char c = s[i + k];
            if (c < 0x80 || c > 0xBF)
                return -1;
            cp = (cp << 6) | (c & 0x3F);
        }
        // minimality and range checks match strict UTF-8; the ONLY extension
        // is that a 3-byte sequence may decode to a surrogate (WTF-8)
        if ((seq == 2 && cp < 0x80) ||
            (seq == 3 && cp < 0x800) ||
            (seq == 4 && (cp < 0x10000 || cp > 0x10FFFF)))
            return -1;
        if (cp >= 0x10000)
        {
            if (buf != NULL)
            {
                if (out + 2 > bufSize)
                    return -2;
                buf[out] = (WCHAR)(0xD800 + ((cp - 0x10000) >> 10));
                buf[out + 1] = (WCHAR)(0xDC00 + ((cp - 0x10000) & 0x3FF));
            }
            out += 2;
        }
        else
        {
            if (buf != NULL)
            {
                if (out + 1 > bufSize)
                    return -2;
                buf[out] = (WCHAR)cp;
            }
            out++;
        }
        i += seq;
    }
    return out;
}

// WTF-8 decoding fallback with SalU8ToW's exact call semantics; malformed
// non-WTF-8 input keeps failing (returns 0) - callers' ANSI heuristics rely on it
static int SalU8ToWWtf8(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    int bytes = srcLen < 0 ? (int)strlen(src) + 1 : srcLen; // -1: decode the terminator too (WinAPI parity)
    int res = SalWtf8ToWBytes(src, bytes, buf, buf == NULL ? 0 : bufSize);
    if (res < 0)
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    if (srcLen >= 0)
    {
        if (buf != NULL)
        {
            if (res >= bufSize)
            {
                buf[0] = 0;
                return 0;
            }
            buf[res] = 0;
        }
        res++;
    }
    return res;
}

//*****************************************************************************
//
// SalU8ToW
//

int SalU8ToW(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    if (src == NULL)
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    int res = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, srcLen,
                                  buf, buf == NULL ? 0 : bufSize);
    if (res == 0 && srcLen != 0)
    {
        // strict UTF-8 refused: accept WTF-8 (feature 066) - lone-surrogate
        // sequences decode to their unit, every other malformed input still
        // fails here exactly as before
        return SalU8ToWWtf8(src, srcLen, buf, bufSize);
    }
    if (res > 0 && srcLen >= 0)
    {
        // input was not null-terminated: report/write the terminator ourselves
        if (buf != NULL)
        {
            if (res >= bufSize)
            {
                buf[0] = 0;
                return 0;
            }
            buf[res] = 0;
        }
        res++;
    }
    if (res == 0 && buf != NULL && bufSize > 0)
        buf[0] = 0;
    return res;
}

//*****************************************************************************
//
// SalWToU8
//

int SalWToU8(const WCHAR* src, int srcLen, char* buf, int bufSize)
{
    if (src == NULL)
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    int res = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, srcLen,
                                  buf, buf == NULL ? 0 : bufSize, NULL, NULL);
    if (res == 0 && SalWHasLoneSurrogate(src, srcLen))
    {
        // strict UTF-8 cannot carry an unpaired surrogate: encode as WTF-8
        // (feature 066) so every on-disk name round-trips losslessly
        return SalWToU8Wtf8(src, srcLen, buf, bufSize);
    }
    if (res > 0 && srcLen >= 0)
    {
        if (buf != NULL)
        {
            if (res >= bufSize)
            {
                buf[0] = 0;
                return 0;
            }
            buf[res] = 0;
        }
        res++;
    }
    if (res == 0 && buf != NULL && bufSize > 0)
        buf[0] = 0;
    return res;
}

//*****************************************************************************
//
// SalU8ToWAlloc / SalWToU8Alloc
//

WCHAR* SalU8ToWAlloc(const char* src, int srcLen)
{
    int size = SalU8ToW(src, srcLen, NULL, 0);
    if (size == 0)
        return NULL;
    WCHAR* buf = (WCHAR*)malloc(size * sizeof(WCHAR));
    if (buf == NULL)
        return NULL;
    if (SalU8ToW(src, srcLen, buf, size) == 0)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

char* SalWToU8Alloc(const WCHAR* src, int srcLen)
{
    int size = SalWToU8(src, srcLen, NULL, 0);
    if (size == 0)
        return NULL;
    char* buf = (char*)malloc(size);
    if (buf == NULL)
        return NULL;
    if (SalWToU8(src, srcLen, buf, size) == 0)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

//*****************************************************************************
//
// SalLegacyToU8Alloc
//

char* SalLegacyToU8Alloc(const char* src, int maxBytes)
{
    if (src == NULL)
        return NULL;

    char* u8;
    if (SalU8ToW(src, -1, NULL, 0) > 0) // WTF-8-aware probe (feature 066)
    {                                   // already valid UTF-8/WTF-8 (ASCII included) - keep the bytes unchanged
        int len = (int)strlen(src);
        u8 = (char*)malloc(len + 1);
        if (u8 == NULL)
            return NULL;
        memcpy(u8, src, len + 1);
    }
    else
    { // transitional tolerance: a not-yet-migrated producer passed ANSI bytes
        // (the same heuristic the registry facade applies on write, see
        // SalRegSetValueExW8); feature 464: under the UTF-8 code page such bytes
        // are legacy code-page text, never U+FFFD (SalAcpToWDisplay)
        int wlen = SalAcpToWDisplay(src, -1, NULL, 0);
        if (wlen <= 0)
            return NULL;
        WCHAR* w = (WCHAR*)malloc(wlen * sizeof(WCHAR));
        if (w == NULL)
            return NULL;
        if (SalAcpToWDisplay(src, -1, w, wlen) == 0)
            w[0] = 0;
        u8 = SalWToU8Alloc(w, -1);
        free(w);
        if (u8 == NULL)
            return NULL;
    }

    if (maxBytes >= 0 && (int)strlen(u8) > maxBytes)
    { // clamp only at a UTF-8 sequence boundary so the result stays valid UTF-8
        int cut = maxBytes;
        while (cut > 0 && (u8[cut] & 0xC0) == 0x80)
            cut--;
        u8[cut] = 0;
    }
    return u8;
}

char* SalU8ToCodePageTextAlloc(const char* text, UINT acp)
{
    if (text == NULL)
        return NULL;
    const char* s = text;
    while (*s != 0 && (unsigned char)*s < 0x80)
        s++;
    if (*s == 0)
        return NULL; // ASCII
    WCHAR* w = SalU8ToWAlloc(text);
    if (w == NULL)
        return NULL;
    int size = WideCharToMultiByte(acp, 0, w, -1, NULL, 0, NULL, NULL);
    char* out = size > 0 ? (char*)malloc(size) : NULL;
    if (out != NULL && WideCharToMultiByte(acp, 0, w, -1, out, size, NULL, NULL) == 0)
    {
        free(out);
        out = NULL;
    }
    free(w);
    return out;
}

WCHAR* SalLegacyToWAlloc(const char* src)
{
    return SalTextToWDisplayAlloc(src); // strict UTF-8 first, else SalAcpToWDisplay
}

int SalLegacyToW(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    return SalTextToWDisplay(src, srcLen, buf, bufSize);
}

//*****************************************************************************
//
// SalWToACPLossless
//

BOOL SalWToACPLossless(const WCHAR* src, int srcLen, char* buf, int bufSize)
{
    if (src == NULL || buf == NULL || bufSize <= 0)
        return FALSE;
    BOOL usedDefault = FALSE;
    int res = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, src, srcLen,
                                  buf, bufSize, NULL, &usedDefault);
    if (res == 0 || usedDefault)
    {
        buf[0] = 0;
        return FALSE;
    }
    if (srcLen >= 0)
    {
        if (res >= bufSize)
        {
            buf[0] = 0;
            return FALSE;
        }
        buf[res] = 0;
    }
    return TRUE;
}

//*****************************************************************************
//
// SalNormalizeNFC
//

int SalNormalizeNFC(const WCHAR* src, int srcLen, WCHAR* buf, int bufSize)
{
    if (src == NULL)
        return 0;
    if (buf == NULL)
    {
        int est = NormalizeString(NormalizationC, src, srcLen, NULL, 0);
        if (est <= 0)
            return 0;
        if (srcLen >= 0)
            est++; // room for the terminator we add ourselves
        return est;
    }
    int res = NormalizeString(NormalizationC, src, srcLen, buf, bufSize);
    if (res <= 0)
    {
        if (bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    if (srcLen >= 0)
    {
        if (res >= bufSize)
        {
            buf[0] = 0;
            return 0;
        }
        buf[res] = 0;
        res++;
    }
    return res;
}

WCHAR* SalNormalizeNFCAlloc(const WCHAR* src, int srcLen)
{
    if (src == NULL)
        return 0;
    int size = SalNormalizeNFC(src, srcLen, NULL, 0);
    if (size <= 0)
        return NULL;
    for (;;)
    {
        WCHAR* buf = (WCHAR*)malloc(size * sizeof(WCHAR));
        if (buf == NULL)
            return NULL;
        int res = NormalizeString(NormalizationC, src, srcLen, buf, size);
        if (res > 0)
        {
            if (srcLen >= 0)
            {
                if (res >= size)
                {
                    free(buf);
                    size = res + 1;
                    continue;
                }
                buf[res] = 0;
            }
            return buf;
        }
        free(buf);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            return NULL;
        size = -res; // NormalizeString returns the needed size negated
        if (srcLen >= 0)
            size++;
    }
}

//*****************************************************************************
//
// SalIsASCII
//

BOOL SalIsASCII(const char* s, int len)
{
    if (s == NULL)
        return TRUE;
    if (len < 0)
    {
        for (; *s != 0; s++)
            if ((unsigned char)*s >= 0x80)
                return FALSE;
    }
    else
    {
        for (int i = 0; i < len; i++)
            if ((unsigned char)s[i] >= 0x80)
                return FALSE;
    }
    return TRUE;
}

//*****************************************************************************
//
// SalU8Next / SalU8CharCount
//

const char* SalU8Next(const char* s)
{
    if (*s != 0)
    {
        s++;
        while ((*s & 0xC0) == 0x80) // skip continuation bytes
            s++;
    }
    return s;
}

int SalU8ToACP(const char* u8, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    if (u8 == NULL)
        return 0;
    WCHAR* w = SalU8ToWAlloc(u8);
    if (w == NULL)
    { // not valid UTF-8: it already is legacy text, hand it over unchanged
        lstrcpynA(buf, u8, bufSize);
        return (int)strlen(buf) + 1;
    }
    int written = WideCharToMultiByte(CP_ACP, 0, w, -1, buf, bufSize, NULL, NULL);
    free(w);
    if (written == 0)
        buf[0] = 0;
    return written;
}

int SalU8ToOEM(const char* u8, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    if (u8 == NULL)
        return 0;
    WCHAR* w = SalU8ToWAlloc(u8);
    if (w == NULL)
        return 0; // not valid UTF-8 (or WTF-8): the caller keeps the legacy path
    BOOL usedDefault = FALSE;
    // WC_NO_BEST_FIT_CHARS, or the promise above is false: without it the API
    // silently transliterates (z-caron -> z) and leaves usedDefault FALSE, so
    // the archiver would be handed a plausible but DIFFERENT name.
    //
    // Both arguments are passed unconditionally, including when Windows' "Use
    // Unicode UTF-8 worldwide" setting makes the OEM code page CP_UTF8.  MSDN
    // says CP_UTF8 rejects them; measured on Windows 11 (26200) it does not,
    // and it sets usedDefault for an unpaired surrogate - which UTF-8 cannot
    // express either.  That is the ONLY detector for a feature-066 name here,
    // and without it such a file is silently left out of the archive.
    int written = WideCharToMultiByte(CP_OEMCP, WC_NO_BEST_FIT_CHARS, w, -1, buf, bufSize,
                                      NULL, &usedDefault);
    free(w);
    if (written == 0 || usedDefault)
    { // the archiver would be given a name that does not exist on disk
        buf[0] = 0;
        return 0;
    }
    return written;
}

int SalOEMToU8(const char* oem, char* u8Buf, int u8BufSize)
{
    if (u8Buf == NULL || u8BufSize <= 0)
        return 0;
    u8Buf[0] = 0;
    if (oem == NULL)
        return 0;
    int wchars = MultiByteToWideChar(CP_OEMCP, 0, oem, -1, NULL, 0);
    if (wchars <= 0)
        return 0;
    WCHAR* w = (WCHAR*)malloc(wchars * sizeof(WCHAR));
    if (w == NULL)
        return 0;
    int ret = 0;
    if (MultiByteToWideChar(CP_OEMCP, 0, oem, -1, w, wchars) > 0)
        ret = SalWToU8(w, -1, u8Buf, u8BufSize);
    free(w);
    if (ret == 0)
        u8Buf[0] = 0;
    return ret;
}

void SalU8TrimIncompleteTail(char* buf)
{
    if (buf == NULL)
        return;
    int len = (int)strlen(buf);
    int i = len;
    while (i > 0 && ((unsigned char)buf[i - 1] & 0xC0) == 0x80)
        i--; // walk back over the continuation bytes
    if (i > 0)
    {
        unsigned char lead = (unsigned char)buf[i - 1];
        if (lead >= 0xC0) // a lead byte: check whether its sequence is complete
        {
            int seqLen = lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : 2);
            if (len - (i - 1) < seqLen) // fewer bytes present than promised
                buf[i - 1] = 0;         // the sequence was cut: drop it whole
        }
    }
}

int SalWToU8Truncate(const WCHAR* src, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    if (src == NULL)
        return 0;
    int res = SalWToU8(src, -1, buf, bufSize);
    if (res != 0)
        return res; // fits
    char* full = SalWToU8Alloc(src);
    if (full == NULL)
    {
        buf[0] = 0;
        return 0;
    }
    int len = (int)strlen(full);
    if (len > bufSize - 1)
        len = bufSize - 1;
    memcpy(buf, full, len);
    buf[len] = 0;
    free(full);
    SalU8TrimIncompleteTail(buf); // the cut may have torn the last character
    return (int)strlen(buf) + 1;
}

// feature 251: see salunicode.h
BOOL SalWTextFitsU8(const WCHAR* src, int bufSize)
{
    if (bufSize <= 0)
        return FALSE;
    if (src == NULL || src[0] == 0)
        return TRUE;
    int need = SalWToU8(src, -1, NULL, 0); // bytes with the terminator, WTF-8 for a lone surrogate
    return need > 0 && need <= bufSize;
}

// feature 251: see salunicode.h
BOOL SalU8TextFits(const char* src, int bufSize)
{
    if (bufSize <= 0)
        return FALSE;
    return src == NULL || strlen(src) < (size_t)bufSize;
}

// feature 101: see salunicode.h
BOOL SalU8EllipsizeMiddle(const char* src, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (src == NULL)
        return FALSE;
    int len = (int)strlen(src);
    if (len < bufSize)
    {
        memcpy(buf, src, len + 1);
        return FALSE;
    }
    if (bufSize < 8)
    {
        memcpy(buf, src, bufSize - 1);
        buf[bufSize - 1] = 0;
        SalU8TrimIncompleteTail(buf);
        return TRUE;
    }
    int room = bufSize - 1 - 3; // bytes for the start and the end
    int head = room / 3;        // a third for the start, the rest for the end (the last folders)
    int tail = room - head;
    while (head > 0 && ((unsigned char)src[head] & 0xC0) == 0x80)
        head--; // do not end the start inside a character
    int tailStart = len - tail;
    while (tailStart < len && ((unsigned char)src[tailStart] & 0xC0) == 0x80)
        tailStart++; // do not begin the end inside a character
    memcpy(buf, src, head);
    memcpy(buf + head, "...", 3);
    memcpy(buf + head + 3, src + tailStart, len - tailStart + 1);
    return TRUE;
}

// feature 101: see salunicode.h
int SalU8ToWTruncate(const char* src, WCHAR* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    if (src == NULL)
        return 0;
    WCHAR* full = NULL;
    int units = SalU8ToW(src, -1, NULL, 0); // units + 1; 0 = not WTF-8
    if (units > 0)
    {
        full = (WCHAR*)malloc(units * sizeof(WCHAR));
        if (full != NULL && SalU8ToW(src, -1, full, units) == 0)
            full[0] = 0;
    }
    else // legacy code-page text (the transitional tolerance of SalLegacyToU8Alloc)
    {
        units = SalAcpToWDisplay(src, -1, NULL, 0); // feature 464: legacy bytes under UTF-8
        if (units <= 0)
            return 0;
        full = (WCHAR*)malloc(units * sizeof(WCHAR));
        if (full != NULL && SalAcpToWDisplay(src, -1, full, units) == 0)
            full[0] = 0;
    }
    if (full == NULL)
        return 0; // low memory
    int len = (int)wcslen(full);
    if (len > bufSize - 1)
    {
        len = bufSize - 1;
        if (len > 0 && IS_HIGH_SURROGATE(full[len - 1]) && IS_LOW_SURROGATE(full[len]))
            len--; // the cut would split a surrogate pair: leave the whole character out
    }
    memcpy(buf, full, len * sizeof(WCHAR));
    buf[len] = 0;
    free(full);
    return len + 1;
}

int SalU8OffsetToW(const char* u8, int byteOffset)
{
    if (u8 == NULL)
        return -1;
    int len = (int)strlen(u8);
    if (len > 0 && SalU8ToW(u8, len, NULL, 0) == 0)
        return -1; // not WTF-8
    if (byteOffset <= 0)
        return 0;
    if (byteOffset > len)
        byteOffset = len;
    while (byteOffset > 0 && byteOffset < len && ((unsigned char)u8[byteOffset] & 0xC0) == 0x80)
        byteOffset--; // inside a sequence: back to its lead byte
    if (byteOffset == 0)
        return 0;
    int res = SalU8ToW(u8, byteOffset, NULL, 0); // includes the terminator
    return res > 0 ? res - 1 : -1;
}

WCHAR SalACPCharToW(char c)
{
    WCHAR w[2];
    if (MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, &c, 1, w, 2) != 1)
        return 0;
    return w[0];
}

BOOL SalMnemonicMatchW(const char* text, WCHAR typed)
{
    if (text == NULL || typed == 0)
        return FALSE;
    const char* s = text;
    while (*s != 0)
    {
        if (*s == '&')
        {
            if (*(s + 1) == '&')
            {
                s += 2;
                continue;
            }
            break;
        }
        s++;
    }
    if (*s == 0 || *(s + 1) == 0)
        return FALSE;
    s++; // the mnemonic character
    WCHAR w[4];
    int units = 0;
    unsigned char lead = (unsigned char)*s;
    int seqLen = lead < 0x80 ? 1 : (lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : (lead >= 0xC0 ? 2 : 0)));
    if (seqLen > 0 && (int)strnlen(s, seqLen) == seqLen)
    {
        units = SalU8ToW(s, seqLen, w, 4);
        if (units > 0)
            units--; // the terminator
    }
    if (units == 0) // not UTF-8: a legacy code-page string
    {
        w[0] = SalACPCharToW(*s);
        units = w[0] != 0 ? 1 : 0;
    }
    if (units != 1)
        return FALSE;
    return (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)w[0]) ==
           (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)typed);
}

int SalU8CharCount(const char* s, int len)
{
    if (len < 0)
        len = (int)strlen(s);
    int count = 0;
    int i;
    for (i = 0; i < len; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80)
            count++;
    return count;
}

//*****************************************************************************
//
// helpers: convert a UTF-8 name to its NFC UTF-16 form (transient)
//

static WCHAR* SalU8ToNFCAlloc(const char* u8, int len)
{
    WCHAR* w = SalU8ToWAlloc(u8, len);
    if (w == NULL)
        return NULL;
    WCHAR* nfc = SalNormalizeNFCAlloc(w, -1);
    free(w);
    return nfc;
}

//*****************************************************************************
//
// SalNameEquivalent
//

BOOL SalNameEquivalent(const char* u8a, const char* u8b)
{
    if (u8a == NULL || u8b == NULL)
        return u8a == u8b;
    if (strcmp(u8a, u8b) == 0)
        return TRUE; // identical bytes are always equivalent
    if (SalIsASCII(u8a) && SalIsASCII(u8b))
        return FALSE; // different ASCII bytes cannot be equivalent
    WCHAR* na = SalU8ToNFCAlloc(u8a, -1);
    WCHAR* nb = SalU8ToNFCAlloc(u8b, -1);
    BOOL eq = na != NULL && nb != NULL && wcscmp(na, nb) == 0;
    if (na != NULL)
        free(na);
    if (nb != NULL)
        free(nb);
    return eq;
}

//*****************************************************************************
//
// SalCompareNamesUTF8
//

int SalCompareNamesUTF8(const char* u8a, int aLen, const char* u8b, int bLen, BOOL ignoreCase)
{
    if (u8a == NULL || u8b == NULL)
        return (u8a == NULL) - (u8b == NULL);
    WCHAR* na = SalU8ToNFCAlloc(u8a, aLen);
    WCHAR* nb = SalU8ToNFCAlloc(u8b, bLen);
    int res;
    if (na == NULL || nb == NULL)
    { // unconvertible input: deterministic byte-wise fallback, items must not vanish from sort
        int la = aLen < 0 ? (int)strlen(u8a) : aLen;
        int lb = bLen < 0 ? (int)strlen(u8b) : bLen;
        res = memcmp(u8a, u8b, la < lb ? la : lb);
        if (res == 0)
            res = la - lb;
    }
    else
    {
        res = CompareStringEx(LOCALE_NAME_USER_DEFAULT,
                              ignoreCase ? LINGUISTIC_IGNORECASE : 0,
                              na, -1, nb, -1, NULL, NULL, 0);
        res = res == 0 ? strcmp(u8a, u8b) /* API failure fallback */ : res - CSTR_EQUAL;
    }
    if (na != NULL)
        free(na);
    if (nb != NULL)
        free(nb);
    return res;
}

//*****************************************************************************
//
// SalNameEqualCI
//

BOOL SalNameEqualCI(const char* u8a, int aLen, const char* u8b, int bLen)
{
    if (u8a == NULL || u8b == NULL)
        return u8a == u8b;
    if (SalIsASCII(u8a, aLen) && SalIsASCII(u8b, bLen))
    {
        int la = aLen < 0 ? (int)strlen(u8a) : aLen;
        int lb = bLen < 0 ? (int)strlen(u8b) : bLen;
        if (la != lb)
            return FALSE;
        return _strnicmp(u8a, u8b, la) == 0;
    }
    return SalCompareNamesUTF8(u8a, aLen, u8b, bLen, TRUE) == 0;
}

//*****************************************************************************
//
// SalU8ToWDisplay
//
// Lenient counterpart of SalU8ToW, for display only. MultiByteToWideChar
// without MB_ERR_INVALID_CHARS substitutes U+FFFD for malformed sequences and
// keeps going, which is exactly the degradation a display surface wants: one
// bad byte costs one character, not the whole string.
//

int SalU8ToWDisplay(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    if (src == NULL)
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    // names may be WTF-8 (feature 066): the strict decoder maps a
    // lone-surrogate sequence to its true unit, which paints like Explorer
    // (the font's notdef glyph); only input that is not WTF-8 falls through
    // to the lenient substitution below
    int strict = SalU8ToW(src, srcLen, buf, bufSize);
    if (strict > 0)
        return strict;
    int res = MultiByteToWideChar(CP_UTF8, 0, src, srcLen,
                                  buf, buf == NULL ? 0 : bufSize);
    if (res > 0 && srcLen >= 0)
    {
        // input was not null-terminated: report/write the terminator ourselves
        if (buf != NULL)
        {
            if (res >= bufSize)
            {
                buf[0] = 0;
                return 0;
            }
            buf[res] = 0;
        }
        res++;
    }
    if (res == 0 && buf != NULL && bufSize > 0)
        buf[0] = 0;
    return res;
}

WCHAR* SalU8ToWDisplayAlloc(const char* src, int srcLen)
{
    if (src == NULL)
        return NULL;
    int need = SalU8ToWDisplay(src, srcLen, NULL, 0);
    if (need <= 0)
        return NULL;
    if (srcLen >= 0)
        need++; // room for the terminator we add ourselves
    WCHAR* buf = (WCHAR*)malloc(need * sizeof(WCHAR));
    if (buf == NULL)
        return NULL;
    if (SalU8ToWDisplay(src, srcLen, buf, need) == 0)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

//*****************************************************************************
//
// SalAcpToWDisplay (feature 464), see salunicode.h
//

// length of the valid UTF-8 sequence at p (RFC 3629: no overlong form, no
// surrogate, nothing above U+10FFFF), 0 when the byte does not start one
static int SalU8ValidSeqLen(const unsigned char* p, int remaining)
{
    unsigned char b = p[0];
    if (b < 0x80)
        return 1;
    int len;
    unsigned char lo = 0x80, hi = 0xBF; // range of the second byte
    if (b >= 0xC2 && b <= 0xDF)
        len = 2;
    else if (b >= 0xE0 && b <= 0xEF)
    {
        len = 3;
        if (b == 0xE0)
            lo = 0xA0; // overlong
        else if (b == 0xED)
            hi = 0x9F; // surrogates
    }
    else if (b >= 0xF0 && b <= 0xF4)
    {
        len = 4;
        if (b == 0xF0)
            lo = 0x90; // overlong
        else if (b == 0xF4)
            hi = 0x8F; // above U+10FFFF
    }
    else
        return 0;
    if (remaining < len || p[1] < lo || p[1] > hi)
        return 0;
    for (int i = 2; i < len; i++)
        if ((p[i] & 0xC0) != 0x80)
            return 0;
    return len;
}

// converts one run with 'cp' into buf at *pos (or counts it when buf == NULL);
// a code page that cannot convert it gives U+FFFD per byte; FALSE = no room
static BOOL SalAcpDisplayEmit(UINT cp, const char* p, int n, WCHAR* buf, int bufSize, int* pos)
{
    if (n <= 0)
        return TRUE;
    int got;
    if (buf == NULL)
        got = MultiByteToWideChar(cp, 0, p, n, NULL, 0);
    else
    {
        if (*pos >= bufSize)
            return FALSE;
        got = MultiByteToWideChar(cp, 0, p, n, buf + *pos, bufSize - *pos);
        if (got == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
            return FALSE;
    }
    if (got <= 0) // the code page cannot decode it (not installed, ...)
    {
        if (buf != NULL)
        {
            if (bufSize - *pos < n)
                return FALSE;
            for (int i = 0; i < n; i++)
                buf[*pos + i] = 0xFFFD;
        }
        got = n;
    }
    *pos += got;
    return TRUE;
}

int SalAcpToWDisplayCp(const char* src, int srcLen, UINT acp, UINT legacyCp, WCHAR* buf, int bufSize)
{
    if (src == NULL || (buf != NULL && bufSize <= 0))
    {
        if (buf != NULL && bufSize > 0)
            buf[0] = 0;
        return 0;
    }
    if (bufSize <= 0)
        buf = NULL;
    if (acp != CP_UTF8)
        return MultiByteToWideChar(acp, 0, src, srcLen, buf, buf == NULL ? 0 : bufSize);

    int len = srcLen < 0 ? (int)strlen(src) + 1 : srcLen; // -1: the terminator too
    const unsigned char* s = (const unsigned char*)src;
    int pos = 0;
    int i = 0;
    while (i < len)
    {
        int start = i;
        int seq = SalU8ValidSeqLen(s + i, len - i);
        if (seq > 0) // a run of valid UTF-8
        {
            while (i < len && (seq = SalU8ValidSeqLen(s + i, len - i)) > 0)
                i += seq;
            if (!SalAcpDisplayEmit(CP_UTF8, src + start, i - start, buf, bufSize, &pos))
                return 0;
        }
        else // a run of bytes that are not UTF-8: legacy code-page text
        {
            while (i < len && SalU8ValidSeqLen(s + i, len - i) == 0)
            {
                // a DBCS lead byte keeps its trail byte (which may be ASCII-range)
                if (legacyCp != 0 && i + 1 < len && IsDBCSLeadByteEx(legacyCp, s[i]))
                    i += 2;
                else
                    i++;
            }
            if (!SalAcpDisplayEmit(legacyCp, src + start, i - start, buf, bufSize, &pos))
                return 0;
        }
    }
    return pos;
}

int SalAcpDisplayCharLen(const char* text, int len, int i)
{
    if (text == NULL || i < 0 || i >= len)
        return 0;
    const unsigned char* s = (const unsigned char*)text;
    UINT acp = GetACP();
    UINT cp = acp;
    if (acp == CP_UTF8)
    {
        int seq = SalU8ValidSeqLen(s + i, len - i);
        if (seq > 0)
            return seq;
        cp = SalLegacyAnsiCodePage(); // the legacy run of SalAcpToWDisplayCp
    }
    return i + 1 < len && IsDBCSLeadByteEx(cp, s[i]) ? 2 : 1;
}

UINT SalLegacyAnsiCodePage()
{
    static UINT cached = 0;
    if (cached == 0)
    {
        DWORD cp = 0;
        if (GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                           (LPWSTR)&cp, sizeof(cp) / sizeof(WCHAR)) == 0 ||
            cp == 0 || cp == CP_UTF8 || !IsValidCodePage(cp))
        {
            cp = 1252;
        }
        cached = cp;
    }
    return cached;
}

int SalAcpToWDisplay(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    UINT acp = GetACP();
    return SalAcpToWDisplayCp(src, srcLen, acp, acp == CP_UTF8 ? SalLegacyAnsiCodePage() : 0, buf, bufSize);
}

WCHAR* SalAcpToWDisplayAlloc(const char* src, int srcLen, int* outLen)
{
    if (outLen != NULL)
        *outLen = 0;
    if (src == NULL)
        return NULL;
    if (srcLen < 0)
        srcLen = (int)strlen(src);
    int need = srcLen == 0 ? 0 : SalAcpToWDisplay(src, srcLen, NULL, 0);
    WCHAR* buf = (WCHAR*)malloc((need + 1) * sizeof(WCHAR));
    if (buf == NULL)
        return NULL;
    int got = need == 0 ? 0 : SalAcpToWDisplay(src, srcLen, buf, need);
    if (got < 0 || got > need)
        got = 0;
    buf[got] = 0;
    if (outLen != NULL)
        *outLen = got;
    return buf;
}

WCHAR* SalTextToWDisplayAlloc(const char* src, int srcLen, int* outLen)
{
    if (outLen != NULL)
        *outLen = 0;
    if (src == NULL)
        return NULL;
    if (srcLen < 0)
        srcLen = (int)strlen(src);
    if (srcLen > 0)
    {
        WCHAR* w = SalU8ToWAlloc(src, srcLen); // strict: NULL when not UTF-8 / WTF-8
        if (w != NULL)
        {
            if (outLen != NULL)
                *outLen = (int)wcslen(w);
            return w;
        }
        if (SalU8ToW(src, srcLen, NULL, 0) != 0)
            return NULL; // feature 526: low memory - valid UTF-8 is never read as code-page text
    }
    return SalAcpToWDisplayAlloc(src, srcLen, outLen);
}

int SalTextToWDisplay(const char* src, int srcLen, WCHAR* buf, int bufSize)
{
    if (buf != NULL && bufSize <= 0)
        return 0; // no room even for the terminator (the counting form is buf == NULL)
    int res = SalU8ToW(src, srcLen, buf, bufSize); // strict UTF-8 / WTF-8 first
    if (res != 0 || src == NULL || srcLen == 0)
        return res;
    if (buf != NULL && bufSize > 0 && SalU8ToW(src, srcLen, NULL, 0) != 0)
    {
        buf[0] = 0; // feature 526: UTF-8 that does not fit - never read as code-page text
        return 0;
    }
    // not UTF-8
    int need = SalAcpToWDisplay(src, srcLen, NULL, 0); // srcLen == -1: counts the terminator
    if (need <= 0)
        return 0;
    int total = srcLen < 0 ? need : need + 1;
    if (buf == NULL || bufSize == 0)
        return total;
    if (total > bufSize)
    {
        buf[0] = 0;
        return 0;
    }
    if (SalAcpToWDisplay(src, srcLen, buf, need) != need)
    {
        buf[0] = 0;
        return 0;
    }
    buf[total - 1] = 0;
    return total;
}

//*****************************************************************************
//
// Locale text as UTF-8
//
// Each wrapper calls the W variant and transcodes to UTF-8. The returned byte
// count matches what the A variant would have returned for an ASCII result, so
// callers that test "== 0" or subtract 1 for the length keep working.
//

// converts a wide result into the caller's UTF-8 buffer; 'wideLen' counts
// WCHARs INCLUDING the terminating null, as the locale APIs report it
static int LocaleWideToU8(const WCHAR* wide, int wideLen, char* u8Buf, int u8BufSize)
{
    if (wideLen <= 0)
    {
        if (u8Buf != NULL && u8BufSize > 0)
            u8Buf[0] = 0;
        return 0;
    }
    if (wideLen == 1) // the API returned an empty string (terminator only)
    {
        if (u8Buf == NULL)
            return 1;
        if (u8BufSize < 1)
            return 0;
        u8Buf[0] = 0;
        return 1;
    }
    // the APIs include the terminator in the count; SalWToU8 adds its own
    int res = SalWToU8(wide, wideLen - 1, u8Buf, u8BufSize);
    if (res == 0 && u8Buf != NULL && u8BufSize > 0)
        u8Buf[0] = 0;
    return res;
}

int SalGetLocaleInfoU8(LCID locale, LCTYPE lcType, char* u8Buf, int u8BufSize)
{
    WCHAR wide[256];
    int wideLen = GetLocaleInfoW(locale, lcType, wide, _countof(wide));
    return LocaleWideToU8(wide, wideLen, u8Buf, u8BufSize);
}

int SalGetDateFormatU8(LCID locale, DWORD flags, const SYSTEMTIME* date,
                       const char* u8Format, char* u8Buf, int u8BufSize)
{
    WCHAR wideFormat[128];
    const WCHAR* format = NULL;
    if (u8Format != NULL)
    {
        if (SalU8ToW(u8Format, -1, wideFormat, _countof(wideFormat)) == 0)
            return 0;
        format = wideFormat;
    }
    WCHAR wide[256];
    int wideLen = GetDateFormatW(locale, flags, date, format, wide, _countof(wide));
    return LocaleWideToU8(wide, wideLen, u8Buf, u8BufSize);
}

int SalGetTimeFormatU8(LCID locale, DWORD flags, const SYSTEMTIME* time,
                       const char* u8Format, char* u8Buf, int u8BufSize)
{
    WCHAR wideFormat[128];
    const WCHAR* format = NULL;
    if (u8Format != NULL)
    {
        if (SalU8ToW(u8Format, -1, wideFormat, _countof(wideFormat)) == 0)
            return 0;
        format = wideFormat;
    }
    WCHAR wide[256];
    int wideLen = GetTimeFormatW(locale, flags, time, format, wide, _countof(wide));
    return LocaleWideToU8(wide, wideLen, u8Buf, u8BufSize);
}
//*****************************************************************************
//
// Name identity (feature 092) - see salunicode.h
//

// the legacy fold of str.cpp (LowerCase[] = CharLowerA per byte), rebuilt here
// so that this module does not depend on str.cpp (saltests does not link it);
// filling it twice from two threads writes the same values
static const BYTE* SalLegacyLowerTable()
{
    static BYTE table[256];
    static volatile LONG ready = 0;
    if (!ready)
    {
        for (int i = 0; i < 256; i++)
            table[i] = (BYTE)(UINT_PTR)CharLowerA((LPSTR)(UINT_PTR)i);
        InterlockedExchange(&ready, 1);
    }
    return table;
}

// exactly StrICmpEx (str.cpp)
static int SalLegacyCompareCI(const char* a, int la, const char* b, int lb)
{
    const BYTE* lower = SalLegacyLowerTable();
    int l = la < lb ? la : lb;
    for (int i = 0; i < l; i++)
    {
        int res = (int)lower[(BYTE)a[i]] - (int)lower[(BYTE)b[i]];
        if (res != 0)
            return res < 0 ? -1 : 1;
    }
    if (la != lb)
        return la < lb ? -1 : 1;
    return 0;
}

static inline BYTE SalAsciiUpper(BYTE c)
{
    return (c >= 'a' && c <= 'z') ? (BYTE)(c - ('a' - 'A')) : c;
}

static BOOL SalBytesAreASCII(const char* s, int len)
{
    for (int i = 0; i < len; i++)
        if ((BYTE)s[i] >= 0x80)
            return FALSE;
    return TRUE;
}

// converts 'len' bytes of WTF-8 to UTF-16 into 'stackBuf' or, when it does not
// fit, into a heap block returned in '*heap' (free it); returns the buffer and
// the unit count in '*units', NULL when the text is not valid WTF-8 or memory
// is low ('*heap' NULL then)
#define SAL_IDENT_STACK_UNITS 520
static const WCHAR* SalIdentToW(const char* s, int len, WCHAR* stackBuf, WCHAR** heap, int* units)
{
    *heap = NULL;
    *units = 0;
    if (len == 0)
    {
        stackBuf[0] = 0;
        return stackBuf;
    }
    WCHAR* buf = stackBuf;
    int bufSize = SAL_IDENT_STACK_UNITS;
    if (len + 1 > SAL_IDENT_STACK_UNITS) // units never outnumber bytes
    {
        buf = (WCHAR*)malloc((len + 1) * sizeof(WCHAR));
        if (buf == NULL)
            return NULL;
        bufSize = len + 1;
        *heap = buf;
    }
    int res = SalU8ToW(s, len, buf, bufSize); // counts the terminator it adds
    if (res <= 0)
    {
        if (*heap != NULL)
        {
            free(*heap);
            *heap = NULL;
        }
        return NULL;
    }
    *units = res - 1;
    return buf;
}

// copied header-only for plug-ins by salnameorder.h (feature 115) and, as equality, by
// salzipname.h (110) - a change here must go there too (saltests' parity checks catch drift)
int SalNameCompareOrdinalCI(const char* a, int aLen, const char* b, int bLen)
{
    if (a == NULL)
    {
        a = "";
        aLen = 0;
    }
    if (b == NULL)
    {
        b = "";
        bLen = 0;
    }
    // The order is lexicographic over: the leading ASCII characters (folded to upper
    // case), then "the tail" - everything from the first non-ASCII byte on. For two
    // valid WTF-8 strings that IS CompareStringOrdinal(..., TRUE) on the whole strings
    // (an ASCII unit sorts below every other unit and equals none of them - checked by
    // saltests against the operating system's table). Written this way it is a total
    // order over ALL byte strings, valid or not, so a sorted list may hold both.
    // NUL-terminated strings (length -1) are not measured before they are read: most
    // comparisons of a sort or a look-up end within the first few bytes (review of S5:
    // two strlen calls up front made an ASCII sort 5x slower than the byte fold).
    int i = 0;
    while (1)
    {
        BOOL endA = aLen < 0 ? a[i] == 0 : i >= aLen;
        BOOL endB = bLen < 0 ? b[i] == 0 : i >= bLen;
        if (endA || endB) // one string is a prefix of the other (ignoring ASCII case): shorter is smaller
            return endA && endB ? 0 : (endA ? -1 : 1);
        BYTE ra = (BYTE)a[i];
        BYTE rb = (BYTE)b[i];
        if ((ra | rb) & 0x80)
            break;
        BYTE ca = SalAsciiUpper(ra);
        BYTE cb = SalAsciiUpper(rb);
        if (ca != cb)
            return ca < cb ? -1 : 1;
        i++;
    }
    if (((BYTE)a[i] & 0x80) == 0)
        return -1; // an ASCII character against a tail
    if (((BYTE)b[i] & 0x80) == 0)
        return 1;

    // two tails: valid WTF-8 ones by the file system's rule, text that is not WTF-8 (a
    // legacy plug-in's name) after them and among itself by the legacy byte fold
    const char* ta = a + i;
    const char* tb = b + i;
    int lta = aLen < 0 ? (int)strlen(ta) : aLen - i;
    int ltb = bLen < 0 ? (int)strlen(tb) : bLen - i;
    WCHAR stackA[SAL_IDENT_STACK_UNITS];
    WCHAR stackB[SAL_IDENT_STACK_UNITS];
    WCHAR* heapA = NULL;
    WCHAR* heapB = NULL;
    int ua = 0;
    int ub = 0;
    const WCHAR* wa = SalIdentToW(ta, lta, stackA, &heapA, &ua);
    const WCHAR* wb = SalIdentToW(tb, ltb, stackB, &heapB, &ub);
    int ret;
    if (wa != NULL && wb != NULL)
    {
        int cmp = CompareStringOrdinal(wa, ua, wb, ub, TRUE);
        if (cmp == 0) // cannot happen with valid arguments; stay deterministic
            ret = SalLegacyCompareCI(ta, lta, tb, ltb);
        else
            ret = cmp - CSTR_EQUAL;
    }
    else if (wa != NULL)
        ret = -1;
    else if (wb != NULL)
        ret = 1;
    else
        ret = SalLegacyCompareCI(ta, lta, tb, ltb);
    if (heapA != NULL)
        free(heapA);
    if (heapB != NULL)
        free(heapB);
    return ret;
}

BOOL SalNameEqualOrdinalCI(const char* a, int aLen, const char* b, int bLen)
{
    if (a == NULL)
    {
        a = "";
        aLen = 0;
    }
    if (b == NULL)
    {
        b = "";
        bLen = 0;
    }
    // Look-up loops call this once per item and almost every call differs in the first
    // character: two ASCII first bytes that differ after the fold settle it at once, in
    // every tier, before the strings are even measured.
    if (aLen != 0 && bLen != 0)
    {
        BYTE fa = (BYTE)a[0];
        BYTE fb = (BYTE)b[0];
        if (((fa | fb) & 0x80) == 0 && SalAsciiUpper(fa) != SalAsciiUpper(fb))
            return FALSE;
    }
    int la = aLen < 0 ? (int)strlen(a) : aLen;
    int lb = bLen < 0 ? (int)strlen(b) : bLen;
    if (la == lb && memcmp(a, b, la) == 0)
        return TRUE; // byte-identical
    return SalNameCompareOrdinalCI(a, la, b, lb) == 0;
}

BOOL SalPathEqualOrdinalCI(const char* path1, const char* path2)
{
    if (path1 == NULL)
        path1 = "";
    if (path2 == NULL)
        path2 = "";
    // IsTheSamePath (salamdr1.cpp): one leading backslash is skipped on each side,
    // and one trailing backslash on either side does not matter
    if (*path1 == '\\')
        path1++;
    if (*path2 == '\\')
        path2++;
    int l1 = (int)strlen(path1);
    int l2 = (int)strlen(path2);
    if (SalNameEqualOrdinalCI(path1, l1, path2, l2))
        return TRUE;
    if (l1 > 0 && path1[l1 - 1] == '\\' && SalNameEqualOrdinalCI(path1, l1 - 1, path2, l2))
        return TRUE;
    if (l2 > 0 && path2[l2 - 1] == '\\' && SalNameEqualOrdinalCI(path1, l1, path2, l2 - 1))
        return TRUE;
    return FALSE;
}

BOOL SalPathHasPrefixOrdinalCI(const char* path, const char* prefix, int prefixLen, int* pathBytes)
{
    if (pathBytes != NULL)
        *pathBytes = 0;
    if (path == NULL)
        path = "";
    if (prefix == NULL)
    {
        prefix = "";
        prefixLen = 0;
    }
    int pl = prefixLen < 0 ? (int)strlen(prefix) : prefixLen;
    if (pl == 0)
        return TRUE;
    int pathLen = (int)strlen(path);

    // tier 1: the prefix and the same number of bytes of the path are ASCII
    if (SalBytesAreASCII(prefix, pl))
    {
        if (pathLen >= pl && SalBytesAreASCII(path, pl))
        {
            for (int i = 0; i < pl; i++)
                if (SalAsciiUpper((BYTE)path[i]) != SalAsciiUpper((BYTE)prefix[i]))
                    return FALSE;
            if (pathBytes != NULL)
                *pathBytes = pl;
            return TRUE;
        }
        // No character outside ASCII equals an ASCII one today (measured over the
        // whole BMP), but that is the operating system's table, not ours: let
        // tier 2 decide rather than assume.
    }

    WCHAR stackP[SAL_IDENT_STACK_UNITS];
    WCHAR stackT[SAL_IDENT_STACK_UNITS];
    WCHAR* heapP = NULL;
    WCHAR* heapT = NULL;
    int up = 0;
    int ut = 0;
    const WCHAR* wt = SalIdentToW(path, pathLen, stackT, &heapT, &ut);
    const WCHAR* wp = wt != NULL ? SalIdentToW(prefix, pl, stackP, &heapP, &up) : NULL;
    BOOL ret = FALSE;
    if (wt != NULL && wp == NULL)
    {
        // the path is valid WTF-8 and the prefix is not (e.g. it was cut in the middle of a
        // character): it cannot be a prefix of this path
    }
    else if (wp != NULL && wt != NULL)
    {
        // tier 2: the first 'up' units of the path must equal the prefix, and the
        // cut must not fall inside a surrogate pair of the path
        if (ut >= up &&
            !(ut > up && wt[up - 1] >= 0xD800 && wt[up - 1] <= 0xDBFF && wt[up] >= 0xDC00 && wt[up] <= 0xDFFF) &&
            CompareStringOrdinal(wt, up, wp, up, TRUE) == CSTR_EQUAL)
        {
            // the bytes of the path that hold those 'up' units, counted on the path itself
            // (a 4-byte sequence is two units, everything else one)
            int bytes = 0;
            int units = 0;
            while (units < up && bytes < pathLen)
            {
                BYTE lead = (BYTE)path[bytes];
                int seq = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
                units += seq == 4 ? 2 : 1;
                bytes += seq;
            }
            if (units == up && bytes <= pathLen)
            {
                ret = TRUE;
                if (pathBytes != NULL)
                    *pathBytes = bytes;
            }
        }
    }
    else
    {
        // tier 3 (the path is not WTF-8 - legacy text): the old answer, StrNICmp(path, prefix, pl) == 0
        // for a path of at least pl bytes
        if (pathLen >= pl && SalLegacyCompareCI(path, pl, prefix, pl) == 0)
        {
            ret = TRUE;
            if (pathBytes != NULL)
                *pathBytes = pl;
        }
    }
    if (heapP != NULL)
        free(heapP);
    if (heapT != NULL)
        free(heapT);
    return ret;
}

// feature 101: see salunicode.h
BOOL SalPathIsWithinOrdinalCI(const char* path, const char* dir, int* pathBytes)
{
    if (pathBytes != NULL)
        *pathBytes = 0;
    if (path == NULL || dir == NULL || dir[0] == 0)
        return FALSE;
    int dl = (int)strlen(dir);
    BOOL dirEndsWithBackslash = dir[dl - 1] == '\\';
    int n = 0;
    if (SalPathHasPrefixOrdinalCI(path, dir, dl, &n))
    {
        if (!dirEndsWithBackslash && path[n] != 0 && path[n] != '\\')
            return FALSE; // "C:\foo" is not a folder of "C:\foobar"
    }
    else
    {
        // "C:" is the root "C:\" without its backslash
        if (!dirEndsWithBackslash || dl < 2 || !SalPathHasPrefixOrdinalCI(path, dir, dl - 1, &n) || path[n] != 0)
            return FALSE;
    }
    if (pathBytes != NULL)
        *pathBytes = n;
    return TRUE;
}

// feature 109: see salunicode.h

typedef WCHAR(NTAPI* FSalRtlUpcaseUnicodeChar)(WCHAR c);

// ntdll's RtlUpcaseUnicodeChar: the upper-case table of the operating system - the one
// CompareStringOrdinal(..., TRUE) folds with (saltests proves the two agree over every unit);
// looked up once, NULL only if ntdll had no such export (it always has)
static FSalRtlUpcaseUnicodeChar SalGetRtlUpcase()
{
    static FSalRtlUpcaseUnicodeChar fn = NULL;
    static volatile LONG ready = 0;
    if (!ready)
    {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        fn = ntdll != NULL ? (FSalRtlUpcaseUnicodeChar)(void*)GetProcAddress(ntdll, "RtlUpcaseUnicodeChar") : NULL;
        InterlockedExchange(&ready, 1);
    }
    return fn;
}

WCHAR SalNameIdentityFoldUnit(WCHAR c)
{
    if (c < 0x80)
        return (WCHAR)SalAsciiUpper((BYTE)c);
    FSalRtlUpcaseUnicodeChar up = SalGetRtlUpcase();
    // without the table a non-ASCII unit stays itself: two names that differ only in the case
    // of such a unit then get two keys (two copies) - never one key for two different names
    return up != NULL ? up(c) : c;
}

char* SalNameIdentityKeyAlloc(const char* s, int len, size_t reserve)
{
    if (s == NULL)
    {
        s = "";
        len = 0;
    }
    if (len < 0)
        len = (int)strlen(s);
    if (reserve > (size_t)0x7FFFFFF0 - 8 || (size_t)len > (size_t)0x7FFFFFF0 - 8 - reserve)
        return NULL;
    if (SalBytesAreASCII(s, len)) // the common case: no conversion
    {
        char* key = (char*)malloc((size_t)len + 1 + reserve);
        if (key == NULL)
            return NULL;
        for (int i = 0; i < len; i++)
            key[i] = (char)SalAsciiUpper((BYTE)s[i]);
        key[len] = 0;
        return key;
    }
    WCHAR stackW[SAL_IDENT_STACK_UNITS];
    WCHAR* heapW = NULL;
    int units = 0;
    const WCHAR* w = SalIdentToW(s, len, stackW, &heapW, &units);
    if (w == NULL)
    {
        if (SalU8ToW(s, len, NULL, 0) > 0)
            return NULL; // valid WTF-8, the conversion buffer could not be allocated: low memory
        // not WTF-8: the legacy tier
        char* key = (char*)malloc((size_t)len + 2 + reserve);
        if (key == NULL)
            return NULL;
        const BYTE* lower = SalLegacyLowerTable();
        key[0] = (char)0xFF;
        for (int i = 0; i < len; i++)
            key[i + 1] = (char)lower[(BYTE)s[i]];
        key[len + 1] = 0;
        return key;
    }
    WCHAR* folded = (WCHAR*)malloc(((size_t)units + 1) * sizeof(WCHAR));
    char* key = NULL;
    if (folded != NULL)
    {
        for (int i = 0; i < units; i++)
            folded[i] = SalNameIdentityFoldUnit(w[i]);
        folded[units] = 0;
        // the fold keeps every surrogate unit as it is and maps no other unit to a surrogate
        // (saltests), so lone surrogates stay lone and pairs stay pairs: WTF-8 encodes it 1:1
        int need = SalWToU8(folded, units, NULL, 0); // counts the terminator
        if (need > 0 && (size_t)need <= (size_t)0x7FFFFFF0 - reserve)
        {
            key = (char*)malloc((size_t)need + reserve);
            if (key != NULL && SalWToU8(folded, units, key, need) != need)
            {
                free(key);
                key = NULL;
            }
        }
        free(folded);
    }
    if (heapW != NULL)
        free(heapW);
    return key;
}

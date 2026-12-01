// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salviewfind.h (feature 446)
//
// The internal viewer's Find takes its text from a wide field as UTF-8 and
// compares bytes with the file's bytes (after the viewer's conversion table).
// Before 446 the UTF-8 bytes were searched also in content the viewer shows in
// a code page (no BOM, not valid UTF-8): `café` was searched as 63 61 66 C3 A9
// in a file holding 63 61 66 E9 - "Cannot find the string" for a word the
// viewer shows.
//
//   SalViewerFindBytes - the bytes the viewer searches for the Find text 'u8'
//                        ('u8Len' bytes of UTF-8 / WTF-8, no NUL inside) in
//                        content of the encoding 'enc' (the viewer's VCE_*
//                        value: 0 code page 'codePage', 1 UTF-8, 2 / 3 UTF-16
//                        LE / BE). UTF-8 and UTF-16 content (the latter is not
//                        detected by the viewer yet): the UTF-8 bytes as they
//                        are (unchanged behaviour). Code page content: the text
//                        in that code page, so a word the viewer shows is
//                        found; a code page that is UTF-8 (CP_UTF8, or CP_ACP on
//                        a system whose ANSI code page is 65001) keeps the
//                        UTF-8 bytes, as the viewer draws such content as UTF-8.
//                        A character the code page cannot hold (no mapping, a
//                        best-fit look-alike, a lone surrogate of WTF-8, bytes
//                        that are not UTF-8) is never searched as other bytes:
//                        the result is SVFB_NOTINCODEPAGE. The conversion is
//                        accepted only when decoding the bytes back gives the
//                        same UTF-16 text (round trip). The bytes are written
//                        whole with a terminating NUL or not at all (never cut:
//                        SVFB_TOOLONG when they do not fit 'outCap').
//
//   SalViewerFindRegexSafe - FALSE when the code page form of a regular
//                        expression holds a double-byte character whose trail
//                        byte the byte-wise regular expression parser would
//                        read as its syntax - META of regexp.cpp and a class's
//                        ']' / '-' (Shift-JIS U+30BD = 83 5C, the 5C a
//                        backslash; U+30FC = 81 5B, the 5B a '['); the viewer
//                        then keeps the UTF-8 pattern (review 1, NOTE 1). With
//                        'caseInsensitive' also a trail byte that is an ASCII
//                        letter: the search lowers every byte (LowerCase[]),
//                        trail bytes too, so U+30A2 (83 41) would match U+30C2
//                        (83 61) (review 2, SHOULD 2). Always TRUE for a
//                        single-byte code page.
//
//   SalViewerFindDbcsHitOk - for a plain case-insensitive search of the code
//                        page form: TRUE when the 'len' bytes found at 'hit'
//                        match the pattern 'pat' character by character - a
//                        double-byte character exactly, a single-byte one
//                        through 'lower' (the search's LowerCase[] table); a
//                        hit made only by lowering a trail byte is FALSE
//                        (review 2, SHOULD 2). Always TRUE for a single-byte
//                        code page.
//
// The viewer (CViewerWindow::PrepareFindPattern, review 1 MUST 1) searches code
// page content for this form first and then for the UTF-8 bytes too (up to the
// first form's hit, the nearer one wins - review 2, SHOULD 1): the viewer
// detects UTF-8 only in the start of a file (RECOGNIZE_FILE_TYPE_BUFFER_LEN), so
// a UTF-8 file with a long ASCII beginning is shown as code page content and was
// searched as UTF-8 before 446 - that keeps working; a best-fit look-alike or a
// '?' default character is never searched.
//
// Header-only and pure apart from the code-page calls: saltests
// (TestViewerFindBytes446).
//
//*****************************************************************************

#include <windows.h>

#define SVFB_OK 0            // 'out' holds the bytes to search for ('*outLen' without the NUL)
#define SVFB_NOTINCODEPAGE 1 // the text holds a character the code page cannot hold
#define SVFB_TOOLONG 2       // the bytes do not fit 'outCap' (nothing written)
#define SVFB_BADARG 3        // a NULL pointer, a negative length or 'outCap' <= 0

inline int SalViewerFindBytes(const char* u8, int u8Len, int enc, unsigned int codePage,
                              char* out, int outCap, int* outLen)
{
    if (outLen != NULL)
        *outLen = 0;
    if (u8 == NULL || u8Len < 0 || out == NULL || outCap <= 0 || outLen == NULL)
        return SVFB_BADARG;
    out[0] = 0;
    if (enc == 0 && (codePage == CP_UTF8 || (codePage == CP_ACP && GetACP() == CP_UTF8)))
        enc = 1; // the viewer draws code page 65001 content as UTF-8 (feature 398)
    if (enc != 0 || u8Len == 0)
    {
        if (u8Len >= outCap)
            return SVFB_TOOLONG;
        memcpy(out, u8, (size_t)u8Len);
        out[u8Len] = 0;
        *outLen = u8Len;
        return SVFB_OK;
    }
    // UTF-8 -> UTF-16; a lone surrogate (WTF-8) or a byte that is not UTF-8 fails here: no code
    // page holds such a character
    int wLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, u8, u8Len, NULL, 0);
    if (wLen <= 0)
        return SVFB_NOTINCODEPAGE;
    wchar_t* w = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (size_t)wLen * 2 * sizeof(wchar_t));
    if (w == NULL)
        return SVFB_TOOLONG; // no memory: refused like a text that does not fit, nothing searched
    wchar_t* back = w + wLen;
    int ret = SVFB_NOTINCODEPAGE;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, u8, u8Len, w, wLen) == wLen)
    {
        // WC_NO_BEST_FIT_CHARS: a look-alike ('č' -> 'c' in 1252) would be another word; some code
        // pages refuse the flag - then without it, the round trip below decides
        BOOL usedDefault = FALSE;
        int n = WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, w, wLen, NULL, 0, NULL, &usedDefault);
        BOOL withFlags = TRUE;
        if (n <= 0)
        {
            withFlags = FALSE;
            usedDefault = FALSE;
            n = WideCharToMultiByte(codePage, 0, w, wLen, NULL, 0, NULL, NULL);
        }
        if (n > 0 && !usedDefault)
        {
            if (n >= outCap)
                ret = SVFB_TOOLONG;
            else
            {
                char* tmp = (char*)HeapAlloc(GetProcessHeap(), 0, (size_t)n);
                if (tmp == NULL)
                    ret = SVFB_TOOLONG;
                else
                {
                    usedDefault = FALSE;
                    int m = withFlags ? WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, w, wLen, tmp, n, NULL, &usedDefault)
                                      : WideCharToMultiByte(codePage, 0, w, wLen, tmp, n, NULL, NULL);
                    if (m == n && !usedDefault &&
                        MultiByteToWideChar(codePage, 0, tmp, n, back, wLen) == wLen &&
                        memcmp(back, w, (size_t)wLen * sizeof(wchar_t)) == 0)
                    {
                        bool nul = false;
                        for (int i = 0; i < n; i++)
                            if (tmp[i] == 0)
                                nul = true;
                        if (!nul) // a NUL byte would end the search text (the viewer's Set takes a string)
                        {
                            memcpy(out, tmp, (size_t)n);
                            out[n] = 0;
                            *outLen = n;
                            ret = SVFB_OK;
                        }
                    }
                    HeapFree(GetProcessHeap(), 0, tmp);
                }
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, w);
    return ret;
}

inline bool SalViewerFindRegexSafe(const char* bytes, int len, unsigned int codePage, bool caseInsensitive = false)
{
    if (bytes == NULL || len <= 0)
        return true;
    for (int i = 0; i < len; i++)
    {
        if (IsDBCSLeadByteEx(codePage, (BYTE)bytes[i]) && i + 1 < len)
        {
            unsigned char t = (unsigned char)bytes[i + 1];
            if (t < 0x80 && t != 0 && strchr("\\[]()|^$.*+?-", (char)t) != NULL)
                return false;
            if (caseInsensitive && ((t >= 'A' && t <= 'Z') || (t >= 'a' && t <= 'z')))
                return false;
            i++; // the trail byte
        }
    }
    return true;
}

// review 3, SHOULD 1: the second pass (the UTF-8 bytes in code page content) takes only a hit whose
// bytes are UTF-8 - a class of the UTF-8 pattern holds single bytes ("[čć]" = C4 8D 87, in 1250
// 'Ä', 'Ť', '‡') and a case-insensitive search lowers bytes ('č' C4 8D -> E4 9D = "äť"), so a
// code page letter would win as the nearer hit
inline bool SalViewerFindU8HitOk(const char* hit, int len)
{
    if (hit == NULL || len <= 0)
        return true;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, hit, len, NULL, 0) > 0;
}

// review 4, SHOULD 1: a regular expression works on bytes, so in a real UTF-8 file its match can start
// or end inside a character ("ž." matches C5 BE C3 of "žá", 0.4.0 found it) - the hit is widened to
// whole characters within [lo, hi) (back over up to 3 continuation bytes to a lead byte, forward over
// up to 3 continuation bytes) and that is checked; a code page letter stays rejected (1250 't-caron'
// 9D after ASCII, 'A-breve' C3 before a space, "äť" E4 9D before a space). Review 5, SHOULD 1: the
// widening only in a line that is UTF-8 as a whole; in a line that is not, a code page letter next to
// a byte that happens to be a UTF-8 lead byte ("ÝŠ" DD 8A in 1250) would pass, so there the hit itself
// must be UTF-8 (review 3's check). A line is taken whole - leaving a character cut by its start or
// end out of the test would also take a code page letter at a real line end ("ă" E3) for a cut lead
// byte; a line longer than FIND_LINE_LEN is searched in blocks that may cut a character at either
// end - such a block is not UTF-8 as a whole, so in it a regexp hit of part of a character (a class
// matching one byte of it) is not taken (0.4.0 found it; needs a UTF-8 file with an ASCII start,
// lines over 10,000 bytes and such a regexp - review 5 NOTE 1, review 6 NOTE 1)
inline bool SalViewerFindU8LineOk(const char* lo, const char* hi)
{
    if (lo == NULL || hi == NULL || hi <= lo)
        return true;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, lo, (int)(hi - lo), NULL, 0) > 0;
}

inline bool SalViewerFindU8HitOkIn(const char* lo, const char* hi, const char* hit, int len)
{
    if (lo == NULL || hi == NULL || hit == NULL || len <= 0 || hit < lo || hit + len > hi)
        return true;
    if (!SalViewerFindU8LineOk(lo, hi))
        return SalViewerFindU8HitOk(hit, len); // review 5: not a UTF-8 line - the hit alone
    const char* s = hit;
    for (int k = 0; k < 3 && s > lo && ((BYTE)*s & 0xC0) == 0x80; k++)
        s--;
    const char* e = hit + len;
    for (int k = 0; k < 3 && e < hi && ((BYTE)*e & 0xC0) == 0x80; k++)
        e++;
    return SalViewerFindU8HitOk(s, (int)(e - s));
}

inline bool SalViewerFindDbcsHitOk(const char* hit, const char* pat, int len, unsigned int codePage, const BYTE* lower)
{
    if (hit == NULL || pat == NULL || len <= 0 || lower == NULL)
        return true;
    for (int i = 0; i < len; i++)
    {
        if (IsDBCSLeadByteEx(codePage, (BYTE)pat[i]) && i + 1 < len)
        {
            if (hit[i] != pat[i] || hit[i + 1] != pat[i + 1])
                return false; // a double-byte character matches only itself
            i++;
        }
        else if (lower[(BYTE)hit[i]] != lower[(BYTE)pat[i]])
            return false;
    }
    return true;
}

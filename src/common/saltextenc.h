// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltextenc.h (feature 530)
//
// One rule for "what encoding does this content have?" and "what is a character?" for the
// internal viewer, Find Files and the DB Viewer (specs/530-viewer-utf16-text/contracts/text-rules.md).
//
//   SalTextDetect       a mark decides (FF FE 00 00 is UTF-32, not UTF-16); without a mark UTF-8 when
//                       the sample is valid UTF-8 with a character outside ASCII and no zero byte;
//                       UTF-16 only when it is certain; anything else STE_LEGACY (code page / binary)
//   SalTextDecode       one code point; a surrogate pair is one character, a broken sequence is
//                       U+FFFD and always moves forward
//   SalTextPrev         start of the character that ends at a character boundary
//   SalTextAlign        start of the character an offset lies in
//   SalTextCells        cells of a character on the screen: 0 (combining, format), 1, 2 (East Asian wide)
//   SalTextFold         the form equal for letters that differ only in case: the invariant capital
//                       letter, one to one; an ASCII letter equals only an ASCII letter
//   SalTextIsWordChar   letters, digits and combining marks of all languages
//
// Header-only, Windows headers only; the tables are built at the first use, thread-safe.
//
//*****************************************************************************

#include <windows.h>
#include <stdint.h>
#include <string.h>

// the same values as the viewer's VCE_xxx
#define STE_LEGACY 0  // a code page or binary content, one byte = one character
#define STE_UTF8 1    // UTF-8
#define STE_UTF16LE 2 // UTF-16, the low byte first
#define STE_UTF16BE 3 // UTF-16, the high byte first

#define STE_BADCHAR 0xFFFD // shown and searched for a broken sequence

struct CSalTextRange
{
    uint32_t First, Last;
};

inline bool SalTextInRanges(uint32_t c, const CSalTextRange* r, int count)
{
    int lo = 0, hi = count - 1;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        if (c < r[mid].First)
            hi = mid - 1;
        else if (c > r[mid].Last)
            lo = mid + 1;
        else
            return true;
    }
    return false;
}

inline bool SalTextIsUtf16(int enc) { return enc == STE_UTF16LE || enc == STE_UTF16BE; }

// the smallest step of an encoding in bytes
inline int SalTextUnit(int enc) { return SalTextIsUtf16(enc) ? 2 : 1; }

inline uint32_t SalTextUnit16(const unsigned char* p, int enc)
{
    return enc == STE_UTF16LE ? (uint32_t)(p[0] | (p[1] << 8)) : (uint32_t)((p[0] << 8) | p[1]);
}

// Decodes the character at 'p' ('avail' bytes are there, at least 1; 'more' = the content goes on
// behind them). 'len' = its bytes, 0 when the character is cut and 'more' is set (call again with
// more bytes). STE_LEGACY returns the byte.
inline uint32_t SalTextDecode(const unsigned char* p, size_t avail, int enc, bool more, int* len)
{
    if (avail == 0)
    {
        *len = 0;
        return STE_BADCHAR;
    }
    if (SalTextIsUtf16(enc))
    {
        if (avail < 2)
        {
            *len = more ? 0 : 1; // the odd last byte of a broken file
            return STE_BADCHAR;
        }
        uint32_t u = SalTextUnit16(p, enc);
        *len = 2;
        if (u < 0xD800 || u > 0xDFFF)
            return u;
        if (u >= 0xDC00)
            return STE_BADCHAR;
        if (avail < 4)
        {
            if (more)
                *len = 0;
            return STE_BADCHAR;
        }
        uint32_t v = SalTextUnit16(p + 2, enc);
        if (v < 0xDC00 || v > 0xDFFF)
            return STE_BADCHAR;
        *len = 4;
        return 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00);
    }
    uint32_t c = p[0];
    *len = 1;
    if (c < 0x80 || enc == STE_LEGACY)
        return c;
    int n;
    uint32_t min;
    if ((c & 0xE0) == 0xC0)
    {
        n = 1;
        min = 0x80;
        c &= 0x1F;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        n = 2;
        min = 0x800;
        c &= 0x0F;
    }
    else if ((c & 0xF8) == 0xF0)
    {
        n = 3;
        min = 0x10000;
        c &= 0x07;
    }
    else
        return STE_BADCHAR;
    for (int i = 1; i <= n; i++)
    {
        if ((size_t)i >= avail)
        {
            if (more)
                *len = 0;
            return STE_BADCHAR;
        }
        if ((p[i] & 0xC0) != 0x80)
            return STE_BADCHAR;
        c = (c << 6) | (p[i] & 0x3F);
    }
    if (c < min || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
        return STE_BADCHAR;
    *len = n + 1;
    return c;
}

// Start of the character that ends at 'p' ('begin' <= start < 'p'; 'begin' and 'p' are boundaries).
inline const unsigned char* SalTextPrev(const unsigned char* begin, const unsigned char* p, int enc)
{
    int len;
    if (SalTextIsUtf16(enc))
    {
        if (p - begin < 2)
            return begin;
        if (p - begin >= 4 && SalTextDecode(p - 4, 4, enc, false, &len) != STE_BADCHAR && len == 4)
            return p - 4;
        return p - 2;
    }
    if (enc == STE_UTF8 && p[-1] >= 0x80)
    {
        for (int i = 2; i <= 4 && p - begin >= i; i++)
        {
            SalTextDecode(p - i, i, enc, false, &len);
            if (len == i)
                return p - i;
            if ((p[-i] & 0xC0) != 0x80)
                break;
        }
    }
    return p - 1;
}

// Start of the character 'p' lies in ('begin' <= p <= 'end'; 'begin' is a boundary; in UTF-16 'p' is
// an even number of bytes behind it).
inline const unsigned char* SalTextAlign(const unsigned char* begin, const unsigned char* p,
                                         const unsigned char* end, int enc)
{
    int len;
    if (SalTextIsUtf16(enc))
    {
        if (p - begin >= 2 && end - p >= 2)
        {
            SalTextDecode(p - 2, 4, enc, false, &len);
            if (len == 4)
                return p - 2;
        }
        return p;
    }
    if (enc == STE_UTF8 && p < end && (*p & 0xC0) == 0x80)
    {
        for (int i = 1; i <= 3 && p - begin >= i; i++)
        {
            SalTextDecode(p - i, end - (p - i), enc, false, &len);
            if (len > i)
                return p - i;
            if ((p[-i] & 0xC0) != 0x80)
                break;
        }
    }
    return p;
}

// UTF-16 of a code point; returns the number of units
inline int SalTextToUtf16(uint32_t c, wchar_t out[2])
{
    if (c < 0x10000)
    {
        out[0] = (wchar_t)c;
        return 1;
    }
    c -= 0x10000;
    out[0] = (wchar_t)(0xD800 + (c >> 10));
    out[1] = (wchar_t)(0xDC00 + (c & 0x3FF));
    return 2;
}

// Bytes of a code point in UTF-8 or UTF-16; returns their number (at most 4)
inline int SalTextEncode(uint32_t c, int enc, unsigned char out[4])
{
    if (SalTextIsUtf16(enc))
    {
        wchar_t w[2];
        int n = SalTextToUtf16(c, w);
        for (int i = 0; i < n; i++)
        {
            out[2 * i + (enc == STE_UTF16LE ? 0 : 1)] = (unsigned char)(w[i] & 0xFF);
            out[2 * i + (enc == STE_UTF16LE ? 1 : 0)] = (unsigned char)(w[i] >> 8);
        }
        return 2 * n;
    }
    if (c < 0x80)
    {
        out[0] = (unsigned char)c;
        return 1;
    }
    if (c < 0x800)
    {
        out[0] = (unsigned char)(0xC0 | (c >> 6));
        out[1] = (unsigned char)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000)
    {
        out[0] = (unsigned char)(0xE0 | (c >> 12));
        out[1] = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
        out[2] = (unsigned char)(0x80 | (c & 0x3F));
        return 3;
    }
    out[0] = (unsigned char)(0xF0 | (c >> 18));
    out[1] = (unsigned char)(0x80 | ((c >> 12) & 0x3F));
    out[2] = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
    out[3] = (unsigned char)(0x80 | (c & 0x3F));
    return 4;
}

//
// character tables
//

// capital letters and character types of the basic plane
struct CSalTextTables
{
    wchar_t Fold[0x10000];
    unsigned char Word[0x10000 / 8];
    unsigned char Defined[0x10000 / 8];

    CSalTextTables()
    {
        wchar_t src[256];
        wchar_t dst[256];
        WORD type[256];
        memset(Word, 0, sizeof(Word));
        memset(Defined, 0, sizeof(Defined));
        for (int page = 0; page < 256; page++)
        {
            for (int i = 0; i < 256; i++)
                src[i] = (wchar_t)(page * 256 + i);
            bool surrogates = page >= 0xD8 && page <= 0xDF;
            if (surrogates || LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, src, 256, dst, 256, NULL, NULL, 0) != 256)
                memcpy(dst, src, sizeof(dst));
            if (surrogates || !GetStringTypeW(CT_CTYPE1, src, 256, type))
                memset(type, 0, sizeof(type));
            for (int i = 0; i < 256; i++)
            {
                int c = page * 256 + i;
                Fold[c] = c >= 0x80 && dst[i] < 0x80 ? src[i] : dst[i];
                if (type[i] & (C1_ALPHA | C1_DIGIT))
                    Word[c >> 3] |= 1 << (c & 7);
                if (type[i] & C1_DEFINED)
                    Defined[c >> 3] |= 1 << (c & 7);
            }
        }
        Fold[0x3C2] = 0x3A3; // the final sigma: Windows maps only the other small one
    }
};

inline const CSalTextTables& SalTextTables()
{
    static const CSalTextTables tables;
    return tables;
}

// characters without a cell of their own: combining marks, format characters, the inner parts of
// Hangul syllables (Unicode 16; unassigned code points inside a range belong to it)
inline bool SalTextIsZeroWidth(uint32_t c)
{
    static const CSalTextRange ranges[] = {
        {0x300, 0x36F}, {0x483, 0x489}, {0x591, 0x5BD}, {0x5BF, 0x5BF}, {0x5C1, 0x5C2}, {0x5C4, 0x5C5}, {0x5C7, 0x5C7}, {0x610, 0x61A}, {0x61C, 0x61C}, {0x64B, 0x65F}, {0x670, 0x670}, {0x6D6, 0x6DC}, {0x6DF, 0x6E4}, {0x6E7, 0x6E8}, {0x6EA, 0x6ED}, {0x711, 0x711}, {0x730, 0x74A}, {0x7A6, 0x7B0}, {0x7EB, 0x7F3}, {0x7FD, 0x7FD}, {0x816, 0x819}, {0x81B, 0x823}, {0x825, 0x827}, {0x829, 0x82D}, {0x859, 0x85B}, {0x897, 0x89F}, {0x8CA, 0x8E1}, {0x8E3, 0x902}, {0x93A, 0x93A}, {0x93C, 0x93C}, {0x941, 0x948}, {0x94D, 0x94D}, {0x951, 0x957}, {0x962, 0x963}, {0x981, 0x981}, {0x9BC, 0x9BC}, {0x9C1, 0x9C4}, {0x9CD, 0x9CD}, {0x9E2, 0x9E3}, {0x9FE, 0xA02}, {0xA3C, 0xA3C}, {0xA41, 0xA51}, {0xA70, 0xA71}, {0xA75, 0xA75}, {0xA81, 0xA82}, {0xABC, 0xABC}, {0xAC1, 0xAC8}, {0xACD, 0xACD}, {0xAE2, 0xAE3}, {0xAFA, 0xB01}, {0xB3C, 0xB3C}, {0xB3F, 0xB3F}, {0xB41, 0xB44}, {0xB4D, 0xB56}, {0xB62, 0xB63}, {0xB82, 0xB82}, {0xBC0, 0xBC0}, {0xBCD, 0xBCD}, {0xC00, 0xC00}, {0xC04, 0xC04}, {0xC3C, 0xC3C}, {0xC3E, 0xC40}, {0xC46, 0xC56}, {0xC62, 0xC63}, {0xC81, 0xC81}, {0xCBC, 0xCBC}, {0xCBF, 0xCBF}, {0xCC6, 0xCC6}, {0xCCC, 0xCCD}, {0xCE2, 0xCE3}, {0xD00, 0xD01}, {0xD3B, 0xD3C}, {0xD41, 0xD44}, {0xD4D, 0xD4D}, {0xD62, 0xD63}, {0xD81, 0xD81}, {0xDCA, 0xDCA}, {0xDD2, 0xDD6}, {0xE31, 0xE31}, {0xE34, 0xE3A}, {0xE47, 0xE4E}, {0xEB1, 0xEB1}, {0xEB4, 0xEBC}, {0xEC8, 0xECE}, {0xF18, 0xF19}, {0xF35, 0xF35}, {0xF37, 0xF37}, {0xF39, 0xF39}, {0xF71, 0xF7E}, {0xF80, 0xF84}, {0xF86, 0xF87}, {0xF8D, 0xFBC}, {0xFC6, 0xFC6}, {0x102D, 0x1030}, {0x1032, 0x1037}, {0x1039, 0x103A}, {0x103D, 0x103E}, {0x1058, 0x1059}, {0x105E, 0x1060}, {0x1071, 0x1074}, {0x1082, 0x1082}, {0x1085, 0x1086}, {0x108D, 0x108D}, {0x109D, 0x109D}, {0x1160, 0x11FF}, {0x135D, 0x135F}, {0x1712, 0x1714}, {0x1732, 0x1733}, {0x1752, 0x1753}, {0x1772, 0x1773}, {0x17B4, 0x17B5}, {0x17B7, 0x17BD}, {0x17C6, 0x17C6}, {0x17C9, 0x17D3}, {0x17DD, 0x17DD}, {0x180B, 0x180F}, {0x1885, 0x1886}, {0x18A9, 0x18A9}, {0x1920, 0x1922}, {0x1927, 0x1928}, {0x1932, 0x1932}, {0x1939, 0x193B}, {0x1A17, 0x1A18}, {0x1A1B, 0x1A1B}, {0x1A56, 0x1A56}, {0x1A58, 0x1A60}, {0x1A62, 0x1A62}, {0x1A65, 0x1A6C}, {0x1A73, 0x1A7F}, {0x1AB0, 0x1B03}, {0x1B34, 0x1B34}, {0x1B36, 0x1B3A}, {0x1B3C, 0x1B3C}, {0x1B42, 0x1B42}, {0x1B6B, 0x1B73}, {0x1B80, 0x1B81}, {0x1BA2, 0x1BA5}, {0x1BA8, 0x1BA9}, {0x1BAB, 0x1BAD}, {0x1BE6, 0x1BE6}, {0x1BE8, 0x1BE9}, {0x1BED, 0x1BED}, {0x1BEF, 0x1BF1}, {0x1C2C, 0x1C33}, {0x1C36, 0x1C37}, {0x1CD0, 0x1CD2}, {0x1CD4, 0x1CE0}, {0x1CE2, 0x1CE8}, {0x1CED, 0x1CED}, {0x1CF4, 0x1CF4}, {0x1CF8, 0x1CF9}, {0x1DC0, 0x1DFF}, {0x200B, 0x200F}, {0x202A, 0x202E}, {0x2060, 0x206F}, {0x20D0, 0x20F0}, {0x2CEF, 0x2CF1}, {0x2D7F, 0x2D7F}, {0x2DE0, 0x2DFF}, {0x302A, 0x302D}, {0x3099, 0x309A}, {0xA66F, 0xA672}, {0xA674, 0xA67D}, {0xA69E, 0xA69F}, {0xA6F0, 0xA6F1}, {0xA802, 0xA802}, {0xA806, 0xA806}, {0xA80B, 0xA80B}, {0xA825, 0xA826}, {0xA82C, 0xA82C}, {0xA8C4, 0xA8C5}, {0xA8E0, 0xA8F1}, {0xA8FF, 0xA8FF}, {0xA926, 0xA92D}, {0xA947, 0xA951}, {0xA980, 0xA982}, {0xA9B3, 0xA9B3}, {0xA9B6, 0xA9B9}, {0xA9BC, 0xA9BD}, {0xA9E5, 0xA9E5}, {0xAA29, 0xAA2E}, {0xAA31, 0xAA32}, {0xAA35, 0xAA36}, {0xAA43, 0xAA43}, {0xAA4C, 0xAA4C}, {0xAA7C, 0xAA7C}, {0xAAB0, 0xAAB0}, {0xAAB2, 0xAAB4}, {0xAAB7, 0xAAB8}, {0xAABE, 0xAABF}, {0xAAC1, 0xAAC1}, {0xAAEC, 0xAAED}, {0xAAF6, 0xAAF6}, {0xABE5, 0xABE5}, {0xABE8, 0xABE8}, {0xABED, 0xABED}, {0xD7B0, 0xD7FB}, {0xFB1E, 0xFB1E}, {0xFE00, 0xFE0F}, {0xFE20, 0xFE2F}, {0xFEFF, 0xFEFF}, {0xFFF9, 0xFFFB}, {0x101FD, 0x101FD}, {0x102E0, 0x102E0}, {0x10376, 0x1037A}, {0x10A01, 0x10A0F}, {0x10A38, 0x10A3F}, {0x10AE5, 0x10AE6}, {0x10D24, 0x10D27}, {0x10D69, 0x10D6D}, {0x10EAB, 0x10EAC}, {0x10EFC, 0x10EFF}, {0x10F46, 0x10F50}, {0x10F82, 0x10F85}, {0x11001, 0x11001}, {0x11038, 0x11046}, {0x11070, 0x11070}, {0x11073, 0x11074}, {0x1107F, 0x11081}, {0x110B3, 0x110B6}, {0x110B9, 0x110BA}, {0x110C2, 0x110C2}, {0x11100, 0x11102}, {0x11127, 0x1112B}, {0x1112D, 0x11134}, {0x11173, 0x11173}, {0x11180, 0x11181}, {0x111B6, 0x111BE}, {0x111C9, 0x111CC}, {0x111CF, 0x111CF}, {0x1122F, 0x11231}, {0x11234, 0x11234}, {0x11236, 0x11237}, {0x1123E, 0x1123E}, {0x11241, 0x11241}, {0x112DF, 0x112DF}, {0x112E3, 0x112EA}, {0x11300, 0x11301}, {0x1133B, 0x1133C}, {0x11340, 0x11340}, {0x11366, 0x11374}, {0x113BB, 0x113C0}, {0x113CE, 0x113CE}, {0x113D0, 0x113D0}, {0x113D2, 0x113D2}, {0x113E1, 0x113E2}, {0x11438, 0x1143F}, {0x11442, 0x11444}, {0x11446, 0x11446}, {0x1145E, 0x1145E}, {0x114B3, 0x114B8}, {0x114BA, 0x114BA}, {0x114BF, 0x114C0}, {0x114C2, 0x114C3}, {0x115B2, 0x115B5}, {0x115BC, 0x115BD}, {0x115BF, 0x115C0}, {0x115DC, 0x115DD}, {0x11633, 0x1163A}, {0x1163D, 0x1163D}, {0x1163F, 0x11640}, {0x116AB, 0x116AB}, {0x116AD, 0x116AD}, {0x116B0, 0x116B5}, {0x116B7, 0x116B7}, {0x1171D, 0x1171D}, {0x1171F, 0x1171F}, {0x11722, 0x11725}, {0x11727, 0x1172B}, {0x1182F, 0x11837}, {0x11839, 0x1183A}, {0x1193B, 0x1193C}, {0x1193E, 0x1193E}, {0x11943, 0x11943}, {0x119D4, 0x119DB}, {0x119E0, 0x119E0}, {0x11A01, 0x11A0A}, {0x11A33, 0x11A38}, {0x11A3B, 0x11A3E}, {0x11A47, 0x11A47}, {0x11A51, 0x11A56}, {0x11A59, 0x11A5B}, {0x11A8A, 0x11A96}, {0x11A98, 0x11A99}, {0x11C30, 0x11C3D}, {0x11C3F, 0x11C3F}, {0x11C92, 0x11CA7}, {0x11CAA, 0x11CB0}, {0x11CB2, 0x11CB3}, {0x11CB5, 0x11CB6}, {0x11D31, 0x11D45}, {0x11D47, 0x11D47}, {0x11D90, 0x11D91}, {0x11D95, 0x11D95}, {0x11D97, 0x11D97}, {0x11EF3, 0x11EF4}, {0x11F00, 0x11F01}, {0x11F36, 0x11F3A}, {0x11F40, 0x11F40}, {0x11F42, 0x11F42}, {0x11F5A, 0x11F5A}, {0x13430, 0x13440}, {0x13447, 0x13455}, {0x1611E, 0x16129}, {0x1612D, 0x1612F}, {0x16AF0, 0x16AF4}, {0x16B30, 0x16B36}, {0x16F4F, 0x16F4F}, {0x16F8F, 0x16F92}, {0x16FE4, 0x16FE4}, {0x1BC9D, 0x1BC9E}, {0x1BCA0, 0x1BCA3}, {0x1CF00, 0x1CF46}, {0x1D167, 0x1D169}, {0x1D173, 0x1D182}, {0x1D185, 0x1D18B}, {0x1D1AA, 0x1D1AD}, {0x1D242, 0x1D244}, {0x1DA00, 0x1DA36}, {0x1DA3B, 0x1DA6C}, {0x1DA75, 0x1DA75}, {0x1DA84, 0x1DA84}, {0x1DA9B, 0x1DAAF}, {0x1E000, 0x1E02A}, {0x1E08F, 0x1E08F}, {0x1E130, 0x1E136}, {0x1E2AE, 0x1E2AE}, {0x1E2EC, 0x1E2EF}, {0x1E4EC, 0x1E4EF}, {0x1E5EE, 0x1E5EF}, {0x1E8D0, 0x1E8D6}, {0x1E944, 0x1E94A}, {0xE0001, 0xE01EF}};
    return c >= 0x300 && SalTextInRanges(c, ranges, _countof(ranges));
}

// East Asian wide and fullwidth characters, emoji
inline bool SalTextIsWide(uint32_t c)
{
    static const CSalTextRange ranges[] = {
        {0x1100, 0x115F}, {0x231A, 0x231B}, {0x2329, 0x232A}, {0x23E9, 0x23EC}, {0x23F0, 0x23F0}, {0x23F3, 0x23F3}, {0x25FD, 0x25FE}, {0x2614, 0x2615}, {0x2630, 0x2637}, {0x2648, 0x2653}, {0x267F, 0x267F}, {0x268A, 0x268F}, {0x2693, 0x2693}, {0x26A1, 0x26A1}, {0x26AA, 0x26AB}, {0x26BD, 0x26BE}, {0x26C4, 0x26C5}, {0x26CE, 0x26CE}, {0x26D4, 0x26D4}, {0x26EA, 0x26EA}, {0x26F2, 0x26F3}, {0x26F5, 0x26F5}, {0x26FA, 0x26FA}, {0x26FD, 0x26FD}, {0x2705, 0x2705}, {0x270A, 0x270B}, {0x2728, 0x2728}, {0x274C, 0x274C}, {0x274E, 0x274E}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2795, 0x2797}, {0x27B0, 0x27B0}, {0x27BF, 0x27BF}, {0x2B1B, 0x2B1C}, {0x2B50, 0x2B50}, {0x2B55, 0x2B55}, {0x2E80, 0x3029}, {0x302E, 0x303E}, {0x3041, 0x3096}, {0x309B, 0x3247}, {0x3250, 0xA4C6}, {0xA960, 0xA97C}, {0xAC00, 0xD7A3}, {0xF900, 0xFAD9}, {0xFE10, 0xFE19}, {0xFE30, 0xFE6B}, {0xFF01, 0xFF60}, {0xFFE0, 0xFFE6}, {0x16FE0, 0x16FE3}, {0x16FF0, 0x1B2FB}, {0x1D300, 0x1D376}, {0x1F004, 0x1F004}, {0x1F0CF, 0x1F0CF}, {0x1F18E, 0x1F18E}, {0x1F191, 0x1F19A}, {0x1F200, 0x1F320}, {0x1F32D, 0x1F335}, {0x1F337, 0x1F37C}, {0x1F37E, 0x1F393}, {0x1F3A0, 0x1F3CA}, {0x1F3CF, 0x1F3D3}, {0x1F3E0, 0x1F3F0}, {0x1F3F4, 0x1F3F4}, {0x1F3F8, 0x1F43E}, {0x1F440, 0x1F440}, {0x1F442, 0x1F4FC}, {0x1F4FF, 0x1F53D}, {0x1F54B, 0x1F54E}, {0x1F550, 0x1F567}, {0x1F57A, 0x1F57A}, {0x1F595, 0x1F596}, {0x1F5A4, 0x1F5A4}, {0x1F5FB, 0x1F64F}, {0x1F680, 0x1F6C5}, {0x1F6CC, 0x1F6CC}, {0x1F6D0, 0x1F6D2}, {0x1F6D5, 0x1F6DF}, {0x1F6EB, 0x1F6EC}, {0x1F6F4, 0x1F6FC}, {0x1F7E0, 0x1F7F0}, {0x1F90C, 0x1F93A}, {0x1F93C, 0x1F945}, {0x1F947, 0x1F9FF}, {0x1FA70, 0x1FAF8}, {0x20000, 0x323AF}};
    return c >= 0x1100 && SalTextInRanges(c, ranges, _countof(ranges));
}

// a character without a cell that is drawn: a combining mark or a joiner, not the format characters
// (the mark of the file, direction marks that would turn the text of a line)
inline bool SalTextIsDrawnMark(uint32_t c)
{
    return !(c == 0x200B || c == 0x200E || c == 0x200F || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) ||
             c == 0x61C || c == 0xFEFF || (c >= 0xFFF9 && c <= 0xFFFB) || (c >= 0xE0000 && c <= 0xE007F));
}

inline int SalTextCells(uint32_t c)
{
    if (c < 0x300)
        return 1;
    return SalTextIsZeroWidth(c) ? 0 : SalTextIsWide(c) ? 2
                                                        : 1;
}

inline bool SalTextIsWordChar(uint32_t c)
{
    if (c < 0x10000)
    {
        if ((SalTextTables().Word[c >> 3] >> (c & 7)) & 1)
            return true;
        return (c < 0xFE00 || c > 0xFE0F) && c != 0xFEFF && (c < 0x2000 || c > 0x206F) && SalTextIsZeroWidth(c);
    }
    static const CSalTextRange ranges[] = {// letters, digits and marks above the basic plane
                                           {0x10000, 0x100FA},
                                           {0x10107, 0x10133},
                                           {0x10140, 0x10178},
                                           {0x1018A, 0x1018B},
                                           {0x101FD, 0x1039D},
                                           {0x103A0, 0x103CF},
                                           {0x103D1, 0x10563},
                                           {0x10570, 0x10855},
                                           {0x10858, 0x10876},
                                           {0x10879, 0x1091B},
                                           {0x10920, 0x10939},
                                           {0x10980, 0x10A48},
                                           {0x10A60, 0x10A7E},
                                           {0x10A80, 0x10AC7},
                                           {0x10AC9, 0x10AEF},
                                           {0x10B00, 0x10B35},
                                           {0x10B40, 0x10B91},
                                           {0x10BA9, 0x10D6D},
                                           {0x10D6F, 0x10D85},
                                           {0x10E60, 0x10EAC},
                                           {0x10EB0, 0x10F54},
                                           {0x10F70, 0x10F85},
                                           {0x10FB0, 0x11046},
                                           {0x11052, 0x110BA},
                                           {0x110C2, 0x110C2},
                                           {0x110D0, 0x1113F},
                                           {0x11144, 0x11173},
                                           {0x11176, 0x111C4},
                                           {0x111C9, 0x111CC},
                                           {0x111CE, 0x111DA},
                                           {0x111DC, 0x111DC},
                                           {0x111E1, 0x11237},
                                           {0x1123E, 0x112A8},
                                           {0x112B0, 0x113D3},
                                           {0x113E1, 0x1144A},
                                           {0x11450, 0x11459},
                                           {0x1145E, 0x114C5},
                                           {0x114C7, 0x115C0},
                                           {0x115D8, 0x11640},
                                           {0x11644, 0x11659},
                                           {0x11680, 0x116B8},
                                           {0x116C0, 0x1173B},
                                           {0x11740, 0x1183A},
                                           {0x118A0, 0x11943},
                                           {0x11950, 0x119E1},
                                           {0x119E3, 0x11A3E},
                                           {0x11A47, 0x11A99},
                                           {0x11A9D, 0x11A9D},
                                           {0x11AB0, 0x11AF8},
                                           {0x11BC0, 0x11BE0},
                                           {0x11BF0, 0x11C40},
                                           {0x11C50, 0x11C6C},
                                           {0x11C72, 0x11EF6},
                                           {0x11F00, 0x11F42},
                                           {0x11F50, 0x11FD4},
                                           {0x12000, 0x1246E},
                                           {0x12480, 0x12FF0},
                                           {0x13000, 0x1342F},
                                           {0x13440, 0x16A69},
                                           {0x16A70, 0x16AF4},
                                           {0x16B00, 0x16B36},
                                           {0x16B40, 0x16B43},
                                           {0x16B50, 0x16D6C},
                                           {0x16D70, 0x16E96},
                                           {0x16F00, 0x16FE1},
                                           {0x16FE3, 0x1BC99},
                                           {0x1BC9D, 0x1BC9E},
                                           {0x1CCF0, 0x1CCF9},
                                           {0x1CF00, 0x1CF46},
                                           {0x1D165, 0x1D169},
                                           {0x1D16D, 0x1D172},
                                           {0x1D17B, 0x1D182},
                                           {0x1D185, 0x1D18B},
                                           {0x1D1AA, 0x1D1AD},
                                           {0x1D242, 0x1D244},
                                           {0x1D2C0, 0x1D2F3},
                                           {0x1D360, 0x1D6C0},
                                           {0x1D6C2, 0x1D6DA},
                                           {0x1D6DC, 0x1D6FA},
                                           {0x1D6FC, 0x1D714},
                                           {0x1D716, 0x1D734},
                                           {0x1D736, 0x1D74E},
                                           {0x1D750, 0x1D76E},
                                           {0x1D770, 0x1D788},
                                           {0x1D78A, 0x1D7A8},
                                           {0x1D7AA, 0x1D7C2},
                                           {0x1D7C4, 0x1D7FF},
                                           {0x1DA00, 0x1DA36},
                                           {0x1DA3B, 0x1DA6C},
                                           {0x1DA75, 0x1DA75},
                                           {0x1DA84, 0x1DA84},
                                           {0x1DA9B, 0x1E14E},
                                           {0x1E290, 0x1E2F9},
                                           {0x1E4D0, 0x1E5FA},
                                           {0x1E7E0, 0x1E959},
                                           {0x1EC71, 0x1ECAB},
                                           {0x1ECAD, 0x1ECAF},
                                           {0x1ECB1, 0x1ED2D},
                                           {0x1ED2F, 0x1EEBB},
                                           {0x1F100, 0x1F10C},
                                           {0x1FBF0, 0x323AF},
                                           {0xE0100, 0xE01EF}};
    return SalTextInRanges(c, ranges, _countof(ranges));
}

inline uint32_t SalTextFold(uint32_t c)
{
    if (c < 0x80)
        return c >= 'a' && c <= 'z' ? c - 32 : c;
    if (c < 0x10000)
        return SalTextTables().Fold[c];
    // the scripts with letter case above the basic plane
    if ((c >= 0x10428 && c <= 0x1044F) || (c >= 0x104D8 && c <= 0x104FB))
        return c - 0x28;
    if (c >= 0x10597 && c <= 0x105BC && c != 0x105A2 && c != 0x105B2 && c != 0x105BA)
        return c - 0x27;
    if (c >= 0x10CC0 && c <= 0x10CF2)
        return c - 0x40;
    if ((c >= 0x10D70 && c <= 0x10D85) || (c >= 0x118C0 && c <= 0x118DF) || (c >= 0x16E60 && c <= 0x16E7F))
        return c - 0x20;
    if (c >= 0x1E922 && c <= 0x1E943)
        return c - 0x22;
    return c;
}

// All characters equal to 'c' without regard to case, 'c' first; returns their number (at most 'max').
inline int SalTextVariants(uint32_t c, uint32_t* out, int max)
{
    int n = 0;
    out[n++] = c;
    uint32_t fold = SalTextFold(c);
    if (c < 0x80)
    {
        if (fold >= 'A' && fold <= 'Z' && n < max)
            out[n++] = c == fold ? c + 32 : fold;
        return n;
    }
    if (c < 0x10000)
    {
        const wchar_t* table = SalTextTables().Fold;
        for (uint32_t i = 0x80; i < 0x10000 && n < max; i++)
            if (table[i] == fold && i != c)
                out[n++] = i;
        return n;
    }
    for (uint32_t i = 0x10400; i < 0x1E950 && n < max; i++)
        if (i != c && SalTextFold(i) == fold)
            out[n++] = i;
    return n;
}

//
// detection
//

inline bool SalTextHasHighByte(const unsigned char* p, size_t size)
{
    size_t i = 0;
    for (; i + 32 <= size; i += 32)
    {
        uint64_t v[4];
        memcpy(v, p + i, 32);
        if ((v[0] | v[1] | v[2] | v[3]) & 0x8080808080808080ULL)
            return true;
    }
    for (; i < size; i++)
        if (p[i] & 0x80)
            return true;
    return false;
}

// true: valid UTF-8 with at least one character outside ASCII and no zero byte. 'whole' = nothing
// follows the sample; otherwise its last character may be cut.
inline bool SalTextIsUtf8(const unsigned char* p, size_t size, bool whole)
{
    if (!SalTextHasHighByte(p, size)) // most files of a content search
        return false;
    bool high = false;
    size_t i = 0;
    while (i < size)
    {
        if (p[i] == 0)
            return false;
        if (p[i] < 0x80)
        {
            i++;
            continue;
        }
        int len;
        uint32_t c = SalTextDecode(p + i, size - i, STE_UTF8, !whole, &len);
        if (len == 0)
            return true; // cut by the end of the sample
        if (len == 1 || (c == STE_BADCHAR && len != 3))
            return false;
        high = true;
        i += len;
    }
    return high;
}

// true: the content is UTF-16 in the order 'enc' for certain (research D1)
inline bool SalTextIsCertainUtf16(const unsigned char* p, size_t size, bool whole, int enc)
{
    if (whole && (size & 1) != 0)
        return false;
    size &= ~(size_t)1;
    if (size < 16 || memchr(p, 0, size) == NULL) // a clear share of ASCII characters is needed
        return false;
    const CSalTextTables* tables = NULL;
    size_t ascii = 0, swapped = 0;
    for (size_t i = 0; i < size; i += 2)
    {
        uint32_t c = SalTextUnit16(p + i, enc);
        if (c < 0x80)
        {
            if (c < 0x20 ? (c != '\t' && c != '\n' && c != '\r' && c != '\f') : c == 0x7F)
                return false;
            ascii++;
            continue;
        }
        if ((c & 0xFF) == 0 && (c >> 8) < 0x80)
            swapped++;
        if (c < 0xA0 || (c & 0xFFFE) == 0xFFFE || (c >= 0xFDD0 && c <= 0xFDEF))
            return false;
        if (c >= 0xD800 && c <= 0xDFFF)
        {
            int len;
            SalTextDecode(p + i, size - i, enc, !whole, &len);
            if (len == 0)
                break; // a pair cut by the end of the sample
            if (len != 4)
                return false;
            i += 2;
            continue;
        }
        if (tables == NULL)
            tables = &SalTextTables();
        if (((tables->Defined[c >> 3] >> (c & 7)) & 1) == 0)
            return false;
    }
    return ascii >= 4 && ascii * 10 >= size / 2 && swapped * 4 <= ascii;
}

inline int SalTextDetect(const unsigned char* p, size_t size, bool whole, int* bomLen)
{
    *bomLen = 0;
    if (p == NULL || size == 0)
        return STE_LEGACY;
    if (size >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF)
    {
        *bomLen = 3;
        return STE_UTF8;
    }
    if (size >= 2 && p[0] == 0xFF && p[1] == 0xFE && !(size >= 4 && p[2] == 0 && p[3] == 0))
    {
        *bomLen = 2;
        return STE_UTF16LE;
    }
    if (size >= 2 && p[0] == 0xFE && p[1] == 0xFF)
    {
        *bomLen = 2;
        return STE_UTF16BE;
    }
    if (SalTextIsUtf8(p, size, whole))
        return STE_UTF8;
    if (SalTextIsCertainUtf16(p, size, whole, STE_UTF16LE))
        return STE_UTF16LE;
    if (SalTextIsCertainUtf16(p, size, whole, STE_UTF16BE))
        return STE_UTF16BE;
    return STE_LEGACY;
}

// Zero bytes of a sample at even and at odd offsets (Find Files: which byte orders are worth a try in
// content whose encoding is not certain).
inline void SalTextCountZeros(const unsigned char* p, size_t size, size_t* even, size_t* odd)
{
    size_t n[2] = {0, 0};
    for (size_t i = 0; i < size; i++)
        if (p[i] == 0)
            n[i & 1]++;
    *even = n[0];
    *odd = n[1];
}

// UTF-8 text as code points (a broken byte as U+FFFD); returns their number, at most 'max'
inline int SalTextFromU8(const char* u8, int len, uint32_t* out, int max)
{
    int n = 0;
    for (int i = 0; i < len && n < max;)
    {
        int l;
        out[n++] = SalTextDecode((const unsigned char*)u8 + i, len - i, STE_UTF8, false, &l);
        i += l;
    }
    return n;
}

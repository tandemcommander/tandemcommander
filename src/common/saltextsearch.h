// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltextsearch.h (feature 530)
//
// Search for a text of any language in memory whose encoding is known. The text is prepared once for
// the encoding (every character with its case variants as bytes), the content is compared as it is -
// nothing is converted. A hit begins and ends at a character boundary.
//
//   CSalTextPattern::Set         prepares the text for UTF-8, UTF-16 LE / BE or a code page; FALSE when
//                                the text cannot stand in that code page or memory is low
//   CSalTextPattern::Forward     the first hit that begins at or behind 'from'
//   CSalTextPattern::Backward    the last hit that ends at or before 'end'
//   SalTextIsWholeWord           no letter or digit directly before or behind a hit
//
// Speed: the longest run of characters whose variants have equal lengths is searched by a skip table
// over sets of bytes (Horspool); the rest of the text is compared around it.
//
// Header-only; an object is used by one thread at a time (searching does not change it).
//
//*****************************************************************************

#include "saltextenc.h"
#include <stdlib.h>
#include <new>

#define SALTEXT_MAXVARIANTS 8 // variants of one character

struct CSalTextVariant
{
    unsigned char Bytes[4];
    unsigned char Len;
};

struct CSalTextElement
{
    CSalTextVariant Variant[SALTEXT_MAXVARIANTS];
    int Count;
    int EqualLen; // the length of all variants, 0 = they differ
};

class CSalTextPattern
{
protected:
    CSalTextElement* Elements;
    int Count;
    int MaxLen;
    int Unit;      // hits begin at multiples of it
    int RunFirst;  // the run searched by the skip table: elements ...
    int RunEnd;    // ... up to this one
    int RunLen;    // its bytes, 0 = no run
    int MinBefore; // the fewest bytes before the run
    int MinBehind; // the fewest bytes behind the run
    int SkipFwd[256];
    int SkipBack[256];

public:
    CSalTextPattern()
    {
        Elements = NULL;
        Count = MaxLen = 0;
    }
    ~CSalTextPattern() { Clear(); }
    CSalTextPattern(const CSalTextPattern&) = delete;
    CSalTextPattern& operator=(const CSalTextPattern&) = delete;

    void Clear()
    {
        free(Elements);
        Elements = NULL;
        Count = 0;
    }

    bool IsGood() const { return Count > 0; }

    // the most bytes a hit can take
    int GetMaxLen() const { return MaxLen; }

    // 'enc' STE_UTF8 / STE_UTF16xx, or STE_LEGACY for the code page 'codePage'
    bool Set(const uint32_t* text, int count, bool caseSensitive, int enc, UINT codePage = CP_ACP)
    {
        Clear();
        if (count <= 0)
            return false;
        Elements = (CSalTextElement*)malloc(count * sizeof(CSalTextElement));
        if (Elements == NULL)
            return false;
        Unit = SalTextUnit(enc);
        for (int i = 0; i < count; i++)
        {
            uint32_t variants[SALTEXT_MAXVARIANTS];
            int n = 1;
            variants[0] = text[i];
            if (!caseSensitive)
                n = SalTextVariants(text[i], variants, SALTEXT_MAXVARIANTS);
            CSalTextElement* e = Elements + i;
            e->Count = 0;
            for (int j = 0; j < n; j++)
            {
                CSalTextVariant* v = e->Variant + e->Count;
                int len = enc == STE_LEGACY ? ToCodePage(variants[j], codePage, v->Bytes)
                                            : SalTextEncode(variants[j], enc, v->Bytes);
                if (len == 0)
                    continue;
                v->Len = (unsigned char)len;
                e->EqualLen = e->Count == 0 || e->EqualLen == len ? len : 0;
                e->Count++;
            }
            if (e->Count == 0)
            {
                Clear();
                return false; // the code page does not hold this character
            }
        }
        Count = count;
        Prepare();
        return true;
    }

    // returns the offset of the hit, -1 = none; 'hitLen' = its bytes; 'anyOffset': a hit in UTF-16 may
    // begin at an odd offset too
    ptrdiff_t Forward(const unsigned char* buf, size_t size, size_t from, int* hitLen, bool anyOffset = false) const
    {
        if (Count == 0 || from > size)
            return -1;
        if (RunLen == 0)
        {
            for (size_t i = from; i < size; i += anyOffset ? 1 : Unit)
                if (MatchForward(buf, size, i, 0, hitLen))
                    return i;
            return -1;
        }
        size_t i = from + MinBefore;
        while (i + RunLen <= size)
        {
            int skip = SkipFwd[buf[i + RunLen - 1]];
            if (skip == 0)
            {
                ptrdiff_t hit = Check(buf, size, i, from, size, hitLen, anyOffset);
                if (hit >= 0)
                    return hit;
                skip = 1;
            }
            i += skip;
        }
        return -1;
    }

    ptrdiff_t Backward(const unsigned char* buf, size_t end, int* hitLen) const
    {
        if (Count == 0)
            return -1;
        if (RunLen == 0)
        {
            for (ptrdiff_t i = (ptrdiff_t)(end / Unit * Unit) - Unit; i >= 0; i -= Unit)
                if (MatchForward(buf, end, i, 0, hitLen))
                    return i;
            return -1;
        }
        ptrdiff_t i = (ptrdiff_t)end - MinBehind - RunLen;
        while (i >= 0)
        {
            int skip = SkipBack[buf[i]];
            if (skip == 0)
            {
                ptrdiff_t hit = Check(buf, end, i, 0, end, hitLen);
                if (hit >= 0)
                    return hit;
                skip = 1;
            }
            i -= skip;
        }
        return -1;
    }

protected:
    static int ToCodePage(uint32_t c, UINT codePage, unsigned char out[4])
    {
        wchar_t w[2], back[4];
        char a[8];
        int n = SalTextToUtf16(c, w);
        BOOL usedDefault = FALSE;
        int len = WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, w, n, a, 4, NULL, &usedDefault);
        if (len <= 0 || usedDefault ||
            MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, a, len, back, 4) != n || memcmp(back, w, n * sizeof(wchar_t)) != 0)
            return 0;
        memcpy(out, a, len);
        return len;
    }

    void Prepare()
    {
        RunFirst = RunEnd = RunLen = 0;
        int first = 0, len = 0;
        for (int i = 0; i <= Count; i++)
        {
            if (i < Count && Elements[i].EqualLen != 0)
            {
                len += Elements[i].EqualLen;
                continue;
            }
            if (len > RunLen)
            {
                RunFirst = first;
                RunEnd = i;
                RunLen = len;
            }
            first = i + 1;
            len = 0;
        }
        MinBefore = MinBehind = MaxLen = 0;
        for (int i = 0; i < Count; i++)
        {
            int max = 0;
            for (int j = 0; j < Elements[i].Count; j++)
                if (Elements[i].Variant[j].Len > max)
                    max = Elements[i].Variant[j].Len;
            MaxLen += max;
            if (i >= RunFirst && i < RunEnd)
                continue;
            int min = 4;
            for (int j = 0; j < Elements[i].Count; j++)
                if (Elements[i].Variant[j].Len < min)
                    min = Elements[i].Variant[j].Len;
            *(i < RunFirst ? &MinBefore : &MinBehind) += min;
        }
        for (int i = 0; i < 256; i++)
            SkipFwd[i] = SkipBack[i] = RunLen;
        int pos = 0;
        for (int i = RunFirst; i < RunEnd; i++)
        {
            for (int b = 0; b < Elements[i].EqualLen; b++, pos++)
                for (int j = 0; j < Elements[i].Count; j++)
                    SkipFwd[Elements[i].Variant[j].Bytes[b]] = RunLen - 1 - pos;
        }
        for (int i = RunEnd - 1; i >= RunFirst; i--)
        {
            for (int b = Elements[i].EqualLen - 1; b >= 0; b--)
            {
                pos--;
                for (int j = 0; j < Elements[i].Count; j++)
                    SkipBack[Elements[i].Variant[j].Bytes[b]] = pos;
            }
        }
    }

    // compares the elements from 'element' on with the content at 'pos'; 'len' = the bytes they take
    bool MatchForward(const unsigned char* buf, size_t size, size_t pos, int element, int* len) const
    {
        size_t p = pos;
        for (int i = element; i < Count; i++)
        {
            const CSalTextElement* e = Elements + i;
            int j = 0;
            for (; j < e->Count; j++)
                if (e->Variant[j].Len <= size - p && memcmp(buf + p, e->Variant[j].Bytes, e->Variant[j].Len) == 0)
                    break;
            if (j == e->Count)
                return false;
            p += e->Variant[j].Len;
        }
        *len = (int)(p - pos);
        return true;
    }

    // the run may stand at 'run'; the whole hit must lie in <from, end)
    ptrdiff_t Check(const unsigned char* buf, size_t size, size_t run, size_t from, size_t end, int* hitLen, bool anyOffset = false) const
    {
        if (Unit > 1 && !anyOffset && run % Unit != 0) // a multiple of the unit from 'buf'
            return -1;
        int len;
        if (!MatchForward(buf, size, run, RunFirst, &len))
            return -1;
        size_t p = run;
        for (int i = RunFirst - 1; i >= 0; i--)
        {
            const CSalTextElement* e = Elements + i;
            int j = 0;
            for (; j < e->Count; j++)
                if (e->Variant[j].Len <= p - from && memcmp(buf + p - e->Variant[j].Len, e->Variant[j].Bytes, e->Variant[j].Len) == 0)
                    break;
            if (j == e->Count)
                return -1;
            p -= e->Variant[j].Len;
        }
        if (run + len > end)
            return -1;
        *hitLen = (int)(run - p) + len;
        return p;
    }
};

// The hit <start, end) of the content 'buf' has no letter or digit (and no underscore with
// 'underscore' set - the rule of the viewer and of Find Files, not of the DB Viewer) directly before or behind it.
// STE_LEGACY: 'notAlphaNum' says it for every byte (the program's IsNotAlphaNorNum[]).
inline bool SalTextIsWholeWord(const unsigned char* buf, size_t size, size_t start, size_t end, int enc,
                               const BOOL* notAlphaNum, bool underscore = false)
{
    if (enc == STE_LEGACY)
        return (start == 0 || notAlphaNum[buf[start - 1]]) && (end >= size || notAlphaNum[buf[end]]);
    int len;
    if (start > 0)
    {
        const unsigned char* p = SalTextPrev(buf, buf + start, enc);
        uint32_t c = SalTextDecode(p, buf + start - p, enc, false, &len);
        if (SalTextIsWordChar(c) || (underscore && c == '_'))
            return false;
    }
    if (end >= size)
        return true;
    uint32_t c = SalTextDecode(buf + end, size - end, enc, false, &len);
    return !SalTextIsWordChar(c) && !(underscore && c == '_');
}

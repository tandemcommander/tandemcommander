// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltextgrep.h (feature 530)
//
// The content search of Find Files: is the text (or a match of the expression) in the file? The caller
// gives the file piece by piece; the encoding is decided from its beginning.
//
//   text          UTF-16 content: the text in that byte order. UTF-8 content: its UTF-8 form. Any other
//                 content: the UTF-8 form and the form in the code page, and where there are zero bytes
//                 (programs, databases) UTF-16 of both byte orders at any offset. An ASCII text has one
//                 form in every code page and is searched by the old CSearchData.
//   expression    line by line. ASCII expressions on ASCII lines and on lines in the code page go to the
//                 old byte engine (the answers and the speed stay); other lines are decoded.
//   bytes         hex mode: the bytes, nothing else.
//
// An object is used by one thread at a time.
//
//*****************************************************************************

#include "moore.h"
#include "regexp.h"
#include "saltextsearch.h"
#include "salregexu.h"

#define SALGREP_SAMPLE 16384 // the encoding is decided from this many first bytes
#define SALGREP_BLOCK 65536  // a text is searched in blocks of this size (even)
#define SALGREP_AROUND 4     // the character before / behind a hit fits in it

#define SALGREP_ERROR -1
#define SALGREP_NOTFOUND 0
#define SALGREP_FOUND 1

class CSalTextGrep
{
protected:
    enum CKind
    {
        kNone,
        kText,
        kBytes,
        kRegExp
    };

    CKind Kind;
    bool WholeWords;
    bool Ascii; // the text / expression has no character outside ASCII
    bool EolCRLF, EolCR, EolLF;
    const BOOL* NotAlphaNum; // for every byte in the code page: neither a letter nor a digit
    UINT CodePage;
    int LineLen;   // the longest line for an expression, in units
    size_t Around; // blocks overlap by this many bytes (even)
    size_t Block;

    CSearchData Bytes;       // hex mode, an ASCII text
    CSalTextPattern U8;      // a text outside ASCII
    CSalTextPattern Cp;      // the same in the code page; not good = the code page does not hold it
    CSalTextPattern Wide[2]; // UTF-16 LE, BE
    CRegularExpression RegExp;
    CSalRegExpU RegExpU;
    uint32_t* Line; // LineLen characters
    wchar_t* LineW;
    int Error; // of an expression, CRegExpErrors

    int Enc; // of the current file

public:
    CSalTextGrep()
    {
        Kind = kNone;
        NotAlphaNum = NULL;
        Line = NULL;
        LineW = NULL;
        LineLen = 0;
        Error = SREU_OK;
        Enc = STE_LEGACY;
        WholeWords = Ascii = EolCRLF = EolCR = EolLF = false;
        CodePage = CP_ACP;
        Around = 0;
        Block = SALGREP_BLOCK;
    }
    ~CSalTextGrep()
    {
        free(Line);
        free(LineW);
    }
    CSalTextGrep(const CSalTextGrep&) = delete;
    CSalTextGrep& operator=(const CSalTextGrep&) = delete;

    // hex mode; FALSE = low memory or no bytes
    BOOL SetBytes(const char* bytes, int len, BOOL caseSensitive, BOOL wholeWords, const BOOL* notAlphaNum)
    {
        Init(kBytes, wholeWords, notAlphaNum, CP_ACP);
        Bytes.Set(bytes, len, (WORD)(sfForward | (caseSensitive ? sfCaseSensitive : 0)));
        Around = (size_t)(len + 2 * SALGREP_AROUND + 1) & ~(size_t)1;
        return len > 0 && Bytes.IsGood();
    }

    // 'text' is UTF-8; FALSE = low memory or an empty text
    BOOL SetText(const char* text, BOOL caseSensitive, BOOL wholeWords, const BOOL* notAlphaNum, UINT codePage = CP_ACP)
    {
        Init(kText, wholeWords, notAlphaNum, codePage);
        int len = (int)strlen(text);
        uint32_t* chars = (uint32_t*)malloc((len + 1) * sizeof(uint32_t));
        if (chars == NULL)
            return FALSE;
        int count = SalTextFromU8(text, len, chars, len);
        Ascii = !SalTextHasHighByte((const unsigned char*)text, len);
        BOOL ok = count > 0 && Wide[0].Set(chars, count, caseSensitive != FALSE, STE_UTF16LE) &&
                  Wide[1].Set(chars, count, caseSensitive != FALSE, STE_UTF16BE);
        int maxLen = Wide[0].GetMaxLen();
        Cp.Clear();
        if (Ascii)
        {
            Bytes.Set(text, (WORD)(sfForward | (caseSensitive ? sfCaseSensitive : 0)));
            ok = ok && Bytes.IsGood();
        }
        else
        {
            ok = ok && U8.Set(chars, count, caseSensitive != FALSE, STE_UTF8);
            maxLen = maxLen > U8.GetMaxLen() ? maxLen : U8.GetMaxLen();
            if (Cp.Set(chars, count, caseSensitive != FALSE, STE_LEGACY, codePage))
                maxLen = maxLen > Cp.GetMaxLen() ? maxLen : Cp.GetMaxLen();
        }
        free(chars);
        Around = (size_t)(maxLen + 2 * SALGREP_AROUND + 1) & ~(size_t)1;
        return ok;
    }

    // 'expr' is UTF-8; FALSE = GetError()
    BOOL SetRegExp(const char* expr, BOOL caseSensitive, BOOL wholeWords, BOOL eolCRLF, BOOL eolCR, BOOL eolLF,
                   int lineLen, const BOOL* notAlphaNum, UINT codePage = CP_ACP)
    {
        Init(kRegExp, wholeWords, notAlphaNum, codePage);
        EolCRLF = eolCRLF != FALSE;
        EolCR = eolCR != FALSE;
        EolLF = eolLF != FALSE;
        int len = (int)strlen(expr);
        Ascii = !SalTextHasHighByte((const unsigned char*)expr, len);
        free(Line);
        free(LineW);
        LineLen = lineLen;
        Line = (uint32_t*)malloc((lineLen + 1) * sizeof(uint32_t));
        LineW = (wchar_t*)malloc((lineLen + 1) * sizeof(wchar_t));
        uint32_t* chars = (uint32_t*)malloc((len + 1) * sizeof(uint32_t));
        Error = SREU_LOWMEMORY;
        if (Line != NULL && LineW != NULL && chars != NULL)
        {
            int count = SalTextFromU8(expr, len, chars, len);
            Error = RegExpU.Set(chars, count, caseSensitive != FALSE, true);
            if (Error == SREU_OK && Ascii && !RegExp.Set(expr, (WORD)(sfForward | (caseSensitive ? sfCaseSensitive : 0))))
                Error = SREU_INTERNAL;
        }
        free(chars);
        return Error == SREU_OK;
    }
    int GetError() const { return Error; }

    // for the unit tests: an even number, more than two texts
    void SetBlock(size_t block) { Block = block; }

    // a new file: 'start' = its first 'size' bytes, 'whole' = that is all of it
    void Begin(const unsigned char* start, size_t size, bool whole)
    {
        int bom;
        size_t sample = min(size, (size_t)SALGREP_SAMPLE);
        Enc = Kind == kBytes ? STE_LEGACY : SalTextDetect(start, sample, whole && sample == size, &bom);
    }

    // A piece of the file at the offset 'offset'. Not found: '*next' = the bytes of the piece that are
    // done, the next piece begins there; > 0 for a piece of more than two blocks (two of the longest
    // lines), the whole piece when 'atEnd'. SALGREP_ERROR: low memory.
    int Search(const unsigned char* buf, size_t size, uint64_t offset, bool atEnd, const volatile BOOL* stop, size_t* next)
    {
        *next = size;
        if (Kind == kNone)
            return SALGREP_NOTFOUND;
        if (Kind != kRegExp)
            return SearchBlocks(buf, size, offset, atEnd, stop, next);
        if (SalTextIsUtf16(Enc))
        { // the lines of single bytes too, see SearchBlock
            size_t next1;
            int ret = SearchLines<2>(buf, size, Enc, offset, atEnd, stop, next);
            if (ret == SALGREP_NOTFOUND && !*stop)
            {
                ret = SearchLines<1>(buf, size, STE_LEGACY, offset, atEnd, stop, &next1);
                if (next1 < *next)
                    *next = next1 & ~(size_t)1;
            }
            return ret;
        }

        int ret = SearchLines<1>(buf, size, STE_LEGACY, offset, atEnd, stop, next);
        if (ret == SALGREP_NOTFOUND && Enc == STE_LEGACY && !*stop && memchr(buf, 0, size) != NULL)
        { // text in UTF-16 has its zero bytes at one parity
            size_t skip = (size_t)(offset & 1), even, odd;
            if (size > skip)
            {
                SalTextCountZeros(buf + skip, size - skip, &even, &odd);
                if ((even == 0) != (odd == 0))
                {
                    size_t next2;
                    ret = SearchLines<2>(buf + skip, size - skip, even == 0 ? STE_UTF16LE : STE_UTF16BE, offset + skip, atEnd, stop, &next2);
                    *next = min(*next, next2 + skip);
                }
            }
        }
        return ret;
    }

protected:
    void Init(CKind kind, BOOL wholeWords, const BOOL* notAlphaNum, UINT codePage)
    {
        Kind = kind;
        WholeWords = wholeWords != FALSE;
        NotAlphaNum = notAlphaNum;
        CodePage = codePage;
        Ascii = false;
        Enc = STE_LEGACY;
        Error = SREU_OK;
    }

    //
    // a text
    //

    int SearchBlocks(const unsigned char* buf, size_t size, uint64_t offset, bool atEnd, const volatile BOOL* stop, size_t* next)
    {
        size_t off = 0;
        while (!*stop)
        {
            size_t n = min(size - off, Block);
            bool last = off + n == size;
            if (SearchBlock(buf + off, n, offset + off == 0, last && atEnd))
                return SALGREP_FOUND;
            if (last)
            {
                *next = atEnd || n <= Around ? size : off + ((n - Around) & ~(size_t)1);
                return SALGREP_NOTFOUND;
            }
            off += n - Around;
        }
        return SALGREP_NOTFOUND;
    }

    bool SearchBlock(const unsigned char* buf, size_t size, bool atBegin, bool atEnd)
    {
        // UTF-16 content may go on in single bytes (a log two programs write to, a mark before ASCII text):
        // these are searched too, as they always were
        if (SalTextIsUtf16(Enc) && SearchForm(Wide[Enc == STE_UTF16BE], Enc, buf, size, atBegin, atEnd))
            return true;
        if (Kind == kBytes || Ascii)
        {
            if (SearchBytes(buf, size, atBegin, atEnd))
                return true;
            if (Kind == kBytes)
                return false;
        }
        else if (SalTextHasHighByte(buf, size))
        {
            if (SearchForm(U8, STE_UTF8, buf, size, atBegin, atEnd) ||
                Enc == STE_LEGACY && Cp.IsGood() && SearchForm(Cp, STE_LEGACY, buf, size, atBegin, atEnd))
            {
                return true;
            }
        }
        if (Enc != STE_LEGACY)
            return false;
        if (memchr(buf, 0, size) == NULL) // UTF-16 without a mark in other content: only where zero bytes are
            return false;
        return SearchForm(Wide[0], STE_UTF16LE, buf, size, atBegin, atEnd) ||
               SearchForm(Wide[1], STE_UTF16BE, buf, size, atBegin, atEnd);
    }

    bool SearchBytes(const unsigned char* buf, size_t size, bool atBegin, bool atEnd)
    {
        int len = Bytes.GetLength();
        int from = 0;
        while ((size_t)(from + len) <= size)
        {
            int hit = Bytes.SearchForward((const char*)buf, (int)size, from);
            if (hit < 0)
                return false;
            if (!IsHalfOfUnit(buf, size, hit, hit + len, atBegin, atEnd) &&
                (!WholeWords || IsWholeWord(Kind == kBytes ? -1 : STE_LEGACY, buf, size, hit, hit + len, atBegin, atEnd)))
            {
                return true;
            }
            from = hit + 1;
        }
        return false;
    }

    // One byte next to a zero byte is no text of single bytes in UTF-16 content, it is a half of a UTF-16
    // character. A byte at the edge of a block is judged in the block before / behind.
    bool IsHalfOfUnit(const unsigned char* buf, size_t size, size_t start, size_t end, bool atBegin, bool atEnd)
    {
        if (!SalTextIsUtf16(Enc) || end - start > 1)
            return false;
        return (start > 0 ? buf[start - 1] == 0 : !atBegin) || (end < size ? buf[end] == 0 : !atEnd);
    }

    bool SearchForm(const CSalTextPattern& form, int enc, const unsigned char* buf, size_t size, bool atBegin, bool atEnd)
    {
        size_t from = 0;
        while (from < size)
        {
            // UTF-16 in content that is not UTF-16 for certain may stand at an odd offset
            int len;
            ptrdiff_t hit = form.Forward(buf, size, from, &len, SalTextIsUtf16(enc) && Enc == STE_LEGACY);
            if (hit < 0)
                return false;
            if (!WholeWords || IsWholeWord(enc, buf, size, hit, hit + len, atBegin, atEnd))
                return true;
            from = hit + 1;
        }
        return false;
    }

    // a hit at the edge of a block whose neighbour is not there is judged in the block before / behind
    bool IsWholeWord(int enc, const unsigned char* buf, size_t size, size_t start, size_t end, bool atBegin, bool atEnd)
    {
        if (!atBegin && start < SALGREP_AROUND || !atEnd && size - end < SALGREP_AROUND)
            return false;
        if (enc >= 0 && SalTextIsUtf16(enc))
        {
            size_t odd = start & 1;
            return SalTextIsWholeWord(buf + odd, size - odd, start - odd, end - odd, enc, NotAlphaNum, true);
        }
        if (start > 0)
        {
            const unsigned char* p = buf + start - 1;
            if (enc >= 0 && *p >= 0x80)
                p = SalTextPrev(buf, buf + start, STE_UTF8);
            if (IsWordAt(enc, p, buf + start - p))
                return false;
        }
        return end >= size || !IsWordAt(enc, buf + end, size - end);
    }

    // the character at 'p' of UTF-8 / code page content belongs to a word; 'enc' -1 = bytes
    bool IsWordAt(int enc, const unsigned char* p, size_t avail)
    {
        if (enc >= 0 && *p >= 0x80)
        {
            int len;
            uint32_t c = SalTextDecode(p, avail, STE_UTF8, false, &len);
            if (len > 1)
                return SalTextIsWordChar(c);
            if (Enc == STE_UTF8)
                return false;
        }
        return *p == '_' || !NotAlphaNum[*p];
    }

    //
    // an expression
    //

    template <size_t unit>
    int SearchLines(const unsigned char* buf, size_t size, int enc, uint64_t offset, bool atEnd, const volatile BOOL* stop, size_t* next)
    {
        *next = size;
        size = size / unit * unit;
        size_t beg = 0;
        while (!*stop && beg < size)
        {
            size_t limit = min(beg + LineLen * unit, size);
            size_t end = beg;
            size_t nextBeg = 0;
            uint32_t all = 0; // the bits of the characters of the line
            for (; end < limit; end += unit)
            {
                uint32_t c = unit == 2 ? SalTextUnit16(buf + end, enc) : buf[end];
                if (c > '\r')
                {
                    all |= c;
                    continue;
                }
                if (c == '\r')
                {
                    bool more = end + unit < size;
                    if (EolCRLF && more && (unit == 2 ? SalTextUnit16(buf + end + unit, enc) : buf[end + unit]) == '\n')
                    {
                        nextBeg = end + 2 * unit;
                        break;
                    }
                    if (EolCR && (more || !EolCRLF || atEnd)) // it is known that there is no LF there
                    {
                        nextBeg = end + unit;
                        break;
                    }
                }
                else if (c == '\n' && EolLF || c == 0)
                {
                    nextBeg = end + unit;
                    break;
                }
            }
            if (nextBeg == 0)
            {
                if (end == size && !atEnd && beg > 0) // the line may continue in the next piece
                {
                    *next = beg;
                    return SALGREP_NOTFOUND;
                }
                if (end < size) // a line longer than the limit is cut, not inside a character
                {
                    size_t cut = SalTextAlign(buf + beg, buf + end, buf + size, unit == 2 ? enc : STE_UTF8) - buf;
                    if (cut > beg)
                        end = cut;
                }
                nextBeg = end;
            }
            int ret = SALGREP_NOTFOUND;
            if (unit == 2 || !SalTextIsUtf16(Enc) || end - beg > 1 || // else see IsHalfOfUnit
                (beg == 0 || buf[beg - 1] != 0) && (end == size || buf[end] != 0) && (nextBeg == size || buf[nextBeg] != 0))
            {
                ret = TestLine(buf + beg, end - beg, enc, all >= 0x80, offset + beg == 0);
            }
            if (ret != SALGREP_NOTFOUND)
                return ret;
            beg = nextBeg;
        }
        return SALGREP_NOTFOUND;
    }

    int TestLine(const unsigned char* line, size_t len, int enc, bool high, bool first)
    {
        int count = 0;
        if (!SalTextIsUtf16(enc))
        {
            bool u8 = high && (Enc == STE_UTF8 || SalTextIsUtf8(line, len, true));
            if (Ascii && !u8)
                return TestLineBytes(line, len);
            enc = STE_UTF8;
            if (high && !u8 && Enc == STE_LEGACY) // the code page
            {
                int n = MultiByteToWideChar(CodePage, 0, (const char*)line, (int)len, LineW, LineLen);
                line = (const unsigned char*)LineW;
                len = n * sizeof(wchar_t);
                enc = STE_UTF16LE;
            }
        }
        for (size_t i = 0; i < len && count < LineLen;)
        {
            int l;
            Line[count] = SalTextDecode(line + i, len - i, enc, false, &l);
            if (!first || count > 0 || i > 0 || Line[0] != 0xFEFF) // the mark of the file is in no line
                count++;
            i += l;
        }
        int from = 0;
        while (from <= count)
        {
            int foundLen;
            int found = RegExpU.Search(Line, count, from, &foundLen);
            if (found == -2)
                return LowMemory();
            if (found < 0)
                break;
            if (!WholeWords || !(found > 0 && IsWord(Line[found - 1])) &&
                                   !(found + foundLen < count && IsWord(Line[found + foundLen])))
            {
                return SALGREP_FOUND;
            }
            from = found + 1;
        }
        return SALGREP_NOTFOUND;
    }

    static bool IsWord(uint32_t c) { return c == '_' || SalTextIsWordChar(c); }

    int LowMemory()
    {
        Error = SREU_LOWMEMORY;
        return SALGREP_ERROR;
    }

    int TestLineBytes(const unsigned char* line, size_t len)
    {
        if (!RegExp.SetLine((const char*)line, (const char*)line + len))
            return LowMemory();
        int start = 0;
        do
        {
            int foundLen;
            int found = RegExp.SearchForward(start, foundLen);
            if (found == -1)
                break;
            if (!WholeWords || (found == 0 || line[found - 1] != '_' && NotAlphaNum[line[found - 1]]) &&
                                   ((size_t)(found + foundLen) >= len ||
                                    line[found + foundLen] != '_' && NotAlphaNum[line[found + foundLen]]))
            {
                return SALGREP_FOUND;
            }
            start = found + 1;
        } while ((size_t)start < len);
        return SALGREP_NOTFOUND;
    }
};

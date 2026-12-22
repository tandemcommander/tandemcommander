// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 530: the text rules of the viewer, Find Files and the DB Viewer - encodings, characters,
// search by case variants, expressions on characters, places on a line

#include "../common/saltextenc.h"
#include "../common/saltextsearch.h"
#include "../common/salregexu.h"
#include "../common/saltextlayout.h"
#include "../common/regexp.h"

#include <string>
#include <vector>

// what regexp.cpp (the byte engine the new one is compared with) needs from the program
BYTE LowerCase[256];
const char* RegExpErrorText(CRegExpErrors) { return "error"; }
#include "../common/saltextgrep.h"

static std::vector<uint32_t> Cp530(const wchar_t* w)
{
    std::vector<uint32_t> v;
    size_t len = wcslen(w);
    for (size_t i = 0; i < len;)
    {
        int l;
        v.push_back(SalTextDecode((const unsigned char*)(w + i), (len - i) * 2, STE_UTF16LE, false, &l));
        i += l / 2;
    }
    return v;
}

static std::string Enc530(const wchar_t* w, int enc, bool bom = false)
{
    std::string s;
    std::vector<uint32_t> v = Cp530(w);
    if (bom)
        v.insert(v.begin(), 0xFEFF);
    for (size_t i = 0; i < v.size(); i++)
    {
        unsigned char b[4];
        int n = SalTextEncode(v[i], enc, b);
        s.append((const char*)b, n);
    }
    return s;
}

static const unsigned char* U530(const std::string& s) { return (const unsigned char*)s.data(); }

static int Detect530(const std::string& s, bool whole = true, int* bom = NULL)
{
    int b;
    int enc = SalTextDetect(U530(s), s.size(), whole, &b);
    if (bom != NULL)
        *bom = b;
    return enc;
}

static void TestTextDetect530()
{
    const wchar_t* text = L"P\x159\xEDli\x161 \x17Elu\x165ou\x10Dk\xFD k\x16F\x148\r\n\x43F\x440\x438\x432\x435\x442 \xD83D\xDE00\r\n";
    int bom;
    for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
    {
        CHECK(Detect530(Enc530(text, enc), true, &bom) == enc && bom == 0);
        CHECK(Detect530(Enc530(text, enc, true), true, &bom) == enc && bom == (enc == STE_UTF8 ? 3 : 2));
        CHECK(Detect530(Enc530(L"", enc, true), true, &bom) == enc);
    }
    CHECK(Detect530(Enc530(L"plain ASCII text", STE_UTF16LE)) == STE_UTF16LE);
    CHECK(Detect530(Enc530(L"plain ASCII text", STE_UTF16BE)) == STE_UTF16BE);
    CHECK(Detect530("plain ASCII text") == STE_LEGACY);
    CHECK(Detect530("") == STE_LEGACY);
    // Chinese with U+4E00 (its bytes are an ASCII letter in the other order)
    CHECK(Detect530(Enc530(L"\x4E00\x4E2A abc def ghi \x4E00\r\n", STE_UTF16LE)) == STE_UTF16LE);
    // UTF-32 is not UTF-16
    CHECK(Detect530(std::string("\xFF\xFE\0\0a\0\0\0", 8)) == STE_LEGACY);
    // not certain: a zero unit, a control character, an odd size, a half pair, too short, no ASCII
    std::string le = Enc530(L"plain ASCII text", STE_UTF16LE);
    CHECK(Detect530(le + std::string("\0\0", 2)) == STE_LEGACY);
    CHECK(Detect530(le + std::string("\1\0", 2)) == STE_LEGACY);
    CHECK(Detect530(le + "a") == STE_LEGACY);
    CHECK(Detect530(le + std::string("\0\xD8", 2)) == STE_LEGACY);
    CHECK(Detect530(le + std::string("\0\xD8", 2), false) == STE_UTF16LE); // cut by the end of the sample
    CHECK(Detect530(le + "a", false) == STE_UTF16LE);
    CHECK(Detect530(le + std::string("\0\xD8"
                                     "a\0",
                                     4),
                    false) == STE_LEGACY);
    CHECK(Detect530(Enc530(L"abc", STE_UTF16LE)) == STE_LEGACY);
    CHECK(Detect530(Enc530(L"\x4E2D\x6587\x4E2D\x6587\x4E2D\x6587\x4E2D\x6587\x4E2D\x6587", STE_UTF16LE)) == STE_LEGACY);
    // numbers of 16 bits are not text
    std::string nums;
    for (int i = 0; i < 400; i++)
    {
        nums += (char)(i * 7);
        nums += (char)((i * 7) >> 8);
    }
    CHECK(Detect530(nums) == STE_LEGACY);
    // UTF-8: a code page text whose last byte looks like a lead byte; the same as a cut sample
    CHECK(Detect530("kav\xE1") == STE_LEGACY);
    CHECK(Detect530("kav\xE1", false) == STE_UTF8);
    CHECK(Detect530("\xC3\xA1 kav\xC3", false) == STE_UTF8);
    CHECK(Detect530("\xC3\xA1 kav\xE1z", false) == STE_LEGACY);
    CHECK(Detect530("\xED\xA0\x80 a") == STE_LEGACY); // a surrogate
    CHECK(Detect530("\xEF\xBF\xBD a") == STE_UTF8);   // the replacement character itself
    CHECK(Detect530(std::string("\xC3\xA1\0", 3)) == STE_LEGACY);
}

static void TestTextChars530()
{
    int len;
    CHECK(SalTextDecode((const unsigned char*)"\x3D\xD8\x00\xDE", 4, STE_UTF16LE, false, &len) == 0x1F600 && len == 4);
    CHECK(SalTextDecode((const unsigned char*)"\xD8\x3D\xDE\x00", 4, STE_UTF16BE, false, &len) == 0x1F600 && len == 4);
    CHECK(SalTextDecode((const unsigned char*)"\x3D\xD8", 2, STE_UTF16LE, false, &len) == STE_BADCHAR && len == 2);
    SalTextDecode((const unsigned char*)"\x3D\xD8", 2, STE_UTF16LE, true, &len);
    CHECK(len == 0);
    CHECK(SalTextDecode((const unsigned char*)"\x00\xDE\x3D\xD8", 4, STE_UTF16LE, false, &len) == STE_BADCHAR && len == 2);
    CHECK(SalTextDecode((const unsigned char*)"a", 1, STE_UTF16LE, false, &len) == STE_BADCHAR && len == 1);
    CHECK(SalTextDecode((const unsigned char*)"\xE4\xB8", 2, STE_UTF8, false, &len) == STE_BADCHAR && len == 1);
    SalTextDecode((const unsigned char*)"\xE4\xB8", 2, STE_UTF8, true, &len);
    CHECK(len == 0);
    CHECK(SalTextDecode((const unsigned char*)"\xE4", 1, STE_LEGACY, true, &len) == 0xE4 && len == 1);

    // back and forward meet at the same boundaries, also in broken content
    unsigned int seed = 530;
    for (int round = 0; round < 3000; round++)
    {
        static const unsigned char pick[] = {'a', 0xC3, 0xA1, 0xE4, 0xB8, 0xAD, 0xF0, 0x9F, 0x98, 0x80, 0x00, 0xD8, 0xDC, 0x3D};
        unsigned char b[24];
        int size = 1 + (seed = seed * 1103515245 + 12345) / 65536 % 24;
        for (int i = 0; i < size; i++)
            b[i] = pick[(seed = seed * 1103515245 + 12345) / 65536 % sizeof(pick)];
        for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
        {
            int n = SalTextIsUtf16(enc) ? size & ~1 : size;
            std::vector<int> fwd;
            for (int p = 0; p < n; p += len)
            {
                fwd.push_back(p);
                SalTextDecode(b + p, n - p, enc, false, &len);
                if (len < 1)
                {
                    CHECK(false);
                    len = n;
                }
            }
            bool same = true;
            const unsigned char* p = b + n;
            for (int i = (int)fwd.size() - 1; i >= 0 && same; i--)
            {
                p = SalTextPrev(b, p, enc);
                same = p == b + fwd[i];
            }
            CHECK(same);
            for (int o = 0; o < n && same; o += SalTextUnit(enc))
            {
                int start = 0;
                for (size_t i = 0; i < fwd.size() && fwd[i] <= o; i++)
                    start = fwd[i];
                same = SalTextAlign(b, b + o, b + n, enc) == b + start;
            }
            CHECK(same);
        }
    }

    CHECK(SalTextCells('a') == 1 && SalTextCells(0x4E2D) == 2 && SalTextCells(0x301) == 0 && SalTextCells(0x1F600) == 2);
    CHECK(SalTextCells(0x159) == 1 && SalTextCells(0x43F) == 1 && SalTextCells(0xFEFF) == 0 && SalTextCells(STE_BADCHAR) == 1);
    CHECK(SalTextCells(0xAC00) == 2 && SalTextCells(0x1161) == 0 && SalTextCells(0x20000) == 2 && SalTextCells(0x200D) == 0);
    CHECK(SalTextCells(0xAD) == 1 && SalTextCells(0xA0) == 1 && SalTextCells(0xFF21) == 2 && SalTextCells(0xFF71) == 1);

    CHECK(SalTextFold('a') == 'A' && SalTextFold('[') == '[' && SalTextFold(0x17E) == 0x17D && SalTextFold(0x44F) == 0x42F);
    CHECK(SalTextFold(0x131) != 'I' && SalTextFold(0x17F) != 'S' && SalTextFold(0xDF) != 'S');
    CHECK(SalTextFold(0x10428) == 0x10400 && SalTextFold(0x1F600) == 0x1F600);
    CHECK(SalTextFold(0x3C2) == SalTextFold(0x3C3)); // the two small sigmas
    uint32_t v[8];
    CHECK(SalTextVariants('k', v, 8) == 2 && v[0] == 'k' && v[1] == 'K');
    CHECK(SalTextVariants('1', v, 8) == 1);
    CHECK(SalTextVariants(0x44F, v, 8) == 2 && v[1] == 0x42F);
    CHECK(SalTextVariants(0x42F, v, 8) == 2 && v[1] == 0x44F);
    CHECK(SalTextVariants(0x10400, v, 8) == 2 && v[1] == 0x10428);
    int most = 0;
    for (uint32_t c = 0x80; c < 0x10000; c++)
        if (SalTextFold(c) != c)
        {
            int n = SalTextVariants(c, v, 8);
            if (n > most)
                most = n;
            c += 6; // a sample
        }
    CHECK(most >= 2 && most < 8);
    CHECK(SalTextIsDrawnMark(0x301) && SalTextIsDrawnMark(0x200D) && !SalTextIsDrawnMark(0xFEFF) && !SalTextIsDrawnMark(0x202E));
    CHECK(SalTextIsWholeWord((const unsigned char*)"_a_", 3, 1, 2, STE_UTF8, NULL) &&
          !SalTextIsWholeWord((const unsigned char*)"_a ", 3, 1, 2, STE_UTF8, NULL, true) &&
          !SalTextIsWholeWord((const unsigned char*)" a_", 3, 1, 2, STE_UTF8, NULL, true));
    CHECK(SalTextIsWordChar('a') && SalTextIsWordChar('0') && !SalTextIsWordChar('_') && !SalTextIsWordChar(' '));
    CHECK(SalTextIsWordChar(0x17E) && SalTextIsWordChar(0x43F) && SalTextIsWordChar(0x4E2D) && SalTextIsWordChar(0x301));
    CHECK(!SalTextIsWordChar(0x1F600) && SalTextIsWordChar(0x20000) && !SalTextIsWordChar(0xFEFF) && !SalTextIsWordChar(0x200B));
    CHECK(!SalTextIsWordChar(0x2013) && !SalTextIsWordChar(STE_BADCHAR) && !SalTextIsWordChar(0x3002));
    CHECK(!SalTextHasHighByte((const unsigned char*)"0123456789012345678901234567890123456789", 40));
    for (int i = 0; i < 40; i++)
    {
        char s[41] = "0123456789012345678901234567890123456789";
        s[i] = (char)0x80;
        CHECK(SalTextHasHighByte((const unsigned char*)s, 40));
    }
}

static ptrdiff_t Find530(const wchar_t* pat, const std::string& s, int enc, bool cs, bool fwd, size_t pos, int* len, UINT cp = 1250)
{
    std::vector<uint32_t> p = Cp530(pat);
    CSalTextPattern t;
    if (!t.Set(p.data(), (int)p.size(), cs, enc, cp))
        return -2;
    return fwd ? t.Forward(U530(s), s.size(), pos, len) : t.Backward(U530(s), pos, len);
}

static void TestTextSearch530()
{
    int len;
    const wchar_t* text = L"\x43F\x440\x438\x432\x435\x442, \x41F\x420\x418\x412\x415\x422 a \x43F\x440\x438\x432\x435\x442\x44B"; // privet, PRIVET a privety
    for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
    {
        std::string s = Enc530(text, enc);
        const wchar_t* w = L"\x43F\x440\x438\x432\x435\x442";
        size_t second = Enc530(L"\x43F\x440\x438\x432\x435\x442, ", enc).size();
        size_t third = Enc530(L"\x43F\x440\x438\x432\x435\x442, \x41F\x420\x418\x412\x415\x422 a ", enc).size();
        CHECK(Find530(w, s, enc, false, true, 0, &len) == 0 && len == 12);
        CHECK(Find530(w, s, enc, false, true, SalTextUnit(enc), &len) == (ptrdiff_t)second);
        CHECK(Find530(w, s, enc, true, true, 1, &len) == (ptrdiff_t)third);
        CHECK(Find530(w, s, enc, false, false, s.size(), &len) == (ptrdiff_t)third);
        CHECK(Find530(w, s, enc, false, false, third + 11, &len) == (ptrdiff_t)second);
        CHECK(Find530(w, s, enc, true, false, third + 11, &len) == 0);
        CHECK(Find530(w, s, enc, true, false, 11, &len) == -1);
        CHECK(Find530(L"\x43F\x440\x438\x432\x456", s, enc, false, true, 0, &len) == -1);
        CHECK(SalTextIsWholeWord(U530(s), s.size(), 0, 12, enc, NULL));
        CHECK(!SalTextIsWholeWord(U530(s), s.size(), third, third + 12, enc, NULL));
        CHECK(!SalTextIsWholeWord(U530(s), s.size(), third + 2, s.size(), enc, NULL));
    }
    // UTF-16: never at an odd offset
    std::string odd("\0a\0b\0c", 6);
    CHECK(Find530(L"b", odd, STE_UTF16LE, true, true, 0, &len) == -1);
    CHECK(Find530(L"b", odd, STE_UTF16BE, true, true, 0, &len) == 2);
    CHECK(Find530(L"b", odd, STE_UTF16LE, true, false, 6, &len) == -1);
    // variants of different lengths in UTF-8: U+2C65 (3 bytes) and U+023A (2 bytes)
    for (int fwd = 0; fwd <= 1; fwd++)
    {
        std::string s = "x\xC8\xBA"
                        "bc-";
        size_t from = fwd ? 0 : s.size();
        CHECK(Find530(L"\x2C65"
                      L"bc",
                      s, STE_UTF8, false, fwd != 0, from, &len) == 1 &&
              len == 4);
        CHECK(Find530(L"x\x2C65", s, STE_UTF8, false, fwd != 0, from, &len) == 0 && len == 3);
        CHECK(Find530(L"\x2C65", s, STE_UTF8, false, fwd != 0, from, &len) == 1 && len == 2);
        CHECK(Find530(L"x\x2C65"
                      L"bc",
                      s, STE_UTF8, false, fwd != 0, from, &len) == 0 &&
              len == 5);
        CHECK(Find530(L"\x2C65", s, STE_UTF8, true, fwd != 0, from, &len) == -1);
    }
    CHECK(Find530(L"x\x2C65", "x\xC8\xBA", STE_UTF8, false, true, 1, &len) == -1); // begins before 'from'
    CHECK(Find530(L"\x2C65"
                  L"b",
                  "\xC8\xBA"
                  "b",
                  STE_UTF8, false, false, 2, &len) == -1);
    // code page: exact characters only
    CHECK(Find530(L"\x17Elut\xFD", "a \x8E"
                                   "LUT\xDD",
                  STE_LEGACY, false, true, 0, &len) == 2 &&
          len == 5);
    CHECK(Find530(L"\x17Elut\xFD", "a \x8E"
                                   "LUT\xDD",
                  STE_LEGACY, true, true, 0, &len) == -1);
    CHECK(Find530(L"\x43F", "a", STE_LEGACY, false, true, 0, &len) == -2);
    CHECK(Find530(L"\xF5\xE3", "a", STE_LEGACY, false, true, 0, &len) == -2); // a with tilde is not in 1250: no look-alike

    // against a slow search, random texts over a small alphabet
    unsigned int seed = 7;
#define R530(n) ((seed = seed * 1103515245 + 12345) / 65536 % (n))
    static const wchar_t* letters = L"aAb\x17E\x17D\x2C65\x23A\x4E2D";
    for (int round = 0; round < 20000; round++)
    {
        wchar_t t[24], p[5];
        int tn = R530(23), pn = 1 + R530(4);
        for (int i = 0; i < tn; i++)
            t[i] = letters[R530(8)];
        t[tn] = 0;
        for (int i = 0; i < pn; i++)
            p[i] = letters[R530(8)];
        p[pn] = 0;
        int enc = STE_UTF8 + R530(3);
        bool cs = R530(2) != 0;
        std::vector<int> off; // byte offset of every character
        std::string s;
        for (int i = 0; i <= tn; i++)
        {
            off.push_back((int)s.size());
            if (i < tn)
            {
                wchar_t one[2] = {t[i], 0};
                s += Enc530(one, enc);
            }
        }
        int fromC = R530(tn + 1);
        int first = -1, last = -1, firstLen = 0, lastLen = 0;
        for (int i = 0; i + pn <= tn; i++)
        {
            bool hit = true;
            for (int j = 0; j < pn && hit; j++)
                hit = cs ? t[i + j] == p[j] : SalTextFold(t[i + j]) == SalTextFold(p[j]);
            if (!hit)
                continue;
            if (first < 0 && i >= fromC)
            {
                first = off[i];
                firstLen = off[i + pn] - off[i];
            }
            if (i + pn <= fromC)
            {
                last = off[i];
                lastLen = off[i + pn] - off[i];
            }
        }
        bool okF = Find530(p, s, enc, cs, true, off[fromC], &len) == first && (first < 0 || len == firstLen);
        bool okB = Find530(p, s, enc, cs, false, off[fromC], &len) == last && (last < 0 || len == lastLen);
        CHECK(okF && okB);
        if (!okF || !okB)
            break;
    }
}

static int Rx530(const wchar_t* pat, const wchar_t* line, bool cs, bool fwd, int pos, int* len, int* error = NULL)
{
    std::vector<uint32_t> p = Cp530(pat), l = Cp530(line);
    CSalRegExpU r;
    int e = r.Set(p.data(), (int)p.size(), cs, fwd);
    if (error != NULL)
        *error = e;
    if (e != 0)
        return -3;
    return r.Search(l.data(), (int)l.size(), pos < 0 ? (int)l.size() : pos, len);
}

static void TestTextRegExp530()
{
    int len, err;
    for (int i = 0; i < 256; i++)
        LowerCase[i] = (BYTE)(i >= 'A' && i <= 'Z' ? i + 32 : i);
    CHECK(Rx530(L"\x43F.+\x442", L"a \x43F\x440\x438\x432\x435\x442!", true, true, 0, &len) == 2 && len == 6);
    CHECK(Rx530(L"\x41F.+\x422", L"a \x43F\x440\x438\x432\x435\x442!", false, true, 0, &len) == 2 && len == 6);
    CHECK(Rx530(L"\x41F.+\x422", L"a \x43F\x440\x438\x432\x435\x442!", true, true, 0, &len) == -1);
    CHECK(Rx530(L"[\x430-\x44F]+", L"abc \x41F\x440\x438", true, true, 0, &len) == 5 && len == 2);
    CHECK(Rx530(L"[\x430-\x44F]+", L"abc \x41F\x440\x438", false, true, 0, &len) == 4 && len == 3);
    CHECK(Rx530(L"[^\x430-\x44F ]+", L"\x41F\x440 b", false, true, 0, &len) == 3 && len == 1);
    CHECK(Rx530(L"[^a]", L"A", false, true, 0, &len) == -1);
    CHECK(Rx530(L"^.$", L"\xD83D\xDE00", true, true, 0, &len) == 0 && len == 1); // a pair is one character
    CHECK(Rx530(L"[\xD83D\xDE00-\xD83D\xDE05]", L"a\xD83D\xDE01", false, true, 0, &len) == 1 && len == 1);
    CHECK(Rx530(L"[\x10D7]", L"a", false, true, 0, &len) == -1);
    // backward: from the end, limits of the line
    CHECK(Rx530(L"\x43F[a-z]*", L"\x43F"
                                L"ab \x43F"
                                L"cd",
                true, false, -1, &len) == 4 &&
          len == 3);
    CHECK(Rx530(L"\x43F[a-z]*", L"\x43F"
                                L"ab \x43F"
                                L"cd",
                true, false, 5, &len) == 4 &&
          len == 1);
    CHECK(Rx530(L"\x43F[a-z]*", L"\x43F"
                                L"ab \x43F"
                                L"cd",
                true, false, 4, &len) == 0 &&
          len == 3);
    CHECK(Rx530(L"b$", L"ab", true, false, -1, &len) == 1 && Rx530(L"b$", L"abc", true, false, 2, &len) == -1);
    CHECK(Rx530(L"^a", L"aa", true, false, -1, &len) == 0 && Rx530(L"^a", L"aa", true, true, 1, &len) == -1);
    // no exponential time, no recursion over the text
    std::wstring a(9000, L'a');
    CHECK(Rx530(L"(a|aa|aaa)+(a|aa)+(a+|b)*c", a.c_str(), true, true, 0, &len) == -1);
    CHECK(Rx530(L"(a|b)+", a.c_str(), true, true, 0, &len) == 0 && len == 9000);
    Rx530(L"[b-a]", L"", true, true, 0, &len, &err);
    CHECK(err == reeInvalidRange);

    // the same answers as the byte engine on ASCII, all four ways
    unsigned int seed = 11;
    static const char alphabet[] = "aabbcAB..[]^$(())||**++??\\-";
    int valid = 0;
    for (int round = 0; round < 60000; round++)
    {
        char pat[12], line[14];
        wchar_t wpat[12], wline[14];
        int pn = 1 + R530(10), ln = R530(13);
        for (int i = 0; i < pn; i++)
            wpat[i] = pat[i] = alphabet[R530(sizeof(alphabet) - 1)];
        wpat[pn] = pat[pn] = 0;
        for (int i = 0; i < ln; i++)
            wline[i] = line[i] = "abcAB-"[R530(6)];
        wline[ln] = line[ln] = 0;
        bool cs = R530(2) != 0, fwd = R530(2) != 0;
        int pos = R530(ln + 1);
        if (strchr(pat, '[') != NULL && (!cs || (!fwd && strchr(pat, '\\') != NULL)))
            continue; // known: the byte engine lowers a range before it reads it, reversing takes \ in a class for an escape
        CRegularExpression old;
        if (!old.Set(pat, (WORD)((cs ? sfCaseSensitive : 0) | (fwd ? sfForward : 0))))
        {
            Rx530(wpat, wline, cs, fwd, pos, &len, &err);
            if (err == 0)
                printf("only the byte engine refuses: %s\n", pat);
            CHECK(err != 0);
            continue;
        }
        valid++;
        int oldLen = 0;
        old.SetLine(line, line + ln);
        int o = fwd ? old.SearchForward(pos, oldLen) : old.SearchBackward(pos, oldLen);
        int n = Rx530(wpat, wline, cs, fwd, pos, &len, &err);
        bool same = err == 0 && o == n && (o < 0 || oldLen == len);
        CHECK(same);
        if (!same)
        {
            printf("'%s' in '%s' cs %d fwd %d pos %d: byte engine %d/%d, new %d/%d error %d\n", pat, line, cs, fwd, pos, o, oldLen, n, len, err);
            break;
        }
    }
    CHECK(valid > 5000);
}

static void TestTextPlace530()
{
    CHECK(SalTextPlace('a', 9, 10, 8, false) == 1 && SalTextPlace('a', 10, 10, 8, false) == -1);
    CHECK(SalTextPlace(0x4E2D, 8, 10, 8, false) == 2 && SalTextPlace(0x4E2D, 9, 10, 8, false) == -1);
    CHECK(SalTextPlace(0x4E2D, 0, 1, 8, true) == 2); // one character always stands on a line
    CHECK(SalTextPlace(0x301, 10, 10, 8, false) == 0);
    CHECK(SalTextPlace('\t', 3, 0, 8, false) == 5 && SalTextPlace('\t', 3, 6, 8, false) == 3);
    CHECK(SalTextPlace('\t', 10, 10, 8, false) == -1 && SalTextPlace('\t', 8, 10, 8, false) == 2);
    CHECK(SalTextPlace('a', 3000000000LL, 0, 8, false) == 1);
}

// the whole content in pieces of 'piece' bytes as Find Files maps it; the piece grows when nothing was done
static int Grep530(CSalTextGrep& g, const std::string& s, size_t piece = 0)
{
    static BOOL stop = FALSE;
    // copies on the heap: a read outside the piece is a read outside the block
    size_t size = s.size(), off = 0;
    if (piece == 0)
        piece = size + 1;
    g.Begin(U530(s), min(size, max(piece, (size_t)SALGREP_SAMPLE)), piece >= size);
    while (off < size)
    {
        size_t n = min(piece, size - off), next = 0;
        std::vector<unsigned char> buf(s.begin() + off, s.begin() + off + n);
        int ret = g.Search(buf.data(), n, off, off + n == size, &stop, &next);
        if (ret != SALGREP_NOTFOUND)
            return ret;
        if (next == 0 || next > n)
            return -100; // no progress
        off += next;
    }
    return SALGREP_NOTFOUND;
}

static void TestTextGrep530()
{
    static BOOL notAlphaNum[256];
    for (int i = 0; i < 256; i++) // 1250
    {
        char c = (char)i;
        wchar_t w[2];
        LowerCase[i] = (BYTE)(UINT_PTR)CharLowerA((LPSTR)(UINT_PTR)i);
        notAlphaNum[i] = MultiByteToWideChar(1250, 0, &c, 1, w, 2) != 1 || !IsCharAlphaNumericW(w[0]);
    }
    const wchar_t* text = L"first\r\nxx Hello \x43F\x440\x438\x432\x435\x442 world, \x4E2D\x6587 _p\x159\xEDli\x161_ k\x16F\x148.\r\n\xD83D\xDE00z";
    std::string cp = "first\r\nxx Hello world, _p\xF8\xEDli\x9A_ k\xF9\xF2.\r\n";
    struct
    {
        const wchar_t* Text;
        bool Case, Whole;
        bool Uni, Cp; // found in the Unicode encodings / in the code page
    } rows[] = {
        {L"HELLO", false, true, true, true},
        {L"HELLO", true, false, false, false},
        {L"\x41F\x420\x418\x412\x415\x422", false, true, true, false},
        {L"\x41F\x420\x418\x412\x415\x422", true, false, false, false},
        {L"\x440\x438\x432", false, false, true, false},
        {L"\x440\x438\x432", false, true, false, false},
        {L"P\x158\xCDLI\x160", false, false, true, true},
        {L"P\x158\xCDLI\x160", false, true, false, false}, // underscores around
        {L"K\x16E\x147", false, true, true, true},
        {L"\x4E2D\x6587", false, true, true, false},
        {L"\xD83D\xDE00", false, false, true, false},
        {L"worlds", false, false, false, false},
    };
    std::string pad(40000, 'x'), junk("\x01\x00\x00\x02\x00\x00\x00", 7);
    pad += "\r\n";
    for (int i = 0; i < _countof(rows); i++)
    {
        CSalTextGrep g;
        CHECK(g.SetText(Enc530(rows[i].Text, STE_UTF8).c_str(), rows[i].Case, rows[i].Whole, notAlphaNum, 1250));
        for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
        {
            CHECK(Grep530(g, Enc530(text, enc, true)) == (int)rows[i].Uni);
            CHECK(Grep530(g, Enc530(text, enc)) == (int)rows[i].Uni);
            CHECK(Grep530(g, junk + Enc530(text, enc) + junk) == (int)rows[i].Uni);          // an odd offset in a program
            CHECK(Grep530(g, junk + "\x01" + Enc530(text, enc) + junk) == (int)rows[i].Uni); // and an even one
        }
        CHECK(Grep530(g, pad + Enc530(text, STE_UTF8)) == (int)rows[i].Uni); // letters behind the sample
        CHECK(Grep530(g, cp) == (int)rows[i].Cp);
        CHECK(Grep530(g, pad + cp) == (int)rows[i].Cp);
    }

    // random contents: every piece and block size gives the answer of the whole, and the plain ASCII search
    // that of CSearchData
    const wchar_t* alphabet = L"abA_ .\x159\x158\x43F\x41F\x4E2D";
    int found = 0;
    unsigned seed = 7;
    for (int round = 0; round < 6000; round++)
    {
        int enc = R530(4);
        bool ascii = enc == STE_LEGACY || R530(3) == 0;
        std::wstring t, content;
        int tn = 1 + R530(4), cn = 100 + R530(500);
        for (int i = 0; i < tn; i++)
            t += alphabet[R530(ascii ? 6 : 11)];
        for (int i = 0; i < cn; i++)
            content += i % 7 == 3 || R530(3) == 0 ? alphabet[R530(ascii ? 6 : 11)] : L'x';
        bool cs = R530(2) != 0, whole = R530(2) != 0;
        CSalTextGrep g;
        CHECK(g.SetText(Enc530(t.c_str(), STE_UTF8).c_str(), cs, whole, notAlphaNum, 1250));
        std::string data = Enc530(content.c_str(), enc == STE_LEGACY ? STE_UTF8 : enc, enc != STE_LEGACY);
        int all = Grep530(g, data);
        found += all;
        g.SetBlock(64 + 2 * R530(40));
        int pieces = Grep530(g, data, 130 + 2 * R530(100));
        CHECK(all == pieces);
        if (all != pieces)
        {
            printf("grep round %d: whole %d, pieces %d\n", round, all, pieces);
            break;
        }
        if (enc == STE_LEGACY && !whole)
        {
            CSearchData old;
            old.Set(Enc530(t.c_str(), STE_UTF8).c_str(), (WORD)(sfForward | (cs ? sfCaseSensitive : 0)));
            CHECK((old.SearchForward(data.c_str(), (int)data.size(), 0) >= 0) == (all == 1));
        }
    }
    CHECK(found > 1000 && found < 5000);

    // UTF-16 content that goes on in single bytes: these are found as before 530, a half of a UTF-16
    // character is not taken for a text
    for (int be = 0; be < 2; be++)
    {
        int enc = be ? STE_UTF16BE : STE_UTF16LE;
        std::string bytes = "\r\nerror: disk full\r\n\r\nq p\xC5\x99\xC3\xADliv\r\nz\r\n";
        std::string wide = Enc530(L"Log started \x43F\x440 a bc\r\nx\r\n", enc, true);
        std::string big = wide;
        while (big.size() < 40000)
            big += Enc530(L"Log goes on\r\n", enc);
        std::string files[] = {wide + bytes, std::string(be ? "\xFE\xFF" : "\xFF\xFE", 2) + bytes, big + bytes, big.substr(2) + bytes};
        struct
        {
            const wchar_t* Text;
            bool RegExp, Whole, Found, InWide;
        } mixed[] = {
            {L"error: disk", false, false, true, false},
            {L"ERROR", false, true, true, false},
            {L"rror", false, true, false, false},
            {L"P\x158\xCDLIV", false, true, true, false},
            {L"q", false, true, true, false},
            {L"error: d.sk", true, false, true, false},
            {L"^q p\x159.liv$", true, false, true, false},
            {L"^$", true, false, true, false},
            {L"^z$", true, false, true, false},
            {L"^L$", true, false, false, false}, // the bytes 'L', 0
            {L"^s$", true, false, false, false},
            {L"b", false, true, false, false}, // of "bc"
            {L"^Log .*", true, false, false, true},
        };
        for (int i = 0; i < _countof(mixed); i++)
            for (int f = 0; f < _countof(files) + 2; f++)
                for (int piece = 0; piece < 700; piece += 350)
                {
                    CSalTextGrep g;
                    std::string t = Enc530(mixed[i].Text, STE_UTF8);
                    CHECK(mixed[i].RegExp ? g.SetRegExp(t.c_str(), FALSE, mixed[i].Whole, TRUE, TRUE, TRUE, 100, notAlphaNum, 1250)
                                          : g.SetText(t.c_str(), FALSE, mixed[i].Whole, notAlphaNum, 1250));
                    if (piece != 0)
                        g.SetBlock(64);
                    bool pure = f >= _countof(files);
                    int want = mixed[i].InWide ? f != 1 : mixed[i].Found && !pure;
                    int got = Grep530(g, pure ? (f == _countof(files) ? wide : big) : files[f], piece);
                    CHECK(got == want);
                    if (got != want)
                        printf("mixed %d, file %d, piece %d, BE %d: %d\n", i, f, piece, be, got);
                }
    }

    // hex mode: bytes only
    {
        CSalTextGrep g;
        CHECK(g.SetBytes("\x3F\x04", 2, TRUE, FALSE, notAlphaNum));
        CHECK(Grep530(g, Enc530(text, STE_UTF16LE, true)) == 1 && Grep530(g, Enc530(text, STE_UTF8)) == 0);
        CHECK(!g.SetBytes("", 0, TRUE, FALSE, notAlphaNum));
        CHECK(!g.SetText("", TRUE, FALSE, notAlphaNum));
    }

    // expressions
    struct
    {
        const wchar_t* Expr;
        bool Case, Whole;
        bool Uni, Cp;
    } exprs[] = {
        {L"^xx .*world", false, false, true, true},
        {L"^first$", false, false, true, true}, // the mark is not on the line
        {L"^FIRST$", true, false, false, false},
        {L"o .{160}", false, false, false, false}, // no counts in this syntax
        {L"o .....,", false, false, false, true},
        {L"o ...... w", false, false, true, false}, // six letters, not twelve bytes
        {L"\x41F[\x430-\x44F]+ ", false, false, true, false},
        {L"\x440\x438\x432+", false, true, false, false},
        {L"P\x158.LI\x160", false, false, true, true},
        {L"K\x16E.", false, true, true, true},
        {L"^\xD83D\xDE00.$", false, false, true, false},
    };
    for (int i = 0; i < _countof(exprs); i++)
    {
        CSalTextGrep g;
        BOOL set = g.SetRegExp(Enc530(exprs[i].Expr, STE_UTF8).c_str(), exprs[i].Case, exprs[i].Whole, TRUE, TRUE, TRUE, 100, notAlphaNum, 1250);
        CHECK(set);
        for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
        {
            int a = Grep530(g, Enc530(text, enc, true)), b = Grep530(g, Enc530(text, enc)), c = Grep530(g, std::string(3000, 'x') + "\n" + Enc530(text, STE_UTF8), 1111);
            CHECK(a == (int)exprs[i].Uni && b == (int)exprs[i].Uni && c == (int)exprs[i].Uni);
            if (a != (int)exprs[i].Uni || b != (int)exprs[i].Uni || c != (int)exprs[i].Uni)
                printf("expression %d, encoding %d: %d %d %d\n", i, enc, a, b, c);
        }
        int a = Grep530(g, cp);
        CHECK(a == (int)exprs[i].Cp);
        if (a != (int)exprs[i].Cp)
            printf("expression %d in the code page: %d\n", i, a);
    }
    {
        CSalTextGrep g;
        CHECK(!g.SetRegExp("a(b", FALSE, FALSE, TRUE, TRUE, TRUE, 100, notAlphaNum) && g.GetError() == SREU_UNMATCHEDPAREN);
        // UTF-16 lines without a mark that are too few to be certain, at an odd offset of the pieces
        CHECK(g.SetRegExp("^a.c$", FALSE, FALSE, TRUE, TRUE, TRUE, 100, notAlphaNum));
        CHECK(Grep530(g, Enc530(L"\r\nabc\r\n", STE_UTF16LE)) == 1 && Grep530(g, Enc530(L"\r\nabc\r\n", STE_UTF16BE)) == 1);
        // a line far over the limit in a content of more pieces: goes on (it stood still before 530)
        std::string lines = std::string(5000, 'y') + "\r\nabc\r\n";
        for (int piece = 250; piece < 300; piece++)
            CHECK(Grep530(g, lines, piece) == 1);
        for (int enc = STE_UTF8; enc <= STE_UTF16BE; enc++)
            for (int piece = 500; piece < 560; piece += 2)
            {
                std::wstring w(700, L'\x43F');
                CHECK(Grep530(g, Enc530((w + L"\r\nabc\r\n" + w).c_str(), enc, true), piece) == 1);
            }
    }
}

static void TestTextEnc530()
{
    TestTextGrep530();
    TestTextDetect530();
    TestTextChars530();
    TestTextSearch530();
    TestTextRegExp530();
    TestTextPlace530();
}

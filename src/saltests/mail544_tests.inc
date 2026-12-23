// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 544: Files > Email - the subject, the unsent message file, its name and age, the program of a
// registered command, the names a code page carries (src/common/salmaildraft.h).

#include "../common/salmaildraft.h"

static std::string Subject544(const std::vector<std::string>& names, size_t max = SAL_MAIL_MAX_SUBJECT)
{
    std::vector<const char*> p;
    for (const std::string& n : names)
        p.push_back(n.c_str());
    return SalMailSubject("Emailing:", p.data(), (int)p.size(), max);
}

static void TestMailSubject544()
{
    std::string longName(200, 'x');
    // the names of the reported overrun: 200 characters were copied in place of ", "
    CHECK(Subject544({longName, "a.txt"}) == "Emailing: " + longName + ", a.txt");
    CHECK(Subject544({"a.txt", longName}) == "Emailing: a.txt, " + longName);
    CHECK(Subject544({"a.txt"}) == "Emailing: a.txt");
    CHECK(Subject544({"a", "b", "c"}) == "Emailing: a, b, c");
    CHECK(Subject544({}) == "Emailing: ");
    // whole names only, and never longer than the limit
    CHECK(Subject544({"aaaa", "bbbb", "cccc"}, 21) == "Emailing: aaaa, ...");
    CHECK(Subject544({"aaaa", "bbbb", "cccc"}, 25) == "Emailing: aaaa, bbbb, ...");
    CHECK(Subject544({"aaaa", "bbbb", "cccc"}, 26) == "Emailing: aaaa, bbbb, cccc");
    CHECK(Subject544({"aaaa", "bbbb"}, 20) == "Emailing: aaaa, bbbb");
    CHECK(Subject544({"aaaa", "bbbb"}, 19) == "Emailing: aaaa, ...");
    CHECK(Subject544({longName}, 50) == "Emailing: ...");
    std::vector<std::string> many(500, "name.txt");
    CHECK(SalMailUnits(Subject544(many).c_str()) <= SAL_MAIL_MAX_SUBJECT);
    CHECK(SalMailUnits("a\xC5\xBE\xE2\x82\xAC\xF0\x9F\x98\x80") == 5); // a, ž, €, a pair
    CHECK(strcmp(SalMailFileName("C:\\a\\b.txt"), "b.txt") == 0);
    CHECK(strcmp(SalMailFileName("b.txt"), "b.txt") == 0);
}

static std::string B64_544(const std::string& s, BOOL lines)
{
    std::string out;
    SalMailBase64(s.data(), s.size(), lines, out);
    return out;
}

static void TestMailText544()
{
    CHECK(B64_544("", FALSE) == "" && B64_544("", TRUE) == "");
    CHECK(B64_544("f", FALSE) == "Zg==" && B64_544("fo", FALSE) == "Zm8=" && B64_544("foo", FALSE) == "Zm9v");
    CHECK(B64_544("foobar", TRUE) == "Zm9vYmFy\r\n");
    CHECK(B64_544(std::string("\0\xFF\xFE", 3), FALSE) == "AP/+");
    CHECK(B64_544(std::string(57, 0), TRUE) == std::string(76, 'A') + "\r\n");
    CHECK(B64_544(std::string(58, 0), TRUE) == std::string(76, 'A') + "\r\nAA==\r\n");

    CHECK(SalMailHeaderText("a b.txt") == "a b.txt");
    CHECK(SalMailHeaderText("\xC5\xBE") == "=?utf-8?B?xb4=?=");
    CHECK(SalMailHeaderText("a\r\nBcc: x").find('\n') == std::string::npos); // no header can be added by a name
    CHECK(SalMailHeaderText("=?x") != "=?x");
    // whole characters in every word, no line over 76 characters
    std::string e = SalMailHeaderText(std::string(1, 'a') + []
                                      { std::string s; for (int i = 0; i < 100; i++) s += "\xE6\x97\xA5"; return s; }());
    size_t from = 0, words = 0;
    unsigned bits = 0;
    int have = 0;
    std::string decoded;
    while (from < e.size())
    {
        size_t to = e.find("\r\n ", from);
        if (to == std::string::npos)
            to = e.size();
        CHECK(to - from <= 75 && e.compare(from, 10, "=?utf-8?B?") == 0 && e.compare(to - 2, 2, "?=") == 0);
        // decoded alone every word is whole characters, together they are the text
        std::string word;
        for (size_t i = from + 10; i < to - 2; i++)
        {
            static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            const char* d = strchr(digits, e[i]);
            bits = (bits << 6) | (d != NULL ? (unsigned)(d - digits) : 0);
            if (e[i] != '=' && (have += 6) >= 8)
                word += (char)(bits >> (have -= 8));
        }
        have = 0;
        CHECK(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, word.data(), (int)word.size(), NULL, 0) > 0);
        decoded += word;
        CHECK(words > 0 || to <= 67); // "Subject: " stands before the first one
        words++;
        from = to + 3;
    }
    CHECK(words == 7 && decoded.size() == 301 && SalMailUnits(decoded.c_str()) == 101);

    CHECK(SalMailFileNameParam("a b.txt") == ";\r\n filename=\"a b.txt\"");
    CHECK(SalMailFileNameParam("\xC5\xBE 1.txt") == ";\r\n filename*=UTF-8''%C5%BE%201.txt");
    CHECK(SalMailFileNameParam("a\"b") == ";\r\n filename*=UTF-8''a%22b");
    std::string longName;
    for (int i = 0; i < 255; i++)
        longName += "\xE6\x97\xA5";
    std::string p = SalMailFileNameParam(longName);
    CHECK(p.compare(0, 24, ";\r\n filename*0*=UTF-8''%") == 0 && p.find(";\r\n filename*3*=%") != std::string::npos);
    size_t start = 0, max = 0;
    for (size_t i = p.find("\r\n"); i != std::string::npos; i = p.find("\r\n", start))
    {
        max = max > i - start ? max : i - start;
        start = i + 2;
    }
    CHECK(max < 998 && p.size() - start < 998);
    size_t pct = 0;
    for (char c : p)
        pct += c == '%';
    CHECK(pct == 255 * 3);

    CHECK(SalMailCleanU8("a\xED\xA0\xBD"
                         "b") == "a\xEF\xBF\xBD"
                                 "b");
    CHECK(SalMailCleanU8("\xED\x9F\xBF") == "\xED\x9F\xBF"); // U+D7FF is a letter
    CHECK(SalMailHtml("a<b>&\n\xC5\xBE\xF0\x9F\x98\x80") == "a&#60;b&#62;&#38;<br>\r\n&#382;&#128512;");

    std::string head = SalMailHead("\xC5\xBE", "\xC5\xBE", "00112233445566778899aabbccddeeff") + SalMailPartHead("\xC5\xBE", "00112233445566778899aabbccddeeff") + SalMailEnd("00112233445566778899aabbccddeeff");
    CHECK(head.compare(0, 13, "X-Unsent: 1\r\n") == 0); // no byte order mark
    BOOL ascii = TRUE;
    for (size_t i = 0; i < head.size(); i++)
    {
        if ((unsigned char)head[i] >= 0x80 || head[i] == '\n' && (i == 0 || head[i - 1] != '\r'))
            ascii = FALSE;
    }
    CHECK(ascii);
}

static void TestMailDraftFile544()
{
    BYTE rnd[16];
    for (int i = 0; i < 16; i++)
        rnd[i] = (BYTE)(i * 17);
    char hex[33];
    SalMailHex(rnd, hex);
    CHECK(strcmp(hex, "00112233445566778899aabbccddeeff") == 0);
    CHECK(SalMailIsDraftNameW(L"00112233445566778899aabbccddeeff.eml"));
    CHECK(!SalMailIsDraftNameW(L"00112233445566778899aabbccddeeff.emlx"));
    CHECK(!SalMailIsDraftNameW(L"00112233445566778899aabbccddeeff"));
    CHECK(!SalMailIsDraftNameW(L"00112233445566778899AABBCCDDEEFF.eml"));
    CHECK(!SalMailIsDraftNameW(L"0011.eml") && !SalMailIsDraftNameW(L"") && !SalMailIsDraftNameW(L"letter.eml"));

    ULONGLONG t = 133000000000000000ULL, hour = 3600ULL * 10000000;
    FILETIME now = {(DWORD)t, (DWORD)(t >> 32)};
    FILETIME young = {(DWORD)(t - hour + 1), (DWORD)((t - hour + 1) >> 32)}, old = {(DWORD)(t - hour), (DWORD)((t - hour) >> 32)};
    FILETIME ahead = {(DWORD)(t + hour), (DWORD)((t + hour) >> 32)};
    CHECK(!SalMailDraftIsOld(now, now) && !SalMailDraftIsOld(young, now) && SalMailDraftIsOld(old, now) && SalMailDraftIsOld(ahead, now));
}

static void TestMailRoute544()
{
    CHECK(SalMailCommandExeW(L"\"C:\\a b\\x.exe\" -m \"%1\"") == L"C:\\a b\\x.exe");
    CHECK(SalMailCommandExeW(L"  C:\\a b\\x.EXE /m %1") == L"C:\\a b\\x.EXE");
    CHECK(SalMailCommandExeW(L"C:\\a.exe.d\\x.exe") == L"C:\\a.exe.d\\x.exe");
    CHECK(SalMailCommandExeW(L"x %1") == L"x");
    CHECK(SalMailCommandExeW(L"\"C:\\x.exe") == L"" && SalMailCommandExeW(L"") == L"");

    CHECK(SalMailCodePageCarries(L"voil\x00E0.txt", 1252));
    CHECK(!SalMailCodePageCarries(L"voil\x00E0.txt", 1250)); // the system would give voila.txt, another file
    CHECK(SalMailCodePageCarries(L"\x017Elu\x0165.txt", 1250) && !SalMailCodePageCarries(L"\x65E5.txt", 1250));
    CHECK(SalMailCodePageCarries(L"\x65E5\x03B1.txt", CP_UTF8) && !SalMailCodePageCarries(L"\xD83D.txt", CP_UTF8));
    CHECK(SalMailCodePageCarries(L"", 1250));
    std::wstring p(259, L'a');
    CHECK(SalMailPathFitsMapi(p.c_str(), TRUE, 1250) && !SalMailPathFitsMapi((p + L"a").c_str(), TRUE, 1250));
    CHECK(SalMailPathFitsMapi(L"C:\\\x65E5", TRUE, 1250) && !SalMailPathFitsMapi(L"C:\\\x65E5", FALSE, 1250));
}

static void RunTests544()
{
    TestMailSubject544();
    TestMailText544();
    TestMailDraftFile544();
    TestMailRoute544();
    // the app by its id; the program file only when one side has no id
    CHECK(SalMailSameApp(L"App.Id", L"app.id", FALSE) && !SalMailSameApp(L"App.A", L"App.B", TRUE));
    CHECK(SalMailSameApp(L"", L"App.B", TRUE) && SalMailSameApp(L"App.A", L"", TRUE) && !SalMailSameApp(L"", L"", FALSE));
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salmaildraft.h
//
// Feature 544: the pure rules of Files > Email (src/mapi.cpp) - the subject, the unsent message
// file (.eml) for a mail app that is no Simple MAPI client, the names of these temporary files and
// when one may be deleted, the program of a registered command, the names a code page can carry.
// Header-only, no globals, no file access; saltests checks it. The functions that return a string
// may throw std::bad_alloc.
//
// The message file is pure ASCII without a byte order mark: a mail app reads the headers from the
// first byte. The names are written as Thunderbird writes them (RFC 2047 in "name", RFC 2231 in
// "filename"). It holds nothing about the program or the user.
//
//*****************************************************************************

#include <windows.h>

#include <stdio.h>
#include <string.h>
#include <string>

// the largest total of the attached files in a message file
#define SAL_MAIL_MAX_BYTES (150ULL * 1024 * 1024)
// the longest subject in UTF-16 units; one name with the text before it always fits
#define SAL_MAIL_MAX_SUBJECT 400
// how long a message file is kept, in seconds
#define SAL_MAIL_DRAFT_SECONDS 3600
// bytes of a file in one line of base64 (76 characters)
#define SAL_MAIL_LINE_BYTES 57
// length of a message file's name: 32 digits + ".eml"
#define SAL_MAIL_DRAFT_NAME_LEN 36

// the name of a file in its UTF-8 path
inline const char* SalMailFileName(const char* path)
{
    const char* p = strrchr(path, '\\');
    return p != NULL ? p + 1 : path;
}

// UTF-16 units of a UTF-8 (WTF-8) text
inline size_t SalMailUnits(const char* u8)
{
    size_t n = 0;
    for (const unsigned char* s = (const unsigned char*)u8; *s != 0; s++)
    {
        if ((*s & 0xC0) != 0x80)
            n += *s >= 0xF0 ? 2 : 1;
    }
    return n;
}

// "<head> a.txt, b.txt": whole names only; ", ..." stands for the names that do not fit
inline std::string SalMailSubject(const char* head, const char* const* names, int count, size_t maxUnits = SAL_MAIL_MAX_SUBJECT)
{
    std::string s(head);
    s += ' ';
    size_t units = SalMailUnits(s.c_str());
    for (int i = 0; i < count; i++)
    {
        size_t add = SalMailUnits(names[i]) + (i > 0 ? 2 : 0);
        if (units + add + (i + 1 < count ? 5 : 0) > maxUnits) // 5: ", ..." must still fit
        {
            s += i > 0 ? ", ..." : "...";
            break;
        }
        if (i > 0)
            s += ", ";
        s += names[i];
        units += add;
    }
    return s;
}

// WTF-8 -> UTF-8: half of a surrogate pair, which UTF-8 cannot carry, becomes U+FFFD
inline std::string SalMailCleanU8(const char* text)
{
    std::string s(text);
    for (size_t i = 0; i + 2 < s.size(); i++)
    {
        if ((unsigned char)s[i] == 0xED && (unsigned char)s[i + 1] >= 0xA0)
        {
            s[i] = (char)0xEF;
            s[i + 1] = (char)0xBF;
            s[i + 2] = (char)0xBD;
            i += 2;
        }
    }
    return s;
}

// TRUE = the text can stand in a header, also between quotes, as it is
inline BOOL SalMailIsPlain(const std::string& s)
{
    for (size_t i = 0; i < s.size(); i++)
    {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c > 0x7E || c == '"' || c == '\\' || (c == '=' && i + 1 < s.size() && s[i + 1] == '?'))
            return FALSE;
    }
    return TRUE;
}

// appends 'data' as base64; with 'lines' in lines of 76 characters, each ended by CR LF (all but the
// last call must then give a multiple of SAL_MAIL_LINE_BYTES)
inline void SalMailBase64(const void* data, size_t len, BOOL lines, std::string& out)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const unsigned char* d = (const unsigned char*)data;
    for (size_t i = 0; i < len; i += 3)
    {
        unsigned v = (unsigned)d[i] << 16;
        if (i + 1 < len)
            v |= (unsigned)d[i + 1] << 8;
        if (i + 2 < len)
            v |= d[i + 2];
        out += digits[v >> 18];
        out += digits[(v >> 12) & 63];
        out += i + 1 < len ? digits[(v >> 6) & 63] : '=';
        out += i + 2 < len ? digits[v & 63] : '=';
        if (lines && (i + 3 >= len || (i + 3) % SAL_MAIL_LINE_BYTES == 0))
            out += "\r\n";
    }
}

// RFC 2047: the text as encoded words of at most 75 characters, each with whole characters only,
// folded with CR LF and a space; the first one is shorter, the name of the header stands before it
// (76 characters in a line). A plain text stays as it is
inline std::string SalMailHeaderText(const std::string& u8)
{
    if (SalMailIsPlain(u8))
        return u8;
    std::string out;
    size_t i = 0;
    while (i < u8.size())
    {
        size_t e = i + (out.empty() ? 36 : 45);
        if (e >= u8.size())
            e = u8.size();
        else
        {
            while (e > i + 1 && ((unsigned char)u8[e] & 0xC0) == 0x80)
                e--;
        }
        if (!out.empty())
            out += "\r\n ";
        out += "=?utf-8?B?";
        SalMailBase64(u8.data() + i, e - i, FALSE, out);
        out += "?=";
        i = e;
    }
    return out;
}

// a character that stands for itself in the percent form
inline BOOL SalMailIsNameChar(unsigned char c)
{
    return c >= '0' && c <= '9' || c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z' || c == '.' || c == '-' || c == '_';
}

// RFC 2231: '; filename="a.txt"', or the percent form, in numbered pieces when it is long
inline std::string SalMailFileNameParam(const std::string& u8)
{
    if (SalMailIsPlain(u8))
        return ";\r\n filename=\"" + u8 + "\"";
    std::string enc;
    std::string out;
    int piece = 0;
    const size_t max = 600; // a header line may have 998 characters
    // is one piece enough?
    size_t len = 0;
    for (size_t i = 0; i < u8.size(); i++)
        len += SalMailIsNameChar((unsigned char)u8[i]) ? 1 : 3;
    BOOL split = len > max;
    char num[40];
    for (size_t i = 0; i <= u8.size(); i++)
    {
        if (i == u8.size() || (split && enc.size() + 3 > max))
        {
            if (split)
                sprintf_s(num, ";\r\n filename*%d*=", piece);
            else
                strcpy_s(num, ";\r\n filename*=");
            out += num;
            if (piece == 0)
                out += "UTF-8''";
            out += enc;
            enc.clear();
            piece++;
            if (i == u8.size())
                break;
        }
        unsigned char c = (unsigned char)u8[i];
        if (SalMailIsNameChar(c))
            enc += (char)c;
        else
        {
            char hex[4];
            sprintf_s(hex, "%%%02X", c);
            enc += hex;
        }
    }
    return out;
}

// UTF-8 text as ASCII HTML: every other character as a number, '\n' as a line break
inline std::string SalMailHtml(const std::string& u8)
{
    std::string out;
    size_t i = 0;
    while (i < u8.size())
    {
        unsigned char c = (unsigned char)u8[i];
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2
                               : c >= 0xC0   ? 1
                                             : 0;
        unsigned v = more == 0 ? c : c & (0x3F >> more);
        for (i++; more > 0 && i < u8.size(); more--, i++)
            v = (v << 6) | ((unsigned char)u8[i] & 0x3F);
        if (v == '\n')
            out += "<br>\r\n";
        else if (v < 0x20 || v > 0x7E || v == '&' || v == '<' || v == '>' || v == '"')
        {
            char num[20];
            sprintf_s(num, "&#%u;", v);
            if (v != '\r')
                out += num;
        }
        else
            out += (char)v;
    }
    return out;
}

inline void SalMailHex(const BYTE* rnd16, char* hex33)
{
    for (int i = 0; i < 16; i++)
        sprintf_s(hex33 + 2 * i, 3, "%02x", rnd16[i]);
}

// everything before the first attachment. 'hex' (32 random digits) makes the boundary and the
// message's id: without an id a mail app may refuse to keep the message, with one used before it
// takes it for a message already sent
inline std::string SalMailHead(const std::string& subjectU8, const std::string& bodyU8, const char* hex)
{
    std::string s = "X-Unsent: 1\r\nSubject: ";
    s += SalMailHeaderText(subjectU8);
    s += "\r\nMessage-ID: <";
    s += hex;
    s += "@draft.local>\r\nMIME-Version: 1.0\r\nContent-Type: multipart/mixed;\r\n boundary=\"----=_Part_";
    s += hex;
    s += "\"\r\n\r\n------=_Part_";
    s += hex;
    s += "\r\nContent-Type: text/html; charset=\"utf-8\"\r\nContent-Transfer-Encoding: 7bit\r\n\r\n<html><body><p>";
    s += SalMailHtml(bodyU8);
    s += "</p></body></html>\r\n";
    return s;
}

// the header of one attachment; the base64 lines follow
inline std::string SalMailPartHead(const std::string& nameU8, const char* hex)
{
    std::string s = "\r\n------=_Part_";
    s += hex;
    s += "\r\nContent-Type: application/octet-stream;\r\n name=\"";
    s += SalMailHeaderText(nameU8);
    s += "\"\r\nContent-Transfer-Encoding: base64\r\nContent-Disposition: attachment";
    s += SalMailFileNameParam(nameU8);
    s += "\r\n\r\n";
    return s;
}

inline std::string SalMailEnd(const char* hex)
{
    return std::string("\r\n------=_Part_") + hex + "--\r\n";
}

// is it exactly a name the program gives its message files (32 lower-case hex digits + ".eml")?
inline BOOL SalMailIsDraftNameW(const WCHAR* name)
{
    int i = 0;
    for (; i < 32; i++)
    {
        if (!(name[i] >= L'0' && name[i] <= L'9') && !(name[i] >= L'a' && name[i] <= L'f'))
            return FALSE;
    }
    return wcscmp(name + i, L".eml") == 0;
}

// may a message file written at 'written' be deleted? A time in the future (the clock was moved)
// counts by its distance too, else such a file would never go
inline BOOL SalMailDraftIsOld(const FILETIME& written, const FILETIME& now)
{
    ULONGLONG w = ((ULONGLONG)written.dwHighDateTime << 32) | written.dwLowDateTime;
    ULONGLONG n = ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
    ULONGLONG d = n >= w ? n - w : w - n;
    return d >= SAL_MAIL_DRAFT_SECONDS * 10000000ULL;
}

// the program file of a registered command: '"C:\a b\x.exe" -m "%1"' and 'C:\a b\x.exe -m %1'
inline std::wstring SalMailCommandExeW(const WCHAR* cmd)
{
    while (*cmd == L' ')
        cmd++;
    if (*cmd == L'"')
    {
        const WCHAR* e = wcschr(++cmd, L'"');
        return e != NULL ? std::wstring(cmd, e) : std::wstring();
    }
    for (const WCHAR* p = cmd; *p != 0; p++)
    {
        if (_wcsnicmp(p, L".exe", 4) == 0 && (p[4] == 0 || p[4] == L' '))
            return std::wstring(cmd, p + 4);
    }
    return std::wstring(cmd, cmd + wcscspn(cmd, L" "));
}

// Does code page 'cp' carry the text exactly? The system's own conversion uses a similar letter
// instead (voilà -> voila), which is the name of another file.
inline BOOL SalMailCodePageCarries(const WCHAR* text, UINT cp)
{
    int len = (int)wcslen(text);
    if (len == 0)
        return TRUE;
    if (cp == CP_ACP)
        cp = GetACP();
    if (cp == CP_UTF8)
        return WideCharToMultiByte(cp, WC_ERR_INVALID_CHARS, text, len, NULL, 0, NULL, NULL) > 0;
    BOOL usedDefault = FALSE;
    return WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, text, len, NULL, 0, NULL, &usedDefault) > 0 && !usedDefault;
}

// Is the handler of a file type the default mail app? Two application ids decide alone: one program
// file may start several apps (the web apps of a browser)
inline BOOL SalMailSameApp(const WCHAR* appId, const WCHAR* handlerId, BOOL sameProgram)
{
    if (appId[0] != 0 && handlerId[0] != 0)
        return _wcsicmp(appId, handlerId) == 0;
    return sameProgram;
}

// can the path be given to a Simple MAPI client? 'wide' = the client is known to take wide names
inline BOOL SalMailPathFitsMapi(const WCHAR* path, BOOL wide, UINT cp)
{
    return wcslen(path) < MAX_PATH && (wide || SalMailCodePageCarries(path, cp));
}

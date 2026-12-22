// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salsshkbdint.h
//
// The questions an SSH server asks at login (keyboard-interactive, feature 531): which one is
// the plain request for the password, and the server's text made fit to be shown.
//
// Until 0.6.1 every question was answered with the saved password, so a one-time code was
// never accepted and the password went where it was not asked for. The rule is a whole-text
// match: a doubtful text is shown to the user, never answered.
// Contract: specs/531-one-time-code-dpapi/contracts/keyboard-interactive.md
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

// 'text' of 'len' units is exactly 'word', without case ('word' is lower case)
inline BOOL SalSshKbdIs(const WCHAR* text, int len, const WCHAR* word)
{
    return CompareStringOrdinal(text, len, word, -1, TRUE) == CSTR_EQUAL;
}

// 'text' of 'len' units names the login: "user" or "user@anything" without a space
inline BOOL SalSshKbdIsLogin(const WCHAR* text, int len, const WCHAR* user)
{
    int l = user != NULL ? (int)wcslen(user) : 0;
    if (l == 0 || len < l || !SalSshKbdIs(text, l, user) || len > l && text[l] != L'@')
        return FALSE;
    for (int i = l; i < len; i++)
        if (text[i] <= L' ')
            return FALSE;
    return TRUE;
}

// TRUE when 'prompt' as a whole is a request for the password of the login of 'user'
inline BOOL SalSshKbdIsPasswordPrompt(const WCHAR* prompt, const WCHAR* user)
{
    if (prompt == NULL)
        return FALSE;
    const WCHAR* s = prompt;
    int len = (int)wcslen(s);
    // spaces around, then the colon (also the wide one of Chinese and Japanese)
    while (len > 0 && (*s == L' ' || *s == L'\r' || *s == L'\n'))
        s++, len--;
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\r' || s[len - 1] == L'\n'))
        len--;
    if (len > 0 && (s[len - 1] == L':' || s[len - 1] == L'\xFF1A'))
        len--;
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\x00A0')) // "Mot de passe :"
        len--;

    static const WCHAR* const prefixes[] = {L"please ", L"enter ", L"your ", L"(current) ", L"current ",
                                            L"unix ", L"login ", L"ssh "};
    for (BOOL again = TRUE; again;)
    {
        again = FALSE;
        for (int i = 0; i < _countof(prefixes); i++)
        {
            int l = (int)wcslen(prefixes[i]);
            if (len > l && SalSshKbdIs(s, l, prefixes[i]))
            {
                s += l;
                len -= l;
                again = TRUE;
            }
        }
    }

    static const WCHAR* const words[] = {
        L"password", L"passwd", L"passwort", L"kennwort", L"heslo", L"mot de passe",
        L"contrase\x00F1" L"a", L"wachtwoord", L"has\x0142o", L"parola", L"parol\x0103", L"senha", L"palavra-passe",
        L"jelsz\x00F3", L"geslo", L"lozinka", L"adgangskode", L"l\x00F6senord", L"passord", L"salasana",
        L"\x043F\x0430\x0440\x043E\x043B\x044C",         // ru, uk
        L"\x5BC6\x7801", L"\x5BC6\x78BC",                // zh
        L"\x30D1\x30B9\x30EF\x30FC\x30C9",               // ja
        L"\xBE44\xBC00\xBC88\xD638"};                    // ko
    for (int i = 0; i < _countof(words); i++)
    {
        int l = (int)wcslen(words[i]);
        if (len < l || !SalSshKbdIs(s, l, words[i]))
            continue;
        if (len == l)
            return TRUE;
        // "Password for user@host" (not "Password for OTP")
        if (len > l + 5 && SalSshKbdIs(s + l, 5, L" for ") && SalSshKbdIsLogin(s + l + 5, len - l - 5, user))
            return TRUE;
    }

    // "user@host's password"
    static const WCHAR own[] = L"'s password";
    int o = _countof(own) - 1;
    return len > o && SalSshKbdIs(s + len - o, o, own) && SalSshKbdIsLogin(s, len - o, user);
}

// Decides one round: TRUE = the known password is the answer (its only question is hidden, asks for
// the password, and the password was not used for a question of this login yet).
inline BOOL SalSshKbdAnswerWithPassword(int prompts, BOOL echo, const WCHAR* prompt, const WCHAR* user, BOOL havePassword, BOOL alreadyUsed)
{
    return prompts == 1 && !echo && havePassword && !alreadyUsed && SalSshKbdIsPasswordPrompt(prompt, user);
}

// Characters that would let the server change how its text looks: they are left out.
inline BOOL SalSshKbdDropChar(WCHAR c)
{
    return c < L' ' || c >= 0x7F && c <= 0x9F ||            // control characters (line breaks are handled before)
           c == 0x061C || c == 0x180E ||                    // direction and invisible marks
           c >= 0x200B && c <= 0x200F && c != 0x200C && c != 0x200D || // (joiners are needed by scripts)
           c >= 0x202A && c <= 0x202E || c >= 0x2060 && c <= 0x206F ||
           c == 0xFEFF || c >= 0xFFF9 && c <= 0xFFFB;
}

// Copies the server's text for an edit control: line breaks as \r\n, at most one empty line in a
// row (a question must not be pushed out of sight), the characters above left out, trimmed.
// 'maxUnits' units at most (without the terminator), 'out' has maxUnits + 1; cut at a whole character.
// Returns the length.
inline int SalSshKbdCleanText(const WCHAR* in, WCHAR* out, int maxUnits)
{
    int n = 0;
    int breaks = 0; // line breaks waiting for a character that follows
    int spaces = 0;
    for (const WCHAR* p = in != NULL ? in : L""; *p != 0; p++)
    {
        WCHAR c = *p;
        if (c == L'\r' && p[1] == L'\n')
            continue;
        if (c == L'\n' || c == L'\r' || c == 0x0B || c == 0x0C || c == 0x85 || c == 0x2028 || c == 0x2029)
        {
            breaks++;
            spaces = 0;
            continue;
        }
        if (c == L'\t')
            c = L' ';
        if (SalSshKbdDropChar(c))
            continue;
        if (c == L' ')
        {
            spaces++;
            continue;
        }
        BOOL pair = c >= 0xD800 && c <= 0xDBFF && p[1] >= 0xDC00 && p[1] <= 0xDFFF;
        if (!pair && c >= 0xD800 && c <= 0xDFFF)
            c = 0xFFFD; // half of a character
        int br = n == 0 ? 0 : min(breaks, 2);
        int sp = n == 0 ? 0 : min(spaces, 40);
        if (n + 2 * br + sp + (pair ? 2 : 1) > maxUnits)
            break;
        for (; br > 0; br--)
        {
            out[n++] = L'\r';
            out[n++] = L'\n';
        }
        for (; sp > 0; sp--)
            out[n++] = L' ';
        breaks = spaces = 0;
        out[n++] = c;
        if (pair)
            out[n++] = *++p;
    }
    out[n] = 0;
    return n;
}

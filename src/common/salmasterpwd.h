// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salmasterpwd.h - feature 467: a NEW Master Password is taken only when every letter of it is kept.
//
// The Master Password is the code-page form of the typed text (the AES key and the stored verifier
// come from these bytes since Open Salamander; feature 465 kept them). WideCharToMultiByte turns a
// letter the code page cannot hold into '?' and a letter with a "similar" one into that letter (best
// fit, e.g. a-macron -> 'a' under 1250), so a Cyrillic password was the same as one of question marks.
// A new password whose text does not survive the round trip to the code page and back is refused;
// a kept one gives exactly the bytes it gave before (SalWToCpBuf). Passwords typed to open, change or
// remove an existing Master Password are read as before, so one set by an earlier version still opens.
// Contract: specs/467-master-password-letters/contracts/new-master-password.md. Header-only.

#pragma once

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "salwintext.h"

// TRUE when 'w' ('wLen' units, < 0 = null-terminated, NULL = empty) converted with
// WideCharToMultiByte(cp, 0, ...) and back with MultiByteToWideChar(cp, 0, ...) is 'w' unit for unit;
// FALSE when a character is lost or replaced, and without memory (refuse, never guess). The temporary
// copies are wiped (they hold a password).
inline BOOL SalWTextKeptInCp(UINT cp, const WCHAR* w, int wLen)
{
    if (w == NULL)
        wLen = 0;
    else if (wLen < 0)
        wLen = (int)wcslen(w);
    if (wLen == 0)
        return TRUE;
    int bytes = WideCharToMultiByte(cp, 0, w, wLen, NULL, 0, NULL, NULL);
    if (bytes <= 0)
        return FALSE;
    char* mb = (char*)malloc((size_t)bytes);
    if (mb == NULL)
        return FALSE;
    BOOL kept = FALSE;
    if (WideCharToMultiByte(cp, 0, w, wLen, mb, bytes, NULL, NULL) == bytes)
    {
        int units = MultiByteToWideChar(cp, 0, mb, bytes, NULL, 0);
        if (units == wLen)
        {
            WCHAR* back = (WCHAR*)malloc((size_t)units * sizeof(WCHAR));
            if (back != NULL)
            {
                if (MultiByteToWideChar(cp, 0, mb, bytes, back, units) == units)
                    kept = wmemcmp(back, w, (size_t)units) == 0;
                SecureZeroMemory(back, (size_t)units * sizeof(WCHAR));
                free(back);
            }
        }
    }
    SecureZeroMemory(mb, (size_t)bytes);
    free(mb);
    return kept;
}

enum SalNewMpwResult
{
    SAL_NEWMPW_OK = 0,      // 'buf' holds the password's bytes, whole, terminated
    SAL_NEWMPW_NOTKEPT = 1, // a letter the code page cannot keep (checked first); 'buf' empty
    SAL_NEWMPW_TOOLONG = 2, // the code-page form with its terminator does not fit 'bufSize'; 'buf' empty
};

// a NEW Master Password typed as 'w': its code-page ('cp') form in 'buf' when every letter is kept and
// it fits 'bufSize' bytes with the terminator - the same bytes SalWToCpBuf gives, so a later entry of
// the same text matches it. 'buf' is empty for every refusal (when bufSize > 0).
inline SalNewMpwResult SalNewMasterPasswordCp(UINT cp, const WCHAR* w, int wLen, char* buf, int bufSize)
{
    if (buf != NULL && bufSize > 0)
        buf[0] = 0;
    if (!SalWTextKeptInCp(cp, w, wLen))
        return SAL_NEWMPW_NOTKEPT;
    BOOL whole = FALSE;
    SalWToCpBuf(cp, w, wLen, buf, bufSize, &whole);
    if (!whole)
    {
        if (buf != NULL && bufSize > 0)
            SecureZeroMemory(buf, (size_t)bufSize);
        return SAL_NEWMPW_TOOLONG;
    }
    return SAL_NEWMPW_OK;
}

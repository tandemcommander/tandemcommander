// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salconvname.h (feature 527)
//
// The names of the conversion tables (convert\<region>\convert.cfg) as UTF-16 / UTF-8
// and the rule that finds a table by a name - also by one an earlier version stored.
// Header-only, no globals; saltests checks it, codetbl.cpp uses it. Contract:
// specs/527-plugin-utf8-services/contracts/plugin-api-112.md, "Names of conversion tables".
//
// convert.cfg keeps a name as bytes of the code page of its line WINDOWS_CODE_PAGE_IDENTIFIER.
// Those bytes ("raw") stay what the old plug-in services give and take. Plug-ins stored them
// through the registry service, which read them in the code page of the SYSTEM and wrote
// UTF-16 - on a system of another region other letters than the name has, and on 932, 936, 949
// and 950 letters that do not convert back. So a stored name is compared with the raw names
// converted the same way, never converted back.
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

#include "salunicode.h"

#define SAL_CONVNAME_RAW 200  // the loader's buffer for a raw name (bytes with the terminator)
#define SAL_CONVNAME_W 200    // UTF-16 units with the terminator: never more than the raw bytes
#define SAL_CONVNAME_U8 600   // bytes with the terminator: SAL_SHORTTEXT_U8 of spl_gen.h
#define SAL_CONVNAME_GIVEN 2048 // units of a name given by a caller; a longer one is no table's name

// The part of 'name' that a comparison counts (units up to U+0020, '-' and '&' are skipped)
// into 'key'. Returns its length; 0 = nothing counts, or it does not fit (= no table's name).
inline int SalConvNameKey(const WCHAR* name, WCHAR* key, int keySize)
{
    int n = 0;
    if (name != NULL)
    {
        for (; *name != 0; name++)
        {
            if (*name <= L' ' || *name == L'-' || *name == L'&')
                continue;
            if (n + 1 >= keySize)
            {
                n = 0;
                break;
            }
            key[n++] = *name;
        }
    }
    if (keySize > 0)
        key[n] = 0;
    return n;
}

// Is 'name' the name with the key 'key' (of 'keyLen' units, > 0)? Upper and lower case are the
// same (Windows' ordinal rule).
inline BOOL SalConvNameHasKey(const WCHAR* name, const WCHAR* key, int keyLen)
{
    WCHAR k[SAL_CONVNAME_W];
    int l = SalConvNameKey(name, k, _countof(k));
    return l > 0 && l == keyLen && CompareStringOrdinal(k, l, key, keyLen, TRUE) == CSTR_EQUAL;
}

// A raw name as UTF-16: valid UTF-8 as it is, other bytes through 'fileCP' (the code page
// convert.cfg names; one that is missing, UTF-8 or not installed: the system's). 0 = failed
// (never expected; 'out' is then empty), else the units with the terminator.
inline int SalConvNameRawToW(const char* raw, DWORD fileCP, WCHAR (&out)[SAL_CONVNAME_W])
{
    out[0] = 0;
    if (raw == NULL)
        return 0;
    int len = (int)strlen(raw);
    if (len >= SAL_CONVNAME_RAW)
        return 0;
    int ret = SalU8ToW(raw, -1, out, _countof(out));
    if (ret == 0 && len == SAL_CONVNAME_RAW - 1)
    {
        // the loader shortened a long name: a UTF-8 one may end inside a letter
        char cut[SAL_CONVNAME_RAW];
        memcpy(cut, raw, len + 1);
        for (int i = 1; i <= 3 && ret == 0; i++)
        {
            BOOL lead = ((unsigned char)cut[len - i] & 0xC0) == 0xC0;
            cut[len - i] = 0;
            if (lead)
            {
                if (!SalIsASCII(cut)) // an ASCII rest does not say that the bytes were UTF-8
                    ret = SalU8ToW(cut, -1, out, _countof(out));
                break;
            }
        }
    }
    if (ret == 0 && fileCP != 0 && fileCP != 0xFFFFFFFF && fileCP != CP_UTF8 && IsValidCodePage(fileCP))
        ret = MultiByteToWideChar(fileCP, 0, raw, -1, out, _countof(out));
    if (ret == 0)
        ret = SalAcpToWDisplay(raw, -1, out, _countof(out));
    if (ret == 0)
        out[0] = 0;
    return ret;
}

// Step 1 of the lookup: the first of 'count' tables whose name nameW(i) (const WCHAR*, NULL = a
// separator) has the key; -1 = none.
template <class TNameW>
int SalConvNameFindName(int count, TNameW nameW, const WCHAR* key, int keyLen)
{
    if (keyLen > 0)
        for (int i = 0; i < count; i++)
        {
            const WCHAR* n = nameW(i);
            if (n != NULL && SalConvNameHasKey(n, key, keyLen))
                return i;
        }
    return -1;
}

// Step 3: the table whose raw name rawName(i) (const char*, NULL = a separator), read in the code
// page of SOME system as earlier versions stored it, has the key. Such a reading may lose letters,
// so it counts only when all matches are the same table; -1 = none or not one.
template <class TRawName>
int SalConvNameFindStored(int count, TRawName rawName, const WCHAR* key, int keyLen)
{
    static const UINT cps[] = {874, 932, 936, 949, 950, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258};
    int found = -1;
    if (keyLen <= 0)
        return -1;
    for (int i = 0; i < count; i++)
    {
        const char* raw = rawName(i);
        if (raw == NULL || SalIsASCII(raw)) // an ASCII name is the same in every code page: step 1
            continue;
        BOOL match = FALSE;
        WCHAR w[SAL_CONVNAME_W];
        // the system set to UTF-8, before feature 464
        if (MultiByteToWideChar(CP_UTF8, 0, raw, -1, w, _countof(w)) > 0) // encoding-check: allow lossy-lenient-at-intake - the lossy form is what the earlier version stored; compared only
            match = SalConvNameHasKey(w, key, keyLen);
        for (int c = 0; !match && c < _countof(cps); c++)
        {
            if (!IsValidCodePage(cps[c]))
                continue;
            match = MultiByteToWideChar(cps[c], 0, raw, -1, w, _countof(w)) > 0 &&
                        SalConvNameHasKey(w, key, keyLen) ||
                    // the system set to UTF-8 with this legacy code page (since feature 464)
                    SalAcpToWDisplayCp(raw, -1, CP_UTF8, cps[c], w, _countof(w)) > 0 &&
                        SalConvNameHasKey(w, key, keyLen);
        }
        if (match)
        {
            if (found >= 0)
                return -1; // two tables: not guessed
            found = i;
        }
    }
    return found;
}

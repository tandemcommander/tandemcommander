// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// spllegacycp.h (feature 523)
//
// The code page in which a plug-in reads a name an archive stored in a legacy
// (non-Unicode) code page - a ZIP entry without the UTF-8 flag, written by
// Windows' own ZIP or an old packer in the OEM (or ANSI) code page of its system.
//
// With the Windows setting "Beta: Use Unicode UTF-8 for worldwide language
// support" the system's ANSI and OEM code pages are both 65001 (UTF-8). Read in
// them, such a name became U+FFFD for every non-ASCII letter (measured by the
// regression suite of feature 523: a Czech CP852 archive unpacked as
// "?lu?ou?k? k??.txt"), and two names that differ only in those letters became
// the same name. The legacy code page of the system's locale (the "language for
// non-Unicode programs", still Czech there) is what such a name was written in.
//
// Rule (SplLegacyCodePageChoose, pure; SplLegacyNameCodePage, the system calls):
//   - the system code page asked for (CP_ACP / CP_OEMCP) is not UTF-8 -> it, as before;
//   - it is UTF-8 and the bytes are valid UTF-8 -> UTF-8, as before (a packer on a
//     UTF-8 system writes UTF-8 bytes, often without the flag);
//   - it is UTF-8, the bytes are not UTF-8, and the system locale names a real
//     legacy code page -> that code page;
//   - otherwise -> the code page asked for, as before.
//
// Header-only, so saltests checks the rule without the plug-ins.
//
//*****************************************************************************

#include <windows.h>

// the locale's default code page is a real single- or double-byte legacy code page
// (not 0 = "Unicode only", not CP_OEMCP / CP_MACCP / CP_THREAD_ACP, not UTF-7 / UTF-8)
inline BOOL SplLegacyCodePageIsReal(UINT cp)
{
    return cp > 3 && cp != CP_UTF7 && cp != CP_UTF8;
}

// pure rule: 'systemCp' = the number CP_ACP / CP_OEMCP stands for now (GetACP() / GetOEMCP()),
// 'bytesAreUtf8' = the stored bytes are valid UTF-8, 'localeCp' = the system locale's default
// legacy code page of the same kind (0 when unknown); returns the code page number to read the
// name in, or 0 = keep the code page the caller asked for
inline UINT SplLegacyCodePageChoose(UINT systemCp, BOOL bytesAreUtf8, UINT localeCp)
{
    if (systemCp != CP_UTF8 || bytesAreUtf8 || !SplLegacyCodePageIsReal(localeCp))
        return 0;
    return localeCp;
}

// the code page to read the legacy name 'bytes' (length 'len') in, for a caller that asked
// for 'cp' (CP_ACP or CP_OEMCP; any other value is returned unchanged)
inline UINT SplLegacyNameCodePage(UINT cp, const char* bytes, int len)
{
    if (cp != CP_ACP && cp != CP_OEMCP)
        return cp;
    UINT systemCp = cp == CP_OEMCP ? GetOEMCP() : GetACP();
    if (systemCp != CP_UTF8)
        return cp;
    BOOL utf8 = len <= 0 || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, len, NULL, 0) > 0;
    DWORD localeCp = 0;
    if (!utf8 &&
        GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT,
                        (cp == CP_OEMCP ? LOCALE_IDEFAULTCODEPAGE : LOCALE_IDEFAULTANSICODEPAGE) | LOCALE_RETURN_NUMBER,
                        (LPWSTR)&localeCp, sizeof(localeCp) / sizeof(WCHAR)) == 0)
        localeCp = 0;
    UINT chosen = SplLegacyCodePageChoose(systemCp, utf8, localeCp);
    if (chosen == 0 || !IsValidCodePage(chosen))
        return cp;
    return chosen;
}

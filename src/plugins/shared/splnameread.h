// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// splnameread.h (feature 522)
//
// How a plug-in reads the stored bytes of a name in a format that carries no
// encoding field (TAR / CPIO, ISO 9660 and UDF 8-bit identifiers, XDVDFS, and a
// Joliet name already converted to UTF-8). Header-only, so saltests checks the
// rule without the plug-ins.
//
// The program's names are WTF-8 since feature 066: valid Unicode is plain UTF-8,
// and an unpaired UTF-16 surrogate (legal in an NTFS name) is carried as its
// 3-byte form, which strict UTF-8 forbids. A strict probe
// (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS)) therefore sent such a name
// down the code-page branch, and every other non-ASCII letter of it was garbled
// too. Bytes that are ASCII or WTF-8 are the name as it is - kept byte for byte;
// anything else came from a producer that used a legacy code page and is
// converted by the caller as before.
//
//*****************************************************************************

#include "splunicode.h" // SplIsASCII, SplIsWtf8

// TRUE when the stored bytes 'name' are kept as they are (NULL, ASCII, UTF-8 or
// WTF-8 - exactly what SplU8ToW converts); FALSE = legacy code-page text
inline BOOL SplStoredNameIsU8(const char* name)
{
    return name == NULL || SplIsASCII(name) || SplIsWtf8(name);
}

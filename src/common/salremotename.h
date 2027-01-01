// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// salremotename.h (feature 575)
//
// A name a server sent, on its way to the screen and to the disk. A server may send anything: a control
// character, a mark that turns the direction of writing ("report_exe.doc" for a program), a name Windows takes
// for a device. Pure rules, header-only: checked by saltests.
//
//   SalRemoteTextAlloc     the text as it is shown: what cannot be seen is U+FFFD
//   SalRemoteNameToLocal   one name as the name of a local file
//
// Neither is ever used to ask the server: a request has the name as it came.

#pragma once

#include <windows.h>
#include <stdlib.h>
#include <string.h>

// The length of the UTF-8 sequence at 's' that must not be shown as it is, 0 = an ordinary character: a control
// character (C0, DEL, C1), a line or paragraph separator, a mark of the direction of writing, a character without
// width. The joiners U+200C and U+200D are ordinary: Persian, Hindi and some emoji are written with them.
// 'keepLines': tabulators and ends of lines are ordinary as well.
inline int SalRemoteHiddenAt(const char* s, BOOL keepLines = FALSE)
{
    unsigned char a = (unsigned char)s[0];
    if (a < 0x20)
        return a == 0 || keepLines && (a == '\t' || a == '\n' || a == '\r') ? 0 : 1;
    if (a == 0x7F)
        return 1;
    if (a < 0xC2)
        return 0;
    unsigned char b = (unsigned char)s[1];
    if (a == 0xC2)
        return b >= 0x80 && b <= 0x9F ? 2 : 0;
    if (a == 0xD8)
        return b == 0x9C ? 2 : 0; // U+061C
    if (b == 0)
        return 0;
    unsigned char c = (unsigned char)s[2];
    if (a == 0xE2 && b == 0x80)
        return c == 0x8B || c == 0x8E || c == 0x8F || c >= 0xA8 && c <= 0xAE ? 3 : 0; // U+200B, 200E, 200F, 2028 - 202E
    if (a == 0xE2 && b == 0x81)
        return c >= 0xA0 && c <= 0xAF ? 3 : 0; // U+2060 - 206F
    if (a == 0xEF && b == 0xBB)
        return c == 0xBF ? 3 : 0; // U+FEFF
    return 0;
}

// 'text' (UTF-8) as it is shown; free() it, NULL = low memory
inline char* SalRemoteTextAlloc(const char* text, BOOL keepLines = FALSE)
{
    size_t size = 1;
    for (const char* s = text; *s != 0;)
    {
        int hidden = SalRemoteHiddenAt(s, keepLines);
        size += hidden > 0 ? 3 : 1;
        s += hidden > 0 ? hidden : 1;
    }
    char* res = (char*)malloc(size);
    if (res == NULL)
        return NULL;
    char* d = res;
    for (const char* s = text; *s != 0;)
    {
        int hidden = SalRemoteHiddenAt(s, keepLines);
        if (hidden > 0)
        {
            memcpy(d, "\xEF\xBF\xBD", 3);
            d += 3;
            s += hidden;
        }
        else
            *d++ = *s++;
    }
    *d = 0;
    return res;
}

// Does the name, or its part before the first dot, name a device? "CON", "nul.txt", "CON .txt", "COM1", "COM" with a
// superscript 1, 2 or 3, "CONIN$". Windows 11 opens most of them as files; older programs and Windows 10 do not.
inline BOOL SalRemoteNameIsDevice(const char* name)
{
    size_t n = strcspn(name, ".");
    while (n > 0 && name[n - 1] == ' ')
        n--;
    static const char* const devices[] = {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"};
    for (int i = 0; i < (int)(sizeof(devices) / sizeof(devices[0])); i++)
    {
        if (strlen(devices[i]) == n && _strnicmp(name, devices[i], n) == 0)
            return TRUE;
    }
    if (n < 4 || _strnicmp(name, "COM", 3) != 0 && _strnicmp(name, "LPT", 3) != 0)
        return FALSE;
    if (n == 4)
        return name[3] >= '1' && name[3] <= '9';
    unsigned char c = (unsigned char)name[4];
    return n == 5 && (unsigned char)name[3] == 0xC2 && (c == 0xB9 || c == 0xB2 || c == 0xB3);
}

// One name of a server as a safe name of a local file: separators, ':' and what Windows does not allow become '_' (so no name
// leads out of the folder), dots and spaces at the end go (Windows would drop them and mean another file), "." and ".." are "_",
// a device gets a '_' in front. FALSE and an empty 'out' when it does not fit: a name is never cut.
inline BOOL SalRemoteNameToLocal(const char* name, char* out, int outSize)
{
    size_t len = strlen(name);
    if (outSize < 3 || len >= (size_t)outSize)
    {
        if (outSize > 0)
            out[0] = 0;
        return FALSE;
    }
    for (size_t i = 0; i < len; i++)
        out[i] = (unsigned char)name[i] < 0x20 || strchr("\\/:*?\"<>|", name[i]) != NULL ? '_' : name[i];
    while (len > 0 && (out[len - 1] == '.' || out[len - 1] == ' '))
        len--;
    out[len] = 0;
    if (len == 0)
    {
        strcpy_s(out, outSize, "_");
        return TRUE;
    }
    if (SalRemoteNameIsDevice(out))
    {
        if (len + 2 > (size_t)outSize)
        {
            out[0] = 0;
            return FALSE;
        }
        memmove(out + 1, out, len + 1);
        out[0] = '_';
    }
    return TRUE;
}

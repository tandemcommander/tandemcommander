// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salarcname.h
//
// Names taken from an archive, made safe (feature 087), and the archive-format
// signatures the 7zip plugin recognises.
//
// An archive stores whatever names its author wrote: "..\..\Windows\x.dll",
// "C:\Users\x", "\\server\share\x", "file.txt:hidden" (an NTFS alternate data
// stream), "CON", names ending in a dot. Joined to a target folder as they are,
// such names write outside the folder or into streams. Until feature 087 the
// 7zip plugin did exactly that (extract.cpp: target + name through
// SalPathAppend). Every name the plugin shows or extracts now goes through
// SalArcCleanItemPath first.
//
// Header-only on purpose (as salrandom.h, feature 086): plugins cannot compile
// a shared .cpp from src/common with their precompiled header. Pure: no
// globals. Text is UTF-8; every byte >= 0x80 is copied unchanged, so a
// multi-byte character is never split or altered.
//
// Contract: specs/087-7zip-2603-rar/contracts/item-names.md
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

namespace SalArcNameDetail
{

inline bool IsSep(char c) { return c == '\\' || c == '/'; }

inline char Lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

inline bool EqualNoCase(const char* a, int aLen, const char* b)
{
    int bLen = (int)strlen(b);
    if (aLen != bLen)
        return false;
    for (int i = 0; i < aLen; i++)
        if (Lower(a[i]) != Lower(b[i]))
            return false;
    return true;
}

// CON, PRN, AUX, NUL, CONIN$, CONOUT$, COM0-9, LPT0-9 and COM/LPT with a
// superscript digit (U+00B9, U+00B2, U+00B3) - also "con.txt" and "con .txt":
// Windows takes the part before the first dot, without trailing spaces
inline bool IsReservedDeviceName(const char* comp, int len)
{
    int stem = 0;
    while (stem < len && comp[stem] != '.')
        stem++;
    while (stem > 0 && comp[stem - 1] == ' ')
        stem--;
    static const char* const names[] = {"con", "prn", "aux", "nul", "conin$", "conout$"};
    for (const char* n : names)
        if (EqualNoCase(comp, stem, n))
            return true;
    if (stem >= 4 && (EqualNoCase(comp, 3, "com") || EqualNoCase(comp, 3, "lpt")))
    {
        if (stem == 4 && comp[3] >= '0' && comp[3] <= '9')
            return true;
        unsigned char c1 = (unsigned char)comp[3];
        unsigned char c2 = stem == 5 ? (unsigned char)comp[4] : 0;
        if (stem == 5 && c1 == 0xC2 && (c2 == 0xB9 || c2 == 0xB2 || c2 == 0xB3))
            return true;
    }
    return false;
}

// One name made safe in place (feature 327; the rule of feature 326's SalSuspCleanRockRidgeName):
// control characters, '\', '/', ':', '<', '>', '"', '|', '?', '*' become '_'; trailing dots and
// spaces become '_'; a reserved device name gets a '_' prefix; an empty name becomes "_". When the
// prefix does not fit 'size': 'overwriteWhenFull' -> the name's first character (an ASCII letter of
// the device name) becomes '_' instead, else false and the name unchanged. False (unchanged) also
// for a name not terminated inside the buffer. Bytes >= 0x80 are kept.
inline bool CleanOneName(char* name, size_t size, bool overwriteWhenFull)
{
    if (name == NULL || size == 0)
        return false;
    size_t len = strnlen(name, size);
    if (len >= size)
        return false; // not terminated inside the buffer
    if (len == 0)
    {
        if (size < 2)
            return false;
        name[0] = '_';
        name[1] = 0;
        return true;
    }
    bool reserved = IsReservedDeviceName(name, (int)len);
    bool prefix = reserved && len + 1 < size;
    if (reserved && !prefix && !overwriteWhenFull)
        return false;
    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '<' || c == '>' || c == '"' || c == '|' ||
            c == '?' || c == '*')
            name[i] = '_';
    }
    for (size_t i = len; i > 0 && (name[i - 1] == '.' || name[i - 1] == ' '); i--)
        name[i - 1] = '_';
    if (prefix)
    {
        memmove(name + 1, name, len + 1);
        name[0] = '_';
    }
    else if (reserved)
        name[0] = '_'; // the prefix does not fit: "con.txt" -> "_on.txt", never a cut name
    return true;
}

} // namespace SalArcNameDetail

// N1: 'in' (UTF-8, as stored in the archive) -> 'out', a relative path of clean
// components separated by '\'. Drive, UNC/device prefixes and leading
// separators are removed; empty, "." and ".." components are dropped (never
// climb); in each component ':', '<', '>', '"', '|', '?', '*' and control
// characters become '_', trailing dots/spaces become '_', a reserved device
// name gets a '_' prefix. An empty result becomes "_". Returns FALSE (and an
// empty 'out') only when 'outSize' is too small. Idempotent.
inline BOOL SalArcCleanItemPath(const char* in, char* out, int outSize)
{
    using namespace SalArcNameDetail;
    if (out == NULL || outSize <= 0)
        return FALSE;
    out[0] = 0;
    if (in == NULL)
        in = "";

    const char* p = in;
    // UNC / device prefixes: \\?\, \\.\, \\server\share\ (also with '/')
    if (IsSep(p[0]) && IsSep(p[1]))
    {
        p += 2;
        if ((p[0] == '?' || p[0] == '.') && IsSep(p[1]))
        {
            p += 2; // \\?\C:\x -> C:\x (the drive is removed below), \\?\UNC\srv\sh -> UNC\srv\sh
            if (EqualNoCase(p, 3, "unc") && IsSep(p[3]))
            {
                p += 4;
                for (int skip = 0; skip < 2 && *p != 0; skip++) // server, share
                {
                    while (*p != 0 && !IsSep(*p))
                        p++;
                    while (IsSep(*p))
                        p++;
                }
            }
        }
        else
        {
            for (int skip = 0; skip < 2 && *p != 0; skip++) // server, share
            {
                while (*p != 0 && !IsSep(*p))
                    p++;
                while (IsSep(*p))
                    p++;
            }
        }
    }
    // a drive ("C:", "C:\..."); "C:x" or "x::$DATA" is not taken for one - its
    // ':' becomes '_' below, which is just as safe and keeps the name
    if (((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':' &&
        (p[2] == 0 || IsSep(p[2])))
        p += 2;

    int w = 0;
    while (*p != 0)
    {
        while (IsSep(*p))
            p++;
        if (*p == 0)
            break;
        const char* comp = p;
        while (*p != 0 && !IsSep(*p))
            p++;
        int len = (int)(p - comp);
        if (len == 1 && comp[0] == '.' || len == 2 && comp[0] == '.' && comp[1] == '.')
            continue; // ".", ".." - dropped

        bool reserved = IsReservedDeviceName(comp, len);
        // the component's length after cleaning: optional '_' prefix
        int need = (w > 0 ? 1 : 0) + (reserved ? 1 : 0) + len;
        if (w + need + 1 > outSize)
        {
            out[0] = 0;
            return FALSE;
        }
        if (w > 0)
            out[w++] = '\\';
        if (reserved)
            out[w++] = '_';
        int start = w;
        for (int i = 0; i < len; i++)
        {
            unsigned char c = (unsigned char)comp[i];
            if (c < 0x20 || c == ':' || c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*')
                out[w++] = '_';
            else
                out[w++] = (char)c;
        }
        // trailing dots and spaces: Windows would strip them (two names could
        // merge, a name could vanish) - replace them instead
        for (int i = w - 1; i >= start && (out[i] == '.' || out[i] == ' '); i--)
            out[i] = '_';
    }
    if (w == 0)
    {
        if (outSize < 2)
            return FALSE;
        out[w++] = '_';
    }
    out[w] = 0;
    return TRUE;
}

// N3 (feature 327): one item name - a single component, as a disc image's directory stores it - made
// safe in place by SalArcNameDetail::CleanOneName; a '\' or '/' inside it is a character of the
// name, not a path step. Never fails for a name terminated inside its buffer (size >= 2): a device
// name whose '_' prefix does not fit gets '_' as its first character instead. A safe name is left
// byte for byte. Contract: specs/327-uniso-safe-names/contracts/item-name.md
inline bool SalArcCleanItemName(char* name, size_t size)
{
    return SalArcNameDetail::CleanOneName(name, size, true);
}

// N4 (feature 478): a path the tar plug-in normalized (SalTarNormalizeNameU8: components separated
// by single '\', no leading separator, no "." / ".." components, an optional trailing '\' = a
// folder) -> 'out', every non-empty component made safe by the one-name rule of
// SalArcNameDetail::CleanOneName (control characters and \ / : < > " | ? * -> '_', trailing dots and
// spaces -> '_', a reserved device name gets a '_' prefix); every separator is copied, so the number
// of components and the trailing folder mark stay ('/' is read as a separator and written as '\').
// A path whose components are all safe is copied byte for byte. 'outSize' >= 2 * strlen(in) + 2
// always suffices (a component grows by at most its '_' prefix). False (and an empty 'out' when it
// has room) only for NULL arguments or a too small 'out'. Idempotent. Bytes >= 0x80 are kept.
// Contract: specs/478-gz-stored-name-escape/contracts/name-rules.md
inline bool SalArcCleanPathComponentsU8(const char* in, char* out, size_t outSize)
{
    using namespace SalArcNameDetail;
    if (out == NULL || outSize == 0)
        return false;
    out[0] = 0;
    if (in == NULL)
        return false;
    size_t w = 0;
    const char* p = in;
    while (*p != 0)
    {
        if (IsSep(*p))
        {
            if (w + 2 > outSize)
            {
                out[0] = 0;
                return false;
            }
            out[w++] = '\\';
            p++;
            continue;
        }
        const char* comp = p;
        while (*p != 0 && !IsSep(*p))
            p++;
        size_t len = (size_t)(p - comp);
        bool reserved = IsReservedDeviceName(comp, (int)len);
        if (w + (reserved ? 1 : 0) + len + 1 > outSize)
        {
            out[0] = 0;
            return false;
        }
        if (reserved)
            out[w++] = '_';
        size_t start = w;
        for (size_t i = 0; i < len; i++)
        {
            unsigned char c = (unsigned char)comp[i];
            if (c < 0x20 || c == ':' || c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*')
                out[w++] = '_';
            else
                out[w++] = (char)c;
        }
        for (size_t i = w; i > start && (out[i - 1] == '.' || out[i - 1] == ' '); i--)
            out[i - 1] = '_';
    }
    out[w] = 0;
    return true;
}

// N5 (feature 478): a file name stored in a single-file stream (the gzip header's original name,
// chosen by whoever made the file), UTF-8, in a buffer of 'size' >= strlen(name) + 2 bytes -> only
// its last component (after the last '\' or '/') is kept, moved to the start of the buffer, and made
// safe by SalArcCleanItemName. False when that component is empty, "." or "..": the stream stores no
// usable name and the caller takes the archive's own name ('name' is then unspecified). A safe
// one-component name is left byte for byte. Contract: specs/478-gz-stored-name-escape/contracts/name-rules.md
inline bool SalArcStoredFileNameU8(char* name, size_t size)
{
    if (name == NULL || size == 0)
        return false;
    size_t len = strnlen(name, size);
    if (len >= size)
        return false; // not terminated inside the buffer
    const char* last = name;
    for (const char* s = name; *s != 0; s++)
        if (SalArcNameDetail::IsSep(*s))
            last = s + 1;
    size_t keep = len - (size_t)(last - name);
    memmove(name, last, keep + 1);
    if (keep == 0 || (keep == 1 && name[0] == '.') || (keep == 2 && name[0] == '.' && name[1] == '.'))
        return false;
    return SalArcCleanItemName(name, size);
}

// N2: the archive format by signature (at least 8 bytes of 'head' are read
// when available): 1 = 7z, 2 = RAR 1.5-4, 3 = RAR5, 0 = unknown.
#define SALARC_FORMAT_UNKNOWN 0
#define SALARC_FORMAT_7Z 1
#define SALARC_FORMAT_RAR 2
#define SALARC_FORMAT_RAR5 3

inline int SalArcDetectFormat(const BYTE* head, int headLen)
{
    static const BYTE sig7z[] = {0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C};
    static const BYTE sigRar[] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x00};
    static const BYTE sigRar5[] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x01, 0x00};
    if (head == NULL)
        return SALARC_FORMAT_UNKNOWN;
    if (headLen >= (int)sizeof(sig7z) && memcmp(head, sig7z, sizeof(sig7z)) == 0)
        return SALARC_FORMAT_7Z;
    if (headLen >= (int)sizeof(sigRar5) && memcmp(head, sigRar5, sizeof(sigRar5)) == 0)
        return SALARC_FORMAT_RAR5;
    if (headLen >= (int)sizeof(sigRar) && memcmp(head, sigRar, sizeof(sigRar)) == 0)
        return SALARC_FORMAT_RAR;
    return SALARC_FORMAT_UNKNOWN;
}

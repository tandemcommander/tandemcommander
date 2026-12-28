// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salarcdosvar.h
//
// Feature 561: the commands of external archivers no longer know the variables with short (8.3)
// names. A stored command that uses one is converted when the settings are read:
//
//   $(ArchiveDOSFullName) -> "$(ArchiveFullName)"     $(ListDOSFullName) -> "$(ListFullName)"
//   $(ArchiveDOSFileName) -> "$(ArchiveFileName)"     $(TargetDOSPath)   -> "$(TargetPath)"
//
// The quotation marks are added only where the variable does not stand in them already: a long name
// can have spaces, a short one has none. In a packing command $(TargetPath) is the folder in the
// archive, "\" or nothing: it gets no quotation marks ("\" would read as an open quotation mark).
// The variables are read as DoExpandVarString reads them (salamdr2.cpp): letters in any case, "$$" is
// a dollar sign, ":" starts a width, which is kept. Everything else stays byte for byte.
//
// A command is "<program> <arguments>", two values of the settings: '*inQuotes' goes from the
// first to the second. Every replacement is one character shorter or more, so a value never outgrows its
// field; a buffer that is too small is refused all the same, never cut.
//
// Header-only; saltests checks it (dosvar561_tests.inc).
//
//*****************************************************************************

#include <string.h>

enum ESalArcDosVar
{
    sadvNone,      // no such variable: 'out' is empty, keep the value
    sadvConverted, // 'out' is the new value
    sadvRefused,   // 'out' is too small: it is empty, keep the value
};

inline ESalArcDosVar SalConvertArchiverDosVars(const char* value, bool packing, bool* inQuotes, char* out, size_t outSize)
{
    static const struct
    {
        const char* Old;
        const char* New;
        bool Target;
    } vars[] = {{"ArchiveDOSFullName", "ArchiveFullName", false},
                {"ArchiveDOSFileName", "ArchiveFileName", false},
                {"ListDOSFullName", "ListFullName", false},
                {"TargetDOSPath", "TargetPath", true}};

    if (out != NULL && outSize > 0)
        out[0] = 0;
    if (value == NULL)
        return sadvNone;

    bool found = false, fits = out != NULL && outSize > 0;
    size_t used = 0;
    auto add = [&](const char* text, size_t len)
    {
        if (fits && len < outSize - used)
        {
            memcpy(out + used, text, len);
            used += len;
        }
        else
            fits = false;
    };

    const char* s = value;
    while (*s != 0)
    {
        if (*s != '$' || s[1] != '$' && s[1] != '(' && s[1] != '[')
        {
            if (*s == '"')
                *inQuotes = !*inQuotes;
            add(s++, 1);
            continue;
        }
        if (s[1] == '$')
        {
            add(s, 2);
            s += 2;
            continue;
        }
        const char* end = strchr(s, s[1] == '(' ? ')' : ']');
        if (end == NULL) // not closed: the command cannot be expanded, nothing after it is a variable
        {
            add(s, strlen(s));
            break;
        }
        const char* name = s + 2;
        size_t nameLen = 0; // up to the width; "::" belongs to the name
        while (name + nameLen < end && (name[nameLen] != ':' || name[nameLen + 1] == ':'))
            nameLen += name[nameLen] == ':' ? 2 : 1;
        int i = s[1] == '(' ? 0 : _countof(vars);
        while (i < _countof(vars) && (strlen(vars[i].Old) != nameLen || _strnicmp(name, vars[i].Old, nameLen) != 0))
            i++;
        if (i == _countof(vars))
            add(s, end + 1 - s);
        else
        {
            found = true;
            bool quote = !*inQuotes && !(packing && vars[i].Target);
            if (quote)
                add("\"", 1);
            add("$(", 2);
            add(vars[i].New, strlen(vars[i].New));
            add(name + nameLen, end + 1 - (name + nameLen)); // the width and the bracket
            if (quote)
                add("\"", 1);
        }
        s = end + 1;
    }

    if (!found || !fits)
    {
        if (out != NULL && outSize > 0)
            out[0] = 0;
        return found ? sadvRefused : sadvNone;
    }
    out[used] = 0;
    return sadvConverted;
}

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
// can have spaces, a short one has none. Where they are placed (the programs' own reading of a line):
//   - most programs read \" as an ordinary character, so the opening mark goes in front of what ends with a
//     backslash: C:\x\$(ArchiveDOSFileName) -> C:\x"\$(ArchiveFileName)", and
//     $(ArchivePath)$(ArchiveDOSFileName) -> "$(ArchivePath)$(ArchiveFileName)";
//   - they read "" in a quoted text as an ordinary character too, so two quoted texts beside each other
//     become one: "a b"$(ArchiveDOSFileName) -> "a b$(ArchiveFileName)".
// In a packing command $(TargetPath) is the folder in the archive, "\" or nothing: it gets no quotation
// marks of its own. The variables are read as DoExpandVarString reads them (salamdr2.cpp): letters in any
// case, "$$" is a dollar sign, ":" starts a width, which is kept. Everything else stays byte for byte.
//
// A command is "<program> <arguments>", two values of the settings: '*inQuotes' goes from the
// first to the second. The new value is always shorter, so it never outgrows its field; a buffer
// that is too small is refused all the same, never cut.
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

// TRUE when the program of a command (its first value) reads \" as an ordinary character, as programs with
// the C runtime do; 7-Zip, RAR and cmd.exe take every quotation mark as one
inline bool SalArchiverEscapesQuotes(const char* program)
{
    if (program == NULL)
        return true;
    while (*program == ' ' || *program == '\t' || *program == '"')
        program++;
    const char* end = program + strcspn(program, "\"");
    const char* name = program;
    for (const char* s = program; s < end; s++)
        if (*s == '\\')
            name = s + 1;
    static const char* const others[] = {"$(SevenZipExecutable)", "$(Rar32bitExecutable)", "7z", "7za", "7zr", "7zz", "7zg",
                                         "rar", "unrar", "winrar", "cmd"};
    for (const char* other : others)
    {
        size_t len = strlen(other);
        if ((size_t)(end - name) >= len && _strnicmp(name, other, len) == 0 &&
            (name + len == end || name[len] == '.' || name[len] == ' '))
            return false;
    }
    return true;
}

// 'escapes' = SalArchiverEscapesQuotes of the program
inline ESalArcDosVar SalConvertArchiverDosVars(const char* value, bool packing, bool escapes, bool* inQuotes, char* out, size_t outSize)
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
    // outside quotation marks: where the opening mark of a variable written now belongs, that is in front of
    // the backslashes, and of the variables that can end with one, which directly precede it
    size_t openAt = 0;
    bool afterClose = false; // a closing mark stands directly in front of 'openAt' ...
    bool ownClose = false;   // ... and it was added here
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
    auto drop = [&](size_t at) // takes one character away
    {
        if (fits)
        {
            memmove(out + at, out + at + 1, used - at - 1);
            used--;
        }
    };
    auto joins = [&](bool close, bool own) // what comes next starts anew
    {
        openAt = used;
        afterClose = close;
        ownClose = own;
    };

    size_t backslashes = 0; // directly in front of 's'
    const char* s = value;
    while (*s != 0)
    {
        if (*s != '$' || s[1] != '$' && s[1] != '(' && s[1] != '[')
        {
            bool mark = *s == '"' && !(escapes && (backslashes & 1));
            if (mark && !*inQuotes && afterClose && ownClose && openAt == used && fits)
                drop(used - 1); // "$(x)""a b" -> "$(x)a b"
            else
                add(s, 1);
            if (mark)
                *inQuotes = !*inQuotes;
            if (mark && !*inQuotes)
                joins(true, false);
            else if (*s != '\\')
                joins(false, false);
            backslashes = *s == '\\' ? backslashes + 1 : 0;
            s++;
            continue;
        }
        backslashes = 0;
        if (s[1] == '$')
        {
            add(s, 2);
            joins(false, false);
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
        {
            add(s, end + 1 - s);
            if (s[1] == '(' && !(nameLen == 11 && _strnicmp(name, "ArchivePath", nameLen) == 0) &&
                !(nameLen == 10 && _strnicmp(name, "TargetPath", nameLen) == 0))
                joins(false, false);
        }
        else
        {
            found = true;
            bool quote = !*inQuotes && !(packing && vars[i].Target);
            if (quote && fits)
            {
                if (afterClose)
                {
                    drop(--openAt); // the text in quotation marks goes on
                    size_t n = 0;   // "C:\x\\" is C:\x\: without the mark behind them they are not doubled
                    while (escapes && n < openAt && out[openAt - 1 - n] == '\\')
                        n++;
                    for (n /= 2; n > 0; n--)
                        drop(--openAt);
                }
                else
                {
                    add("\"", 1);
                    if (fits)
                    {
                        memmove(out + openAt + 1, out + openAt, used - 1 - openAt);
                        out[openAt] = '"';
                    }
                }
            }
            add("$(", 2);
            add(vars[i].New, strlen(vars[i].New));
            add(name + nameLen, end + 1 - (name + nameLen)); // the width and the bracket
            if (quote)
            {
                add("\"", 1);
                joins(true, true);
            }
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

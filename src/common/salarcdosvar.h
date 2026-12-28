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
//   - cmd.exe takes the first and the last mark of the text behind /c away, unless there are just two in it.
//     Text that begins with a mark is converted as cmd.exe reads it and gets a pair of marks around:
//     /c "C:\a b\x.cmd" $(ListDOSFullName) -> /c ""C:\a b\x.cmd" "$(ListFullName)""
// Not solved: text that another interpreter reads (PowerShell -Command, bash -c) follows its own rules.
// In a packing command $(TargetPath) is the folder in the archive, "\" or nothing: it gets no quotation
// marks of its own. The variables are read as DoExpandVarString reads them (salamdr2.cpp): letters in any
// case, "$$" is a dollar sign, ":" starts a width, which is kept. Everything else stays byte for byte.
//
// A command is "<program> <arguments>", two values of the settings. The new value is shorter, with
// cmd.exe at most two characters longer; a buffer that is too small is refused, never cut.
//
// Header-only; saltests checks it (dosvar561_tests.inc).
//
//*****************************************************************************

#include <stdlib.h>
#include <string.h>

enum ESalArcDosVar
{
    sadvNone,      // no such variable: 'out' is empty, keep the value
    sadvConverted, // 'out' is the new value
    sadvRefused,   // 'out' is too small: it is empty, keep the value
};

enum ESalArcProgram
{
    sapOther,       // reads \" as an ordinary character, as programs with the C runtime do
    sapSwitchMarks, // 7-Zip, RAR: every quotation mark counts
    sapCmd,         // cmd.exe: the same, and see above
};

// the program of a command (its first value, which can hold arguments too)
inline ESalArcProgram SalArchiverProgram(const char* program)
{
    static const struct
    {
        const char* Name;
        ESalArcProgram Program;
    } names[] = {{"$(SevenZipExecutable)", sapSwitchMarks}, {"$(Rar32bitExecutable)", sapSwitchMarks}, {"7z", sapSwitchMarks},
                 {"7za", sapSwitchMarks}, {"7zr", sapSwitchMarks}, {"7zz", sapSwitchMarks}, {"7zg", sapSwitchMarks},
                 {"rar", sapSwitchMarks}, {"unrar", sapSwitchMarks}, {"winrar", sapSwitchMarks}, {"cmd", sapCmd}, {"$[ComSpec]", sapCmd}};
    if (program == NULL)
        return sapOther;
    while (*program == ' ' || *program == '\t' || *program == '"')
        program++;
    for (const char* s = program; *s != 0 && *s != '"'; s++)
    {
        if (s > program && s[-1] != '\\' && s[-1] != '/')
            continue; // not the beginning of a name
        for (const auto& n : names)
        {
            size_t len = strlen(n.Name);
            if (_strnicmp(s, n.Name, len) == 0 && (s[len] == 0 || strchr(". \t\"", s[len]) != NULL))
                return n.Program;
        }
    }
    return sapOther;
}

// one value; 'escapes' = the program is sapOther; '*inQuotes' goes from the program to the arguments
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
    size_t doubled = 0;      // the backslashes in front of it that only double others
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
            {
                joins(true, false);
                doubled = escapes ? backslashes / 2 : 0;
            }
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
            bool path = s[1] == '(' && nameLen == 11 && _strnicmp(name, "ArchivePath", nameLen) == 0;
            if (path && end[1] == '\\') // its value ends with a backslash too
                backslashes = 1;
            if (s[1] == '(' && !path &&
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
                    // "C:\x\\" is C:\x\: without the mark behind them they are not doubled
                    for (; !ownClose && doubled > 0 && openAt > 0 && out[openAt - 1] == '\\'; doubled--)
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

// a whole command; sadvConverted: both values are in the buffers, also one that did not change. A
// buffer of strlen + 3 bytes is always large enough
inline ESalArcDosVar SalConvertArchiverDosCommand(const char* program, const char* args, bool packing, char* outProgram,
                                                  size_t outProgramSize, char* outArgs, size_t outArgsSize)
{
    program = program != NULL ? program : "";
    args = args != NULL ? args : "";
    ESalArcProgram kind = SalArchiverProgram(program);
    bool inQuotes = false;
    ESalArcDosVar p = SalConvertArchiverDosVars(program, packing, kind == sapOther, &inQuotes, outProgram, outProgramSize);

    // the text cmd.exe runs: behind /c or /k in the arguments, or the arguments when the program ends with it
    const char* text = NULL;
    bool strip = false; // /s: the first and the last mark always go
    if (kind == sapCmd && !inQuotes)
    {
        size_t len = strlen(program);
        while (len > 0 && program[len - 1] == ' ')
            len--;
        if (len > 3 && program[len - 3] == ' ' && program[len - 2] == '/' && strchr("cCkK", program[len - 1]) != NULL)
            text = args;
        const char* s = args;
        while (text == NULL)
        {
            while (*s == ' ')
                s++;
            if (*s != '/' || s[1] == 0)
                break;
            if (strchr("cCkK", s[1]) != NULL)
                text = s + 2;
            else
            {
                strip |= s[1] == 's' || s[1] == 'S';
                for (s += 2; *s != 0 && *s != ' ' && *s != '/'; s++)
                    ;
            }
        }
        while (text != NULL && *text == ' ')
            text++;
    }

    ESalArcDosVar a;
    if (text != NULL && *text == '"')
    {
        const char* last = strrchr(text, '"');
        const char* second = strchr(text + 1, '"');
        // '"x" y' stays as it is for cmd.exe, of '"x y"' and '"x" "y"' the outer marks go. (A program alone,
        // '"C:\a b\x.exe"', keeps them too, but then no variable is there)
        if (second != NULL && (second != last || last[1] == 0))
            strip = true;
        size_t len = strlen(text);
        size_t head = text - args;
        char* run = (char*)malloc(len + 1);
        if (run == NULL || outArgs == NULL || outArgsSize < head + 3)
            a = sadvRefused;
        else
        {
            strcpy_s(run, len + 1, text);
            if (strip && last > text)
            {
                memmove(run + (last - text), run + (last - text) + 1, len - (last - text));
                memmove(run, run + 1, len - 1);
            }
            bool q = false;
            a = SalConvertArchiverDosVars(run, packing, false, &q, outArgs + head + 1, outArgsSize - head - 2);
            if (a == sadvConverted)
            {
                memcpy(outArgs, args, head);
                outArgs[head] = '"';
                strcat_s(outArgs, outArgsSize, "\"");
            }
            else
                outArgs[0] = 0;
        }
        free(run);
    }
    else
        a = SalConvertArchiverDosVars(args, packing, kind == sapOther, &inQuotes, outArgs, outArgsSize);

    bool fits = p != sadvRefused && a != sadvRefused;
    if (fits && p == sadvNone && a == sadvNone)
        return sadvNone;
    if (fits && p == sadvNone)
        fits = outProgram != NULL && strlen(program) < outProgramSize && strcpy_s(outProgram, outProgramSize, program) == 0;
    if (fits && a == sadvNone)
        fits = outArgs != NULL && strlen(args) < outArgsSize && strcpy_s(outArgs, outArgsSize, args) == 0;
    if (!fits)
    {
        if (outProgram != NULL && outProgramSize > 0)
            outProgram[0] = 0;
        if (outArgs != NULL && outArgsSize > 0)
            outArgs[0] = 0;
        return sadvRefused;
    }
    return sadvConverted;
}

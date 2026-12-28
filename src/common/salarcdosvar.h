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
//   - most programs read \" as an ordinary character (not 7-Zip, RAR, cmd.exe and Delphi programs), so the
//     opening mark goes in front of what ends with a backslash: C:\x\$(ArchiveDOSFileName) -> C:\x"\$(ArchiveFileName)", and
//     $(ArchivePath)$(ArchiveDOSFileName) -> "$(ArchivePath)$(ArchiveFileName)";
//   - they read "" in a quoted text as an ordinary character too, so two quoted texts beside each other
//     become one: "a b"$(ArchiveDOSFileName) -> "a b$(ArchiveFileName)".
//   - cmd.exe takes the first and the last mark of the text behind /c away, unless there are just two in it.
//     Text that begins with a mark, before or now, is converted as cmd.exe reads it and gets a pair of marks
//     around: /c "C:\a b\x.cmd" $(ListDOSFullName) -> /c ""C:\a b\x.cmd" "$(ListFullName)""
// Not solved: what reads quotation marks by rules of its own (PowerShell -Command, bash -c, for /f, hh.exe).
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

#include <initializer_list>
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

// the program of a command (its first value, which can hold arguments too); '*behind' = behind its name
inline ESalArcProgram SalArchiverProgram(const char* program, const char** behind = NULL)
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
        if (s > program && s[-1] != '\\' && (s[-1] != '/' || s - program < 2 || s[-2] == ' '))
            continue; // not the beginning of a name (" /x" is a switch)
        for (const auto& n : names)
        {
            size_t len = strlen(n.Name);
            if (_strnicmp(s, n.Name, len) != 0)
                continue;
            if (_strnicmp(s + len, ".exe", 4) == 0)
                len += 4;
            if (s[len] == 0 || strchr(" \t\"", s[len]) != NULL)
            {
                if (behind != NULL)
                    *behind = s + len;
                return n.Program;
            }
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

// the text cmd.exe runs, behind /c or /k: its beginning in 'cmd' (the whole command), NULL = none.
// 'behind' = behind the name of cmd.exe, '*strip' = /s is there
inline const char* SalArcCmdText(const char* cmd, const char* behind, bool* strip)
{
    *strip = false;
    if (*behind == '"')
        behind++;
    bool q = false;
    for (const char* s = cmd; s < behind; s++)
        q ^= *s == '"';
    if (q)
        return NULL;
    const char* s = behind;
    while (true)
    {
        while (*s == ' ' || *s == '\t')
            s++;
        if (*s != '/' || s[1] == 0)
            return NULL;
        if (strchr("cCkK", s[1]) != NULL)
            break;
        *strip |= s[1] == 's' || s[1] == 'S';
        for (s += 2; *s != 0 && *s != ' ' && *s != '\t' && *s != '/'; s++)
            ;
    }
    s += 2;
    while (*s == ' ' || *s == '\t')
        s++;
    return s;
}

// TRUE: 'text' begins with a variable whose value is always in quotation marks (PackExpExeName)
inline bool SalArcQuotedValue(const char* text)
{
    for (const char* v : {"$(SevenZipExecutable)", "$(Rar32bitExecutable)"})
        if (_strnicmp(text, v, strlen(v)) == 0)
            return true;
    return false;
}

// TRUE: cmd.exe takes the first and the last mark of 'text', which begins with a mark, away. It keeps them
// when there are just two and the text between them has a space and is the name of a program; whether it is
// one is judged by its look here
inline bool SalArcCmdStrips(const char* text)
{
    const char* end = strchr(text + 1, '"');
    if (end == NULL || strchr(end + 1, '"') != NULL)
        return true;
    const char* s = text + 1;
    size_t len = end - s;
    if (SalArcQuotedValue(s)) // with the marks of the value there are four
        return true;
    bool space = false, option = false, var = false, dos = false, path = false;
    for (size_t i = 0; i < len; i++)
    {
        if (strchr("&<>^|@", s[i]) != NULL)
            return true;
        bool first = !space; // the first word
        space |= s[i] == ' ' || s[i] == '\t';
        option |= i > 0 && (s[i - 1] == ' ' || s[i - 1] == '\t') && (s[i] == '/' || s[i] == '-');
        var |= s[i] == '$';
        path |= first && strchr("\\/:$", s[i]) != NULL;
        dos |= s[i] == '$' && i + 1 < len && s[i + 1] == '(' &&
               (_strnicmp(s + i + 2, "ArchiveDOS", 10) == 0 || _strnicmp(s + i + 2, "ListDOS", 7) == 0 || _strnicmp(s + i + 2, "TargetDOS", 9) == 0);
    }
    if (dos || !space && !var) // a command with its arguments; no space: the marks do not matter
        return true;
    for (const char* ext : {".exe", ".cmd", ".bat", ".com"})
        if (len > 4 && _strnicmp(end - 4, ext, 4) == 0)
            return false;
    return option || !path; // "tar -xf", "cd C:\x y", but not "C:\a b\x"
}

// a whole command; sadvConverted: both values are in the buffers, also one that did not change. A
// buffer of strlen + 3 bytes is always large enough
inline ESalArcDosVar SalConvertArchiverDosCommand(const char* program, const char* args, bool packing, char* outProgram,
                                                  size_t outProgramSize, char* outArgs, size_t outArgsSize)
{
    program = program != NULL ? program : "";
    args = args != NULL ? args : "";
    if (outProgram == NULL || outProgramSize == 0 || outArgs == NULL || outArgsSize == 0)
        return sadvRefused;
    outProgram[0] = outArgs[0] = 0;
    const char* behind = NULL;
    ESalArcProgram kind = SalArchiverProgram(program, &behind);
    size_t split = strlen(program); // in 'cmd': the space between the two values
    size_t size = split + strlen(args) + 2;
    char* cmd = (char*)malloc(size);
    if (cmd == NULL)
        return sadvRefused;
    strcpy_s(cmd, size, program);
    cmd[split] = ' ';
    strcpy_s(cmd + split + 1, size - split - 1, args);

    // A program not known here that has an open quotation mark at the end when \" is an ordinary character,
    // and none when every mark counts, reads its line the other way (Delphi programs, a renamed 7-Zip)
    bool escapes = kind == sapOther;
    if (escapes)
    {
        bool open = false, plainOpen = false;
        SalConvertArchiverDosVars(cmd, packing, true, &open, NULL, 0);
        SalConvertArchiverDosVars(cmd, packing, false, &plainOpen, NULL, 0);
        escapes = !open || plainOpen;
    }

    // The text of cmd.exe is converted without the marks cmd.exe takes away and then gets a pair of them,
    // when it had one or begins with a mark now
    bool strip = false, pair = false;
    const char* text = kind == sapCmd ? SalArcCmdText(cmd, cmd + (behind - program), &strip) : NULL;
    size_t start = text != NULL ? text - cmd : 0; // what is in front of it stays
    if (text != NULL && *text == '"')
    {
        pair = true;
        if (strip || SalArcCmdStrips(text))
        {
            size_t last = strrchr(text, '"') - cmd;
            if (last > start)
            {
                memmove(cmd + last, cmd + last + 1, strlen(cmd + last));
                split -= last < split;
            }
            memmove(cmd + start, cmd + start + 1, strlen(cmd + start));
            split -= start < split;
        }
    }
    cmd[split] = 0;

    bool converted = false, fits = true, inQuotes = false, opened = false;
    auto field = [&](size_t from, char* out, size_t outSize, bool withText) // one value, 'from' = where it is in 'cmd'
    {
        size_t len = strlen(cmd + from);
        size_t head = !withText ? 0 : start > from ? start - from : 0; // stays as it is
        bool open = withText && !opened;                               // the text begins in this value
        size_t room = open ? 1 : 0;                                    // for the opening mark
        if (outSize < len + room + 1)
        {
            fits = false;
            return;
        }
        memcpy(out, cmd + from, head);
        ESalArcDosVar res = SalConvertArchiverDosVars(cmd + from + head, packing, escapes, &inQuotes, out + head + room, outSize - head - room);
        fits &= res != sadvRefused;
        converted |= res == sadvConverted;
        if (res == sadvNone)
            strcpy_s(out + head + room, outSize - head - room, cmd + from + head);
        if (open)
        {
            opened = true;
            pair |= out[head + 1] == '"' || SalArcQuotedValue(out + head + 1);
            if (pair)
                out[head] = '"';
            else
                memmove(out + head, out + head + 1, strlen(out + head + 1) + 1);
        }
    };
    bool inProgram = text != NULL && start < split;
    if (text != NULL && !inProgram) // only switches are in it
    {
        fits = strlen(program) < outProgramSize;
        if (fits)
            strcpy_s(outProgram, outProgramSize, program);
    }
    if (text == NULL || inProgram)
        field(0, outProgram, outProgramSize, inProgram);
    if (fits)
        field(split + 1, outArgs, outArgsSize, text != NULL);
    if (fits && converted && pair)
    {
        char* out = args[0] != 0 ? outArgs : outProgram;
        fits = strlen(out) + 1 < (args[0] != 0 ? outArgsSize : outProgramSize);
        if (fits)
            strcat_s(out, args[0] != 0 ? outArgsSize : outProgramSize, "\"");
    }
    free(cmd);
    if (fits && converted)
        return sadvConverted;
    outProgram[0] = outArgs[0] = 0;
    return fits ? sadvNone : sadvRefused;
}

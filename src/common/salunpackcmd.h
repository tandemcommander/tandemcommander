// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salunpackcmd.h
//
// Feature 555: the rules on the text of an unpack command that does not name its target. Such a command
// unpacks into its working folder. Before feature 554 that was the target; now it is a temporary folder
// in the target, so that the files get the archive's mark and existing files are asked about. These rules
// give the command back what it lost by the move one folder deeper. They work on the command as it is
// stored, before ExpandVarString.
//
//   SalUnpackCommandHasBareName       TRUE when it uses $(ArchiveFileName) or $(ArchiveDOSFileName)
//   SalUnpackCommandFromSubfolder     the bare archive name written as a path from a subfolder
//   SalUnpackCommand7ZipIntoTarget    a 7-Zip command told to unpack into $(TargetPath)
//
// Header-only, no globals; saltests checks it (TestUnpackCommand555).
//
//*****************************************************************************

#include <string.h>
#include <stdlib.h>

#include "sallonglimits.h"

// the next variable $(ArchiveFileName) or $(ArchiveDOSFileName) (letters in any case, with or without a width)
// at or after 'from': its '$', and the character after its ')' in 'end'; NULL = none. "$$" is a dollar sign.
inline const char* SalUnpackCommandNextBareName(const char* from, const char** end)
{
    for (const char* s = from; s != NULL && *s != 0; s++)
    {
        if (*s != '$')
            continue;
        if (s[1] == '$')
        {
            s++;
            continue;
        }
        if (s[1] != '(')
            continue;
        const char* close = strchr(s, ')');
        if (close == NULL)
            break;
        size_t len = strcspn(s + 2, "):"); // ':' starts a width
        if (len == 15 && _strnicmp(s + 2, "ArchiveFileName", len) == 0 ||
            len == 18 && _strnicmp(s + 2, "ArchiveDOSFileName", len) == 0)
        {
            *end = close + 1;
            return s;
        }
        s = close;
    }
    return NULL;
}

inline BOOL SalUnpackCommandHasBareName(const char* command)
{
    const char* end;
    return SalUnpackCommandNextBareName(command, &end) != NULL;
}

// TRUE when the variable at 'var' (up to 'end') of 'command' is by itself a relative path of the archive: at the
// start of an argument, after a switch or after ".\". FALSE where it continues a path ("$(ArchivePath)$(ArchiveFileName)")
// or is a part of another name ("$(ArchiveFileName)_dir"). 'slash' gets the separator a leading ".\" uses.
inline BOOL SalUnpackCommandIsArchivePath(const char* command, const char* var, const char* end, char* slash)
{
    if (*end != 0 && strchr(" \t\"'`)],;|&<>", *end) == NULL)
        return FALSE; // another name made of it
    const char* run = var; // ".\", "./", "..\..\" before it
    while (run > command && strchr("./\\", run[-1]) != NULL)
        run--;
    if (run < var)
    {
        if (var[-1] == '.')
            return FALSE;
        for (const char* s = run; s < var; s++) // "." or "..", one separator, again
        {
            size_t dots = strspn(s, ".");
            if (dots < 1 || dots > 2)
                return FALSE;
            s += dots; // at a separator: the last character of the run is one
        }
        *slash = var[-1];
    }
    if (run == command)
        return TRUE;
    if (run[-1] == ')' || run[-1] == ']')
        return FALSE; // it continues another variable
    if (strchr(" \t\"'`=,(;:<>|&@", run[-1]) != NULL)
        return TRUE;
    // after other text: a switch ("-i$(ArchiveFileName)"), or a part of another name
    const char* token = run;
    while (token > command && strchr(" \t\"'`=,", token[-1]) == NULL)
        token--;
    return *token == '-' || *token == '/' || *token == '+' || *token == '@';
}

// the separator a program reads in "../archive". Measured (555, research R2): '/' suits every program tried,
// '\' is an escape for shells and script languages; only the commands of cmd.exe itself need '\'.
inline char SalUnpackCommandSeparator(const char* command)
{
    while (*command == ' ' || *command == '\t')
        command++;
    BOOL quoted = *command == '"';
    if (quoted)
        command++;
    size_t len = strcspn(command, quoted ? "\"" : " \t\"");
    const char* name = command + len;
    while (name > command && strchr("\\/", name[-1]) == NULL)
        name--;
    len -= name - command;
    BOOL cmd = len == 3 && _strnicmp(name, "cmd", 3) == 0 || len == 7 && _strnicmp(name, "cmd.exe", 7) == 0 ||
               len == 10 && _strnicmp(name, "$[ComSpec]", 10) == 0 ||
               len > 4 && (_strnicmp(name + len - 4, ".cmd", 4) == 0 || _strnicmp(name + len - 4, ".bat", 4) == 0);
    if (cmd)
    {
        // it only starts another one
        for (const char* s = name + len; *s != 0; s++)
        {
            if (_strnicmp(s, "bash", 4) == 0 || _strnicmp(s, "wsl", 3) == 0 || _strnicmp(s, "python", 6) == 0)
                return '/';
        }
        return '\\';
    }
    return SalExternalArchiverUidOfCommand(command) == SAL_EXTARC_UID_RAR32 ? '\\' : '/';
}

// 'command' for a run in a subfolder of the archive's folder: "../" before every bare archive name that is a
// path of the archive. A new string (free it), NULL = out of memory.
inline char* SalUnpackCommandFromSubfolder(const char* command)
{
    char* out = (char*)malloc(2 * strlen(command) + 1); // 3 characters more for a variable of 18 or 21
    if (out == NULL)
        return NULL;
    char* o = out;
    char sep = SalUnpackCommandSeparator(command);
    const char* s = command;
    const char* end;
    const char* var;
    while ((var = SalUnpackCommandNextBareName(s, &end)) != NULL)
    {
        memcpy(o, s, var - s);
        o += var - s;
        char slash = sep;
        if (SalUnpackCommandIsArchivePath(command, var, end, &slash))
        {
            *o++ = '.';
            *o++ = '.';
            *o++ = slash;
        }
        memcpy(o, var, end - var);
        o += end - var;
        s = end;
    }
    strcpy(o, s);
    return out;
}

// a command that starts "$(SevenZipExecutable)" and does not name $(TargetPath), told to unpack there: -o"$(TargetPath)"
// is put before its arguments, or before the relative folder of its own -o ("-osub" -> -o"$(TargetPath)\sub").
// 'changed' = FALSE: its -o names a folder that does not depend on the working folder's inside (absolute, "..");
// the command is returned as it is. A new string (free it), NULL = out of memory.
inline char* SalUnpackCommand7ZipIntoTarget(const char* command, BOOL* changed)
{
    static const char into[] = "-o\"$(TargetPath)";
    const size_t intoLen = sizeof(into) - 1;
    *changed = FALSE;
    size_t size = strlen(command) + 1;
    char* out = (char*)malloc(size * (intoLen + 4)); // every token could be an -o
    if (out == NULL)
        return NULL;
    const char* args = strchr(command, ')'); // the program: the variable, maybe in quotes
    if (args != NULL && *++args == '"')
        args++;
    if (args == NULL)
        return strcpy(out, command);

    char* value = (char*)malloc(size);
    if (value == NULL)
    {
        free(out);
        return NULL;
    }
    char* o = out;
    memcpy(o, command, args - command);
    o += args - command;
    BOOL found = FALSE, leave = FALSE, switches = TRUE;
    const char* s = args;
    while (*s != 0 && !leave)
    {
        if (*s == ' ' || *s == '\t')
        {
            *o++ = *s++;
            continue;
        }
        const char* token = s;
        size_t len = 0; // of the token without its quotes
        for (BOOL quoted = FALSE; *s != 0 && (quoted || *s != ' ' && *s != '\t'); s++)
        {
            if (*s == '"')
                quoted = !quoted;
            else
                value[len++] = *s;
        }
        value[len] = 0;
        if (strcmp(value, "--") == 0)
            switches = FALSE;
        if (switches && value[0] == '-' && (value[1] == 'o' || value[1] == 'O') && value[2] != 0)
        {
            found = TRUE;
            char* dir = value + 2;
            const char* end;
            leave = *dir == '\\' || *dir == '/' || dir[1] == ':' || strstr(dir, "..") != NULL ||
                    *dir == '$' && dir[1] != '$' && SalUnpackCommandNextBareName(dir, &end) != dir;
            while (len > 2 && (value[len - 1] == '\\' || value[len - 1] == '/')) // "\" before the quote would escape it
                value[--len] = 0;
            memcpy(o, into, intoLen);
            o += intoLen;
            *o++ = '\\';
            memcpy(o, dir, len - 2);
            o += len - 2;
            *o++ = '"';
        }
        else
        {
            memcpy(o, token, s - token);
            o += s - token;
        }
    }
    *o = 0;
    free(value);
    if (leave)
        return strcpy(out, command);
    if (!found)
    {
        o = out + (args - command);
        *o++ = ' ';
        memcpy(o, into, intoLen);
        o += intoLen;
        *o++ = '"';
        strcpy(o, args); // the arguments start with a space
    }
    *changed = TRUE;
    return out;
}

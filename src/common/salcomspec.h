// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// salcomspec.h (feature 526)
//
// Running a typed command through the command shell (COMSPEC): pure rules, checked by saltests.
// COMSPEC is UTF-8 here (SalGetEnvVarU8); lengths are UTF-16 units, as cmd.exe and CreateProcess count.

#pragma once

#include <string.h>

#include "salheapstr.h"
#include "salpathfits.h"
#include "salunicode.h"

// COMSPEC without surrounding blanks and quotes: the name the "do not run" policy is asked about (with
// the quotes the policy compared cmd.exe" and let a forbidden shell run). FALSE when memory is low;
// an empty 'path' = COMSPEC is not usable.
inline bool SalShellPathFromComSpec(const char* comspec, CSalHeapString& path)
{
    const char* beg = comspec != NULL ? comspec : "";
    while (*beg != 0 && (unsigned char)*beg <= ' ')
        beg++;
    const char* end = beg + strlen(beg);
    while (end > beg && (unsigned char)*(end - 1) <= ' ')
        end--;
    if (end - beg >= 2 && *beg == '"' && *(end - 1) == '"')
    {
        beg++;
        end--;
    }
    if (!path.Copy(beg))
        return false;
    path.Get()[end - beg] = 0;
    return true;
}

// the shell's name as it stands on the command line needs quotes
inline bool SalShellPathNeedsQuotes(const char* path)
{
    return strchr(path, ' ') != NULL || strchr(path, '\t') != NULL;
}

// The longest command (UTF-16 units) the shell takes: 8191 units for everything after CreateProcess,
// less the shell's own name and ' /K ""'. A name so long that nothing is left gives 1 - the command is
// then refused when it is run; 0 would mean "no limit" to the control.
inline int SalShellCommandLimit(const char* path)
{
    int units = path[0] != 0 ? SalUtf16UnitsU8(path) + (SalShellPathNeedsQuotes(path) ? 2 : 0) : 0;
    int limit = 8191 - units - 6;
    return limit < 1 ? 1 : limit;
}

// 'path /C "command"' ('/K' when 'keepOpen'). The command is always quoted, otherwise the shell takes
// apart a command that has quotes itself. FALSE when memory is low.
inline bool SalShellCommandLine(const char* path, const char* command, bool keepOpen, CSalHeapString& out)
{
    const char* q = SalShellPathNeedsQuotes(path) ? "\"" : "";
    return out.Printf("%s%s%s %s \"%s\"", q, path, q, keepOpen ? "/K" : "/C", command);
}

// CreateProcess takes 32,767 units including the terminator
inline bool SalCommandLineFits(const char* cmdLine)
{
    return SalUtf16UnitsU8(cmdLine) <= 32766;
}

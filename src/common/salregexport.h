// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salregexport.h
//
// Feature 486: the Registry Editor plug-in's Export runs reg.exe EXPORT (one key) or
// regedit.exe /e (the whole registry) into a temporary file next to the target; only a
// successful, non-empty export takes the target's place (salsafereplace.h, feature 105).
// Before, the target was deleted first and every failure lost it.
//
// The pure rules of that command line (contract specs/486-regedt-export-safe-replace/
// contracts/regexport-rules.md):
//   - every argument quoted by the rules CommandLineToArgvW and the MSVC CRT use - a key
//     name may hold '"' (measured: unescaped, reg.exe failed or got another argument list);
//   - reg.exe gets /y: it writes only into the temporary file the plug-in reserved, and
//     without /y it would wait at "overwrite?" on its hidden console for ever (measured);
//   - the tool comes from the system / Windows folder; no folder = refused, never a bare
//     program name searched for;
//   - a command line longer than CreateProcessW takes is refused, never cut;
//   - regedit.exe gets __COMPAT_LAYER=RunAsInvoker in its environment: without it, its
//     highestAvailable manifest makes CreateProcessW fail with 740 for an administrator
//     with UAC (measured);
//   - success is exit code 0 AND a non-empty file: regedit.exe ends with 0 also when it
//     wrote nothing (measured: a missing key).
//
// Header-only (std::wstring): regedt.spl and saltests share it.
//
//*****************************************************************************

#include <windows.h>
#include <string>
#include <wchar.h>

// CreateProcessW's limit for lpCommandLine, without the terminating NUL
#define SAL_REGEXPORT_MAX_CMDLINE 32766

// appends ' ' (when 'cmd' is not empty) and 'arg' in double quotes, escaped so that
// CommandLineToArgvW / the CRT give 'arg' back as one argument whatever it holds
inline void SalRegExportAppendArg(std::wstring& cmd, const WCHAR* arg)
{
    if (!cmd.empty())
        cmd.push_back(L' ');
    cmd.push_back(L'"');
    if (arg != NULL)
    {
        for (const WCHAR* p = arg;; p++)
        {
            size_t bs = 0;
            while (*p == L'\\')
            {
                bs++;
                p++;
            }
            if (*p == 0)
            {
                cmd.append(bs * 2, L'\\'); // before the closing quote: doubled
                break;
            }
            if (*p == L'"')
            {
                cmd.append(bs * 2 + 1, L'\\'); // doubled, plus one escaping the quote
                cmd.push_back(L'"');
            }
            else
            {
                cmd.append(bs, L'\\'); // backslashes not before a quote stay as they are
                cmd.push_back(*p);
            }
        }
    }
    cmd.push_back(L'"');
}

// the command line of the export: '"<toolDir>reg.exe" EXPORT "<key>" "<outFile>" /y', or for
// the whole registry '"<toolDir>regedit.exe" /e "<outFile>"'. FALSE (and 'cmd' empty) when
// 'toolDir' or 'outFile' is empty, 'key' is empty for a key export, or the line is too long.
inline BOOL SalRegExportBuildCommand(const WCHAR* toolDir, BOOL wholeRegistry, const WCHAR* key, const WCHAR* outFile,
                                     std::wstring& cmd)
{
    cmd.clear();
    if (toolDir == NULL || *toolDir == 0 || outFile == NULL || *outFile == 0)
        return FALSE;
    if (!wholeRegistry && (key == NULL || *key == 0))
        return FALSE;
    std::wstring exe = toolDir;
    if (exe[exe.size() - 1] != L'\\')
        exe.push_back(L'\\');
    exe += wholeRegistry ? L"regedit.exe" : L"reg.exe";
    SalRegExportAppendArg(cmd, exe.c_str());
    if (wholeRegistry)
    {
        cmd += L" /e";
        SalRegExportAppendArg(cmd, outFile);
    }
    else
    {
        cmd += L" EXPORT";
        SalRegExportAppendArg(cmd, key);
        SalRegExportAppendArg(cmd, outFile);
        cmd += L" /y";
    }
    if (cmd.size() > SAL_REGEXPORT_MAX_CMDLINE)
    {
        cmd.clear();
        return FALSE;
    }
    return TRUE;
}

// ordinal, case-insensitive comparison of an environment name (ASCII letters folded; the
// names this is used for are ASCII)
inline BOOL SalRegExportEnvNameIs(const WCHAR* entry, size_t nameLen, const WCHAR* name)
{
    for (size_t i = 0; i < nameLen; i++)
    {
        WCHAR a = entry[i], b = name[i];
        if (a >= L'a' && a <= L'z')
            a = (WCHAR)(a - L'a' + L'A');
        if (b >= L'a' && b <= L'z')
            b = (WCHAR)(b - L'a' + L'A');
        if (a != b || b == 0)
            return FALSE;
    }
    return name[nameLen] == 0;
}

// 'out' = the environment block 'block' ("a=b\0c=d\0\0", NULL = empty) without an entry named
// 'name', then "name=value", then the block's closing NUL (out.c_str() is a valid block for
// CreateProcessW with CREATE_UNICODE_ENVIRONMENT). Entries starting with '=' ("=C:=C:\x") are
// kept. FALSE when 'name' is empty or holds '='.
inline BOOL SalRegExportEnvWithVar(const WCHAR* block, const WCHAR* name, const WCHAR* value, std::wstring& out)
{
    out.clear();
    if (name == NULL || *name == 0 || wcschr(name, L'=') != NULL)
        return FALSE;
    if (block != NULL)
    {
        for (const WCHAR* e = block; *e != 0; e += wcslen(e) + 1)
        {
            const WCHAR* eq = wcschr(e + 1, L'='); // e + 1: the hidden "=C:=..." entries
            size_t nameLen = eq != NULL ? (size_t)(eq - e) : wcslen(e);
            if (*e != L'=' && SalRegExportEnvNameIs(e, nameLen, name))
                continue; // replaced below
            out.append(e);
            out.push_back(0);
        }
    }
    out.append(name);
    out.push_back(L'=');
    if (value != NULL)
        out.append(value);
    out.push_back(0);
    out.push_back(0); // the block's closing NUL (stored, so out.size() counts the whole block)
    return TRUE;
}

// did the export tool produce the export? exit code 0 and a non-empty output file
inline BOOL SalRegExportSucceeded(DWORD exitCode, ULONGLONG outSize)
{
    return exitCode == 0 && outSize > 0;
}

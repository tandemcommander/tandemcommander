// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salenvdiff.h (feature 445)
//
// With "Reload Environment Variables" on, the program lets the shell
// regenerate its environment (RegenerateUserEnvironment) and re-adds the
// variables its launcher passed that the regeneration dropped
// (CEnvVariables, salamdr7.cpp). The snapshot was the code-page block
// (GetEnvironmentStrings) and the re-add the code-page SetEnvironmentVariable:
// a name or value with letters outside the ANSI code page arrived as '?' or
// as a best-fit look-alike (another path). The rules are wide now and live
// here, without side effects:
//
//   SalEnvNameCompare    environment names by the system's rule (ordinal,
//                        case-insensitive - CompareStringOrdinal(..., TRUE))
//   SalEnvParseBlock     a GetEnvironmentStringsW block -> sorted entries
//                        (exact UTF-16 copies, '=X:' entries skipped)
//   SalEnvFind           lookup in a sorted list (finds every present name -
//                        the old FindItemIndex never checked its last
//                        candidate)
//   SalEnvLauncherOnly   the entries of the start snapshot whose name the
//                        regenerated one lacks (nothing is ever deleted, a
//                        name in both keeps the regenerated value)
//
// Header-only; needs <windows.h>. Contract:
// specs/445-env-vars-wide/contracts/salenvdiff.md
//
//*****************************************************************************

#include <algorithm>
#include <string>
#include <vector>

struct SalEnvEntry
{
    std::wstring Name;
    std::wstring Value;
};

// <0 / 0 / >0; a total order consistent with how Windows matches environment
// names (the operating system's upper-case table, as RtlSetEnvironmentVariable)
inline int SalEnvNameCompare(const std::wstring& a, const std::wstring& b)
{
    int r = CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE);
    if (r == 0) // cannot happen for valid lengths; fall back to an ordinal order
        return a.compare(b);
    return r - CSTR_EQUAL;
}

inline bool SalEnvNameLess(const SalEnvEntry& a, const SalEnvEntry& b)
{
    return SalEnvNameCompare(a.Name, b.Name) < 0;
}

// 'block': "NAME=VALUE\0...\0\0" as GetEnvironmentStringsW returns it (NULL = empty).
// Entries starting with '=' (the per-drive current directories "=C:=C:\...") are
// skipped; the name ends at the first '=' after its first unit, an entry without
// '=' has an empty value. 'out' is sorted by SalEnvNameCompare (stable).
inline void SalEnvParseBlock(const WCHAR* block, std::vector<SalEnvEntry>& out)
{
    out.clear();
    if (block == NULL)
        return;
    const WCHAR* p = block;
    while (*p != 0)
    {
        const WCHAR* begin = p;
        while (*p != 0)
            p++;
        if (*begin != L'=')
        {
            const WCHAR* eq = begin + 1;
            while (eq < p && *eq != L'=')
                eq++;
            SalEnvEntry e;
            e.Name.assign(begin, eq - begin);
            if (eq < p)
                e.Value.assign(eq + 1, p - (eq + 1));
            out.push_back(std::move(e));
        }
        p++;
    }
    std::stable_sort(out.begin(), out.end(), SalEnvNameLess);
}

// index of the entry named 'name' (SalEnvNameCompare) in the sorted 'list', else -1
inline int SalEnvFind(const std::vector<SalEnvEntry>& list, const std::wstring& name)
{
    int left = 0;
    int right = (int)list.size() - 1;
    while (left <= right)
    {
        int index = left + (right - left) / 2;
        int cmp = SalEnvNameCompare(list[index].Name, name);
        if (cmp == 0)
            return index;
        if (cmp > 0)
            right = index - 1;
        else
            left = index + 1;
    }
    return -1;
}

// 'out' = the entries of 'before' whose name 'after' lacks (both sorted by
// SalEnvNameCompare), exact copies, in 'before''s order. Entries only in 'after'
// are ignored (the program never deletes a variable); a name in both is left out
// (the regenerated value wins).
inline void SalEnvLauncherOnly(const std::vector<SalEnvEntry>& before, const std::vector<SalEnvEntry>& after,
                               std::vector<SalEnvEntry>& out)
{
    out.clear();
    size_t b = 0, a = 0;
    while (b < before.size())
    {
        int cmp = a < after.size() ? SalEnvNameCompare(before[b].Name, after[a].Name) : -1;
        if (cmp < 0)
            out.push_back(before[b++]);
        else if (cmp > 0)
            a++;
        else
            b++; // present in both; 'a' stays for a same-named duplicate in 'before'
    }
}

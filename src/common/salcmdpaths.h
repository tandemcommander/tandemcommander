// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salcmdpaths.h
//
// Feature 557: which paths a command line names. An unpacker the user added may write to a folder of its own; nothing else says
// where it is, and its files must get the Mark of the Web too. What a script does that the command runs is not read: too much of it
// would be guessed.
//
// The command is read in two ways and what either of them finds counts (SalCommandNames):
//   - as the program gets it (SalCmdArguments, SalCmdPathOf): the arguments without their quotes, wherever these stand; the text behind "cmd /c" as
//     cmd.exe takes it apart, that of PowerShell as PowerShell does. There a comma, "&" or ")" is a part of the name when it is one for the program.
//   - as a text in which paths stand (SalCommandPaths), for what is a list, a command in quotes of a program not known here, and the like.
//
// Of a path with a mask or a variable nobody knows in it ("D:\out\%RANDOM%") the last whole folder is taken. That can be a whole disk or the
// profile: who asks looks at such a place less deeply (salzonerun.h). Known are "D:\out", "D:/out", "-oD:\out", "\\server\share", "//server/share",
// "/d/out", "/mnt/d/out", "/cygdrive/d/out" (Git, WSL, Cygwin), "\out", ".\out" and "..\out" (from the folder the
// command runs in), "D:" and "D:out" (from the folder that is the current one there) and doubled backslashes of a string.
//
// Header-only; no file is touched here. Checked by saltests (TestCommandPaths557, TestCommandNames557).
//
//*****************************************************************************

#include <windows.h>
#include <algorithm>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#define SAL_CMD_WORDS 128 // words divided by spaces that a path can have
#define SAL_CMD_FORMS 32  // and how many shorter ones are tried

// one place in the text: the path to its end and the shorter forms that end at a space, the longest first
struct CSalCommandPath
{
    std::vector<std::wstring> Forms;
    bool Part = false; // the last form is only the folder above a path that is not known whole
};

inline bool SalCmdIsLetter(WCHAR c) { return c >= L'a' && c <= L'z' || c >= L'A' && c <= L'Z'; }
inline bool SalCmdIsSlash(WCHAR c) { return c == L'\\' || c == L'/'; }

// the command with the variables of the environment replaced: %NAME%, $env:NAME, ${env:NAME}, $HOME, ~/, and %CD% and $PWD ('workDir', the
// folder the command runs in). What is not known stays, and so does a list as PATH: no folder to unpack into
inline std::wstring SalCommandText(const std::wstring& text, const std::wstring& workDir)
{
    auto value = [&](const std::wstring& name, std::wstring* out)
    {
        if (_wcsicmp(name.c_str(), L"CD") == 0)
        {
            *out = workDir;
            return !workDir.empty();
        }
        size_t part = name.find(L":~"); // "%NAME:~0,-1%" of cmd.exe
        if (part != std::wstring::npos && part > 0)
        {
            std::wstring whole(GetEnvironmentVariableW(name.substr(0, part).c_str(), NULL, 0), 0);
            if (whole.empty())
                return false;
            whole.resize(GetEnvironmentVariableW(name.substr(0, part).c_str(), &whole[0], (DWORD)whole.size()));
            const WCHAR* number = name.c_str() + part + 2;
            WCHAR* end;
            const long long size = (long long)whole.size();
            long long from = wcstol(number, &end, 10), to = size;
            from = min(max(from < 0 ? size + from : from, 0), size);
            if (*end == L',')
            {
                to = wcstol(end + 1, &end, 10);
                to = to < 0 ? size + to : from + to;
            }
            if (*end != 0)
                return false;
            *out = whole.substr((size_t)from, (size_t)max(min(to, size) - from, 0));
            return !out->empty() && out->find(L';') == std::wstring::npos;
        }
        DWORD size = name.empty() ? 0 : GetEnvironmentVariableW(name.c_str(), NULL, 0);
        if (size == 0)
            return false;
        out->resize(size);
        out->resize(GetEnvironmentVariableW(name.c_str(), &(*out)[0], size));
        return !out->empty() && out->find(L';') == std::wstring::npos;
    };
    auto starts = [&](size_t i, const WCHAR* what)
    { return _wcsnicmp(text.c_str() + i, what, wcslen(what)) == 0; };
    auto isName = [&](size_t i)
    { return i < text.size() && (SalCmdIsLetter(text[i]) || text[i] >= L'0' && text[i] <= L'9' || text[i] == L'_'); };

    const size_t most = text.size() + 4 * 1024 * 1024; // of long variables named again and again
    std::wstring out, v;
    for (size_t i = 0; i < text.size();)
    {
        size_t used = 0;
        if (text[i] == L'%')
        {
            size_t close = text.find(L'%', i + 1);
            if (close != std::wstring::npos && value(text.substr(i + 1, close - i - 1), &v))
                used = close + 1 - i;
        }
        else if (text[i] == L'$')
        {
            bool brace = starts(i, L"${env:");
            size_t from = i + (brace ? 6 : 5), to = from;
            while (isName(to))
                to++;
            if ((brace || starts(i, L"$env:")) && value(text.substr(from, to - from), &v))
                used = to - i + (brace && to < text.size() && text[to] == L'}' ? 1 : 0);
            else if (starts(i, L"$PWD") && !isName(i + 4) && value(L"CD", &v))
                used = 4;
            else if (starts(i, L"$HOME") && !isName(i + 5) && value(L"USERPROFILE", &v))
                used = 5;
        }
        else if (text[i] == L'~' && i + 1 < text.size() && SalCmdIsSlash(text[i + 1]) && (i == 0 || wcschr(L" \t\"'=", text[i - 1]) != NULL) &&
                 value(L"USERPROFILE", &v))
            used = 1;
        if (used > 0 && out.size() < most)
        {
            out += v;
            i += used;
        }
        else
            out += text[i++];
    }
    return out;
}

// what is a program or a script by its extension
inline bool SalCmdIsProgram(const std::wstring& path)
{
    size_t dot = path.rfind(L'.');
    for (const WCHAR* ext : {L".cmd", L".bat", L".ps1", L".py", L".sh", L".pl", L".rb", L".js", L".vbs", L".ahk", L".exe", L".com"})
    {
        if (dot != std::wstring::npos && _wcsicmp(path.c_str() + dot, ext) == 0)
            return true;
    }
    return false;
}

// the paths of 'text' (of SalCommandText); 'dir' = the folder the command runs in, "D:\..." or "\\server\share\...". The paths are
// absolute, "." and ".." may still be in them
inline void SalCommandPaths(const std::wstring& text, const std::wstring& dir, std::vector<CSalCommandPath>& paths, const std::function<bool()>& cancelled = nullptr)
{
    // the root of 'dir': "D:" or "\\server\share"
    std::wstring root = dir.substr(0, 2);
    if (root == L"\\\\")
    {
        size_t share = dir.find(L'\\', 2);
        root = dir.substr(0, share == std::wstring::npos ? share : dir.find(L'\\', share + 1));
    }
    std::set<std::wstring> known; // the same path again says nothing new
    auto isName = [&](size_t i)
    { return i < text.size() && (SalCmdIsLetter(text[i]) || text[i] >= L'0' && text[i] <= L'9'); };
    WCHAR quote = 0;
    size_t quoted = 0; // where the text in the quotes begins
    auto begins = [&](size_t i, size_t most = 4) // a word can begin here, also behind a switch: "-oD:", "-op..", "-C/d/out"
    {
        if (i == 0 || wcschr(L" \t\r\n\"'=:,;(@<>|&[{", text[i - 1]) != NULL)
            return true;
        size_t j = i;
        while (j > 0 && i - j < most && SalCmdIsLetter(text[j - 1]))
            j--;
        return j < i && j > 0 && (text[j - 1] == L'-' || text[j - 1] == L'/') && (j == 1 || wcschr(L" \t\r\n\"'=", text[j - 2]) != NULL);
    };
    for (size_t i = 0; i < text.size();)
    {
        WCHAR c = text[i], prev = i > 0 ? text[i - 1] : L' ';
        WCHAR c1 = i + 1 < text.size() ? text[i + 1] : 0, c2 = i + 2 < text.size() ? text[i + 2] : 0;
        if (c == L'\r' || c == L'\n')
            quote = 0;
        else if (quote != 0 && c == quote)
        {
            quote = 0;
            i++;
            if (i < text.size() && SalCmdIsSlash(text[i])) // "\"%APPDATA%\"\\out": the same path goes on
                i++;
            continue;
        }
        else if (quote == 0 && (c == L'"' || c == L'\'' && !(SalCmdIsLetter(prev) || prev >= L'0' && prev <= L'9')))
        {
            quote = c;
            quoted = ++i;
            continue;
        }

        bool begin = begins(i);
        std::wstring start; // what stands before the text from 'from' on
        size_t from = i;
        if (SalCmdIsLetter(c) && c1 == L':' && (begin || begins(i, 40)) && // "-destD:\out"
            SalCmdIsSlash(c2) && !(c2 == L'/' && i + 3 < text.size() && text[i + 3] == L'/') && // not "http://"
            !(SalCmdIsLetter(prev) && i + 3 < text.size() && text[i + 3] == L'"'))              // nor the last letter of "-Path:\"D:\out\""
        {
            start = std::wstring(1, c) + L":";
            from = i + 2;
        }
        else if ((c == L'\\' || c == L'/') && c1 == c && !SalCmdIsSlash(prev) && prev != L':')
        {
            while (from < text.size() && text[from] == c)
                from++;
            bool server = from < text.size() && wcschr(L"?.*\"' \t\r\n\\/", text[from]) == NULL;
            if (server)
                start = L"\\\\";
            else
            {
                i = from;
                continue;
            }
        }
        else if (c == L'/' && begins(i, 1)) // "-C/d/out", not "-osub/d/out"
        {
            static const WCHAR* const before[] = {L"/", L"/mnt/", L"/cygdrive/"};
            for (const WCHAR* b : before)
            {
                size_t d = i + wcslen(b);
                if (text.compare(i, d - i, b) == 0 && d < text.size() && SalCmdIsLetter(text[d]) && d + 1 < text.size() && text[d + 1] == L'/')
                {
                    start = std::wstring(1, text[d]) + L":";
                    from = d + 1;
                }
            }
        }
        else if (c == L'\\' && begins(i, 1) && c1 != 0 && wcschr(L"\\ \t\r\n\"'", c1) == NULL)
            start = root;
        else if (c == L'.' && c1 == L'.' && c2 != L'.' && prev != L'.' && !SalCmdIsSlash(prev) &&
                 (SalCmdIsSlash(c2) || begin && (c2 == 0 || wcschr(L" \t\r\n\"';,)&", c2) != NULL)))
            start = dir + (dir.empty() || dir.back() != L'\\' ? L"\\" : L"");
        else if (c == L'.' && begin && SalCmdIsSlash(c1) && c2 != 0) // ".\out", ".\..\out"
        {
            start = dir + (dir.empty() || dir.back() != L'\\' ? L"\\" : L"");
            from = i + 2;
        }
        if (start.empty())
        {
            i++;
            continue;
        }

        // to the end of the path; a mask or a variable that is not known ends it too, then it is not complete
        size_t end = from;
        auto isVariable = [&](size_t i) // "!name!" of cmd.exe
        {
            size_t j = i + 1;
            while (j < text.size() && (SalCmdIsLetter(text[j]) || text[j] >= L'0' && text[j] <= L'9' || text[j] == L'_'))
                j++;
            return j > i + 1 && j < text.size() && text[j] == L'!';
        };
        if (cancelled && cancelled())
            return;
        int words = 0; // a path is not made of more of them, nor longer than Windows takes: a long line is not gone through again and again
        const WCHAR* stop = quote != 0 ? L"\r\n" : L"\r\n;,&'\"";
        bool bracket = false;
        auto isApostrophe = [&](size_t i) // "D:\\it's"
        { return text[i] == L'\'' && isName(i - 1) && isName(i + 1); };
        while (end < text.size() && (wcschr(stop, text[end]) == NULL || end > from && isApostrophe(end)) && (text[end] != L')' || quote != 0 || bracket) && text[end] != quote && wcschr(L"<>|*?%{\"", text[end]) == NULL &&
               !(text[end] == L'$' && end + 1 < text.size() && (SalCmdIsLetter(text[end + 1]) || text[end + 1] == L'(' || text[end + 1] == L'_')) &&
               !(text[end] == L'!' && isVariable(end)) &&
               !(text[end] == L':' && end > from) && end - from < 32768 && words < SAL_CMD_WORDS)
        {
            words += text[end] == L' ' || text[end] == L'\t';
            bracket |= text[end++] == L'('; // "C:\Program Files (x86)"
        }
        // quotes in the middle of a path: it goes on behind them
        const bool goesOn = end + 1 < text.size() && text[end] == (quote != 0 ? quote : L'"') && (quote != 0 || end == from || text[end - 1] != L' ' && text[end - 1] != L'\t') &&
                            (SalCmdIsSlash(text[end + 1]) || isName(end + 1) || text[end + 1] == L'_' || text[end + 1] == L'.' || text[end + 1] >= 0x80);
        const bool isFolder = goesOn && quote != 0 && SalCmdIsSlash(text[end + 1]);
        bool cut = goesOn || end < text.size() && wcschr(L"*?%{$!:", text[end]) != NULL, tooLong = end - from >= 32768 || words >= SAL_CMD_WORDS;
        if (end < text.size() && text[end] == L':' && end > from + 1 && SalCmdIsLetter(text[end - 1]) && !SalCmdIsLetter(text[end - 2]))
        {
            end--; // the next path begins with this letter
            cut = false;
        }
        std::wstring path = start;
        for (size_t j = from; j < end; j++)
        {
            WCHAR ch = text[j] == L'/' ? L'\\' : text[j];
            if (ch != L'\\' || path.back() != L'\\' || path.size() < 2)
                path += ch;
        }
        size_t least = start.size() + (start == L"\\\\" ? 0 : 1);
        bool share = true;
        if (start == L"\\\\") // a server alone is no folder
        {
            size_t slash = path.find(L'\\', 2);
            share = slash != std::wstring::npos && slash > 2 && slash + 1 < path.size();
            if (share)
                least = slash + 2; // no shorter form is without the share
        }
        if (share && path.size() >= least)
        {
            CSalCommandPath found;
            size_t last = path.rfind(L'\\');
            std::wstring folder; // the last whole one of a path that is not
            if (cut && !tooLong && text[end] != L':' && !(goesOn && text[end] == L'"') && // what goes on behind such quotes is read as an argument
                 last != std::wstring::npos && (start != L"\\\\" || last > path.find(L'\\', 2)))
                folder = isFolder ? path : path.substr(0, max(last, least));
            const std::wstring before = path; // the sign that ends it
            while (path.size() > least && (path.back() == L' ' || path.back() == L'\t'))
                path.pop_back();
            if (!cut && !tooLong) // else what ends at a space before, and that folder
                found.Forms.push_back(path);
            // the shorter forms, the longest first; of very many the shortest, a path is rarely so long. Quotes can hold a whole command ("cmd /c ..."),
            // where a sign after the path ends it too. A path that begins with the quotes is the whole text in them, or a program and what it is given
            bool only = quote != 0 && (i == quoted || i > quoted && text[quoted] == L'-' && begins(i, 40) && text.find_first_of(L" \t", quoted) >= i);
            const WCHAR* ends = quote != 0 ? L" \t&;,)}'" : L" \t}"; // "{Expand-Archive a.zip D:\out}"
            if (cut && !tooLong && wcschr(L"%{$!", text[end]) != NULL) // the sign can be a part of the name: "D:\100% done\out"
            {
                size_t close = quote != 0 ? text.find_first_of(std::wstring(L"\r\n") + quote, end) : end, space = text.find_first_of(L" \t\r\n;,&'\"", end);
                for (size_t to : {min(close, text.size()), min(space, text.size())})
                {
                    std::wstring whole = before;
                    for (size_t j = end; j < to && to - from < 32768; j++)
                    {
                        WCHAR ch = text[j] == L'/' ? L'\\' : text[j];
                        if (ch != L'\\' || whole.back() != L'\\')
                            whole += ch;
                    }
                    while (whole.size() > least && (whole.back() == L' ' || whole.back() == L'\t'))
                        whole.pop_back();
                    if (to > end && whole.find_first_of(L"<>|*?:\"", least) == std::wstring::npos && (found.Forms.empty() || found.Forms.back() != whole))
                        found.Forms.push_back(std::move(whole));
                }
            }
            std::vector<std::wstring> forms;
            for (size_t space = path.find_first_of(ends, least); space != std::wstring::npos && forms.size() < SAL_CMD_FORMS; space = path.find_first_of(ends, space + 1))
            {
                std::wstring form = path.substr(0, space);
                while (form.size() > least && (form.back() == L' ' || form.back() == L'\t'))
                    form.pop_back();
                if (form != path && (!only || SalCmdIsProgram(form)) && (forms.empty() || form != forms.back()))
                    forms.push_back(std::move(form));
            }
            found.Forms.insert(found.Forms.end(), std::make_move_iterator(forms.rbegin()), std::make_move_iterator(forms.rend()));
            if (!folder.empty() && (found.Forms.empty() || found.Forms.back() != folder))
            {
                found.Forms.push_back(folder);
                found.Part = true;
            }
            if (!found.Forms.empty() && known.insert(only ? found.Forms[0] + L'"' : found.Forms[0]).second)
                paths.push_back(std::move(found));
        }
        // a path may end at any space: what comes after it is looked at too
        size_t next = text.find_first_of(quote != 0 ? L" \t&;,'" : L" \t", from);
        i = next < end ? next : end;
        if (i <= from)
            i = from + 1;
    }
}

struct CSalCmdArgument
{
    std::wstring Text; // without the quotes
    size_t Begin;
    size_t End; // where what follows it begins
};

// the arguments of a command line. Quotes are taken out wherever they stand. 'escapes': a backslash before a quote makes it a sign, as for the C
// runtime; for cmd.exe and 7-Zip it is the end of a folder
inline void SalCmdArguments(const std::wstring& text, bool escapes, std::vector<CSalCmdArgument>& args)
{
    for (size_t i = 0; i < text.size();)
    {
        if (wcschr(L" \t\r\n", text[i]) != NULL)
        {
            i++;
            continue;
        }
        CSalCmdArgument arg;
        arg.Begin = i;
        for (bool quote = false; i < text.size() && (quote || wcschr(L" \t\r\n", text[i]) == NULL); i++)
        {
            size_t n = i;
            while (escapes && n < text.size() && text[n] == L'\\')
                n++;
            if (n > i && n < text.size() && text[n] == L'"')
            {
                arg.Text.append((n - i) / 2, L'\\');
                if ((n - i) % 2 != 0)
                    arg.Text += L'"';
                else
                    n--;
                i = n;
            }
            else if (text[i] == L'"')
                quote = !quote;
            else if (!escapes && text[i] == L'\\' && i + 1 < text.size() && text[i + 1] == L'"' && (i == 0 || wcschr(L" \t'=(,", text[i - 1]) != NULL ||
                                                                                                          text[i - 1] == L':' && i + 3 < text.size() && (text[i + 3] == L':' || text[i + 2] == L'\\')))
                ; // a quote that is a sign, in a command in quotes: no root of a disk
            else
                arg.Text += text[i];
        }
        arg.End = i;
        args.push_back(std::move(arg));
    }
}

// the path one argument names, alone or behind a switch: "D:\out", "-oD:\out", "--dir=D:\out", "/out:D:\out", "-oD:", "-o..\out". 'dir' as in SalCommandPaths
inline void SalCmdPathOf(const std::wstring& argument, const std::wstring& dir, std::vector<CSalCommandPath>& paths)
{
    const size_t npos = std::wstring::npos;
    std::wstring arg = argument;
    std::replace(arg.begin(), arg.end(), L'/', L'\\');
    for (size_t i; (i = arg.find(L"\\\\?\\")) != npos;) // the exact form
        arg.replace(i, arg.compare(i + 4, 4, L"UNC\\") == 0 ? 8 : 4, arg.compare(i + 4, 4, L"UNC\\") == 0 ? L"\\\\" : L"");
    if (arg.empty())
        return;

    // the root of 'dir': "D:" or "\\server\share"
    std::wstring root = dir.substr(0, 2);
    if (root == L"\\\\")
    {
        size_t share = dir.find(L'\\', 2);
        root = dir.substr(0, share == npos ? share : dir.find(L'\\', share + 1));
    }
    const std::wstring in = dir.empty() || dir.back() == L'\\' ? dir : dir + L"\\";
    auto add = [&](std::wstring path)
    {
        std::wstring spaces; // at the end of a name in quotes: a program that uses the exact form keeps them
        while (!path.empty() && (path.back() == L' ' || path.back() == L'\t'))
        {
            spaces += path.back();
            path.pop_back();
        }
        std::reverse(spaces.begin(), spaces.end());
        for (size_t i = 2; i < path.size();)
        {
            if (path[i] == L'\\' && path[i - 1] == L'\\')
                path.erase(i, 1);
            else
                i++;
        }
        size_t least = 3; // the root
        if (path.compare(0, 2, L"\\\\") == 0)
        {
            const size_t share = path.find(L'\\', 2);
            if (share == npos || share == 2 || share + 1 >= path.size())
                return; // a server alone is no folder
            least = min(path.find(L'\\', share + 1), path.size());
        }
        if (path.size() < least || path.size() > 32767 || path.find_first_of(L"<>|\":", 2) != npos)
            return;
        CSalCommandPath found;
        const size_t mask = path.find_first_of(L"*?");
        size_t sign = min(mask, path.size());
        for (size_t i = least; i < sign; i++)
        {
            const WCHAR next = i + 1 < path.size() ? path[i + 1] : 0;
            if (path[i] == L'%' || path[i] == L'{' || path[i] == L'$' && (SalCmdIsLetter(next) || next == L'(' || next == L'_') || path[i] == L'!' && path.find(L'!', i + 1) != npos)
                sign = i; // a variable nobody knows, or a part of the name
        }
        if (mask == npos && !spaces.empty() && path.back() != L'\\')
            found.Forms.push_back(path + spaces);
        if (mask == npos)
            found.Forms.push_back(path);
        if (sign < path.size())
        {
            found.Forms.push_back(path.substr(0, max(path.rfind(L'\\', sign), least)));
            found.Part = true;
        }
        paths.push_back(std::move(found));
    };
    auto isSwitch = [&](size_t end) // TRUE when a path can begin behind these signs
    {
        size_t i = 0;
        while (i < end && (arg[i] == L'-' || arg[i] == L'\\'))
            i++;
        while (i < end && (SalCmdIsLetter(arg[i]) || arg[i] >= L'0' && arg[i] <= L'9' || arg[i] == L'-' || arg[i] == L'_'))
            i++;
        return i == end || i + 1 == end && (arg[i] == L'=' || arg[i] == L':');
    };

    for (size_t colon = arg.find(L':'); colon != npos; colon = arg.find(L':', colon + 1))
    {
        if (colon == 0 || !SalCmdIsLetter(arg[colon - 1]) || !isSwitch(colon - 1))
            continue;
        const WCHAR before = colon > 1 ? arg[colon - 2] : 0;
        if (colon + 1 < arg.size() && arg[colon + 1] == L'\\')
        {
            if (argument.compare(colon + argument.size() - arg.size(), 3, L"://") != 0) // else an address of the Internet
                return add(arg.substr(colon - 1));
        }
        // "D:", "D:out"; not a switch with a value: "\D:1", "-d:1", "-mx:9"
        else if (arg.find(L':', colon + 1) == npos && (colon == 1 || before == L'=' || before == L':' ||
                                                       arg[0] == L'-' && colon > 2 && (colon + 1 == arg.size() || arg.find_first_not_of(L"0123456789", colon + 1) != npos)))
        {
            std::wstring base;
            if (!dir.empty() && towupper(arg[colon - 1]) == towupper(dir[0]) && dir.size() > 1 && dir[1] == L':')
                base = in;
            else
            {
                const std::wstring name = std::wstring(L"=") + (WCHAR)towupper(arg[colon - 1]) + L":"; // where the system keeps it
                base.resize(GetEnvironmentVariableW(name.c_str(), NULL, 0));
                if (!base.empty())
                    base.resize(GetEnvironmentVariableW(name.c_str(), &base[0], (DWORD)base.size()));
                if (base.size() < 3)
                    base = arg.substr(colon - 1, 2);
                base += L'\\';
            }
            return add(base + arg.substr(colon + 1));
        }
    }

    size_t value = 0; // behind the switch
    if (argument[0] == L'-' || argument[0] == L'/' && argument.compare(0, 2, L"//") != 0)
    {
        while (value < arg.size() && (arg[value] == L'-' || arg[value] == L'\\'))
            value++;
        while (value < arg.size() && (SalCmdIsLetter(arg[value]) || arg[value] >= L'0' && arg[value] <= L'9' || arg[value] == L'-' || arg[value] == L'_'))
            value++;
    }
    const bool set = value < arg.size() && (arg[value] == L'=' || arg[value] == L':');
    if (set)
        value++;
    else if (argument[0] == L'/')
        value = 0; // "/cygdrive/d/out"
    else if (value == 0 && argument[0] != L'\\' && arg.find(L'=') != npos && isSwitch(arg.find(L'=') + 1)) // "DIR=..\out"
        value = arg.find(L'=') + 1;
    const std::wstring rest = arg.substr(value);
    const bool up = (L"\\" + arg + L"\\").find(L"\\..\\") != npos || rest.compare(0, 3, L"..\\") == 0 || rest == L"..";
    const bool own = value == 0 || set || value == 2 || value == 3 && _wcsnicmp(arg.c_str(), L"-op", 3) == 0; // not "-osub\out"
    if (own && arg.size() == argument.size() && value < arg.size() && argument[value] == L'/')
    {
        for (const WCHAR* before : {L"\\", L"\\mnt\\", L"\\cygdrive\\"}) // "/d/out"
        {
            const size_t letter = wcslen(before);
            if (rest.compare(0, letter, before) == 0 && letter + 1 < rest.size() && SalCmdIsLetter(rest[letter]) && rest[letter + 1] == L'\\')
                return add(rest.substr(letter, 1) + L":" + rest.substr(letter + 1));
        }
    }
    if (rest.compare(0, 2, L"\\\\") == 0)
        add(rest);
    else if (argument[0] == L'/' && !set)
    {
        if (arg.find(L'\\', 1) != npos) // "/tmp/out"; else a switch
            add(root + arg);
    }
    else if (own && rest.size() > 1 && rest[0] == L'\\')
        add(root + rest);
    else if (up)
        add(in + (value < 2 || set || rest[0] == L'.' ? rest : arg.substr(2))); // "-oold\..\..\out"
}

// the commands cmd.exe makes of a line; the quotes stay
inline std::vector<std::wstring> SalCmdSplit(const std::wstring& text)
{
    std::vector<std::wstring> commands(1);
    bool quote = false;
    int open = 0;
    for (size_t i = 0; i < text.size(); i++)
    {
        const WCHAR c = text[i];
        std::wstring& now = commands.back();
        if (c == L'\r' || c == L'\n' || !quote && (c == L'&' || c == L'|' || c == L')' && open > 0))
        {
            quote = false;
            open -= c == L')';
            commands.push_back(std::wstring());
        }
        else if (c == L'"')
        {
            quote = !quote;
            now += c;
        }
        else if (quote)
            now += c;
        else if (c == L'^')
        {
            if (++i < text.size() && text[i] != L'\r' && text[i] != L'\n')
                now += text[i];
        }
        else if (c == L'(' && (now.empty() || now.back() == L' '))
        {
            open++;
            now += L' ';
        }
        else
            now += c == L'<' || c == L'>' ? L' ' : c;
    }
    return commands;
}

// the words of a PowerShell command, without the quotes
inline std::vector<std::wstring> SalPowerShellWords(const std::wstring& text)
{
    std::vector<std::wstring> words(1);
    WCHAR quote = 0;
    for (size_t i = 0; i < text.size(); i++)
    {
        WCHAR c = text[i];
        if (c >= 0x2018 && c <= 0x201B) // PowerShell takes the quotes of a text editor too
            c = L'\'';
        else if (c >= 0x201C && c <= 0x201E)
            c = L'"';
        if (c == L'`' && quote != L'\'' && i + 1 < text.size())
            words.back() += text[++i];
        else if (quote != 0 && c == quote)
        {
            const WCHAR next = i + 1 < text.size() ? text[i + 1] : 0;
            if (next == text[i] || next == quote) // a doubled one is a sign
                words.back() += text[++i];
            else
                quote = 0;
        }
        else if (quote != 0)
            words.back() += c;
        else if (c == L'"' || c == L'\'')
            quote = c;
        else if (wcschr(L" \t\r\n;,|&(){}<>", c) != NULL)
            words.push_back(std::wstring());
        else
            words.back() += c;
    }
    return words;
}

// all the paths a command names ('text' of SalCommandText), read in both ways; 'dir' as in SalCommandPaths. 'depth', 'cmd': of a command in a command
inline void SalCommandNames(const std::wstring& text, const std::wstring& dir, std::vector<CSalCommandPath>& paths, const std::function<bool()>& cancelled = nullptr, bool cmd = false, int depth = 0)
{
    std::vector<CSalCommandPath> found;
    std::vector<std::wstring> inner; // commands behind "cmd /c"
    for (const std::wstring& command : cmd ? SalCmdSplit(text) : std::vector<std::wstring>(1, text))
    {
        std::wstring own = command; // without what is behind "cmd /c"
        for (bool escapes : {false, true})
        {
            if (escapes && command.find(L"\\\"") == std::wstring::npos)
                continue;
            std::vector<CSalCmdArgument> args;
            SalCmdArguments(command, escapes, args);
            bool power = false; // behind "powershell"
            for (size_t i = 0; i < args.size() && !(cancelled && cancelled()); i++)
            {
                const size_t before = found.size();
                SalCmdPathOf(args[i].Text, dir, found);
                if (power && found.size() > before && found.back().Part) // the signs in it are those of the script: its words say more
                    found.pop_back();
                std::wstring program = args[i].Text.substr(args[i].Text.find_last_of(L"\\/:@") + 1);
                if (program.size() > 4 && _wcsicmp(program.c_str() + program.size() - 4, L".exe") == 0)
                    program.resize(program.size() - 4);
                if (!power && (_wcsicmp(program.c_str(), L"powershell") == 0 || _wcsicmp(program.c_str(), L"pwsh") == 0))
                {
                    power = true;
                    std::wstring script;
                    for (size_t j = i + 1; j < args.size(); j++)
                        script += args[j].Text + L" ";
                    for (const std::wstring& word : SalPowerShellWords(script))
                        SalCmdPathOf(word, dir, found);
                }
                size_t at = args[i].End;
                for (const WCHAR* glued : {L"cmd/", L"cmd.exe/"})
                {
                    if (_wcsnicmp(command.c_str() + args[i].Begin, glued, wcslen(glued)) == 0)
                    {
                        program = L"cmd";
                        at = args[i].Begin + wcslen(glued) - 1;
                    }
                }
                if (escapes || _wcsicmp(program.c_str(), L"cmd") != 0)
                    continue;
                const size_t behind = at; // its switches, "/s/c" too
                bool runs = false;
                while (!runs && at < command.size())
                {
                    if (command[at] == L'/' && at + 1 < command.size())
                    {
                        runs = wcschr(L"cCkKrR", command[at + 1]) != NULL;
                        at += 2;
                    }
                    else if (command[at] == L' ' || command[at] == L'\t' || at > behind && command[at - 1] != L' ' && command[at - 1] != L'\t')
                        at++;
                    else
                        break;
                }
                if (!runs || depth >= 4)
                    continue;
                std::wstring line = command.substr(at);
                own.resize(at);
                const size_t first = line.find_first_not_of(L" \t"), last = line.rfind(L'"');
                if (first != std::wstring::npos && line[first] == L'"' && last > first) // cmd.exe takes the first and the last one away
                {
                    line.erase(last, 1);
                    line.erase(first, 1);
                }
                inner.push_back(std::move(line));
                break;
            }
        }
        SalCommandPaths(own, dir, found, cancelled);
    }
    for (const std::wstring& command : inner)
        SalCommandNames(command, dir, found, cancelled, true, depth + 1);
    std::set<std::wstring> known;
    for (CSalCommandPath& path : found)
    {
        std::wstring key(path.Part ? L"+" : L"-");
        for (const std::wstring& form : path.Forms)
            key += form + L'|';
        if (known.insert(std::move(key)).second)
            paths.push_back(std::move(path));
    }
}

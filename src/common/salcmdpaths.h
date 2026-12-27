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
// Of a path with a mask or a variable nobody knows in it ("D:\out\%RANDOM%") the last whole folder is taken. That can be a whole disk or the
// profile: who asks looks at such a place less deeply (salzonerun.h). Known are "D:\out", "D:/out", "-oD:\out", "\\server\share", "//server/share",
// "/d/out", "/mnt/d/out", "/cygdrive/d/out" (Git, WSL, Cygwin), "\out", ".\out" and "..\out" (from the folder the
// command runs in) and doubled backslashes of a string.
//
// Header-only; no file is touched here. Checked by saltests (TestCommandPaths557).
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
            SalCmdIsSlash(c2) && !(c2 == L'/' && i + 3 < text.size() && text[i + 3] == L'/')) // not "http://"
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
        else if (c == L'/' && begin)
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
        else if (c == L'\\' && begin && c1 != 0 && wcschr(L"\\ \t\r\n\"'", c1) == NULL)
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
        bool cut = end < text.size() && wcschr(L"*?%{$!:", text[end]) != NULL, tooLong = end - from >= 32768 || words >= SAL_CMD_WORDS;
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
            if (cut && !tooLong && text[end] != L':' && last != std::wstring::npos && (start != L"\\\\" || last > path.find(L'\\', 2)))
                folder = path.substr(0, max(last, least));
            const std::wstring before = path; // the sign that ends it
            while (path.size() > least && (path.back() == L' ' || path.back() == L'\t'))
                path.pop_back();
            if (!cut && !tooLong) // else what ends at a space before, and that folder
                found.Forms.push_back(path);
            // the shorter forms, the longest first; of very many the shortest, a path is rarely so long. Quotes can hold a whole command ("cmd /c ..."),
            // where a sign after the path ends it too. A path that begins with the quotes is the whole text in them, or a program and what it is given
            bool only = quote != 0 && (i == quoted || i > quoted && text[quoted] == L'-' && begins(i, 40));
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

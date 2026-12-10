// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitsidebar.h - feature 460: the Git Client's sidebar fold state per repository (pure rules,
// saltests git460_tests.inc). A group of the sidebar is named by a key: "S:<section>" (workspace,
// branches, tags, remotes, stashes), "F:<branch folder path>" (a/b), "R:<remote>" (origin). The
// state is the set of collapsed keys; it is stored as UTF-8 text "1\n<key>\n<key>\n..." with the
// repository's settings ("" = never stored: the defaults apply).

#pragma once

#include <set>
#include <string>
#include <vector>

#define SALGIT_SIDEBAR_MAX_KEYS 256 // keys kept (the stored state stays bounded, FR-006)
#define SALGIT_SIDEBAR_MAX_KEY 1024 // bytes of one key

// a repository without a remembered state: WORKSPACE and BRANCHES expanded, the rest collapsed
// (the maintainer's decision of 2026-12-10); a folder or remote without a state is expanded
inline std::set<std::string> SalGitSidebarDefaultCollapsed()
{
    return {"S:remotes", "S:stashes", "S:tags"};
}

// a key that may be stored: a known prefix, a name after it, no line break or NUL, bounded
inline bool SalGitSidebarKeyOk(const std::string& k)
{
    if (k.size() < 3 || k.size() > SALGIT_SIDEBAR_MAX_KEY || k[1] != ':' || (k[0] != 'S' && k[0] != 'F' && k[0] != 'R'))
        return false;
    for (char c : k)
        if (c == '\n' || c == '\r' || c == '\0')
            return false;
    return true;
}

// the stored form; keys that may not be stored are left out, at most SALGIT_SIDEBAR_MAX_KEYS
// (sections first: they are what the user sees first)
inline std::string SalGitSidebarEncode(const std::set<std::string>& collapsed)
{
    std::string out = "1\n";
    int n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (const std::string& k : collapsed)
        {
            if ((k.compare(0, 2, "S:") == 0) != (pass == 0) || !SalGitSidebarKeyOk(k))
                continue;
            if (n >= SALGIT_SIDEBAR_MAX_KEYS)
                return out;
            out += k;
            out += '\n';
            n++;
        }
    return out;
}

// reads a stored state into *collapsed; false (and *collapsed untouched) when there is none or it
// cannot be read - the caller uses the defaults (FR-009). Unreadable keys are skipped.
inline bool SalGitSidebarDecode(const std::string& stored, std::set<std::string>* collapsed)
{
    if (stored.size() < 2 || stored.compare(0, 2, "1\n") != 0)
        return false;
    std::set<std::string> r;
    size_t p = 2;
    while (p < stored.size() && (int)r.size() < SALGIT_SIDEBAR_MAX_KEYS)
    {
        size_t e = stored.find('\n', p);
        std::string k = stored.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (SalGitSidebarKeyOk(k))
            r.insert(k);
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    *collapsed = r;
    return true;
}

// drops the state of branch folders and remotes the repository no longer has (FR-006): "F:a/b"
// stays while a local branch "a/b/..." exists, "R:origin" while a remote-tracking branch
// "origin/..." exists; sections always stay. 'locals' / 'remotes' are short names (a/b/c,
// origin/main).
inline std::set<std::string> SalGitSidebarPrune(const std::set<std::string>& collapsed, const std::vector<std::string>& locals,
                                                const std::vector<std::string>& remotes)
{
    auto under = [](const std::vector<std::string>& names, const std::string& prefix)
    {
        for (const std::string& n : names)
            if (n.size() > prefix.size() + 1 && n.compare(0, prefix.size(), prefix) == 0 && n[prefix.size()] == '/')
                return true;
        return false;
    };
    std::set<std::string> r;
    for (const std::string& k : collapsed)
    {
        if (k.compare(0, 2, "S:") == 0 || (k.compare(0, 2, "F:") == 0 && under(locals, k.substr(2))) ||
            (k.compare(0, 2, "R:") == 0 && under(remotes, k.substr(2))))
            r.insert(k);
    }
    return r;
}

// a click or Left / Right on a group changes its fold only where the fold can be seen (FR-007):
// not while the branch filter holds text (every group shows expanded), not on an empty section
// (it always shows collapsed)
inline bool SalGitSidebarCanToggle(bool filtering, bool isSection, int sectionCount)
{
    return !filtering && !(isSection && sectionCount == 0);
}

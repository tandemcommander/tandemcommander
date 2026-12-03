// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitrules.h - feature 449 (Git Client): pure decisions of the plug-in that saltests cover:
// the start folder (FR-005..FR-008), the trust scan (Q073, FR-025), protected branches (Q047),
// large files (Q070), safety-snapshot retention (Q054), safety classes (FR-094), the narrow-window
// collapse steps (Q027), the snapshot tree builder (research D11), the operation journal line
// (Q055), the recent-repositories list (Q017, FR-119), initials for the avatar (Q086), contrast
// (FR-131) and .gitignore suggestions (FR-069).

#pragma once

#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>

//*****************************************************************************
//
// start folder (research D5)
//

enum CSalGitPanelKind
{
    sgpkDisk,     // a Windows path (C:\..., \\server\share\...)
    sgpkArchive,  // inside an archive: 'path' is the archive file's full name
    sgpkPluginFS, // a plug-in file system (FTP, SFTP, ...)
};

enum CSalGitStartResult
{
    sgsrFolder,      // '*out' is the folder to discover the repository from
    sgsrRefusedFS,   // FR-007: no repository on a plug-in file system
    sgsrRefusedPath, // not an absolute Windows path
};

// the parent folder of a full name ("C:\a\b.zip" -> "C:\a"; "C:\b.zip" -> "C:\"); "" when none
inline std::wstring SalGitParentFolder(const std::wstring& full)
{
    size_t s = full.find_last_of(L'\\');
    if (s == std::wstring::npos)
        return std::wstring();
    if (s == 2 && full.size() >= 3 && full[1] == L':')
        return full.substr(0, 3);
    return full.substr(0, s);
}

inline bool SalGitIsAbsoluteWindowsPath(const std::wstring& p)
{
    if (p.size() >= 3 && ((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) && p[1] == L':' && p[2] == L'\\')
        return true;
    if (p.size() >= 5 && p[0] == L'\\' && p[1] == L'\\' && p[2] != L'\\')
        return true; // UNC (also \\?\...)
    return false;
}

// 'focusedDir' (optional): the focused item when it is a folder (not ".."); FR-008: used only when
// 'panelFolderInRepo' is false and the focused folder itself is a repository (decided by Git later:
// the caller passes the candidate; this rule returns the order to try).
inline CSalGitStartResult SalGitStartFolder(CSalGitPanelKind kind, const std::wstring& path, std::wstring* out)
{
    out->clear();
    if (kind == sgpkPluginFS)
        return sgsrRefusedFS;
    std::wstring p = path;
    if (kind == sgpkArchive)
        p = SalGitParentFolder(path);
    while (p.size() > 3 && p.back() == L'\\')
        p.pop_back();
    if (!SalGitIsAbsoluteWindowsPath(p))
        return sgsrRefusedPath;
    *out = p;
    return sgsrFolder;
}

//*****************************************************************************
//
// trust scan (Q073, research D17)
//

struct CSalGitTrustFinding
{
    std::string Key; // config key, or "hook:<name>"
    std::string Value;
};

inline std::string SalGitLower(const std::string& s)
{
    std::string r = s;
    for (auto& c : r)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    return r;
}

inline bool SalGitEndsWith(const std::string& s, const char* suf)
{
    size_t n = strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

// TRUE when a local configuration key makes Git run a program
inline bool SalGitIsProgramKey(const std::string& keyIn, const std::string& value)
{
    std::string k = SalGitLower(keyIn);
    static const char* exact[] = {"core.fsmonitor", "core.sshcommand", "core.editor", "core.pager", "core.askpass",
                                  "credential.helper", "diff.external", "gpg.program", "sequence.editor",
                                  "uploadpack.packobjectshook", "core.hookspath", "core.gitproxy", "merge.tool",
                                  "diff.tool", "pager.log", "pager.diff", "pager.show", "pager.status"};
    for (const char* e : exact)
        if (k == e)
        {
            if (k == "core.fsmonitor" && (value == "false" || value.empty()))
                return false;
            if (k == "core.hookspath")
                return true; // hooks from another folder
            return true;
        }
    if (k.compare(0, 4, "gpg.") == 0 && SalGitEndsWith(k, ".program"))
        return true;
    if (k.compare(0, 5, "diff.") == 0 && (SalGitEndsWith(k, ".textconv") || SalGitEndsWith(k, ".command")))
        return true;
    if (k.compare(0, 6, "merge.") == 0 && SalGitEndsWith(k, ".driver"))
        return true;
    if (k.compare(0, 9, "mergetool") == 0 || k.compare(0, 8, "difftool") == 0)
        return SalGitEndsWith(k, ".cmd") || SalGitEndsWith(k, ".path");
    if (k.compare(0, 7, "filter.") == 0 && (SalGitEndsWith(k, ".clean") || SalGitEndsWith(k, ".smudge") || SalGitEndsWith(k, ".process")))
    {
        // the Git LFS filter is expected (git-lfs clean/smudge/filter-process)
        if (k == "filter.lfs.clean" || k == "filter.lfs.smudge" || k == "filter.lfs.process")
            return value.compare(0, 8, "git-lfs ") != 0;
        return true;
    }
    if (k.compare(0, 6, "alias.") == 0)
        return !value.empty() && value[0] == '!';
    if (k.compare(0, 7, "remote.") == 0 && (SalGitEndsWith(k, ".uploadpack") || SalGitEndsWith(k, ".receivepack") || SalGitEndsWith(k, ".vcs")))
        return true;
    if (k.compare(0, 4, "url.") == 0)
        return false;
    if (k == "include.path" || (k.compare(0, 10, "includeif.") == 0 && SalGitEndsWith(k, ".path")))
        return true; // configuration from another file
    return false;
}

// 'hooks' = names of files in the hooks folder; sample files and folders are not hooks
inline std::vector<CSalGitTrustFinding> SalGitTrustFindings(const std::vector<std::pair<std::string, std::string>>& config,
                                                            const std::vector<std::string>& hooks)
{
    std::vector<CSalGitTrustFinding> r;
    for (auto& kv : config)
        if (SalGitIsProgramKey(kv.first, kv.second))
            r.push_back({kv.first, kv.second});
    static const char* known[] = {"applypatch-msg", "pre-applypatch", "post-applypatch", "pre-commit", "pre-merge-commit",
                                  "prepare-commit-msg", "commit-msg", "post-commit", "pre-rebase", "post-checkout",
                                  "post-merge", "pre-push", "pre-receive", "update", "proc-receive", "post-receive",
                                  "post-update", "reference-transaction", "push-to-checkout", "pre-auto-gc",
                                  "post-rewrite", "sendemail-validate", "fsmonitor-watchman", "p4-changelist",
                                  "p4-prepare-changelist", "p4-post-changelist", "p4-pre-submit", "post-index-change"};
    for (auto& h : hooks)
    {
        if (SalGitEndsWith(h, ".sample"))
            continue;
        std::string base = h;
        size_t dot = base.find('.');
        std::string stem = dot == std::string::npos ? base : base.substr(0, dot);
        for (const char* k : known)
            if (stem == k)
            {
                r.push_back({"hook:" + h, ""});
                break;
            }
    }
    return r;
}

// a stable 32-bit hash (FNV-1a) of the findings: the user's "Open" answer is kept for this set
inline uint32_t SalGitTrustHash(const std::vector<CSalGitTrustFinding>& f)
{
    uint32_t h = 2166136261u;
    auto mix = [&](const std::string& s)
    {
        for (unsigned char c : s)
        {
            h ^= c;
            h *= 16777619u;
        }
        h ^= 0xff;
        h *= 16777619u;
    };
    for (auto& x : f)
    {
        mix(x.Key);
        mix(x.Value);
    }
    return f.empty() ? 0 : (h == 0 ? 1 : h);
}

//*****************************************************************************
//
// protected branches (Q047): ';'-separated patterns, '*' matches any run (also '/')
//

inline bool SalGitGlobMatch(const char* pat, const char* s)
{
    const char* star = NULL;
    const char* ss = s;
    while (*s)
    {
        if (*pat == '*')
        {
            star = pat++;
            ss = s;
            continue;
        }
        if (*pat == '?' || *pat == *s)
        {
            pat++;
            s++;
            continue;
        }
        if (star)
        {
            pat = star + 1;
            s = ++ss;
            continue;
        }
        return false;
    }
    while (*pat == '*')
        pat++;
    return *pat == 0;
}

inline bool SalGitBranchProtected(const std::string& patterns, const std::string& branch)
{
    size_t pos = 0;
    while (pos <= patterns.size())
    {
        size_t e = patterns.find(';', pos);
        std::string p = patterns.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        while (!p.empty() && p.front() == ' ')
            p.erase(0, 1);
        while (!p.empty() && p.back() == ' ')
            p.pop_back();
        if (!p.empty() && SalGitGlobMatch(p.c_str(), branch.c_str()))
            return true;
        if (e == std::string::npos)
            break;
        pos = e + 1;
    }
    return false;
}

#define SALGIT_DEFAULT_PROTECTED "main;master;develop;release/*"

//*****************************************************************************
//
// large files (Q070, FR-107)
//

// TRUE when staging this file should warn (not in LFS, at least 'threshold' bytes, extension not
// excluded by the user's "do not warn again for *.ext")
inline bool SalGitWarnLargeFile(unsigned long long size, unsigned long long threshold, bool isLfs, const std::string& path,
                                const std::string& noWarnExts)
{
    if (isLfs || threshold == 0 || size < threshold)
        return false;
    size_t dot = path.find_last_of('.');
    size_t sl = path.find_last_of("/\\");
    if (dot != std::string::npos && (sl == std::string::npos || dot > sl))
    {
        std::string ext = SalGitLower(path.substr(dot));
        std::string list = ";" + SalGitLower(noWarnExts) + ";";
        if (list.find(";" + ext + ";") != std::string::npos || list.find(";*" + ext + ";") != std::string::npos)
            return false;
    }
    return true;
}

//*****************************************************************************
//
// safety snapshots (Q052, Q054)
//

struct CSalGitSnapshotRef
{
    std::string Name;   // refs/tandem/safety/...
    long long Time = 0; // seconds since 1970
};

// the refs to delete: older than 'days' and not among the newest 'keep'
inline std::vector<std::string> SalGitSnapshotsToPrune(std::vector<CSalGitSnapshotRef> refs, long long now, int days = 30,
                                                       int keep = 50)
{
    std::sort(refs.begin(), refs.end(), [](const CSalGitSnapshotRef& a, const CSalGitSnapshotRef& b)
              { return a.Time != b.Time ? a.Time > b.Time : a.Name > b.Name; });
    std::vector<std::string> r;
    for (size_t i = 0; i < refs.size(); i++)
        if ((int)i >= keep && now - refs[i].Time > (long long)days * 86400)
            r.push_back(refs[i].Name);
    return r;
}

// "refs/tandem/safety/20261203T101500Z-3"
inline std::string SalGitSnapshotRefName(int y, int mo, int d, int h, int mi, int s, int n)
{
    char buf[80];
    snprintf(buf, sizeof(buf), "refs/tandem/safety/%04d%02d%02dT%02d%02d%02dZ-%d", y, mo, d, h, mi, s, n);
    return buf;
}

// the snapshot tree: the directories of the paths, deepest first (each must be written with
// "git mktree" before its parent can name it)
inline std::vector<std::string> SalGitMktreeDirs(const std::vector<std::string>& paths)
{
    std::vector<std::string> dirs;
    dirs.push_back("");
    for (auto& p : paths)
    {
        size_t s = 0;
        while ((s = p.find('/', s)) != std::string::npos)
        {
            std::string d = p.substr(0, s);
            if (std::find(dirs.begin(), dirs.end(), d) == dirs.end())
                dirs.push_back(d);
            s++;
        }
    }
    std::sort(dirs.begin(), dirs.end(), [](const std::string& a, const std::string& b)
              {
        int da = a.empty() ? -1 : (int)std::count(a.begin(), a.end(), '/');
        int db = b.empty() ? -1 : (int)std::count(b.begin(), b.end(), '/');
        return da != db ? da > db : a < b; });
    return dirs;
}

struct CSalGitTreeEntry
{
    std::string Path; // full path in the repository ("a/b/c.txt")
    std::string Mode; // "100644", "100755", "120000", "040000"
    std::string Oid;
};

// the "git mktree -z" input for directory 'dir' ("" = root): its files from 'files' and its
// direct subdirectories from 'trees' (written earlier)
inline std::string SalGitMktreeInput(const std::string& dir, const std::vector<CSalGitTreeEntry>& files,
                                     const std::vector<CSalGitTreeEntry>& trees)
{
    std::string out;
    std::string prefix = dir.empty() ? std::string() : dir + "/";
    auto direct = [&](const std::string& p, std::string* name)
    {
        if (p.compare(0, prefix.size(), prefix) != 0)
            return false;
        std::string rest = p.substr(prefix.size());
        if (rest.empty() || rest.find('/') != std::string::npos)
            return false;
        *name = rest;
        return true;
    };
    std::string name;
    for (auto& t : trees)
        if (direct(t.Path, &name))
            out += "040000 tree " + t.Oid + "\t" + name + '\0';
    for (auto& f : files)
        if (direct(f.Path, &name))
            out += f.Mode + (f.Mode == "160000" ? " commit " : " blob ") + f.Oid + "\t" + name + '\0';
    return out;
}

//*****************************************************************************
//
// safety classes (FR-094)
//

enum CSalGitSafety
{
    sgsReadOnly = 0,      // C0 read-only
    sgsReflog = 1,        // C1 recoverable through Git's reflog
    sgsRecord = 2,        // C2 recoverable through the plug-in's record (snapshot / journal)
    sgsUnrecoverable = 3, // C3 not recoverable by Git (needs a second confirmation)
    sgsRemote = 4,        // C4 changes a remote
};

enum CSalGitOp
{
    sgoStatus,
    sgoStage,
    sgoUnstage,
    sgoCommit,
    sgoAmend,
    sgoDiscardTracked,
    sgoDiscardUntracked,
    sgoResetSoft,
    sgoResetMixed,
    sgoResetKeep,
    sgoResetHard,
    sgoCheckout,
    sgoBranchCreate,
    sgoBranchDelete,
    sgoBranchRename,
    sgoMerge,
    sgoRebase,
    sgoCherryPick,
    sgoRevert,
    sgoTagCreate,
    sgoTagDelete,
    sgoStash,
    sgoStashApply,
    sgoStashDrop,
    sgoFetch,
    sgoPull,
    sgoPush,
    sgoForcePush,
    sgoRemoteDelete,
    sgoClone,
};

inline CSalGitSafety SalGitSafetyOf(CSalGitOp op, bool recycleBinAvailable = true)
{
    switch (op)
    {
    case sgoStatus:
    case sgoFetch:
        return sgsReadOnly;
    case sgoStage:
    case sgoUnstage:
    case sgoDiscardTracked:
    case sgoResetHard:
    case sgoStashDrop:
    case sgoBranchDelete:
    case sgoTagDelete:
        return sgsRecord;
    case sgoDiscardUntracked:
        return recycleBinAvailable ? sgsRecord : sgsUnrecoverable;
    case sgoPush:
    case sgoForcePush:
    case sgoRemoteDelete:
        return sgsRemote;
    default:
        return sgsReflog;
    }
}

//*****************************************************************************
//
// narrow windows (Q027, contracts/ui-layout.md)
//

struct CSalGitCollapse
{
    bool ToolbarLabels = true;
    bool RightGroupInline = true; // false: folded into the overflow button
    bool ShowAuthor = true, ShowDate = true, ShowCommit = true;
    bool Sidebar = true;
    bool LowerStacked = false;
};

inline CSalGitCollapse SalGitCollapseFor(int widthDip)
{
    CSalGitCollapse c;
    c.ToolbarLabels = widthDip >= 1000;
    c.RightGroupInline = widthDip >= 920;
    c.ShowAuthor = widthDip >= 880;
    c.Sidebar = widthDip >= 860;
    c.ShowDate = widthDip >= 820;
    c.ShowCommit = widthDip >= 780;
    c.LowerStacked = widthDip < 760;
    return c;
}

//*****************************************************************************
//
// operation journal (Q055, data-model.md)
//

struct CSalGitJournalEntry
{
    std::string Time; // ISO 8601 UTC
    std::string Op;   // "discard", "stage", "reset-hard", ...
    int Safety = 0;
    std::string Result;                  // "ok" / "failed"
    std::vector<std::string> RefMoves;   // "name:old:new"
    std::string IndexBefore, IndexAfter; // trees
    std::string Snapshot;                // ref
    int Files = 0;
    std::string Summary;
};

inline std::string SalGitJournalEscape(const std::string& s)
{
    std::string r;
    for (char c : s)
    {
        if (c == '\t')
            r += "\\t";
        else if (c == '\n')
            r += "\\n";
        else if (c == '\r')
            r += "\\r";
        else if (c == '\\')
            r += "\\\\";
        else
            r += c;
    }
    return r;
}

inline std::string SalGitJournalUnescape(const std::string& s)
{
    std::string r;
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] == '\\' && i + 1 < s.size())
        {
            char n = s[++i];
            r += n == 't' ? '\t' : n == 'n' ? '\n'
                               : n == 'r'   ? '\r'
                                            : n;
        }
        else
            r += s[i];
    }
    return r;
}

inline std::string SalGitJournalFormat(const CSalGitJournalEntry& e)
{
    std::string refs;
    for (size_t i = 0; i < e.RefMoves.size(); i++)
        refs += (i ? ";" : "") + e.RefMoves[i];
    char num[32];
    snprintf(num, sizeof(num), "%d", e.Safety);
    char files[32];
    snprintf(files, sizeof(files), "%d", e.Files);
    return SalGitJournalEscape(e.Time) + "\t" + SalGitJournalEscape(e.Op) + "\t" + num + "\t" + SalGitJournalEscape(e.Result) +
           "\tref=" + SalGitJournalEscape(refs) + "\tindex=" + e.IndexBefore + ":" + e.IndexAfter + "\tsnapshot=" +
           SalGitJournalEscape(e.Snapshot) + "\tfiles=" + files + "\t" + SalGitJournalEscape(e.Summary);
}

inline bool SalGitJournalParse(const std::string& lineIn, CSalGitJournalEntry* e)
{
    std::string line = lineIn;
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
        line.pop_back();
    std::vector<std::string> f;
    size_t pos = 0;
    for (;;)
    {
        size_t t = line.find('\t', pos);
        f.push_back(line.substr(pos, t == std::string::npos ? std::string::npos : t - pos));
        if (t == std::string::npos)
            break;
        pos = t + 1;
    }
    if (f.size() != 9 || f[4].compare(0, 4, "ref=") != 0 || f[5].compare(0, 6, "index=") != 0 ||
        f[6].compare(0, 9, "snapshot=") != 0 || f[7].compare(0, 6, "files=") != 0)
        return false;
    *e = CSalGitJournalEntry();
    e->Time = SalGitJournalUnescape(f[0]);
    e->Op = SalGitJournalUnescape(f[1]);
    e->Safety = atoi(f[2].c_str());
    e->Result = SalGitJournalUnescape(f[3]);
    std::string refs = SalGitJournalUnescape(f[4].substr(4));
    size_t p = 0;
    while (p < refs.size())
    {
        size_t s = refs.find(';', p);
        e->RefMoves.push_back(refs.substr(p, s == std::string::npos ? std::string::npos : s - p));
        if (s == std::string::npos)
            break;
        p = s + 1;
    }
    std::string idx = f[5].substr(6);
    size_t c = idx.find(':');
    if (c != std::string::npos)
    {
        e->IndexBefore = idx.substr(0, c);
        e->IndexAfter = idx.substr(c + 1);
    }
    e->Snapshot = SalGitJournalUnescape(f[6].substr(9));
    e->Files = atoi(f[7].c_str() + 6);
    e->Summary = SalGitJournalUnescape(f[8]);
    return true;
}

// a ref move "name:old:new" -> its three parts (the name may itself contain ':'? Git forbids it)
inline bool SalGitSplitRefMove(const std::string& m, std::string* name, std::string* oldOid, std::string* newOid)
{
    size_t b = m.rfind(':');
    if (b == std::string::npos || b == 0)
        return false;
    size_t a = m.rfind(':', b - 1);
    if (a == std::string::npos)
        return false;
    *name = m.substr(0, a);
    *oldOid = m.substr(a + 1, b - a - 1);
    *newOid = m.substr(b + 1);
    return !name->empty();
}

//*****************************************************************************
//
// recent repositories (Q017, FR-119): newest first, unique by identity, at most 'max'
//

struct CSalGitRecent
{
    std::wstring Path;
    std::string Identity; // hex volume serial + file id ("" = unknown; then the path decides)
    unsigned long long LastUse = 0;
};

inline void SalGitRecentTouch(std::vector<CSalGitRecent>* list, const CSalGitRecent& e, int max = 20)
{
    for (size_t i = 0; i < list->size(); i++)
    {
        const CSalGitRecent& x = (*list)[i];
        bool same = (!e.Identity.empty() && x.Identity == e.Identity) ||
                    ((e.Identity.empty() || x.Identity.empty()) && _wcsicmp(x.Path.c_str(), e.Path.c_str()) == 0);
        if (same)
        {
            list->erase(list->begin() + i);
            break;
        }
    }
    list->insert(list->begin(), e);
    if ((int)list->size() > max)
        list->resize(max);
}

//*****************************************************************************
//
// the avatar (Q086): initials and a colour from the e-mail (no network)
//

// the first character of 'name's first and last word, upper-cased for ASCII; UTF-8 kept whole
inline std::string SalGitInitials(const std::string& name)
{
    std::vector<std::string> words;
    size_t i = 0;
    while (i < name.size())
    {
        while (i < name.size() && (name[i] == ' ' || name[i] == '.' || name[i] == '-' || name[i] == '_'))
            i++;
        if (i >= name.size())
            break;
        size_t s = i;
        while (i < name.size() && name[i] != ' ' && name[i] != '.' && name[i] != '-' && name[i] != '_')
            i++;
        words.push_back(name.substr(s, i - s));
    }
    auto first = [](const std::string& w)
    {
        size_t len = 1;
        unsigned char c = (unsigned char)w[0];
        if (c >= 0xF0)
            len = 4;
        else if (c >= 0xE0)
            len = 3;
        else if (c >= 0xC0)
            len = 2;
        std::string r = w.substr(0, (std::min)(len, w.size()));
        if (r.size() == 1 && r[0] >= 'a' && r[0] <= 'z')
            r[0] = (char)(r[0] - 'a' + 'A');
        return r;
    };
    if (words.empty())
        return "?";
    if (words.size() == 1)
        return first(words[0]);
    return first(words.front()) + first(words.back());
}

inline int SalGitAvatarColorIndex(const std::string& email, int paletteSize)
{
    uint32_t h = 2166136261u;
    for (char c : SalGitLower(email))
    {
        h ^= (unsigned char)c;
        h *= 16777619u;
    }
    return paletteSize > 0 ? (int)(h % (uint32_t)paletteSize) : 0;
}

//*****************************************************************************
//
// contrast (WCAG 2), colours as 0x00BBGGRR (COLORREF)
//

inline double SalGitLuminance(uint32_t c)
{
    auto ch = [](int v)
    {
        double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : pow((s + 0.055) / 1.055, 2.4);
    };
    int r = c & 0xff, g = (c >> 8) & 0xff, b = (c >> 16) & 0xff;
    return 0.2126 * ch(r) + 0.7152 * ch(g) + 0.0722 * ch(b);
}

inline double SalGitContrast(uint32_t a, uint32_t b)
{
    double la = SalGitLuminance(a), lb = SalGitLuminance(b);
    if (la < lb)
        std::swap(la, lb);
    return (la + 0.05) / (lb + 0.05);
}

//*****************************************************************************
//
// .gitignore suggestions (FR-069 "Ignore...")
//

enum CSalGitIgnoreKind
{
    sgikThisFile,  // "/path/to/file"
    sgikExtension, // "*.ext"
    sgikFolder,    // "/path/to/"
};

// the pattern to append to .gitignore (root-relative, escaped for a leading '#' / '!', trailing
// spaces, and the glob characters), or "" when the choice does not apply
inline std::string SalGitIgnorePattern(const std::string& path, CSalGitIgnoreKind kind)
{
    auto esc = [](const std::string& s)
    {
        std::string r;
        for (char c : s)
        {
            if (c == '*' || c == '?' || c == '[' || c == '\\')
                r += '\\';
            r += c;
        }
        if (!r.empty() && r.back() == ' ')
            r.insert(r.size() - 1, "\\");
        return r;
    };
    if (path.empty())
        return std::string();
    if (kind == sgikExtension)
    {
        size_t sl = path.find_last_of('/');
        size_t dot = path.find_last_of('.');
        if (dot == std::string::npos || (sl != std::string::npos && dot < sl) || dot + 1 >= path.size() ||
            dot == (sl == std::string::npos ? 0 : sl + 1))
            return std::string();
        return "*" + esc(path.substr(dot));
    }
    if (kind == sgikFolder)
    {
        size_t sl = path.find_last_of('/');
        if (sl == std::string::npos)
            return std::string();
        return "/" + esc(path.substr(0, sl + 1));
    }
    return "/" + esc(path);
}

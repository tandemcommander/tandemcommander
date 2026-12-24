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
#include <set>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>

#include "salexactpath.h" // 545: the names Windows reads as other ones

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

// review round 4 of the Git Client (F-F1): the folder above a tab's top level, where Git's
// discovery stops (GIT_CEILING_DIRECTORIES) - without it a tab whose `.git` was removed (or moved)
// while it was open ran every command in the repository above it (the user profile is often one):
// Commit with stage-all committed that repository's files, its programs ran without a trust
// question. "" for a drive or share root (nothing above it) and for a name that is not absolute.
inline std::wstring SalGitCeilingOf(const std::wstring& top)
{
    if (!SalGitIsAbsoluteWindowsPath(top))
        return std::wstring();
    std::wstring t = top;
    while (t.size() > 3 && t.back() == L'\\')
        t.pop_back();
    std::wstring up = SalGitParentFolder(t);
    if (up.empty() || up == t)
        return std::wstring();
    if (up.size() >= 2 && up[0] == L'\\' && up[1] == L'\\')
    {
        // a UNC name: "\\server\share" is the root, "\\server" (or "\\?\") no folder
        size_t a = up.find(L'\\', 2);
        if (a == std::wstring::npos || (up.compare(0, 4, L"\\\\?\\") == 0 && up.find(L'\\', a + 1) == std::wstring::npos))
            return std::wstring();
    }
    return up;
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
    std::string Key;   // config key, "hook:<name>", or a scan marker "scan:<what>" (455)
    std::string Value; // config value; a hook: "<size>:<last-write time hex>" (455); a marker: the path
    std::string Where; // 455: "" = the repository itself, else the submodule's path (Git form)
    // 458 review round 5 (round 4's leftover): a finding's value - shown in the trust question - may be an
    // inline helper that holds a password, its key a token in an address: wiped when the finding goes (every
    // copy - with this destructor a finding is copied, never moved; a volatile write the optimizer keeps)
    ~CSalGitTrustFinding()
    {
        for (std::string* s : {&Value, &Key})
        {
            volatile char* p = s->empty() ? nullptr : &(*s)[0];
            for (size_t i = 0; i < s->size(); i++)
                p[i] = 0;
        }
    }
};

// 455 (S1): scan markers - the scan could not see everything Git would read (fail closed)
#define SALGIT_SCAN_REPARSE "scan:reparse"       // a link (reparse point) on the way to a configuration
#define SALGIT_SCAN_INCOMPLETE "scan:incomplete" // a cap of configurations or depth was reached
#define SALGIT_SCAN_UNRESOLVED "scan:unresolved" // a submodule's Git folder could not be found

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

// 455 (S2): a URL that names Git's "ext::" transport (it runs a command line)
inline bool SalGitIsExtUrl(const std::string& value)
{
    size_t i = 0;
    while (i < value.size() && (value[i] == ' ' || value[i] == '\t'))
        i++;
    return SalGitLower(value.substr(i, 5)) == "ext::";
}

// 457 (security round 1, F1): TRUE when a local configuration key changes where or how securely
// Git connects - TLS checks, certificates, a proxy, a resolve override, cookies or headers, a URL
// rewrite. With it a repository could send the credentials Git's helpers answer to another server:
// it is a trust finding, and an untrusted run keeps every credential helper from answering
// (SalGitNeutralizeArgs adds "credential.helper="); the key itself stays.
inline bool SalGitIsTransportKey(const std::string& keyIn)
{
    std::string k = SalGitLower(keyIn);
    // 457 (security round 2, S2-2): a repository's own credential.* setting decides what Git and the
    // helpers do with passwords (credential.protectProtocol=false re-opens CVE-2024-52006; Git
    // Credential Manager's credentialStore / plaintextStorePath / trace keys write them elsewhere):
    // a finding, and an untrusted run's helpers answer nothing. Kept out: the user name and
    // useHttpPath (Git for Windows' own setting for Azure DevOps), and *.helper - a program key
    if (k.compare(0, 11, "credential.") == 0)
    {
        std::string name = k.substr(k.rfind('.') + 1);
        return name != "helper" && name != "username" && name != "usehttppath";
    }
    if (k.compare(0, 4, "url.") == 0)
        return SalGitEndsWith(k, ".insteadof") || SalGitEndsWith(k, ".pushinsteadof");
    if (k.compare(0, 7, "remote.") == 0)
        return SalGitEndsWith(k, ".proxy") || SalGitEndsWith(k, ".proxyauthmethod");
    if (k.compare(0, 5, "http.") != 0)
        return false;
    // http.<name> or http.<url>.<name>: the last part decides
    std::string name = k.substr(k.rfind('.') + 1);
    static const char* names[] = {"sslverify", "sslcainfo", "sslcapath", "sslbackend", "sslcert", "sslkey", "sslcerttype",
                                  "sslkeytype", "sslcertpasswordprotected", "sslnorevoke", "schannelcheckrevoke",
                                  "schannelusesslcainfo", "pinnedpubkey", "sslversion", "sslcipherlist", "proxy",
                                  "proxyauthmethod", "proxysslcert", "proxysslkey", "proxysslcainfo",
                                  "proxysslcertpasswordprotected", "curloptresolve", "cookiefile", "savecookies",
                                  "extraheader", "emptyauth", "followredirects", "proactiveauth"};
    for (const char* n : names)
        if (name == n)
            return true;
    return false;
}

// TRUE when a local configuration key makes Git run a program (457: or is a transport key,
// SalGitIsTransportKey - both are findings of the trust question)
inline bool SalGitIsProgramKey(const std::string& keyIn, const std::string& value)
{
    if (SalGitIsTransportKey(keyIn))
        return true;
    std::string k = SalGitLower(keyIn);
    // 455 (S2): keys the first scan did not know - each makes Git start a program or allows a
    // transport that does
    if (k.compare(0, 9, "protocol.") == 0)
        return true; // protocol.allow / protocol.<name>.allow: may allow ext:: or a lazy fetch
    if (k.compare(0, 11, "credential.") == 0 && SalGitEndsWith(k, ".helper"))
        return true; // credential.<url>.helper
    if (k == "core.alternaterefscommand")
        return true;
    if (k.compare(0, 4, "gpg.") == 0 && SalGitEndsWith(k, ".defaultkeycommand"))
        return true;
    if (k.compare(0, 19, "lfs.customtransfer.") == 0 && SalGitEndsWith(k, ".path"))
        return true;
    if (k.compare(0, 14, "lfs.extension.") == 0 && (SalGitEndsWith(k, ".clean") || SalGitEndsWith(k, ".smudge")))
        return true;
    if (k.compare(0, 10, "submodule.") == 0 && SalGitEndsWith(k, ".update"))
    {
        size_t i = 0;
        while (i < value.size() && (value[i] == ' ' || value[i] == '\t'))
            i++;
        return i < value.size() && value[i] == '!';
    }
    if (k.compare(0, 8, "trailer.") == 0 && (SalGitEndsWith(k, ".command") || SalGitEndsWith(k, ".cmd")))
        return true;
    if (k.compare(0, 7, "remote.") == 0 && (SalGitEndsWith(k, ".url") || SalGitEndsWith(k, ".pushurl")))
        return SalGitIsExtUrl(value);
    if (k.compare(0, 4, "url.") == 0 && (SalGitEndsWith(k, ".insteadof") || SalGitEndsWith(k, ".pushinsteadof")))
    {
        // url.<base>.insteadOf: <base> is the URL Git uses - the key's middle part
        size_t last = keyIn.rfind('.');
        return SalGitIsExtUrl(keyIn.substr(4, last == std::string::npos || last < 4 ? std::string::npos : last - 4));
    }
    static const char* exact[] = {"core.fsmonitor", "core.sshcommand", "core.editor", "core.pager", "core.askpass",
                                  "credential.helper", "diff.external", "gpg.program", "sequence.editor",
                                  "uploadpack.packobjectshook", "core.hookspath", "core.gitproxy", "merge.tool",
                                  "diff.tool", "pager.log", "pager.diff", "pager.show", "pager.status",
                                  // 483: the graphical tool's choice, like merge.tool / diff.tool
                                  "merge.guitool", "diff.guitool", "mergetool.guidefault"};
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
        // the Git LFS filter is expected - only the exact commands `git lfs install` writes (a value
        // that merely starts with "git-lfs " can chain another program through the shell)
        if (k == "filter.lfs.clean" || k == "filter.lfs.smudge" || k == "filter.lfs.process")
        {
            static const char* lfs[] = {"git-lfs clean -- %f", "git-lfs smudge -- %f", "git-lfs smudge --skip -- %f",
                                        "git-lfs filter-process", "git-lfs filter-process --skip"};
            for (const char* v : lfs)
                if (value == v)
                    return false;
        }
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

// TRUE when 'fileName' in a hooks folder is a hook Git runs (sample files are not). 483: compared
// ASCII case-insensitively - on NTFS Git for Windows runs "Post-Checkout" or "PRE-COMMIT.EXE" as the
// hook; letters outside ASCII are not folded (NTFS does not fold look-alikes to ASCII, Git did not
// run them). The caller keeps the name as it is on disk for the finding.
inline bool SalGitIsHookFile(const std::string& fileName)
{
    std::string h = SalGitLower(fileName);
    if (SalGitEndsWith(h, ".sample"))
        return false;
    size_t dot = h.find('.');
    std::string stem = dot == std::string::npos ? h : h.substr(0, dot);
    static const char* known[] = {"applypatch-msg", "pre-applypatch", "post-applypatch", "pre-commit", "pre-merge-commit",
                                  "prepare-commit-msg", "commit-msg", "post-commit", "pre-rebase", "post-checkout",
                                  "post-merge", "pre-push", "pre-receive", "update", "proc-receive", "post-receive",
                                  "post-update", "reference-transaction", "push-to-checkout", "pre-auto-gc",
                                  "post-rewrite", "sendemail-validate", "fsmonitor-watchman", "p4-changelist",
                                  "p4-prepare-changelist", "p4-post-changelist", "p4-pre-submit", "post-index-change"};
    for (const char* k : known)
        if (stem == k)
            return true;
    return false;
}

// 455 (S1, S4): the findings of one configuration ('where' = "" for the repository itself, else
// the submodule's path); 'hooks' = (file name, "<size>:<time>") of the files in the hooks folder
// Git uses - a replaced hook changes its value, so the trust question comes again
inline std::vector<CSalGitTrustFinding> SalGitTrustFindingsAt(const std::vector<std::pair<std::string, std::string>>& config,
                                                              const std::vector<std::pair<std::string, std::string>>& hooks,
                                                              const std::string& where)
{
    std::vector<CSalGitTrustFinding> r;
    for (auto& kv : config)
        if (SalGitIsProgramKey(kv.first, kv.second))
            r.push_back({kv.first, kv.second, where});
    for (auto& h : hooks)
        if (SalGitIsHookFile(h.first))
            r.push_back({"hook:" + h.first, h.second, where});
    return r;
}

// 'hooks' = names of files in the hooks folder; sample files and folders are not hooks
inline std::vector<CSalGitTrustFinding> SalGitTrustFindings(const std::vector<std::pair<std::string, std::string>>& config,
                                                            const std::vector<std::string>& hooks)
{
    std::vector<CSalGitTrustFinding> r;
    for (auto& kv : config)
        if (SalGitIsProgramKey(kv.first, kv.second))
            r.push_back({kv.first, kv.second, std::string()});
    for (auto& h : hooks)
        if (SalGitIsHookFile(h))
            r.push_back({"hook:" + h, "", std::string()});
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
        if (!x.Where.empty()) // (a finding of the repository itself hashes as before 455)
        {
            mix("@where");
            mix(x.Where);
        }
    }
    return f.empty() ? 0 : (h == 0 ? 1 : h);
}

// 455 (S3): the "-c" values of every read: no transport is allowed, also not one a repository's
// own protocol.<name>.allow names (a specific key wins over protocol.allow in Git)
inline std::vector<std::string> SalGitReadGuardArgs(const std::vector<CSalGitTrustFinding>& f)
{
    std::vector<std::string> r = {"protocol.allow=never"};
    auto add = [&r](const std::string& v)
    {
        for (const std::string& e : r)
            if (SalGitLower(e) == SalGitLower(v))
                return;
        r.push_back(v);
    };
    static const char* known[] = {"file", "ext", "git", "ssh", "http", "https"};
    for (const char* k : known)
        add(std::string("protocol.") + k + ".allow=never");
    for (const CSalGitTrustFinding& x : f)
    {
        std::string k = SalGitLower(x.Key);
        if (k.compare(0, 9, "protocol.") == 0 && SalGitEndsWith(k, ".allow") && k != "protocol.allow")
            add(x.Key + "=never");
    }
    return r;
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
    // a tree of the snapshot's files as the operation left them (blob ids of their bytes; a file
    // the operation removed is not in it); "" = not recorded (an older entry)
    std::string FilesAfter;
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
           SalGitJournalEscape(e.Snapshot) + (e.FilesAfter.empty() ? std::string() : ":" + e.FilesAfter) + "\tfiles=" + files +
           "\t" + SalGitJournalEscape(e.Summary);
}

// The journal keeps its last 'maxLines' lines (storage contract, PRIVACY.md: the last 500
// operations): returns the text to keep, whole lines only; 'trimmed' says whether any went.
inline std::string SalGitJournalKeepLast(const std::string& text, size_t maxLines, bool* trimmed)
{
    if (trimmed != nullptr)
        *trimmed = false;
    if (maxLines == 0)
    {
        if (trimmed != nullptr)
            *trimmed = !text.empty();
        return std::string();
    }
    size_t start = text.size();
    if (start > 0 && text[start - 1] == '\n')
        start--; // the last line's own end
    size_t count = 0;
    for (;;)
    {
        size_t nl = start == 0 ? std::string::npos : text.rfind('\n', start - 1);
        count++; // the line after 'nl' (or the first line)
        if (nl == std::string::npos)
            return text; // every line fits
        if (count == maxLines)
        {
            if (trimmed != nullptr)
                *trimmed = true;
            return text.substr(nl + 1);
        }
        start = nl;
    }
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
    // "snapshot=<ref>[:<tree>]" (a ref name never holds ':'; older lines have no tree)
    e->Snapshot = SalGitJournalUnescape(f[6].substr(9));
    size_t sc = e->Snapshot.find(':');
    if (sc != std::string::npos)
    {
        e->FilesAfter = e->Snapshot.substr(sc + 1);
        e->Snapshot.erase(sc);
    }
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

// --- pull and push (I3, FR-077 / FR-078 / FR-079) ---

enum CSalGitPullMode
{
    sgpmUnset = -1, // nothing configured: a fast-forward runs, diverged branches ask (Q049)
    sgpmMerge = 0,
    sgpmRebase = 1,
    sgpmFastForwardOnly = 2,
};

// the pull mode the repository's effective Git configuration asks for: 'rebase' = the value of
// pull.rebase, 'ff' = the value of pull.ff ("" = not set). Git's own reading: pull.rebase true /
// merges / interactive rebase, false merges; pull.ff=only refuses anything but a fast-forward;
// pull.ff set to true / false (without pull.rebase) is a merge. Anything else Git rejects itself.
inline CSalGitPullMode SalGitPullModeFromConfig(const std::string& rebaseIn, const std::string& ffIn)
{
    std::string rebase = SalGitLower(rebaseIn), ff = SalGitLower(ffIn);
    // pull.ff=only wins over pull.rebase for a pull without a flag: Git only fast-forwards
    // (measured on git 2.51.1, 451 research/pull-two-step.md §5.5 - the dialog said "Rebase")
    if (ff == "only")
        return sgpmFastForwardOnly;
    if (rebase == "true" || rebase == "yes" || rebase == "on" || rebase == "1" || rebase == "merges" ||
        rebase == "m" || rebase == "interactive" || rebase == "i")
        return sgpmRebase;
    if (ff == "only")
        return sgpmFastForwardOnly;
    if (!rebase.empty() || !ff.empty())
        return sgpmMerge;
    return sgpmUnset;
}

// Git's output (LC_ALL=C) of a `pull --ff-only` that failed because the branches diverged
inline bool SalGitPullDiverged(const std::string& out)
{
    return out.find("Not possible to fast-forward") != std::string::npos ||
           out.find("Diverging branches can't be fast-forwarded") != std::string::npos;
}

// Git's output (LC_ALL=C) of a push the remote refused because it has commits the local branch
// does not have (not an authentication or a hook refusal)
inline bool SalGitPushRejectedBehind(const std::string& out)
{
    if (out.find("[rejected]") == std::string::npos && out.find("! [remote rejected]") == std::string::npos &&
        out.find("Updates were rejected") == std::string::npos)
        return false;
    return out.find("non-fast-forward") != std::string::npos || out.find("(fetch first)") != std::string::npos ||
           out.find("tip of your current branch is behind") != std::string::npos;
}

// whether the rejected refs of a push include the local branch 'branch' (" ! [rejected]  main -> main"):
// a push that names nothing may send several branches (push.default=matching) and another one may be
// the rejected one (review 451 round 6); true when Git names no rejected ref at all (older forms).
// '*dst' (optional) = where Git pushed it, from the same line - the remote's branch, "refs/..." kept
// whole when it is no branch, "" when not named (review 451 round 7: remote.<r>.push and
// push.default=upstream can send it under another name than any rule here derives)
inline bool SalGitPushRejectedIncludes(const std::string& out, const std::string& branch, std::string* dst = nullptr)
{
    if (dst != nullptr)
        dst->clear();
    bool any = false;
    size_t p = 0;
    while ((p = out.find("! [rejected]", p)) != std::string::npos)
    {
        // Git's own status line only (" ! [rejected]" at a line's start): a remote hook's "remote:"
        // echo of such a line must not count (review 451 round 8)
        if (!(p == 1 || (p >= 2 && out[p - 2] == '\n')) || out[p - 1] != ' ')
        {
            p += 12;
            continue;
        }
        size_t e = out.find('\n', p);
        std::string line = out.substr(p + 12, e == std::string::npos ? std::string::npos : e - p - 12);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        size_t a = line.find_first_not_of(' ');
        size_t arrow = line.find(" -> ");
        if (a != std::string::npos && arrow != std::string::npos && arrow > a)
        {
            any = true;
            std::string src = line.substr(a, arrow - a);
            if (src == branch || src == "refs/heads/" + branch)
            {
                if (dst != nullptr)
                {
                    std::string d = line.substr(arrow + 4);
                    size_t sp = d.find(" (");
                    if (sp != std::string::npos)
                        d.erase(sp);
                    if (d.compare(0, 11, "refs/heads/") == 0)
                        d.erase(0, 11);
                    *dst = d;
                }
                return true;
            }
        }
        p += 12;
    }
    return !any;
}

// where a push that names nothing goes (review 451 rounds 5-6): '*remote' = %(push:remotename) (Git's
// pushRemote / pushDefault / the branch's remote), '*branch' = the branch there - %(push)'s under
// refs/remotes/<remote>/ when it is that remote's, else the local name (push.default=simple to a fork
// gives an empty %(push) though Git pushes the same name); false when Git names no remote
inline bool SalGitPushDest(const std::string& local, const std::string& push, const std::string& pushRemote,
                           std::string* remote, std::string* branch)
{
    remote->clear();
    branch->clear();
    if (pushRemote.empty() || pushRemote == ".")
        return false;
    *remote = pushRemote;
    std::string pre = "refs/remotes/" + pushRemote + "/";
    *branch = push.compare(0, pre.size(), pre) == 0 && push.size() > pre.size() ? push.substr(pre.size()) : local;
    return true;
}

// a conflicted file's two-letter status in words (V2-06): 0 both changed, 1 both added,
// 2 deleted by you, 3 deleted by them, 4 added by you, 5 added by them, 6 both deleted, -1 other;
// during a rebase Git's "us" is the branch being rebased onto - "you" are "them" there
inline int SalGitConflictWords(const std::string& xy, bool rebase)
{
    int w = xy == "UU" ? 0 : xy == "AA" ? 1
                         : xy == "DU"   ? 2
                         : xy == "UD"   ? 3
                         : xy == "AU"   ? 4
                         : xy == "UA"   ? 5
                         : xy == "DD"   ? 6
                                        : -1;
    if (rebase && w >= 2 && w <= 5)
        w ^= 1; // 2<->3, 4<->5
    return w;
}

// the line of a failed command's message that says why (visual review 449 V2-02): a push's
// "! [rejected] ... (reason)" first, then the first "fatal:" / "error:" line, then the first line
// that is not Git's "To <url>" / "From <url>" heading; Kind tells the window which explanation fits
enum CSalGitFailKind
{
    sgfLine,          // Text = the line (its "fatal: " / "error: " prefix removed)
    sgfPushStale,     // the lease saw another remote commit (stale info)
    sgfPushBehind,    // non-fast-forward / fetch first
    sgfRemoteRefused, // "! [remote rejected]": Text = the remote's reason
    sgfTagExists,     // 507: a tag the remote has for another object ("(already exists)"): Text = the tag
};
struct CSalGitFailure
{
    CSalGitFailKind Kind = sgfLine;
    std::string Text;
};
inline CSalGitFailure SalGitFailureHeadline(const std::string& msg)
{
    std::vector<std::string> lines;
    size_t p = 0;
    while (p <= msg.size())
    {
        size_t e = msg.find_first_of("\r\n", p);
        std::string l = msg.substr(p, e == std::string::npos ? std::string::npos : e - p);
        size_t a = l.find_first_not_of(" \t");
        size_t b = l.find_last_not_of(" \t");
        lines.push_back(a == std::string::npos ? std::string() : l.substr(a, b - a + 1));
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    CSalGitFailure r;
    // 507: a tag the remote has for another object - only when no other ref was rejected (a branch's
    // rejection leads: its headline and question); Git's hint says it is a tag
    bool tagHint = msg.find("the tag already exists in the remote") != std::string::npos;
    std::string tagExists;
    for (const std::string& l : lines)
    {
        bool remote = l.compare(0, 19, "! [remote rejected]") == 0;
        if (!remote && l.compare(0, 12, "! [rejected]") != 0)
            continue;
        size_t o = l.rfind('(');
        std::string why = o != std::string::npos && l.back() == ')' ? l.substr(o + 1, l.size() - o - 2) : std::string();
        if (!remote && why == "already exists" && tagHint)
        {
            size_t arrow = l.find(" -> ");
            size_t open = l.rfind(" (");
            if (tagExists.empty() && arrow != std::string::npos && open != std::string::npos && open > arrow + 4)
                tagExists = l.substr(arrow + 4, open - arrow - 4);
            if (!tagExists.empty())
                continue;
        }
        if (remote)
        {
            r.Kind = sgfRemoteRefused;
            r.Text = why;
        }
        else if (why == "stale info")
            r.Kind = sgfPushStale;
        else if (why == "non-fast-forward" || why == "fetch first")
            r.Kind = sgfPushBehind;
        else
            r.Text = l;
        return r;
    }
    if (!tagExists.empty())
    {
        r.Kind = sgfTagExists;
        r.Text = tagExists;
        return r;
    }
    for (const std::string& l : lines)
        if (l.compare(0, 7, "fatal: ") == 0 || l.compare(0, 7, "error: ") == 0)
        {
            r.Text = l.substr(7);
            return r;
        }
    for (const std::string& l : lines)
        if (!l.empty() && l.compare(0, 3, "To ") != 0 && l.compare(0, 5, "From ") != 0)
        {
            r.Text = l;
            return r;
        }
    return r;
}

// the --force-with-lease value bound to the remote commit the user saw ("" = the branch did not
// exist on the remote when the window last read it: the push must still create it)
inline std::string SalGitLeaseArg(const std::string& remoteBranch, const std::string& seenOid)
{
    return "--force-with-lease=refs/heads/" + remoteBranch + ":" + seenOid;
}

// --- 507: a push with the branch's tags (specs/507-push-tags-lightweight/contracts/push-tags.md) ---

// the room for the tag refspecs on a push's command line (CreateProcessW takes 32,767 characters; the
// program, the -c options, the remote and the branch stay well under the rest - research R4)
#define SALGIT_PUSH_TAG_ARGS_BUDGET 24000

enum CSalGitPushTagMode
{
    sgptNone,     // no local tag in the branch: nothing to add
    sgptExplicit, // Args = "refs/tags/<t>" for every chosen tag
    sgptExclude,  // Args = "refs/tags/*:refs/tags/*" and "^refs/tags/<o>" for every other local tag
    sgptTooMany,  // neither list fits: the push is refused (Count = the chosen tags)
};

struct CSalGitPushTagPlan
{
    CSalGitPushTagMode Mode = sgptNone;
    std::vector<std::string> Args;
    size_t Count = 0; // the chosen tags
};

// a line of `for-each-ref --format=%(refname) refs/tags/` that names one tag: "refs/tags/<name>" with
// a name a refspec cannot read as anything else (no whitespace, control character, ':', '^', '*',
// '?', '[', '\\'; not ending in '/') - Git never lists another, an odd line is dropped
inline bool SalGitIsTagRefLine(const std::string& l)
{
    if (l.size() <= 10 || l.compare(0, 10, "refs/tags/") != 0 || l.back() == '/')
        return false;
    for (size_t i = 10; i < l.size(); i++)
    {
        unsigned char c = (unsigned char)l[i];
        if (c <= ' ' || c == 0x7F || c == ':' || c == '^' || c == '*' || c == '?' || c == '[' || c == '\\')
            return false;
    }
    return true;
}

// what an argument costs on the command line, counted from above: its UTF-8 bytes (never fewer than
// its UTF-16 units), a separating space, and the quoting SalGitQuoteArg adds for a '"' (a tag name
// holds no space or tab: SalGitIsTagRefLine)
inline size_t SalGitPushTagArgCost(const std::string& a)
{
    size_t quotes = 0;
    for (char c : a)
        if (c == '"')
            quotes++;
    return a.size() + 1 + quotes + (quotes != 0 ? 2 : 0);
}

// the tag refspecs of a push of one branch: 'chosen' = the local tags in the branch
// (`for-each-ref --merged=refs/heads/<b>`), 'all' = every local tag; both as Git lists them
inline CSalGitPushTagPlan SalGitPushTagPlan(const std::vector<std::string>& all, const std::vector<std::string>& chosen,
                                            size_t budget = SALGIT_PUSH_TAG_ARGS_BUDGET)
{
    CSalGitPushTagPlan p;
    std::set<std::string> in;
    std::vector<std::string> pick;
    for (const std::string& l : chosen)
        if (SalGitIsTagRefLine(l) && in.insert(l).second)
            pick.push_back(l);
    p.Count = pick.size();
    if (pick.empty())
        return p;
    size_t cost = 0;
    for (const std::string& t : pick)
        cost += SalGitPushTagArgCost(t);
    if (cost <= budget)
    {
        p.Mode = sgptExplicit;
        p.Args = pick;
        return p;
    }
    // the exclusion form: every local tag but those chosen is excluded - a line of 'all' that is
    // not a plain tag line is excluded too (the glob would push it otherwise)
    std::vector<std::string> ex = {"refs/tags/*:refs/tags/*"};
    std::set<std::string> seen;
    for (const std::string& l : all)
        if (in.find(l) == in.end() && seen.insert(l).second)
        {
            if (!SalGitIsTagRefLine(l))
            {
                p.Mode = sgptTooMany; // (cannot be excluded safely: refuse rather than push it)
                return p;
            }
            ex.push_back("^" + l);
        }
    cost = 0;
    for (const std::string& a : ex)
        cost += SalGitPushTagArgCost(a);
    if (cost <= budget)
    {
        p.Mode = sgptExclude;
        p.Args = ex;
        return p;
    }
    p.Mode = sgptTooMany;
    return p;
}

// the tags a push created on the remote, from Git's own status lines (LC_ALL=C, stderr):
// " * [new tag]         <src> -> <dst>" at a line's start; <dst> as Git shows it ("v1.0"); a
// remote's "remote: ..." echo never counts
inline std::vector<std::string> SalGitPushNewTags(const std::string& out)
{
    std::vector<std::string> r;
    std::set<std::string> seen;
    size_t p = 0;
    while (p <= out.size())
    {
        size_t e = out.find_first_of("\r\n", p);
        std::string l = out.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (l.compare(0, 13, " * [new tag] ") == 0)
        {
            size_t arrow = l.find(" -> ", 13);
            if (arrow != std::string::npos && l.find_first_not_of(' ', 13) < arrow)
            {
                std::string dst = l.substr(arrow + 4);
                while (!dst.empty() && dst.back() == ' ')
                    dst.pop_back();
                if (!dst.empty() && seen.insert(dst).second)
                    r.push_back(dst);
            }
        }
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    return r;
}

// --- temporary copies and untrusted repositories (review:449) ---

// the file name of a temporary copy of a Git path: its last component (after '/' or '\', both
// separators on Windows), characters Windows forbids replaced by '_', trailing dots and spaces
// dropped, a reserved device name prefixed - a name from a commit never leaves its folder
inline std::string SalGitTempLeafName(const std::string& gitPath)
{
    size_t cut = gitPath.find_last_of("/\\");
    std::string n = cut == std::string::npos ? gitPath : gitPath.substr(cut + 1);
    for (char& c : n)
    {
        unsigned char u = (unsigned char)c;
        if (u < 0x20 || c == '<' || c == '>' || c == ':' || c == '"' || c == '|' || c == '?' || c == '*')
            c = '_';
    }
    while (!n.empty() && (n.back() == '.' || n.back() == ' '))
        n.pop_back();
    if (n.empty())
        return "file";
    std::string stem = SalGitLower(n.substr(0, n.find('.')));
    while (!stem.empty() && stem.back() == ' ')
        stem.pop_back();
    bool reserved = stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" || stem == "conin$" || stem == "conout$";
    bool comLpt = stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0;
    if (comLpt && stem.size() == 4 && stem[3] >= '0' && stem[3] <= '9')
        reserved = true;
    if (comLpt && stem.size() == 5 && (unsigned char)stem[3] == 0xC2 &&
        ((unsigned char)stem[4] == 0xB9 || (unsigned char)stem[4] == 0xB2 || (unsigned char)stem[4] == 0xB3))
        reserved = true; // COM¹, LPT² ...
    if (reserved)
        n = "_" + n;
    return n;
}

// review round 4 of the Git Client (D-F6): a path Git listed (UTF-8, '/' or '\') names something
// inside the work tree - not empty, not rooted, no drive or stream (':'), no "." or ".." component.
// A hostile commit can hold a tree entry ".." (git mktree); its file list then shows "../x".
inline bool SalGitIsContainedRelPath(const std::string& rel)
{
    if (rel.empty() || rel[0] == '/' || rel[0] == '\\' || rel.find(':') != std::string::npos)
        return false;
    size_t s = 0;
    while (s <= rel.size())
    {
        size_t e = rel.find_first_of("/\\", s);
        if (e == std::string::npos)
            e = rel.size();
        std::string c = rel.substr(s, e - s);
        if (c == "." || c == "..")
            return false;
        s = e + 1;
    }
    return true;
}

// review round 4 of the Git Client (D-F1): whether the configuration includes other files - an
// include may come into force after the scan (includeIf onbranch / hasconfig, a target a checkout
// brings), so such a repository opened safely is scanned again before each command batch
inline bool SalGitFindingsInclude(const std::vector<CSalGitTrustFinding>& f)
{
    for (const CSalGitTrustFinding& x : f)
    {
        std::string k = SalGitLower(x.Key);
        if (k == "include.path" || (k.compare(0, 10, "includeif.") == 0 && SalGitEndsWith(k, ".path")))
            return true;
    }
    return false;
}

// the "-c" values that keep an untrusted repository's programs from running (Open Safely): each
// finding's key set empty (an empty filter, textconv or helper runs nothing), a filter also made
// not required; hooks stay off by core.hooksPath=NUL, includes are already expanded into findings
inline std::vector<std::string> SalGitNeutralizeArgs(const std::vector<CSalGitTrustFinding>& f)
{
    std::vector<std::string> r;
    auto add = [&r](const std::string& v)
    {
        for (const std::string& e : r)
            if (e == v)
                return;
        r.push_back(v);
    };
    for (const CSalGitTrustFinding& x : f)
    {
        std::string k = SalGitLower(x.Key);
        // 455 (review, S1 edge): a configuration the scan could not read (an unresolved submodule,
        // a link, a cap) cannot be neutralized by its keys: a diff never enters a submodule's work
        // tree (Git would run its programs there); the status read passes --ignore-submodules=dirty
        if (k.compare(0, 5, "scan:") == 0)
            add("diff.ignoreSubmodules=dirty");
        if (k.compare(0, 5, "hook:") == 0 || k.compare(0, 5, "scan:") == 0 || k == "core.hookspath" || k == "include.path" ||
            (k.compare(0, 10, "includeif.") == 0 && SalGitEndsWith(k, ".path")))
            continue;
        // 457 (F1): a transport key stays (a public fetch still works), but no credential helper of
        // any level answers - an empty credential.helper on the command line, read last, empties
        // Git's list of helpers
        if (SalGitIsTransportKey(x.Key))
        {
            add("credential.helper=");
            if (k.compare(0, 4, "url.") != 0)
                continue;
        }
        // 455 (S2): a transport permission is withdrawn, never emptied (an empty value is not
        // "never"); a URL rewrite is left alone - protocol.ext.allow=never stops its transport
        if (k.compare(0, 9, "protocol.") == 0)
        {
            if (SalGitEndsWith(k, ".allow"))
                add(x.Key + "=never");
            continue;
        }
        if (k.compare(0, 4, "url.") == 0 || (k.compare(0, 7, "remote.") == 0 && (SalGitEndsWith(k, ".url") || SalGitEndsWith(k, ".pushurl"))))
            continue;
        if (k.compare(0, 10, "submodule.") == 0 && SalGitEndsWith(k, ".update"))
        {
            add(x.Key + "=none"); // (Git refuses an empty update mode)
            continue;
        }
        add(x.Key + "=");
        if (k.compare(0, 7, "filter.") == 0)
        {
            size_t dot = x.Key.rfind('.');
            add(x.Key.substr(0, dot) + ".required=false");
        }
    }
    return r;
}
//*****************************************************************************
//
// feature 455 (the Git Client audit): pure decisions of the fixes
//

// D3: the untracked paths a reset to a commit with 'targetPaths' (ls-tree -r --name-only)
// throws away: the same path, a path inside one the target has as a file (Git deletes the
// folder), and a path the target has as a folder (Git deletes the file). Git compares names
// case-insensitively on Windows (core.ignoreCase): ASCII case is folded here too.
inline std::vector<std::string> SalGitResetLostUntracked(const std::vector<std::string>& untracked,
                                                         const std::vector<std::string>& targetPaths)
{
    std::set<std::string> files, dirs;
    for (const std::string& t : targetPaths)
    {
        if (t.empty())
            continue;
        std::string l = SalGitLower(t);
        files.insert(l);
        for (size_t s = l.find('/'); s != std::string::npos; s = l.find('/', s + 1))
            dirs.insert(l.substr(0, s));
    }
    std::vector<std::string> r;
    for (const std::string& u : untracked)
    {
        if (u.empty())
            continue;
        std::string l = SalGitLower(u);
        bool lost = files.count(l) != 0 || dirs.count(l) != 0;
        for (size_t s = l.find('/'); !lost && s != std::string::npos; s = l.find('/', s + 1))
            lost = files.count(l.substr(0, s)) != 0;
        if (lost)
            r.push_back(u);
    }
    return r;
}

// D9: the index part of an undo (the trees before and after the operation) runs only when both
// were recorded - write-tree fails on a locked index (D9) and on an unmerged one (any operation
// during a conflict). An undo that is only its index part (stage, unstage, stop tracking) is not
// offered without them; one that also brings files back from its snapshot (discard, remove,
// resolve) is, when it has a snapshot; a reset always is (its ref part; the index part skipped)
inline bool SalGitOpTouchesIndex(const std::string& op)
{
    return op == "stage" || op == "unstage" || op == "stop-tracking" || op == "discard" || op == "remove" || op == "resolve" ||
           op == "reset";
}

inline bool SalGitUndoIndexPart(const std::string& indexBefore, const std::string& indexAfter)
{
    return !indexBefore.empty() && !indexAfter.empty();
}

inline bool SalGitUndoIndexGate(const std::string& op, const std::string& indexBefore, const std::string& indexAfter, bool hasSnapshot)
{
    if (!SalGitOpTouchesIndex(op) || op == "reset")
        return true;
    if (op == "discard" || op == "remove" || op == "resolve")
        return hasSnapshot || SalGitUndoIndexPart(indexBefore, indexAfter);
    return SalGitUndoIndexPart(indexBefore, indexAfter); // stage, unstage, stop-tracking
}

// T3: the rows to select again after a list was rebuilt: the new indices of the old rows' keys
// (a key no longer listed is dropped), in the new order
inline std::vector<int> SalGitRestoreSelection(const std::vector<std::string>& oldSelectedKeys, const std::vector<std::string>& newKeys)
{
    std::set<std::string> want(oldSelectedKeys.begin(), oldSelectedKeys.end());
    std::vector<int> r;
    for (int i = 0; i < (int)newKeys.size(); i++)
        if (want.count(newKeys[i]) != 0)
            r.push_back(i);
    return r;
}

// P1: merge tools Git starts in a console (the Git Client has none to show): their names as
// `git mergetool --tool-help` lists them; a custom tool (mergetool.<name>.cmd) is never refused
inline bool SalGitTerminalMergeTool(const std::string& nameIn)
{
    std::string n = SalGitLower(nameIn);
    while (!n.empty() && (n.back() == ' ' || n.back() == '\t'))
        n.pop_back();
    size_t i = 0;
    while (i < n.size() && (n[i] == ' ' || n[i] == '\t'))
        i++;
    n = n.substr(i);
    static const char* terminal[] = {"vimdiff", "vimdiff1", "vimdiff2", "vimdiff3", "nvimdiff", "nvimdiff1",
                                     "nvimdiff2", "nvimdiff3", "emerge", "vim", "nvim", "vi"};
    for (const char* t : terminal)
        if (n == t)
            return true;
    return false;
}

// 458 review round 4 (V3-3): a temporary file Git's mergetool writes next to the conflicted file 'merged'
// (its name, the last part of the path): "<stem>_<KIND>_<pid><ext>" with KIND one of BASE, LOCAL, REMOTE,
// BACKUP, <pid> decimal digits, and <ext> the conflicted name's last '.' and what follows ("" without a dot;
// git-mergetool: ext=.${MERGED##*.}, BASE=${MERGED%"$ext"}). Compared exactly - Git writes the names from
// the path it got. 'kind': the KIND found
inline bool SalGitMergeToolTemp(const std::string& merged, const std::string& name, std::string* kind = nullptr)
{
    if (merged.empty() || merged.find_first_of("/\\") != std::string::npos)
        return false;
    size_t dot = merged.rfind('.');
    std::string stem = dot == std::string::npos ? merged : merged.substr(0, dot);
    std::string ext = dot == std::string::npos ? std::string() : merged.substr(dot);
    if (name.size() <= stem.size() + ext.size() || name.compare(0, stem.size(), stem) != 0 ||
        name.compare(name.size() - ext.size(), ext.size(), ext) != 0)
        return false;
    std::string mid = name.substr(stem.size(), name.size() - stem.size() - ext.size()); // "_<KIND>_<pid>"
    static const char* kinds[] = {"BASE", "LOCAL", "REMOTE", "BACKUP"};
    for (const char* k : kinds)
    {
        std::string head = std::string("_") + k + "_";
        if (mid.size() > head.size() && mid.compare(0, head.size(), head) == 0 &&
            mid.find_first_not_of("0123456789", head.size()) == std::string::npos)
        {
            if (kind != nullptr)
                *kind = k;
            return true;
        }
    }
    return false;
}

// 458 review round 4 (V3-3): what a run the user cancelled left (the outcome line of the progress window):
// a push that started may have landed; a merge tool that was stopped leaves its files in conflict; refs that
// moved were partly updated; the local changes put aside came back; else - the refs read before and after -
// nothing was changed. 'refsKnown': the refs were read before and after the run
enum CSalGitCancelOutcome
{
    sgcoNone,
    sgcoPushMaybe,
    sgcoToolStopped,
    sgcoPartial,
    sgcoRestored,
    sgcoNoChange,
};
inline CSalGitCancelOutcome SalGitCancelOutcome(bool pushStarted, bool toolStopped, bool refsKnown, bool refsChanged, bool restored)
{
    if (pushStarted)
        return sgcoPushMaybe;
    if (toolStopped)
        return sgcoToolStopped;
    if (refsKnown && refsChanged)
        return sgcoPartial;
    if (restored)
        return sgcoRestored;
    return refsKnown ? sgcoNoChange : sgcoNone;
}

// G1: the operation a sequencer queue (.git/sequencer/todo) continues: 'p' cherry-pick, 'r'
// revert, 0 = no queue (empty, or only comments); the first command decides
inline char SalGitSequencerKind(const std::string& todo)
{
    size_t p = 0;
    while (p < todo.size())
    {
        size_t e = todo.find('\n', p);
        std::string line = todo.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? todo.size() : e + 1;
        size_t i = 0;
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
            i++;
        if (i >= line.size() || line[i] == '#' || line[i] == '\r')
            continue;
        size_t w = line.find_first_of(" \t\r", i);
        std::string cmd = line.substr(i, w == std::string::npos ? std::string::npos : w - i);
        if (cmd == "pick" || cmd == "p")
            return 'p';
        if (cmd == "revert")
            return 'r';
        return 0;
    }
    return 0;
}

// G7: the branch on the remote that the remote-tracking ref 'tracking' ("refs/remotes/o/x")
// mirrors, through the remote's fetch refspecs ("+refs/heads/*:refs/remotes/o/*", an exact
// "refs/heads/a:refs/remotes/o/b"); FALSE when no refspec or more than one source matches
inline bool SalGitRemoteBranchFromTracking(const std::string& tracking, const std::vector<std::string>& fetchRefspecs,
                                           std::string* remoteRef)
{
    std::set<std::string> found;
    for (std::string spec : fetchRefspecs)
    {
        if (!spec.empty() && spec[0] == '+')
            spec.erase(0, 1);
        if (!spec.empty() && spec[0] == '^')
            continue; // a negative refspec maps nothing
        size_t colon = spec.find(':');
        if (colon == std::string::npos)
            continue;
        std::string src = spec.substr(0, colon), dst = spec.substr(colon + 1);
        size_t ss = src.find('*'), ds = dst.find('*');
        if (ss == std::string::npos && ds == std::string::npos)
        {
            if (dst == tracking)
                found.insert(src);
            continue;
        }
        if (ss == std::string::npos || ds == std::string::npos || src.find('*', ss + 1) != std::string::npos ||
            dst.find('*', ds + 1) != std::string::npos)
            continue;
        std::string dPre = dst.substr(0, ds), dSuf = dst.substr(ds + 1);
        if (tracking.size() < dPre.size() + dSuf.size() || tracking.compare(0, dPre.size(), dPre) != 0 ||
            tracking.compare(tracking.size() - dSuf.size(), dSuf.size(), dSuf) != 0)
            continue;
        std::string mid = tracking.substr(dPre.size(), tracking.size() - dPre.size() - dSuf.size());
        if (mid.empty())
            continue;
        found.insert(src.substr(0, ss) + mid + src.substr(ss + 1));
    }
    if (found.size() != 1)
        return false;
    *remoteRef = *found.begin();
    return true;
}

// G8 (review of the 449 regression probe I4): text typed in the Checkout dialog that is no row
// of its list (the list was read before a refresh) may still name a ref: the full names to look
// for, in the order `git switch` / `git checkout` take a name - a local branch, a remote-tracking
// branch, a tag. Only after none exists is the text a commit (detached). Empty for text that
// cannot be a ref name's tail (a revision expression such as "HEAD~2" or "a^", a leading '-').
inline std::vector<std::string> SalGitTypedRefCandidates(const std::string& typed)
{
    std::vector<std::string> out;
    if (typed.empty() || typed[0] == '-' || typed.find_first_of("~^:?*[\\ ") != std::string::npos ||
        typed.find("..") != std::string::npos || typed.find("@{") != std::string::npos || typed.compare(0, 5, "refs/") == 0)
        return out;
    out.push_back("refs/heads/" + typed);
    out.push_back("refs/remotes/" + typed);
    out.push_back("refs/tags/" + typed);
    return out;
}

// H1: the top level of the work tree in the spelling a folder was opened from (a mapped drive,
// SUBST, a junction): the folder minus Git's `rev-parse --show-prefix` ("sub/dir/"); "" when the
// folder does not end with the prefix
inline std::wstring SalGitPanelTop(const std::wstring& openedFrom, const std::wstring& prefixW)
{
    std::wstring f = openedFrom;
    while (f.size() > 3 && (f.back() == L'\\' || f.back() == L'/'))
        f.pop_back();
    std::wstring p = prefixW;
    for (wchar_t& c : p)
        if (c == L'/')
            c = L'\\';
    while (!p.empty() && p.back() == L'\\')
        p.pop_back();
    if (p.empty())
        return f;
    // whole components from the end, compared ordinally ignoring case (the file system's rule)
    if (f.size() < p.size() + 1 || f[f.size() - p.size() - 1] != L'\\')
        return std::wstring();
    if (CompareStringOrdinal(f.c_str() + f.size() - p.size(), (int)p.size(), p.c_str(), (int)p.size(), TRUE) != CSTR_EQUAL)
        return std::wstring();
    std::wstring top = f.substr(0, f.size() - p.size() - 1);
    if (top.size() == 2 && top[1] == L':')
        top += L'\\';
    return top;
}

// H2: 'value' is among the values of a multi-valued setting (safe.directory) already; Git
// compares safe.directory values as text - slashes and ASCII case are folded here, so the same
// folder is never added twice
inline bool SalGitHasPathValue(const std::vector<std::string>& values, const std::string& value)
{
    auto norm = [](std::string s)
    {
        for (char& c : s)
            if (c == '\\')
                c = '/';
        while (s.size() > 1 && s.back() == '/')
            s.pop_back();
        return SalGitLower(s);
    };
    std::string v = norm(value);
    for (const std::string& x : values)
        if (norm(x) == v)
            return true;
    return false;
}

// H3: the folder name of one temporary copy request: unique per process and request
inline std::wstring SalGitTempFolderName(const std::wstring& tag, unsigned long pid, unsigned long counter)
{
    wchar_t buf[64];
    swprintf(buf, 64, L"-%lu-%lu", pid, counter);
    return tag + buf;
}

// H5: two recent entries are the same repository when their identities match or their paths are
// the same name (the file system's rule) - one entry per path, also with another identity
inline bool SalGitRecentSame(const std::string& idA, const std::wstring& pathA, const std::string& idB, const std::wstring& pathB)
{
    if (!idA.empty() && idA == idB)
        return true;
    return !pathA.empty() && pathA.size() == pathB.size() &&
           CompareStringOrdinal(pathA.c_str(), (int)pathA.size(), pathB.c_str(), (int)pathB.size(), TRUE) == CSTR_EQUAL;
}

// H5: indices of the entries to keep - the first (most recent) of each repository
inline std::vector<int> SalGitDedupeRecent(const std::vector<std::pair<std::string, std::wstring>>& list)
{
    std::vector<int> keep;
    for (int i = 0; i < (int)list.size(); i++)
    {
        bool dup = false;
        for (int k : keep)
            if (SalGitRecentSame(list[k].first, list[k].second, list[i].first, list[i].second))
            {
                dup = true;
                break;
            }
        if (!dup)
            keep.push_back(i);
    }
    return keep;
}

// S6: Git LFS has no end-of-options marker: a file name that starts with '-' is refused
inline bool SalGitLfsNameOk(const std::string& name) { return !name.empty() && name[0] != '-'; }

// O3, O6 (and 449's fixed set): the "-c" values every command gets, whatever the user's
// configuration says - output Git writes and the plug-in reads back has one shape
inline std::vector<std::string> SalGitGlobalConfigArgs()
{
    return {"color.ui=false",
            "core.quotePath=false",
            "log.showSignature=false",
            "diff.noprefix=false",
            "diff.mnemonicPrefix=false",
            "diff.srcPrefix=a/", // 455 O6: a user's prefix would misplace a partial patch
            "diff.dstPrefix=b/",
            "core.pager=cat",
            "advice.detachedHead=false",
            "gc.autoDetach=false",
            "i18n.commitEncoding=UTF-8",     // 455 O3: commit messages written as UTF-8 ...
            "i18n.logOutputEncoding=UTF-8"}; // ... and read back as UTF-8
}

// 458 review round 8: an inherited variable of ssh's askpass protocol a run of the Git Client never passes on
// ('name' as the environment block holds it, any case). ssh itself sets SSH_ASKPASS_PROMPT for its askpass
// ("none" for a notice - a FIDO key's "Confirm user presence" -, "confirm" for a confirmation) and leaves an
// inherited one as it is for every other question: one set in the user's environment reached the askpass on
// a password question too, and the askpass took it for a notice - it ended no ssh when its channel could
// not be reached (SalGitAskpassEndsSshUnreached), ssh sent empty passwords. The other variables of the
// protocol are decided by GcEnvironment itself (SSH_ASKPASS and SSH_ASKPASS_REQUIRE - set to "force" by the
// run -, GIT_ASKPASS); DISPLAY stays (with SSH_ASKPASS_REQUIRE=force ssh does not look at it, the askpass
// never reads it, and X11 forwarding is the user's). The merge tool's run ('toolRun') keeps the user's
// environment as it is: it gets no askpass of the Git Client (only the user's own)
inline bool SalGitEnvSshHintDropped(const std::string& name, bool toolRun)
{
    return !toolRun && SalGitLower(name) == "ssh_askpass_prompt";
}

inline bool SalGitRunSweepsUntracked(const std::vector<std::string>& args); // below

// 545: a listing of only the files whose name, or a folder above them, ends with a dot or a space ('*' takes '/'
// too): the whole index, or every file of a long history, is not read
inline std::vector<std::string> SalGitAlteredOnly(std::vector<std::string> args)
{
    args.insert(args.end(), {"--", "*.", "* ", "*./*", "* /*"});
    return args;
}

// such files in the index, each with its mark (-v: SalGitAlteredEntries)
inline std::vector<std::string> SalGitAlteredTrackedArgs()
{
    return SalGitAlteredOnly({"ls-files", "-v", "-z", "--cached", "--stage"});
}

// such files the commits touch, each merge against every parent: of the range 'range', or with an empty
// one of exactly the commits given on stdin
inline std::vector<std::string> SalGitAlteredTouchedArgs(const std::string& range)
{
    std::vector<std::string> a = {"log", "--format=", "--name-only", "-z", "-m", "--full-history", "--no-renames"};
    if (range.empty())
        a.insert(a.end(), {"--no-walk", "--ignore-missing", "--stdin"});
    else
        a.push_back(range);
    return SalGitAlteredOnly(a);
}

// 510 (found on the way): every run of the Git Client passes Git's global option --literal-pathspecs, and Git
// hands it on to git-lfs as GIT_LITERAL_PATHSPECS=1 - `git lfs checkout` (and `git lfs pull`) without a path
// then match their default "every file" filter literally and put no file into the working tree (exit 0, no
// output; measured with git-lfs 3.7.1): the Git Client's Checkout LFS Files and the checkout step of Pull
// LFS Content did nothing. These two commands run without the option when they name no path (the Git
// Client's own form) - they take no name of the user's, so the literal reading protects nothing there;
// every other command keeps it
inline bool SalGitLiteralPathspecsFor(const std::vector<std::string>& args)
{
    if (!args.empty() && (args[0] == "ls-files" || args[0] == "log")) // 545: the listings that ask by patterns
        return args.size() < 6 || SalGitAlteredOnly(std::vector<std::string>(args.begin(), args.end() - 5)) != args;
    // 545: a stash that takes untracked files removes them with `git clean ... :/`; read literally that is a file
    // ':/' and nothing was removed - the files were in the stash and stayed in the work tree, too (measured)
    if (!args.empty() && args[0] == "stash" && std::find(args.begin(), args.end(), "--") == args.end())
        return !SalGitRunSweepsUntracked(args);
    return !(args.size() == 2 && args[0] == "lfs" && (args[1] == "checkout" || args[1] == "pull"));
}

// ---------------------------------------------------------------------------
// 545: Git gets names, never the \\?\ form of a path, and opens them as Windows reads them: `git clean -f --
// twin.` deletes "twin", `git add twin.` with core.protectNTFS switched off stores its content, a run in the
// folder "rep." works in "rep" (measured, specs/545-plugin-exact-names/fix-log.md). A run that would do so is
// not started.

// a name Git listed (UTF-8, '/' or '\' between the components, a '/' at the end = a folder) has a component
// Windows reads as another name or as a device; "." and ".." are steps, not names
inline bool SalGitNameAltered(const std::string& rel)
{
    size_t s = 0;
    while (s < rel.size())
    {
        size_t e = rel.find_first_of("/\\", s);
        if (e == std::string::npos)
            e = rel.size();
        size_t n = e - s;
        bool step = (n == 1 && rel[s] == '.') || (n == 2 && rel[s] == '.' && rel[s + 1] == '.');
        if (!step && SalComponentWin32Alters(rel.data() + s, rel.data() + e))
            return true;
        s = e + 1;
    }
    return false;
}

// the first such name in a NUL-separated listing of Git (ls-files -z), "" = none
inline std::string SalGitFirstAltered(const std::string& listZ)
{
    size_t s = 0;
    while (s < listZ.size())
    {
        size_t e = listZ.find('\0', s);
        if (e == std::string::npos)
            e = listZ.size();
        std::string name = listZ.substr(s, e - s);
        if (SalGitNameAltered(name))
            return name;
        s = e + 1;
    }
    return std::string();
}

// the run takes every untracked file of the work tree by itself (Git lists and opens the names): it is started
// only when no untracked file has such a name
inline bool SalGitRunSweepsUntracked(const std::vector<std::string>& args)
{
    if (args.empty())
        return false;
    auto has = [&args](const char* a, const char* b)
    {
        for (size_t i = 1; i < args.size() && args[i] != "--"; i++)
            if (args[i] == a || args[i] == b)
                return true;
        return false;
    };
    if (args[0] == "add")
        return has("-A", "--all");
    if (args[0] == "stash")
        return has("-u", "--include-untracked") || has("-a", "--all");
    return args[0] == "clean";
}

// the run reads or writes the files of the index in the work tree by itself. A 'twin.' in the index (from a
// commit made elsewhere, or with core.protectNTFS switched off) is the neighbour 'twin' for Git: with
// core.protectNTFS=false stage all stores the content of 'twin' under it and a reset --hard writes over 'twin';
// with the default Git fails, or drops 'twin.' from the index although it is there (measured)
inline bool SalGitRunSweepsTracked(const std::vector<std::string>& args)
{
    if (args.empty())
        return false;
    auto has = [&args](std::initializer_list<const char*> what)
    {
        for (size_t i = 1; i < args.size() && args[i] != "--"; i++)
            for (const char* w : what)
                if (args[i] == w)
                    return true;
        return false;
    };
    if (args[0] == "add")
        return has({"-A", "--all", "-u", "--update"});
    if (args[0] == "commit")
        return has({"-a", "--all"});
    if (args[0] == "stash")
        return args.size() == 1 || args[1] == "push" || args[1] == "save" || args[1].compare(0, 1, "-") == 0;
    if (args[0] == "reset")
        return has({"--hard", "--keep", "--merge"});
    if (args[0] == "checkout" || args[0] == "switch")
        return has({"-f", "--force", "--discard-changes"});
    // --autostash is a stash and a reset --hard before the command. Measured: also with the default of
    // core.protectNTFS a merge then ends with an error and leaves the changes of every file in no stash
    if (args[0] == "merge" || args[0] == "rebase" || args[0] == "pull")
        return has({"--autostash"});
    // Git LFS writes the content of such a name into its neighbour, whatever core.protectNTFS says (measured)
    if (args[0] == "lfs")
        return args.size() > 1 && (args[1] == "checkout" || args[1] == "pull");
    return false;
}

// the settings that make the run put the changes aside as --autostash does (one of them "true" is enough)
inline std::vector<std::string> SalGitAutostashSettings(const std::vector<std::string>& args)
{
    if (args.empty() || (args[0] != "merge" && args[0] != "rebase" && args[0] != "pull"))
        return {};
    for (const std::string& a : args)
        if (a == "--autostash" || a == "--no-autostash" || a == "--abort" || a == "--continue" || a == "--skip" || a == "--quit")
            return {};
    if (args[0] == "pull")
        return {"rebase.autoStash", "merge.autoStash"};
    return {args[0] + ".autoStash"};
}

// the command of a run and its arguments, without Git's own options before it (-c <name>=<value>)
inline std::vector<std::string> SalGitCommandArgs(const std::vector<std::string>& args)
{
    size_t i = 0;
    while (i + 1 < args.size() && args[i] == "-c")
        i += 2;
    return std::vector<std::string>(args.begin() + i, args.end());
}

// the run may bring submodules to another state, too (when submodule.recurse is set). Measured: merge and rebase
// do not. Git keeps to core.protectNTFS there by the submodule's own configuration, or by "-c" of the run
inline bool SalGitMayEnterSubmodules(const std::vector<std::string>& args)
{
    if (args.empty() || (args[0] != "switch" && args[0] != "checkout" && args[0] != "reset" && args[0] != "pull"))
        return false;
    for (const std::string& a : args)
        if (a == "--no-recurse-submodules" || a == "--soft" || a == "--mixed" || a == "--")
            return false;
    return true;
}

// The run brings the work tree to another state (switch, merge, rebase, reset, a stash that comes back ...). With
// core.protectNTFS switched off Git then removes or overwrites 'twin' for a 'twin.' that goes, changes or comes
// (measured; with the default Git itself leaves 'twin' alone).
struct CSalGitMove
{
    bool Moves = false;   // it does
    bool AnyName = false; // where it goes is not known here: every such name of the index counts
    bool Resume = false;  // it goes on with, or gives up, what Git keeps in its state files (SalGitTodoCommits)
    // the states to compare, "from" -> "to"; an empty "from" is the index. A name that differs is touched
    std::vector<std::pair<std::string, std::string>> Pairs;
    // ranges of commits done again one after another: every name they touch counts, also one that comes and goes
    std::vector<std::string> Replays;
};

inline CSalGitMove SalGitMoveOf(const std::vector<std::string>& args)
{
    CSalGitMove m;
    if (args.empty())
        return m;
    const std::string& cmd = args[0];
    std::vector<std::string> revs; // the arguments that are no options
    std::string onto, parent;      // --onto; the parent of a merge a cherry-pick or a revert goes by (-m)
    bool options = true, paths = false, onlyIndex = false, resume = false;
    for (size_t i = 1; i < args.size(); i++)
    {
        const std::string& a = args[i];
        if (options && a == "--end-of-options")
            options = false;
        else if (a == "--")
        {
            paths = true; // files are named: SalGitAlteredNameOf judges them
            break;
        }
        else if (options && !a.empty() && a[0] == '-')
        {
            if (a == "--abort" || a == "--skip" || a == "--continue")
                resume = true;
            else if (a == "--quit" || a == "--soft" || a == "--mixed")
                onlyIndex = true;
            else if (a.compare(0, 21, "--pathspec-from-file=") == 0)
                paths = true;
            else if (a == "--onto")
            {
                if (++i < args.size())
                    onto = args[i];
            }
            else if ((a == "-m" || a == "--mainline") && (cmd == "cherry-pick" || cmd == "revert"))
            {
                if (++i < args.size())
                    parent = args[i];
            }
            else if (a == "-c" || a == "-C" || a == "-b" || a == "-B" || a == "-X" || a == "-s" ||
                     (a == "-m" && cmd != "checkout" && cmd != "switch" && cmd != "rebase"))
                i++; // (its value: the name of a new branch, a message)
        }
        else
            revs.push_back(a);
    }
    if (onlyIndex)
        return m;
    if (cmd == "switch" || cmd == "checkout")
    {
        if (paths)
            return m;
        for (const std::string& r : revs)
        {
            m.Pairs.push_back({"", "refs/heads/" + r}); // (a branch wins over a tag of the same name)
            m.Pairs.push_back({"", r});
        }
        m.Moves = !m.Pairs.empty(); // (only a new branch: nothing moves)
    }
    else if (cmd == "reset")
    {
        m.Moves = false;
        for (const std::string& a : args)
            m.Moves = m.Moves || a == "--hard" || a == "--keep" || a == "--merge";
        if (m.Moves)
            m.Pairs.push_back({"", revs.empty() ? "HEAD" : revs[0]});
    }
    else if (cmd == "merge")
    {
        m.Moves = true;
        for (const std::string& r : revs)
            m.Pairs.push_back({"", r});
        m.AnyName = resume || m.Pairs.empty();
    }
    else if (cmd == "rebase") // [--onto <onto>] <upstream> [<branch>]
    {
        m.Moves = true;
        if (!onto.empty())
            m.Pairs.push_back({"", onto});
        for (size_t i = onto.empty() ? 0 : 1; i < revs.size(); i++)
            m.Pairs.push_back({"", revs[i]});
        if (!revs.empty())
            m.Replays.push_back(revs[0] + ".." + (revs.size() > 1 ? revs[1] : "HEAD"));
        m.AnyName = resume || revs.empty();
    }
    else if (cmd == "pull") // (the caller fetches first and looks at what came)
    {
        m.Moves = true;
        m.Pairs.push_back({"", "FETCH_HEAD"});
        m.Replays.push_back("FETCH_HEAD..HEAD"); // (it may rebase)
    }
    else if (cmd == "commit") // (the end of a merge brings back what its --autostash put aside)
    {
        m.Moves = true;
        m.Pairs.push_back({"MERGE_AUTOSTASH^", "MERGE_AUTOSTASH"});
    }
    else if (cmd == "cherry-pick" || cmd == "revert")
    {
        m.Moves = true;
        for (const std::string& r : revs)
            if (r.find("..") != std::string::npos)
                m.Replays.push_back(r);
            else
                m.Pairs.push_back({r + "^" + parent, r});
        m.AnyName = resume || revs.empty() || !m.Replays.empty(); // (a range: renames are not looked for in it)
    }
    else if (cmd == "stash" && args.size() > 1 && (args[1] == "pop" || args[1] == "apply" || args[1] == "branch"))
    {
        m.Moves = true;
        std::string r = revs.size() > 1 ? revs.back() : "stash@{0}"; // (revs[0] = pop, apply)
        m.Pairs.push_back({r + "^", r});
        if (args[1] == "branch")
            m.Pairs.push_back({"", r + "^"});
    }
    if (resume && m.Moves)
    {
        m.Resume = true;
        m.Pairs.push_back({"", "HEAD"}); // (--abort of a merge, --skip)
        m.Pairs.push_back({"MERGE_AUTOSTASH^", "MERGE_AUTOSTASH"});
    }
    return m;
}

// the files a change ("from" -> "to") modifies or removes (a new one follows only the rename of its folder: the caller
// switches that off, merge.directoryRenames)
inline std::vector<std::string> SalGitChangedFilesArgs(const std::string& from, const std::string& to)
{
    return {"diff-tree", "-r", "-z", "--no-renames", "--name-only", "--diff-filter=MDT", from, to};
}

// Git follows renames: a change of 'a.txt' is written into 'twin.' when the current branch renamed it. TRUE = one
// of the files (NUL-separated) is not in the index, so the change may go to a name that is not seen
inline bool SalGitChangeMayFollowRename(const std::string& changedZ, const std::string& indexZ)
{
    std::set<std::string> have;
    for (int pass = 0; pass < 2; pass++)
    {
        const std::string& z = pass == 0 ? indexZ : changedZ;
        size_t s = 0;
        while (s < z.size())
        {
            size_t e = z.find('\0', s);
            if (e == std::string::npos)
                e = z.size();
            std::string n = z.substr(s, e - s);
            if (pass == 0)
                have.insert(n);
            else if (!n.empty() && have.count(n) == 0)
                return true;
            s = e + 1;
        }
    }
    return false;
}

// a commit's full or shortened id
inline bool SalGitIsCommitId(const std::string& s)
{
    return s.size() >= 4 && s.size() <= 64 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
}

// the commits still to come in a queue of Git (rebase-merge/git-rebase-todo, sequencer/todo), one per line:
// "pick <id> <subject>", "fixup -C <id>", "merge -C <id> <label>"
inline std::string SalGitTodoCommits(const std::string& todo)
{
    std::string res;
    size_t s = 0;
    while (s < todo.size())
    {
        size_t e = todo.find('\n', s);
        if (e == std::string::npos)
            e = todo.size();
        std::vector<std::string> w; // the first three words
        size_t b = s;
        while (b < e && w.size() < 3)
        {
            size_t t = todo.find_first_of(" \t\r", b);
            if (t == std::string::npos || t > e)
                t = e;
            if (t > b)
                w.push_back(todo.substr(b, t - b));
            b = t + 1;
        }
        s = e + 1;
        if (w.size() < 2 || w[0][0] == '#' || w[0] == "exec" || w[0] == "x" || w[0] == "label" || w[0] == "l" ||
            w[0] == "reset" || w[0] == "t" || w[0] == "update-ref" || w[0] == "u")
            continue;
        const std::string& id = w[1][0] == '-' && w.size() > 2 ? w[2] : w[1];
        if (SalGitIsCommitId(id))
            res += id + "\n";
    }
    return res;
}

// the altered names of a listing with the content of each: 'ls-files -v -z --stage' ("mark mode oid
// stage<TAB>name") or 'ls-tree -r -z' ("mode type oid<TAB>name"); equal texts = the same file. 'leftAlone' gets
// those Git was told not to look at in the work tree (skip-worktree 'S', assume-unchanged: a small letter)
inline std::map<std::string, std::string> SalGitAlteredEntries(const std::string& listZ, std::set<std::string>* leftAlone = nullptr)
{
    std::map<std::string, std::string> res;
    size_t s = 0;
    while (s < listZ.size())
    {
        size_t e = listZ.find('\0', s);
        if (e == std::string::npos)
            e = listZ.size();
        size_t tab = listZ.find('\t', s);
        if (tab != std::string::npos && tab < e)
        {
            std::string name = listZ.substr(tab + 1, e - tab - 1);
            if (SalGitNameAltered(name))
            {
                std::string v;
                size_t b = s;
                while (b < tab)
                {
                    size_t w = listZ.find(' ', b);
                    if (w == std::string::npos || w > tab)
                        w = tab;
                    std::string word = listZ.substr(b, w - b);
                    if (b == s && word.size() == 1) // the mark
                    {
                        if (leftAlone != nullptr && (word[0] == 'S' || (word[0] >= 'a' && word[0] <= 'z')))
                            leftAlone->insert(name);
                    }
                    else if (word != "0" && word != "blob" && word != "commit") // (stage 0 and the type say nothing new)
                        v += word + " ";
                    b = w + 1;
                }
                res[name] += v; // (a conflict has up to three entries)
            }
        }
        s = e + 1;
    }
    return res;
}

// the names that are only in one of the two, or not the same in both
inline std::vector<std::string> SalGitAlteredChanged(const std::map<std::string, std::string>& from,
                                                     const std::map<std::string, std::string>& to)
{
    std::vector<std::string> res;
    for (const auto& n : from)
    {
        auto t = to.find(n.first);
        if (t == to.end() || t->second != n.second)
            res.push_back(n.first);
    }
    for (const auto& n : to)
        if (from.find(n.first) == from.end())
            res.push_back(n.first);
    return res;
}

// the first name of a run that Git would open, write or remove in the work tree through a name Windows reads
// as another one; "" = the run may start. 'args' = the command and its arguments, 'input' = its stdin. A
// command that only reads or changes the index or the history takes any name (unstage, stop tracking, show).
inline std::string SalGitAlteredNameOf(const std::vector<std::string>& args, const std::string& input)
{
    if (args.empty())
        return std::string();
    const std::string& cmd = args[0];
    size_t dd = 1;
    while (dd < args.size() && args[dd] != "--")
        dd++;
    auto has = [&args, dd](const char* a)
    {
        for (size_t i = 1; i < dd; i++)
            if (args[i] == a)
                return true;
        return false;
    };
    if (cmd == "apply")
    {
        if (has("--cached"))
            return std::string();
        // the names of the patch: "--- a/name", "+++ b/name" before the first hunk of each file
        bool header = true;
        size_t s = 0;
        while (s < input.size())
        {
            size_t e = input.find('\n', s);
            if (e == std::string::npos)
                e = input.size();
            std::string l = input.substr(s, e - s);
            s = e + 1;
            if (l.compare(0, 2, "@@") == 0)
                header = false;
            else if (l.compare(0, 5, "diff ") == 0)
                header = true;
            else if (header && (l.compare(0, 4, "--- ") == 0 || l.compare(0, 4, "+++ ") == 0))
            {
                std::string n = l.substr(4);
                while (!n.empty() && (n.back() == '\r' || n.back() == '\t'))
                    n.pop_back();
                if (n.size() >= 2 && n[0] == '"' && n.back() == '"')
                    n = n.substr(1, n.size() - 2);
                if (n == "/dev/null")
                    continue;
                size_t slash = n.find('/');
                n = slash == std::string::npos ? n : n.substr(slash + 1);
                if (SalGitNameAltered(n))
                    return n;
            }
        }
        return std::string();
    }
    if (cmd == "clone")
    {
        if (args.size() > 1 && SalGitNameAltered(args.back())) // (the target folder)
            return args.back();
        if (args.size() > 2) // the source, when it is a folder of this computer or of a share - not an address
        {
            std::string src = args[args.size() - 2];
            if (src.compare(0, 8, "file:///") == 0)
                src.erase(0, 8);
            bool local = (src.size() > 2 && src[1] == ':' && (src[2] == '/' || src[2] == '\\')) ||
                         (!src.empty() && (src[0] == '/' || src[0] == '\\' || src[0] == '.'));
            if (local && SalGitNameAltered(src))
                return src;
        }
        return std::string();
    }
    bool touches = false;
    if (cmd == "add" || cmd == "checkout" || cmd == "clean" || cmd == "stash" || cmd == "mergetool" || cmd == "hash-object" ||
        cmd == "mv")
        touches = true;
    else if (cmd == "rm")
        touches = !has("--cached");
    else if (cmd == "restore")
        touches = has("--worktree") || has("-W") || !(has("--staged") || has("-S"));
    else if (cmd == "diff")
    {
        // two revisions, or the index with one: the work tree is not read
        size_t revs = 0;
        for (size_t i = 1; i < dd; i++)
            if (!args[i].empty() && args[i][0] != '-')
                revs++;
        touches = has("--no-index") || (!has("--cached") && !has("--staged") && revs < 2);
    }
    else if (cmd == "lfs" && args.size() > 1 && args[1] == "track")
    {
        // (Git LFS changes the time of the files the pattern names)
        for (size_t i = 2; i + 1 < args.size(); i++)
            if (args[i] == "--filename" && SalGitNameAltered(args[i + 1]))
                return args[i + 1];
        return std::string();
    }
    if (!touches)
        return std::string();
    for (size_t i = dd + 1; i < args.size(); i++)
        if (args[i] != "/dev/null" && SalGitNameAltered(args[i]))
            return args[i];
    if (has("--pathspec-from-file=-"))
        return SalGitFirstAltered(input);
    if (has("--stdin-paths"))
    {
        size_t s = 0;
        while (s < input.size())
        {
            size_t e = input.find('\n', s);
            if (e == std::string::npos)
                e = input.size();
            std::string n = input.substr(s, e - s);
            if (SalGitNameAltered(n))
                return n;
            s = e + 1;
        }
    }
    return std::string();
}

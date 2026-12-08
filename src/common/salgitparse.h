// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitparse.h - feature 449 (Git Client): pure parsers of Git's machine-readable output and
// the small text rules around them (argument quoting, URL password redaction, ref badges).
// Header-only so the gitclient plug-in and saltests compile the same code; no Windows calls
// except the types. Contract: specs/449-git-client-plugin/contracts/git-invocation.md.
//
// Strings are bytes as Git wrote them (UTF-8 with core.quotePath=false; kept as WTF-8 by the
// caller). Nothing here cuts a path: a record that does not parse is skipped whole.

#pragma once

#include <string>
#include <algorithm>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdint>

//*****************************************************************************
//
// command line quoting (the rules CommandLineToArgvW and the MSVC CRT use)
//

inline std::wstring SalGitQuoteArg(const std::wstring& a)
{
    if (!a.empty() && a.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return a;
    std::wstring r = L"\"";
    for (size_t i = 0;; ++i)
    {
        size_t bs = 0;
        while (i < a.size() && a[i] == L'\\')
        {
            ++i;
            ++bs;
        }
        if (i == a.size())
        {
            r.append(bs * 2, L'\\'); // backslashes before the closing quote are doubled
            break;
        }
        if (a[i] == L'"')
        {
            r.append(bs * 2 + 1, L'\\');
            r.push_back(L'"');
        }
        else
        {
            r.append(bs, L'\\');
            r.push_back(a[i]);
        }
    }
    r.push_back(L'"');
    return r;
}

//*****************************************************************************
//
// small helpers
//

inline bool SalGitStartsWith(const std::string& s, const char* prefix)
{
    size_t n = strlen(prefix);
    return s.size() >= n && memcmp(s.data(), prefix, n) == 0;
}

// review round 4 of the Git Client (C-F2): a diff of more lines than this is shown as too large
// (the byte cap alone let millions of short lines through - about 850 MB of parsed and painted rows)
#define SALGIT_DIFF_MAX_LINES 500000

// whether 'text' has more than 'maxLines' lines (counted by '\n', stops early)
inline bool SalGitTooManyLines(const std::string& text, size_t maxLines)
{
    size_t n = 0;
    for (size_t p = text.find('\n'); p != std::string::npos; p = text.find('\n', p + 1))
        if (++n > maxLines)
            return true;
    return false;
}

inline std::string SalGitTrimEol(const std::string& s)
{
    size_t e = s.size();
    while (e > 0 && (s[e - 1] == '\n' || s[e - 1] == '\r'))
        e--;
    return s.substr(0, e);
}

// splits 'data' at 'sep' (the separator is not part of the pieces); a trailing separator does not
// make an empty last piece
inline std::vector<std::string> SalGitSplit(const std::string& data, char sep)
{
    std::vector<std::string> out;
    size_t start = 0;
    while (start < data.size())
    {
        size_t e = data.find(sep, start);
        if (e == std::string::npos)
        {
            out.push_back(data.substr(start));
            break;
        }
        out.push_back(data.substr(start, e - start));
        start = e + 1;
    }
    return out;
}

// splits text into lines (LF or CRLF), the last line kept even without an end of line
inline std::vector<std::string> SalGitLines(const std::string& data)
{
    std::vector<std::string> out = SalGitSplit(data, '\n');
    for (auto& l : out)
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
    return out;
}

inline bool SalGitIsHexOid(const std::string& s)
{
    if (s.size() != 40 && s.size() != 64)
        return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    return true;
}

inline bool SalGitIsZeroOid(const std::string& s)
{
    if (s.empty())
        return false;
    for (char c : s)
        if (c != '0')
            return false;
    return true;
}

//*****************************************************************************
//
// versions
//

struct CSalGitVersion
{
    bool Valid = false;
    int Major = 0, Minor = 0, Patch = 0;
    std::string Text; // the whole version text, e.g. "2.51.1.windows.1"
};

// "git version 2.51.1.windows.1" -> 2.51.1; "git-lfs/3.7.1 (GitHub; ...)" -> 3.7.1
inline CSalGitVersion SalGitParseVersionText(const std::string& out, const char* prefix)
{
    CSalGitVersion v;
    std::string s = SalGitTrimEol(out);
    size_t p = s.find(prefix);
    if (p == std::string::npos)
        return v;
    p += strlen(prefix);
    size_t e = s.find_first_of(" \t\r\n", p);
    v.Text = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
    int parts[3] = {0, 0, 0};
    int n = 0;
    size_t i = 0;
    while (n < 3 && i < v.Text.size() && v.Text[i] >= '0' && v.Text[i] <= '9')
    {
        long x = 0;
        while (i < v.Text.size() && v.Text[i] >= '0' && v.Text[i] <= '9' && x < 100000)
            x = x * 10 + (v.Text[i++] - '0');
        parts[n++] = (int)x;
        if (i < v.Text.size() && v.Text[i] == '.')
            i++;
        else
            break;
    }
    if (n >= 2)
    {
        v.Valid = true;
        v.Major = parts[0];
        v.Minor = parts[1];
        v.Patch = parts[2];
    }
    return v;
}

inline CSalGitVersion SalGitParseVersion(const std::string& out) { return SalGitParseVersionText(out, "git version "); }
inline CSalGitVersion SalGitParseLfsVersion(const std::string& out) { return SalGitParseVersionText(out, "git-lfs/"); }

inline bool SalGitVersionAtLeast(const CSalGitVersion& v, int major, int minor, int patch)
{
    if (!v.Valid)
        return false;
    if (v.Major != major)
        return v.Major > major;
    if (v.Minor != minor)
        return v.Minor > minor;
    return v.Patch >= patch;
}

// feature 449 Q076: minimum 2.41 (refused below), security floor 2.45.1 (warned below)
#define SALGIT_MIN_MAJOR 2
#define SALGIT_MIN_MINOR 41
#define SALGIT_SAFE_MAJOR 2
#define SALGIT_SAFE_MINOR 45
#define SALGIT_SAFE_PATCH 1

//*****************************************************************************
//
// repository discovery (rev-parse)
//

struct CSalGitRevParse
{
    bool Valid = false;
    std::string GitDir, CommonDir;
    bool InsideWorkTree = false, InsideGitDir = false, Bare = false, Shallow = false;
    std::string TopLevel;     // empty unless inside a work tree
    std::string SuperProject; // the containing repository of a submodule, or empty
};

// 'first' = output of: rev-parse --path-format=absolute --git-dir --git-common-dir
//   --is-inside-work-tree --is-inside-git-dir --is-bare-repository --is-shallow-repository
// 'second' = output of: rev-parse --path-format=absolute --show-toplevel
//   --show-superproject-working-tree (only run inside a work tree; may be empty otherwise)
inline CSalGitRevParse SalGitParseRevParse(const std::string& first, const std::string& second)
{
    CSalGitRevParse r;
    std::vector<std::string> a = SalGitLines(first);
    while (!a.empty() && a.back().empty())
        a.pop_back();
    if (a.size() != 6)
        return r;
    auto isTrue = [](const std::string& s)
    { return s == "true"; };
    auto isBool = [](const std::string& s)
    { return s == "true" || s == "false"; };
    for (int i = 2; i < 6; i++)
        if (!isBool(a[i]))
            return r;
    if (a[0].empty() || a[1].empty())
        return r;
    r.GitDir = a[0];
    r.CommonDir = a[1];
    r.InsideWorkTree = isTrue(a[2]);
    r.InsideGitDir = isTrue(a[3]);
    r.Bare = isTrue(a[4]);
    r.Shallow = isTrue(a[5]);
    if (r.InsideWorkTree)
    {
        std::vector<std::string> b = SalGitLines(second);
        while (!b.empty() && b.back().empty())
            b.pop_back();
        if (b.empty() || b[0].empty())
            return r; // a work tree without a top level is not usable
        r.TopLevel = b[0];
        if (b.size() >= 2)
            r.SuperProject = b[1];
    }
    r.Valid = true;
    return r;
}

// Git prints absolute paths with forward slashes ("C:/dir/repo"); Windows wants backslashes.
inline std::string SalGitToWindowsPath(const std::string& p)
{
    std::string r = p;
    for (auto& c : r)
        if (c == '/')
            c = '\\';
    // "//server/share" -> "\\server\share" (already done); a drive root keeps its backslash
    return r;
}

// a path for safe.directory: forward slashes (Git compares its own spelling)
inline std::string SalGitToGitPath(const std::string& p)
{
    std::string r = p;
    for (auto& c : r)
        if (c == '\\')
            c = '/';
    return r;
}

//*****************************************************************************
//
// configuration (git config --list -z)
//

struct CSalGitConfigEntry
{
    std::string Key, Value;
    bool HasValue = true;
};

// -z output: "key\nvalue\0" per entry; a key without a value is "key\0"
// (458 review round 4, note a: the entries are made in place, in a vector reserved once - a listing's
// values may hold a secret, and every split copy or moved block was freed unwiped; the caller wipes the
// entries it no longer needs)
inline std::vector<CSalGitConfigEntry> SalGitParseConfigZ(const std::string& out)
{
    std::vector<CSalGitConfigEntry> r;
    size_t count = 1;
    for (char c : out)
        count += c == '\0' ? 1 : 0;
    r.reserve(count);
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find('\0', p);
        if (e == std::string::npos)
            e = out.size();
        if (e > p)
        {
            r.emplace_back();
            CSalGitConfigEntry& x = r.back();
            size_t nl = out.find('\n', p);
            if (nl == std::string::npos || nl >= e)
            {
                x.Key.assign(out, p, e - p);
                x.HasValue = false;
            }
            else
            {
                x.Key.assign(out, p, nl - p);
                x.Value.assign(out, nl + 1, e - nl - 1);
            }
        }
        p = e + 1;
    }
    return r;
}

//*****************************************************************************
//
// refs (for-each-ref)
//

// the format the plug-in asks for; fields separated by NUL, records by RS (0x1e)
#define SALGIT_REFS_FORMAT "%(objectname)%00%(refname)%00%(objecttype)%00%(*objectname)%00%(upstream)%00%(HEAD)%00%(upstream:track,nobracket)%00%(symref)%00%(push)%00%(push:remotename)%1e"

enum CSalGitRefKind
{
    sgrkLocal,
    sgrkRemote,
    sgrkTag,
    sgrkStash,
    sgrkOther,
};

struct CSalGitRef
{
    CSalGitRefKind Kind = sgrkOther;
    std::string FullName; // refs/heads/main
    std::string Name;     // main, origin/main, v1.0
    std::string Oid;      // the object the ref points to
    std::string Target;   // the commit (peeled oid for an annotated tag, else Oid)
    bool Annotated = false;
    bool IsHead = false;       // the checked-out branch
    std::string Upstream;      // refs/remotes/origin/main (local branches)
    int Ahead = 0, Behind = 0; // relative to the upstream
    bool UpstreamGone = false;
    std::string SymRef;     // refs/remotes/origin/HEAD -> refs/remotes/origin/main
    std::string Push;       // where a push that names nothing goes: refs/remotes/fork/main (local branches;
                            // branch.<b>.pushRemote, remote.pushDefault, push.default - feature 451)
    std::string PushRemote; // the remote such a push goes to (%(push:remotename); "" = none)
};

// "ahead 2, behind 1" / "ahead 3" / "behind 4" / "gone" / ""
inline void SalGitParseTrack(const std::string& t, int* ahead, int* behind, bool* gone)
{
    *ahead = *behind = 0;
    *gone = t == "gone";
    size_t p = t.find("ahead ");
    if (p != std::string::npos)
        *ahead = atoi(t.c_str() + p + 6);
    p = t.find("behind ");
    if (p != std::string::npos)
        *behind = atoi(t.c_str() + p + 7);
}

inline std::vector<CSalGitRef> SalGitParseRefs(const std::string& out)
{
    std::vector<CSalGitRef> r;
    for (std::string rec : SalGitSplit(out, '\x1e'))
    {
        while (!rec.empty() && (rec[0] == '\n' || rec[0] == '\r'))
            rec.erase(0, 1);
        if (rec.empty())
            continue;
        std::vector<std::string> f = SalGitSplit(rec + '\0', '\0');
        while (f.size() < 10)
            f.push_back("");
        CSalGitRef ref;
        ref.Oid = f[0];
        ref.FullName = f[1];
        if (!SalGitIsHexOid(ref.Oid) || ref.FullName.empty())
            continue;
        ref.Annotated = f[2] == "tag";
        ref.Target = (ref.Annotated && SalGitIsHexOid(f[3])) ? f[3] : ref.Oid;
        ref.Upstream = f[4];
        ref.IsHead = f[5] == "*";
        SalGitParseTrack(f[6], &ref.Ahead, &ref.Behind, &ref.UpstreamGone);
        ref.SymRef = f[7];
        ref.Push = f[8];
        ref.PushRemote = f[9];
        if (SalGitStartsWith(ref.FullName, "refs/heads/"))
        {
            ref.Kind = sgrkLocal;
            ref.Name = ref.FullName.substr(11);
        }
        else if (SalGitStartsWith(ref.FullName, "refs/remotes/"))
        {
            ref.Kind = sgrkRemote;
            ref.Name = ref.FullName.substr(13);
        }
        else if (SalGitStartsWith(ref.FullName, "refs/tags/"))
        {
            ref.Kind = sgrkTag;
            ref.Name = ref.FullName.substr(10);
        }
        else if (ref.FullName == "refs/stash")
        {
            ref.Kind = sgrkStash;
            ref.Name = "stash";
        }
        else
        {
            ref.Kind = sgrkOther;
            ref.Name = ref.FullName;
        }
        // feature 449 Q054: the plug-in's private safety refs are never listed
        if (SalGitStartsWith(ref.FullName, "refs/tandem/"))
            continue;
        r.push_back(ref);
    }
    return r;
}

// a remote-tracking ref "origin/HEAD" (symbolic) is never shown (Q033)
inline bool SalGitIsRemoteHeadRef(const CSalGitRef& r)
{
    if (r.Kind != sgrkRemote)
        return false;
    size_t s = r.Name.rfind('/');
    return s != std::string::npos && r.Name.compare(s + 1, std::string::npos, "HEAD") == 0;
}

//*****************************************************************************
//
// stash list (git stash list --format=%H%x00%gd%x00%ct%x00%gs%x1e)
//

struct CSalGitStash
{
    std::string Oid;
    std::string Ref; // stash@{0}
    long long Time = 0;
    std::string Message;
    int Index = -1;
};

// 455 (O5): `stash list -z --format=SALGIT_STASH_FORMAT` - four NUL-terminated fields per entry
// (a message may hold any byte but NUL, the RS byte too)
#define SALGIT_STASH_FORMAT "%H%x00%gd%x00%ct%x00%gs"

inline std::vector<CSalGitStash> SalGitParseStashList(const std::string& out)
{
    std::vector<CSalGitStash> r;
    std::vector<std::string> f = SalGitSplit(out, '\0');
    if (!f.empty() && f.back().empty())
        f.pop_back(); // after the last terminator
    for (size_t i = 0; i + 4 <= f.size(); i += 4)
    {
        std::string oid = f[i];
        while (!oid.empty() && (oid[0] == '\n' || oid[0] == '\r'))
            oid.erase(0, 1);
        if (!SalGitIsHexOid(oid))
            continue;
        CSalGitStash s;
        s.Oid = oid;
        s.Ref = f[i + 1];
        s.Time = atoll(f[i + 2].c_str());
        s.Message = f[i + 3];
        size_t b = s.Ref.find("@{");
        if (b != std::string::npos)
            s.Index = atoi(s.Ref.c_str() + b + 2);
        r.push_back(s);
    }
    return r;
}

//*****************************************************************************
//
// status --porcelain=v2 -z --branch
//

enum CSalGitStatusKind
{
    sgskOrdinary,
    sgskRenamed, // also copied (IndexState 'C')
    sgskUnmerged,
    sgskUntracked,
    sgskIgnored,
};

struct CSalGitStatusEntry
{
    CSalGitStatusKind Kind = sgskOrdinary;
    char IndexState = '.';    // X: . M T A D R C U
    char WorktreeState = '.'; // Y
    std::string Sub;          // "N..." or "S<c><m><u>"
    std::string ModeHead, ModeIndex, ModeWorktree;
    std::string Path;
    std::string OrigPath; // renamed / copied from
    int Score = 0;        // rename / copy similarity
    std::string Conflict; // "UU", "AA", "DU", ... for unmerged entries

    bool IsStaged() const { return Kind != sgskUntracked && Kind != sgskIgnored && Kind != sgskUnmerged && IndexState != '.'; }
    bool IsUnstaged() const { return Kind == sgskUntracked || (Kind != sgskIgnored && Kind != sgskUnmerged && WorktreeState != '.'); }
    bool IsSubmodule() const { return !Sub.empty() && Sub[0] == 'S'; }
};

struct CSalGitStatus
{
    bool Valid = false;
    std::string BranchOid;  // "(initial)" for an unborn branch
    std::string BranchHead; // "(detached)" when detached
    std::string Upstream;
    bool HasAb = false;
    int Ahead = 0, Behind = 0;
    std::vector<CSalGitStatusEntry> Entries;
};

// takes 'n' space-separated fields from 's' starting at '*pos'; the rest stays for the path
inline bool SalGitTakeFields(const std::string& s, size_t* pos, int n, std::vector<std::string>* out)
{
    for (int i = 0; i < n; i++)
    {
        size_t e = s.find(' ', *pos);
        if (e == std::string::npos)
            return false;
        out->push_back(s.substr(*pos, e - *pos));
        *pos = e + 1;
    }
    return true;
}

inline CSalGitStatus SalGitParseStatusV2(const std::string& out)
{
    CSalGitStatus st;
    std::vector<std::string> recs = SalGitSplit(out, '\0');
    for (size_t i = 0; i < recs.size(); i++)
    {
        const std::string& r = recs[i];
        if (r.empty())
            continue;
        if (r[0] == '#')
        {
            if (SalGitStartsWith(r, "# branch.oid "))
                st.BranchOid = r.substr(13);
            else if (SalGitStartsWith(r, "# branch.head "))
                st.BranchHead = r.substr(14);
            else if (SalGitStartsWith(r, "# branch.upstream "))
                st.Upstream = r.substr(18);
            else if (SalGitStartsWith(r, "# branch.ab "))
            {
                st.HasAb = true;
                const char* p = r.c_str() + 12;
                if (*p == '+')
                    st.Ahead = atoi(p + 1);
                const char* m = strchr(p, '-');
                if (m != NULL)
                    st.Behind = atoi(m + 1);
            }
            continue;
        }
        if (r.size() < 3 || r[1] != ' ')
            continue; // unknown record - skipped whole
        CSalGitStatusEntry e;
        size_t pos = 2;
        std::vector<std::string> f;
        switch (r[0])
        {
        case '1': // 1 XY sub mH mI mW hH hI path
            if (!SalGitTakeFields(r, &pos, 7, &f) || f[0].size() != 2)
                continue;
            e.Kind = sgskOrdinary;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Sub = f[1];
            e.ModeHead = f[2];
            e.ModeIndex = f[3];
            e.ModeWorktree = f[4];
            e.Path = r.substr(pos);
            break;
        case '2': // 2 XY sub mH mI mW hH hI Xscore path \0 origPath
            if (!SalGitTakeFields(r, &pos, 8, &f) || f[0].size() != 2 || i + 1 >= recs.size())
                continue;
            e.Kind = sgskRenamed;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Sub = f[1];
            e.ModeHead = f[2];
            e.ModeIndex = f[3];
            e.ModeWorktree = f[4];
            e.Score = f[7].size() > 1 ? atoi(f[7].c_str() + 1) : 0;
            e.Path = r.substr(pos);
            e.OrigPath = recs[++i];
            break;
        case 'u': // u XY sub m1 m2 m3 mW h1 h2 h3 path
            if (!SalGitTakeFields(r, &pos, 9, &f) || f[0].size() != 2)
                continue;
            e.Kind = sgskUnmerged;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Conflict = f[0];
            e.Sub = f[1];
            e.ModeWorktree = f[5];
            e.Path = r.substr(pos);
            break;
        case '?':
            e.Kind = sgskUntracked;
            e.WorktreeState = '?';
            e.Path = r.substr(2);
            break;
        case '!':
            e.Kind = sgskIgnored;
            e.WorktreeState = '!';
            e.Path = r.substr(2);
            break;
        default:
            continue;
        }
        if (e.Path.empty())
            continue;
        st.Entries.push_back(e);
    }
    st.Valid = true;
    return st;
}

//*****************************************************************************
//
// rev-list --left-right --count a...b  ->  "<left>\t<right>"
//

inline bool SalGitParseLeftRight(const std::string& out, int* left, int* right)
{
    std::string s = SalGitTrimEol(out);
    size_t t = s.find_first_of("\t ");
    if (t == std::string::npos || s.empty() || s[0] < '0' || s[0] > '9')
        return false;
    *left = atoi(s.c_str());
    *right = atoi(s.c_str() + t + 1);
    return true;
}

//*****************************************************************************
//
// log records
//

// fields: %H %P %aN %aE %at %cN %cE %ct %D %s, NUL separated; `git log -z` ends each record with
// NUL too (455 O5: a record is exactly SALGIT_LOG_FIELDS NUL-terminated fields - no byte of a name
// or a subject can end or drop a record; the RS byte of 449 could)
#define SALGIT_LOG_FORMAT "%H%x00%P%x00%aN%x00%aE%x00%at%x00%cN%x00%cE%x00%ct%x00%D%x00%s"
#define SALGIT_LOG_FIELDS 10

struct CSalGitLogRecord
{
    std::string Oid;
    std::vector<std::string> Parents;
    std::string AuthorName, AuthorEmail;
    long long AuthorTime = 0;
    std::string CommitterName, CommitterEmail;
    long long CommitTime = 0;
    std::string Decorations; // %D with --decorate=full
    std::string Subject;
};

// parses one record (without the RS); leading line breaks (git's record separator after a
// tformat record) are skipped; FALSE for a malformed record
inline bool SalGitParseLogRecord(const char* p, size_t len, CSalGitLogRecord* rec)
{
    while (len > 0 && (*p == '\n' || *p == '\r'))
    {
        p++;
        len--;
    }
    const char* f[10];
    size_t fl[10];
    int n = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && n < 10; i++)
    {
        if (i == len || p[i] == '\0')
        {
            if (n == 9 && i != len)
                continue; // the subject is the rest (it cannot contain NUL anyway)
            f[n] = p + start;
            fl[n] = i - start;
            n++;
            start = i + 1;
        }
    }
    if (n != 10)
        return false;
    rec->Oid.assign(f[0], fl[0]);
    if (!SalGitIsHexOid(rec->Oid))
        return false;
    rec->Parents.clear();
    std::string parents(f[1], fl[1]);
    for (const std::string& s : SalGitSplit(parents, ' '))
        if (SalGitIsHexOid(s))
            rec->Parents.push_back(s);
    rec->AuthorName.assign(f[2], fl[2]);
    rec->AuthorEmail.assign(f[3], fl[3]);
    rec->AuthorTime = atoll(std::string(f[4], fl[4]).c_str());
    rec->CommitterName.assign(f[5], fl[5]);
    rec->CommitterEmail.assign(f[6], fl[6]);
    rec->CommitTime = atoll(std::string(f[7], fl[7]).c_str());
    rec->Decorations.assign(f[8], fl[8]);
    rec->Subject.assign(f[9], fl[9]);
    while (!rec->Subject.empty() && (rec->Subject.back() == '\n' || rec->Subject.back() == '\r'))
        rec->Subject.pop_back();
    return true;
}

// Incremental splitter of streamed `git log -z` output: feed chunks, take complete records (455
// O5: SALGIT_LOG_FIELDS NUL-terminated fields each).
class CSalGitLogSplitter
{
public:
    void Feed(const char* data, size_t len) { Buf.append(data, len); }

    // takes the next complete record into 'rec'; FALSE when none is complete yet; malformed
    // records are counted in 'Bad' and skipped
    bool Next(CSalGitLogRecord* rec)
    {
        for (;;)
        {
            while (Scan < Buf.size() && Nuls < SALGIT_LOG_FIELDS)
            {
                const void* z = memchr(Buf.data() + Scan, '\0', Buf.size() - Scan);
                if (z == NULL)
                {
                    Scan = Buf.size();
                    break;
                }
                Scan = (size_t)((const char*)z - Buf.data()) + 1;
                Nuls++;
            }
            if (Nuls < SALGIT_LOG_FIELDS)
            {
                if (Pos > 0 && Pos > Buf.size() / 2)
                {
                    Buf.erase(0, Pos);
                    Scan -= Pos;
                    Pos = 0;
                }
                return false;
            }
            // the record is Buf[Pos, Scan - 1): its last terminator left out
            bool ok = SalGitParseLogRecord(Buf.data() + Pos, Scan - 1 - Pos, rec);
            Pos = Scan;
            Nuls = 0;
            if (ok)
                return true;
            Bad++;
        }
    }
    // the end of the output: a last record Git did not terminate (never expected) is taken too
    bool Finish(CSalGitLogRecord* rec)
    {
        if (Nuls == SALGIT_LOG_FIELDS - 1 && Scan == Buf.size() && Pos < Buf.size())
        {
            Buf.push_back('\0');
            return Next(rec);
        }
        return false;
    }
    int Bad = 0;

private:
    std::string Buf;
    size_t Pos = 0;  // start of the record being collected
    size_t Scan = 0; // where the NUL count continues
    int Nuls = 0;    // NULs of the record being collected
};

//*****************************************************************************
//
// decorations (%D with --decorate=full) -> ref badges
//

enum CSalGitBadgeKind
{
    sgbkHeadBranch, // the checked-out branch (filled blue)
    sgbkLocal,      // a local branch (blue outline)
    sgbkRemote,     // a remote-tracking branch (grey, cloud)
    sgbkTag,        // a tag (yellow)
    sgbkStash,      // the stash (purple)
    sgbkDetached,   // detached HEAD (red)
};

struct CSalGitBadge
{
    CSalGitBadgeKind Kind;
    std::string Text;
    bool Synced = false; // a local branch with its upstream at the same commit (Q034: one badge, cloud)
};

struct CSalGitDecoration
{
    bool Head = false;             // "HEAD" or "HEAD -> ..."
    std::string HeadBranch;        // refs/heads/x when "HEAD -> refs/heads/x"
    std::vector<std::string> Refs; // full ref names
};

inline CSalGitDecoration SalGitParseDecorations(const std::string& d)
{
    CSalGitDecoration r;
    size_t pos = 0;
    while (pos < d.size())
    {
        size_t e = d.find(", ", pos);
        std::string item = d.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? d.size() : e + 2;
        if (item.empty())
            continue;
        if (item == "HEAD")
        {
            r.Head = true;
            continue;
        }
        if (SalGitStartsWith(item, "HEAD -> "))
        {
            r.Head = true;
            r.HeadBranch = item.substr(8);
            r.Refs.push_back(r.HeadBranch);
            continue;
        }
        if (SalGitStartsWith(item, "tag: "))
            item = item.substr(5);
        r.Refs.push_back(item);
    }
    return r;
}

// Builds the badges of one commit (Q033, Q034). 'upstreams' maps a local branch full name to its
// upstream full name (pairs). Order: HEAD / current branch first, then local, remote, tags, stash.
inline std::vector<CSalGitBadge> SalGitBadges(const CSalGitDecoration& d,
                                              const std::vector<std::pair<std::string, std::string>>& upstreams)
{
    std::vector<CSalGitBadge> out;
    std::vector<std::string> remotesShown;
    auto upstreamOf = [&](const std::string& local) -> std::string
    {
        for (auto& u : upstreams)
            if (u.first == local)
                return u.second;
        return std::string();
    };
    auto has = [&](const std::string& full)
    {
        for (auto& x : d.Refs)
            if (x == full)
                return true;
        return false;
    };
    std::vector<std::string> mergedRemotes;
    auto addLocal = [&](const std::string& full, bool head)
    {
        CSalGitBadge b;
        b.Kind = head ? sgbkHeadBranch : sgbkLocal;
        b.Text = full.substr(11);
        std::string up = upstreamOf(full);
        if (!up.empty() && has(up))
        {
            b.Synced = true;
            mergedRemotes.push_back(up);
        }
        out.push_back(b);
    };
    if (d.Head && d.HeadBranch.empty())
        out.push_back({sgbkDetached, "HEAD", false});
    if (!d.HeadBranch.empty() && SalGitStartsWith(d.HeadBranch, "refs/heads/"))
        addLocal(d.HeadBranch, true);
    for (auto& r : d.Refs)
        if (r != d.HeadBranch && SalGitStartsWith(r, "refs/heads/"))
            addLocal(r, false);
    for (auto& r : d.Refs)
    {
        if (!SalGitStartsWith(r, "refs/remotes/"))
            continue;
        std::string name = r.substr(13);
        size_t s = name.rfind('/');
        if (s != std::string::npos && name.compare(s + 1, std::string::npos, "HEAD") == 0)
            continue; // origin/HEAD hidden
        bool merged = false;
        for (auto& m : mergedRemotes)
            if (m == r)
                merged = true;
        if (!merged)
            out.push_back({sgbkRemote, name, false});
    }
    for (auto& r : d.Refs)
        if (SalGitStartsWith(r, "refs/tags/"))
            out.push_back({sgbkTag, r.substr(10), false});
    for (auto& r : d.Refs)
        if (r == "refs/stash")
            out.push_back({sgbkStash, "stash", false});
    return out;
}

//*****************************************************************************
//
// commit details (show -s --format=%H%x00%P%x00%aN%x00%aE%x00%aI%x00%cN%x00%cE%x00%cI%x00%D%x00%B)
//

struct CSalGitShowRecord
{
    std::string Oid;
    std::vector<std::string> Parents;
    std::string AuthorName, AuthorEmail, AuthorDate;
    std::string CommitterName, CommitterEmail, CommitterDate;
    std::string Decorations;
    std::string Body;
};

inline bool SalGitParseShowRecord(const std::string& out, CSalGitShowRecord* r)
{
    std::vector<std::string> f;
    size_t pos = 0;
    for (int i = 0; i < 9; i++)
    {
        size_t e = out.find('\0', pos);
        if (e == std::string::npos)
            return false;
        f.push_back(out.substr(pos, e - pos));
        pos = e + 1;
    }
    r->Oid = SalGitTrimEol(f[0]);
    if (!r->Oid.empty() && (r->Oid[0] == '\n'))
        r->Oid.erase(0, 1);
    if (!SalGitIsHexOid(r->Oid))
        return false;
    r->Parents.clear();
    for (const std::string& s : SalGitSplit(f[1], ' '))
        if (SalGitIsHexOid(s))
            r->Parents.push_back(s);
    r->AuthorName = f[2];
    r->AuthorEmail = f[3];
    r->AuthorDate = f[4];
    r->CommitterName = f[5];
    r->CommitterEmail = f[6];
    r->CommitterDate = f[7];
    r->Decorations = f[8];
    r->Body = out.substr(pos);
    while (!r->Body.empty() && (r->Body.back() == '\n' || r->Body.back() == '\r'))
        r->Body.pop_back();
    return true;
}

//*****************************************************************************
//
// changed files (diff-tree / diff --name-status -z)
//

struct CSalGitChange
{
    char Status = 'M'; // A C D M R T U X
    int Score = 0;
    std::string Path;
    std::string OrigPath; // R / C
};

inline std::vector<CSalGitChange> SalGitParseNameStatusZ(const std::string& out)
{
    std::vector<CSalGitChange> r;
    std::vector<std::string> t = SalGitSplit(out, '\0');
    size_t i = 0;
    // diff-tree without --no-commit-id prints the commit id first; skip a leading oid line
    if (i < t.size() && SalGitIsHexOid(SalGitTrimEol(t[i])))
        i++;
    while (i < t.size())
    {
        std::string s = t[i++];
        while (!s.empty() && (s[0] == '\n' || s[0] == '\r'))
            s.erase(0, 1);
        if (s.empty())
            continue;
        char c = s[0];
        if (strchr("ACDMRTUXB", c) == NULL)
            continue;
        CSalGitChange ch;
        ch.Status = c;
        ch.Score = s.size() > 1 ? atoi(s.c_str() + 1) : 0;
        if (c == 'R' || c == 'C')
        {
            if (i + 1 >= t.size())
                break; // a rename needs two names; a cut record is dropped whole
            ch.OrigPath = t[i++];
            ch.Path = t[i++];
        }
        else
        {
            if (i >= t.size())
                break;
            ch.Path = t[i++];
        }
        if (!ch.Path.empty())
            r.push_back(ch);
    }
    return r;
}

//*****************************************************************************
//
// progress lines of fetch / push / clone (stderr, '\r' or '\n' separated)
//

struct CSalGitProgress
{
    bool Valid = false;
    std::string Phase;  // "Receiving objects"
    int Percent = -1;   // 0..100 or -1
    std::string Detail; // the text after the percent ("(450/1000), 1.20 MiB | 2.00 MiB/s")
};

inline CSalGitProgress SalGitParseProgress(const std::string& lineIn)
{
    CSalGitProgress p;
    std::string line = lineIn;
    if (SalGitStartsWith(line, "remote: "))
        line = line.substr(8);
    size_t colon = line.find(": ");
    if (colon == std::string::npos || colon == 0)
        return p;
    p.Phase = line.substr(0, colon);
    std::string rest = line.substr(colon + 2);
    size_t i = 0;
    while (i < rest.size() && rest[i] == ' ')
        i++;
    size_t j = i;
    while (j < rest.size() && rest[j] >= '0' && rest[j] <= '9')
        j++;
    if (j > i && j < rest.size() && rest[j] == '%')
    {
        p.Percent = atoi(rest.c_str() + i);
        if (p.Percent > 100)
            p.Percent = 100;
        size_t k = j + 1;
        while (k < rest.size() && rest[k] == ' ')
            k++;
        p.Detail = rest.substr(k);
    }
    else
        p.Detail = rest.substr(i);
    while (!p.Detail.empty() && (p.Detail.back() == ' ' || p.Detail.back() == '\r'))
        p.Detail.pop_back();
    // ", done." endings are kept in Detail
    p.Valid = true;
    return p;
}

//*****************************************************************************
//
// 455 (S1): gitlinks (submodules) of the index - `git ls-files -s -z`
// ("<mode> <oid> <stage>\t<path>\0"); each path once
//

inline std::vector<std::string> SalGitParseGitlinks(const std::string& out)
{
    std::vector<std::string> r;
    for (const std::string& rec : SalGitSplit(out, '\0'))
    {
        size_t tab = rec.find('\t');
        if (tab == std::string::npos || rec.compare(0, 7, "160000 ") != 0)
            continue;
        std::string path = rec.substr(tab + 1);
        if (!path.empty() && std::find(r.begin(), r.end(), path) == r.end())
            r.push_back(path);
    }
    return r;
}

//*****************************************************************************
//
// credentials in URLs (Q087): never stored, never shown
//

// TRUE when 'url' carries a password: scheme://user:password@host...
inline bool SalGitUrlHasPassword(const std::string& url)
{
    size_t s = url.find("://");
    if (s == std::string::npos)
        return false;
    size_t hostStart = s + 3;
    size_t slash = url.find('/', hostStart);
    std::string auth = url.substr(hostStart, slash == std::string::npos ? std::string::npos : slash - hostStart);
    size_t at = auth.rfind('@');
    if (at == std::string::npos)
        return false;
    return auth.find(':') < at;
}

// the URL without its password ("https://user@host/x"); other URLs unchanged
inline std::string SalGitUrlWithoutPassword(const std::string& url)
{
    if (!SalGitUrlHasPassword(url))
        return url;
    size_t s = url.find("://") + 3;
    size_t slash = url.find('/', s);
    std::string auth = url.substr(s, slash == std::string::npos ? std::string::npos : slash - s);
    size_t at = auth.rfind('@');
    size_t colon = auth.find(':');
    std::string user = auth.substr(0, colon);
    return url.substr(0, s) + user + auth.substr(at) + (slash == std::string::npos ? "" : url.substr(slash));
}

// 457 (security round 1, F8): the value of a credential-protocol secret line ("password=...",
// "oauth_refresh_token=...", "credential=...", at the start of a line) becomes "***"
inline std::string SalGitRedactSecretLines(const std::string& text)
{
    static const char* keys[] = {"password=", "oauth_refresh_token=", "credential="};
    std::string r;
    size_t p = 0;
    while (p < text.size())
    {
        size_t e = text.find_first_of("\r\n", p);
        size_t lineEnd = e == std::string::npos ? text.size() : e;
        size_t k = p;
        while (k < lineEnd && (text[k] == ' ' || text[k] == '\t'))
            k++;
        bool secret = false;
        for (const char* key : keys)
        {
            size_t n = strlen(key);
            if (text.compare(k, n, key) == 0)
            {
                r.append(text, p, k + n - p);
                r.append("***");
                secret = true;
                break;
            }
        }
        if (!secret)
            r.append(text, p, lineEnd - p);
        if (e == std::string::npos)
            break;
        r += text[e];
        p = e + 1;
        // (a secret value cannot hold CR or LF: Git's protocol refuses it)
    }
    return r;
}

// replaces every "scheme://user:password@" in a text (a command line, Git's message) by
// "scheme://user:***@"; 455 (S5): the whole user-info of an http(s) address ("https://token@")
// is a secret too - "https://***@"; 457: and the value of a secret line (SalGitRedactSecretLines)
inline std::string SalGitRedactUrls(const std::string& text);
inline std::string SalGitRedact(const std::string& text)
{
    return SalGitRedactSecretLines(SalGitRedactUrls(text));
}
inline std::string SalGitRedactUrls(const std::string& text)
{
    std::string r;
    size_t pos = 0;
    for (;;)
    {
        size_t s = text.find("://", pos);
        if (s == std::string::npos)
        {
            r.append(text, pos, std::string::npos);
            break;
        }
        size_t hostStart = s + 3;
        size_t end = hostStart;
        while (end < text.size() && text[end] != '/' && text[end] != ' ' && text[end] != '\t' &&
               text[end] != '\n' && text[end] != '\r' && text[end] != '"' && text[end] != '\'')
            end++;
        std::string auth = text.substr(hostStart, end - hostStart);
        size_t at = auth.rfind('@');
        size_t colon = auth.find(':');
        r.append(text, pos, hostStart - pos);
        std::string scheme; // the letters before "://" (case folded)
        for (size_t b = s; b > pos; b--)
        {
            char c = text[b - 1];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))
                break;
            scheme.insert(scheme.begin(), (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
        }
        auto endsWith = [&scheme](const char* x)
        {
            size_t n = strlen(x);
            return scheme.size() >= n && scheme.compare(scheme.size() - n, n, x) == 0;
        };
        // (458 review round 2, V2-1: a configuration key holds an address after a '.', which the scheme's
        // letters may contain - "url.https://tok@h/.insteadof", "http.https://tok@h/.sslverify" - it is
        // http(s) as well; its bare token was left in the command log)
        bool http = scheme == "http" || scheme == "https" || endsWith("+http") || endsWith("+https") || endsWith(".http") ||
                    endsWith(".https");
        if (http && at != std::string::npos)
        {
            r.append("***");
            r.append(auth, at, std::string::npos);
        }
        else if (at != std::string::npos && colon < at)
        {
            r.append(auth, 0, colon);
            r.append(":***");
            r.append(auth, at, std::string::npos);
        }
        else
            r.append(auth);
        pos = end;
    }
    return r;
}

// 458 review round 9 (R8-S1): a configuration key whose value is a command or a program line - an alias
// ("!docker login -u bob -p ..."), an ssh / askpass / editor / pager / gpg program, a tool's or a driver's
// command (*.cmd, *.command, *.program, *.textconv, merge.*.driver, filter.*.clean / smudge / process, a
// hook's command), a remote's receive-pack / upload-pack program. Its WHOLE value is hidden in the command
// log by the key's name: the forms of a secret on a command line cannot be listed (each review round found
// new ones). A false positive only shows "***" in the log, it never changes what runs. 'key' as Git prints
// it (the section and the name in any case); an address (url.*.insteadOf, remote.*.url), a path
// (include.path, *.path) and a tool's name (merge.tool) are not commands
inline bool SalGitConfigKeyHoldsCommand(const std::string& key)
{
    std::string k = key;
    for (char& c : k)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    size_t first = k.find('.');
    size_t dot = k.rfind('.');
    if (first == std::string::npos)
        return false;
    std::string section = k.substr(0, first);
    std::string last = k.substr(dot + 1);
    auto ends = [&last](const char* s)
    {
        size_t n = strlen(s);
        return last.size() >= n && last.compare(last.size() - n, n, s) == 0;
    };
    // alias.*, pager.<command> (core.pager below)
    if (section == "alias" || section == "pager")
        return true;
    if (k == "core.pager" || k == "diff.external" || k == "core.gitproxy" || k == "core.fsmonitor")
        return true;
    // core.editor, sequence.editor, core.askPass, diff.<driver>.textconv, merge.<driver>.driver,
    // credential.helper, lfs.customtransfer.<name>.args, remote.<name>.receivepack / uploadpack / vcs,
    // interactive.diffFilter
    if (last == "editor" || last == "askpass" || last == "textconv" || last == "driver" || last == "helper" || last == "args" ||
        last == "receivepack" || last == "uploadpack" || last == "vcs" || last == "difffilter")
        return true;
    // core.sshCommand, difftool / mergetool / browser / guitool / trailer .<name>.cmd, diff.<driver>.command,
    // hook.<name>.command, sendemail.toCmd / ccCmd / headerCmd / sendmailCmd, gpg.ssh.defaultKeyCommand,
    // core.alternateRefsCommand, gpg.program, gpg.<format>.program, uploadpack.packObjectsHook
    if (ends("cmd") || ends("command") || ends("program") || ends("hook"))
        return true;
    // filter.<driver>.clean / smudge / process, lfs.extension.<name>.clean / smudge
    if ((section == "filter" || section == "lfs") && (last == "clean" || last == "smudge" || last == "process"))
        return true;
    return false;
}

// 458 review round 1 (N6): a configuration key whose value may hold a secret - any credential.* key (an
// inline helper "!f() { echo password=...; }; f", a user name), an http[.<url>].extraHeader (an
// "Authorization: Bearer ..." header), and a key whose last part names a password, a token or a secret
// (sendemail.smtpPass, ...); review round 2 (V2-1): or an API key, a private key or a personal access token
// ("pat" as the whole last part: foo.apiKey, azure.pat). 'key' as Git prints it (the section and the name in
// any case)
inline bool SalGitConfigKeyMayHoldSecret(const std::string& key)
{
    std::string k = key;
    for (char& c : k)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    if (k.compare(0, 11, "credential.") == 0)
        return true;
    size_t dot = k.rfind('.');
    std::string last = dot == std::string::npos ? k : k.substr(dot + 1);
    if (k.compare(0, 5, "http.") == 0 && last == "extraheader")
        return true;
    // (review round 9, R8-S1: the whole value of a key that holds a command)
    if (SalGitConfigKeyHoldsCommand(key))
        return true;
    // (review round 4, V3-2: and "pwd" - foo.pwd -, an auth key - deepl.authKey)
    return last.find("pass") != std::string::npos || last.find("token") != std::string::npos ||
           last.find("secret") != std::string::npos || last.find("apikey") != std::string::npos ||
           last.find("api-key") != std::string::npos || last.find("privatekey") != std::string::npos ||
           last.find("private-key") != std::string::npos || last == "pat" || last.find("pwd") != std::string::npos ||
           last.find("authkey") != std::string::npos || last.find("auth-key") != std::string::npos;
}

// 458 review round 4 (V3-2): a value that holds a secret whatever its key - an HTTP header with a token
// ("Authorization: ...", "PRIVATE-TOKEN: ..." - an alias that runs curl, a header of another tool) and an
// sshpass command ("sshpass -p <password> ssh" in core.sshCommand or an alias); any case. Read in place.
// Review round 5 (V4-1): also a "password=" / "pass=" / "passwd=" / "token=" anywhere (an alias's inline
// credential helper: "... echo password=...; ..."), "--password", plink's "-pw <password>" and curl's /
// wget's "-u <user>:<password>" / "--user <user>:<password>" (attached, after a space or '='); hiding a value
// that only looks like one costs a "***" in the log.
// Review round 8: also the headers "X-Api-Key:" / "Api-Key:" / "ApiKey:", "Cookie:", any "...-Token:"
// ("X-Auth-Token:", "Private-Token:") and a "Bearer " anywhere; npm's "_authToken" / "_auth"; an option word
// whose name holds a token, a secret, a password, a passphrase, an API key or a bearer ("--token X",
// "--access-token X", "--api-key=X", "--oauth2-bearer X") followed by a value; curl's "--proxy-user" / "-U
// <user>:<password>"; and a "-p" with a value glued to it (mysql's "-p<password>"): "-p" alone, "-p 22" and
// "-P3306" stay readable, "ssh -p2222" is hidden too - a false positive only hides a value in the log, it
// never changes what runs
inline bool SalGitConfigValueMayHoldSecret(std::string_view value)
{
    auto lower = [](char c)
    { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; };
    auto at = [&](size_t i, const char* m) -> bool
    {
        size_t n = strlen(m);
        if (i + n > value.size())
            return false;
        for (size_t j = 0; j < n; j++)
            if (lower(value[i + j]) != m[j])
                return false;
        return true;
    };
    auto space = [](char c)
    { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\'' || c == '"'; };
    static const char* marks[] = {"authorization:", "private-token:", "sshpass", "password=", "pass=", "passwd=", "token=", "--password",
                                  // (review round 8)
                                  "api-key:", "apikey:", "api_key:", "cookie:", "token:", "bearer ", "bearer\t", "_authtoken"};
    // (review round 8: the parts of an option's name that make its value a secret)
    static const char* secretWords[] = {"token", "secret", "passw", "passphrase", "apikey", "api-key", "api_key", "bearer", "authkey", "auth-key"};
    auto word = [](char c)
    { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    for (size_t i = 0; i < value.size(); i++)
    {
        for (const char* m : marks)
            if (at(i, m))
                return true;
        // (review round 8: npm's "_auth" as a whole name - not "$GIT_AUTHOR_NAME")
        if (at(i, "_auth") && (i + 5 == value.size() || !word(value[i + 5])))
            return true;
        if (i > 0 && !space(value[i - 1]))
            continue; // (the options below are whole words)
        if (at(i, "-pw") && (i + 3 == value.size() || space(value[i + 3])))
            return true;
        // (review round 8: "-p<password>" - a lower-case "-p" with a value glued to it; "-P" is a port's)
        if (i + 2 < value.size() && value[i] == '-' && value[i + 1] == 'p' && !space(value[i + 2]) && value[i + 2] != '=')
            return true;
        // (review round 8: an option word whose name names a secret, followed by a value - attached by '=' or
        // after spaces)
        if (value[i] == '-')
        {
            size_t w = i;
            while (w < value.size() && !space(value[w]) && value[w] != '=')
                w++;
            std::string name;
            for (size_t j = i; j < w; j++)
                name += lower(value[j]);
            bool secretName = name == "--pass";
            for (const char* s : secretWords)
                secretName = secretName || name.find(s) != std::string::npos;
            if (secretName && w < value.size())
            {
                size_t v = w + 1;
                while (v < value.size() && space(value[v]))
                    v++;
                if (v < value.size() && !space(value[v]))
                    return true;
            }
        }
        size_t o = at(i, "--proxy-user") ? i + 12 : at(i, "--user") ? i + 6
                                                : at(i, "-u")       ? i + 2
                                                                    : std::string_view::npos;
        if (o == std::string_view::npos)
            continue;
        if (o < value.size() && (value[o] == '=' || space(value[o])))
            while (o < value.size() && (value[o] == '=' || space(value[o])))
                o++;
        else if (o - i > 2)
            continue; // ("--username", "--users", "--proxy-users": another option)
        size_t e = o;
        while (e < value.size() && !space(value[e]))
            e++;
        size_t colon = value.find(':', o);
        if (colon != std::string_view::npos && colon > o && colon + 1 < e)
            return true; // (a "user:password" argument)
    }
    return false;
}

// 458 review round 4 (V3-2): the value of a configuration key as the command log keeps it - "***" for a key
// that may hold a secret (SalGitConfigKeyMayHoldSecret) or a value that does (SalGitConfigValueMayHoldSecret);
// a proxy's address (a key whose last part is "proxy": http.proxy, http.<url>.proxy, remote.<name>.proxy)
// written without a scheme - "user:password@host:port", which SalGitRedactUrls never sees - loses its
// user-info ("***@host:port": the proxy's host stays visible); any other value as it is
inline std::string SalGitRedactConfigValue(const std::string& key, std::string_view value)
{
    if (value.empty())
        return std::string();
    if (SalGitConfigKeyMayHoldSecret(key) || SalGitConfigValueMayHoldSecret(value))
        return "***";
    size_t dot = key.rfind('.');
    std::string last = dot == std::string::npos ? key : key.substr(dot + 1);
    for (char& c : last)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    if (last == "proxy" && value.find("://") == std::string_view::npos)
    {
        // (review round 5, V4-1: a password may hold a '/' - "alice:pa/ss@proxy": a ':' before the first '/')
        size_t at = value.rfind('@');
        size_t slash = value.find('/');
        size_t colon = value.find(':');
        if (at != std::string_view::npos && (slash == std::string_view::npos || slash > at || colon < slash))
            return "***" + std::string(value.substr(at));
    }
    return std::string(value);
}

// 458 review round 1 (N6): the output of "git config --list / --get-regexp" as the command log keeps it -
// the value of every key SalGitConfigKeyMayHoldSecret names becomes "***". 'z': the output of -z
// ("key\nvalue" entries ended by NUL; a --show-scope / --show-origin entry before them has no line
// break and stays); else one entry per line, "key=value" (--list) or "key value" (--get-regexp). The
// 455 pull read "config -z --list" and logged an inline helper's password (only URLs and the
// credential protocol's own lines were redacted)
inline std::string SalGitRedactConfigOutput(const std::string& out, bool z)
{
    std::string r;
    r.reserve(out.size());
    char end = z ? '\0' : '\n';
    // (review round 9, R8-S1: in the line form a value with a line break goes on over the next lines - a
    // line that does not start with a key as Git prints it ("section[.subsection].name", the name a letter
    // then letters, digits and '-') after a hidden value is part of it and hidden whole)
    auto looksLikeKey = [](std::string_view key)
    {
        size_t tab = key.rfind('\t'); // (--show-scope / --show-origin: "<scope>\t<origin>\t<key>=<value>")
        if (tab != std::string_view::npos)
            key = key.substr(tab + 1);
        size_t first = key.find('.'), last = key.rfind('.');
        if (first == std::string_view::npos || first == 0 || last + 1 >= key.size())
            return false;
        auto letter = [](char c)
        { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
        auto digitOrDash = [](char c)
        { return (c >= '0' && c <= '9') || c == '-'; };
        for (size_t i = 0; i < first; i++)
            if (!letter(key[i]) && !digitOrDash(key[i]))
                return false;
        if (!letter(key[last + 1]))
            return false;
        for (size_t i = last + 2; i < key.size(); i++)
            if (!letter(key[i]) && !digitOrDash(key[i]))
                return false;
        return true;
    };
    bool hidden = false; // (the line form: the last entry's value was hidden)
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find(end, p);
        size_t stop = e == std::string::npos ? out.size() : e;
        // the key ends at the line break (-z), else at the first '=' or ' '
        size_t k = z ? out.find('\n', p) : out.find_first_of("= ", p);
        bool entry = k != std::string::npos && k < stop;
        if (!z && hidden && !(entry && looksLikeKey(std::string_view(out).substr(p, k - p))))
        {
            // (a line of the hidden value)
            size_t lineEnd = stop > p && out[stop - 1] == '\r' ? stop - 1 : stop;
            if (lineEnd > p)
                r.append("***");
            r.append(out, lineEnd, stop - lineEnd);
        }
        else if (entry)
        {
            // (review round 4, V3-2: the value by SalGitRedactConfigValue - a secret value under any key, a
            // proxy's user-info)
            r.append(out, p, k + 1 - p);
            size_t valueEnd = stop;
            if (!z && valueEnd > k + 1 && out[valueEnd - 1] == '\r')
                valueEnd--; // (the CR of a CRLF line stays)
            std::string_view value = std::string_view(out).substr(k + 1, valueEnd - k - 1);
            // (review round 9: the line form of --show-scope / --show-origin puts "<scope>\t<origin>\t" before
            // the key)
            size_t keyStart = p;
            if (!z)
            {
                size_t tab = out.rfind('\t', k);
                if (tab != std::string::npos && tab >= p)
                    keyStart = tab + 1;
            }
            std::string kept = SalGitRedactConfigValue(out.substr(keyStart, k - keyStart), value);
            hidden = kept != value;
            r.append(kept);
            r.append(out, valueEnd, stop - valueEnd);
        }
        else
        {
            r.append(out, p, stop - p);
            hidden = false;
        }
        if (e == std::string::npos)
            break;
        r += end;
        p = e + 1;
    }
    return r;
}

// 458 review round 9 (R8-S1): the arguments of a Git command line as the command log (and a progress step)
// shows them - the value of each "-c <key>=<value>" before the command and the values after the key of a
// "git config [<options>] [<subcommand>] <key> <value>..." by SalGitRedactConfigValue (a key that holds a
// command or a secret, a secret value: "-c core.sshCommand=***", "config alias.x ***"); every other argument
// as it is. 'args' without "git" itself, UTF-8
inline std::vector<std::string> SalGitRedactConfigArgs(std::vector<std::string> args)
{
    auto redactPair = [](std::string& kv)
    {
        size_t eq = kv.find('=');
        if (eq != std::string::npos && eq > 0)
            kv = kv.substr(0, eq + 1) + SalGitRedactConfigValue(kv.substr(0, eq), std::string_view(kv).substr(eq + 1));
    };
    size_t i = 0;
    // Git's options before the command (git.c handle_options): those that take the next argument
    while (i < args.size() && !args[i].empty() && args[i][0] == '-')
    {
        const std::string& a = args[i];
        if (a == "-c")
        {
            if (i + 1 < args.size())
                redactPair(args[i + 1]);
            i += 2;
        }
        else if (a == "-C" || a == "--git-dir" || a == "--work-tree" || a == "--namespace" || a == "--config-env" ||
                 a == "--super-prefix")
            i += 2;
        else
            i++;
    }
    if (i >= args.size() || args[i] != "config")
        return args;
    std::string key;
    bool options = true, first = true;
    for (size_t j = i + 1; j < args.size(); j++)
    {
        const std::string& a = args[j];
        if (options && (a == "--end-of-options" || a == "--"))
        {
            options = false;
            continue;
        }
        if (options && !a.empty() && a[0] == '-')
        {
            if (a == "--file" || a == "-f" || a == "--blob" || a == "--type" || a == "-t" || a == "--default" || a == "--comment" ||
                a == "--value" || a == "--url")
                j++; // (the option's value is no key)
            continue;
        }
        // (Git 2.46's subcommands: "config set <key> <value>", "config get <key>")
        if (first && (a == "set" || a == "get" || a == "unset" || a == "list" || a == "edit" || a == "rename-section" ||
                      a == "remove-section"))
        {
            first = false;
            continue;
        }
        first = false;
        if (key.empty())
            key = a;
        else
            args[j] = SalGitRedactConfigValue(key, args[j]);
    }
    return args;
}
